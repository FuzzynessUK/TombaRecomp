"""Writes src/mods/tomba_event_helper_data.inc from the apworld in tools/archipelago/tomba_recomp.

The Event Helper (src/mods/tomba_event_helper.cpp) shows every event, grouped by
the area it is in, coloured by whether it can be done yet. That needs the same
logic the apworld uses: what starts and clears each event, and which regions can
be reached through which doors. The apworld's rules are recorded here as trees
(the rule_builder classes and the `state` lambdas are stood in for by recorders)
and written out as flat tables the game evaluates against its own memory:

    python tools/archipelago/gen_event_helper.py

Archipelago itself is not needed.
"""
import importlib
import os
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
APWORLD = os.path.join(HERE, "tomba_recomp")
OUT = os.path.join(HERE, "..", "..", "src", "mods", "tomba_event_helper_data.inc")


# ---- rule recorders ----

class R:
    """One rule node: ("has", item, count) / ("loc", name) / ("region", name) /
    ("and", children) / ("or", children) / ("true",)."""

    def __init__(self, kind, *args):
        self.kind = kind
        self.args = args

    def _join(self, kind, other):
        other = to_rule(other)
        children = []
        for part in (self, other):
            if part.kind == kind:
                children.extend(part.args[0])
            else:
                children.append(part)
        return R(kind, children)

    def __and__(self, other):
        return self._join("and", other)

    def __or__(self, other):
        return self._join("or", other)

    __rand__ = __and__
    __ror__ = __or__


def Has(item, count=1, *args, **kwargs):
    return R("has", item, count)


def CanReachLocation(name, *args, **kwargs):
    return R("loc", name)


def CanReachRegion(name, *args, **kwargs):
    return R("region", name)


class FakeState:
    def has(self, item, player=None, count=1):
        return R("has", item, count)

    def can_reach_location(self, name, player=None):
        return R("loc", name)

    def can_reach_region(self, name, player=None):
        return R("region", name)


def to_rule(rule):
    if rule is None:
        return R("true")
    if isinstance(rule, R):
        return rule
    if callable(rule):
        return to_rule(rule(FakeState()))
    raise TypeError(f"unknown rule {rule!r}")


class _Anything:
    def __init__(self, *args, **kwargs):
        pass

    def __call__(self, *args, **kwargs):
        return _Anything()

    def __getattr__(self, name):
        return _Anything()

    def __or__(self, other):
        return _Anything()

    __and__ = __rand__ = __ror__ = __or__


def _module(name, **attrs):
    module = types.ModuleType(name)
    module.__dict__.update(attrs)
    module.__getattr__ = lambda attr: _Anything
    sys.modules[name] = module
    return module


class EntranceType:
    ONE_WAY = 1
    TWO_WAY = 2


_module("BaseClasses", Item=_Anything, Location=_Anything, Region=_Anything, Entrance=_Anything,
        CollectionRule=object, ItemClassification=_Anything(), LocationProgressType=_Anything())
_module("rule_builder")
_module("rule_builder.rules", Has=Has, CanReachLocation=CanReachLocation, CanReachRegion=CanReachRegion, Rule=R)
_module("entrance_rando", EntranceType=EntranceType)
_module("CommonClient", logger=_Anything())

for name, path in [("tomba_recomp", APWORLD), ("tomba_recomp.client", os.path.join(APWORLD, "client"))]:
    package = types.ModuleType(name)
    package.__path__ = [path]
    sys.modules[name] = package

constants = importlib.import_module("tomba_recomp.constants")
items = importlib.import_module("tomba_recomp.items")
events = importlib.import_module("tomba_recomp.events")
sections = importlib.import_module("tomba_recomp.sections")
regions = importlib.import_module("tomba_recomp.regions")
locations = importlib.import_module("tomba_recomp.locations")

Sections = sections.Sections
EventHandler = events.EventHandler


# ---- the region graph, recorded from regions.connect_regions ----

class FakeRegion:
    def __init__(self, name):
        self.name = name

    def connect(self, target, name, rule=None):
        edges.append((self.name, target.name, to_rule(rule), name))
        return _Anything()


class FakeWorld:
    player = 1

    def __init__(self):
        self.multiworld = _Anything()
        self._regions = {}

    def get_region(self, name):
        return self._regions.setdefault(name, FakeRegion(name))


edges = []
regions.connect_regions(FakeWorld())

# The randomizable doors, by the entrance name connect() gives each direction:
# (area, section, entrance id) of the side it is taken from. The entrance
# randomizer's pairings (slot_data entrance_pairings) are keyed the same way.
door_by_entrance = {}
for door in regions.get_randomizable_doors(1):
    door_by_entrance[door.name] = (door.source.area_id, door.source.section_id, door.start_id)
    if door.back_start_id is not None:
        door_by_entrance[door.back_name] = (door.target.area_id, door.target.section_id, door.back_start_id)


# ---- areas ----

# The game's area numbers (8009BCC8), named as the player knows them.
AREA_NAMES = {
    0x00: "Village of All Beginnings",
    0x01: "Dwarf Forest",
    0x02: "Dwarf Village",
    0x03: "Phoenix Mountain",
    0x04: "Haunted Mansion",
    0x05: "Baccus Village",
    0x06: "Mermaid Beach",
    0x08: "Baccus Lake",
    0x09: "Mushroom Forest",
    0x0A: "Masakari Jungle",
    0x0B: "Lumberjack Town",
    0x0D: "Pig Island",
    0x0E: "Evil Pig Bosses",
    0x0F: "Other",
    0x10: "Clock Tower",
    0x11: "Iron Castle",
    0x12: "Village of Civilization",
    # Listed on their own (no game area of their own: ids from 0x20)
    0x20: "Lava Caves",
    0x21: "Hidden Village",
    0x22: "Mansion",
    0x23: "Trick Village",
    0x24: "Watch Tower",
    0x25: "Charity Square",
    0x26: "Underground Maze",
    0x27: "Phoenix's Nest",
}

# The order areas are listed in: the game's, each split-off place after the
# area it is part of.
AREA_ORDER = [0x00, 0x01, 0x24, 0x25, 0x02, 0x26, 0x03, 0x21, 0x27, 0x20, 0x04, 0x05, 0x06, 0x08, 0x09,
              0x22, 0x0A, 0x23, 0x0B, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12]

# Areas the game reuses for a restored (purified) copy: shown and highlighted
# as the area they restore.
AREA_ALIASES = {0x07: 0x01, 0x13: 0x02, 0x0C: 0x0F}

# Regions the sections table does not place in an area.
REGION_AREA_OVERRIDES = {
    "Menu": 0x00,
    "Lava Caves (Purified)": 0x03,
    "Underground Maze Inner": 0x02,
}

region_area = {}
for section in Sections.all_sections():
    region_area.setdefault(section.name, AREA_ALIASES.get(section.area_id, section.area_id))
region_area.update(REGION_AREA_OVERRIDES)

# Places listed on their own, by region name
SPLIT_REGIONS = {
    "Lava Caves": 0x20,
    "Lava Caves (Purified)": 0x20,
    "Hidden Village": 0x21,
    "Mansion": 0x22,
    "Mansion Ascending Stairs": 0x22,
    "Mansion Descending Stairs": 0x22,
    "Mansion Grandfather Clock Room": 0x22,
    "Trick Village": 0x23,
    # user 2026-12-10: Dwarf Forest / Watch Tower / Underground Maze / Charity
    # Square and Phoenix Mountain / Hidden Village / Phoenix's Nest apart
    "Watch Tower": 0x24,
    "Watch Tower Purified": 0x24,
    "Charity Square": 0x25,
    "Charity Square Purified": 0x25,
    "Underground Maze": 0x26,
    "Underground Maze Inner": 0x26,
    "Million Year Old Man's Room": 0x26,
    "Phoenix's Nest": 0x27,
}
region_area.update(SPLIT_REGIONS)
assert sorted(AREA_ORDER) == sorted(AREA_NAMES), "AREA_ORDER must list every area once"

# Items the apworld names that are not inventory items: money thresholds.
AP_THRESHOLDS = {"150,000 AP": 150}
# Logic events read from the game's ability word 8009BCEC (constants.ANIMAL_DASH:
# the monkey teaches it, or open world gives it at the start)
ABILITY_BITS = {"Animal Dash": 0x40}
# ...and from the purification flags 8009C62B (constants.LAVA_CAVES_PURIFIED)
PURIFIED_BITS = {"Lava Caves Purified": 0x04}


def c_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    item_ids = {data.name: data.game_id for data in items.ItemHandler.item_table} \
        if hasattr(items.ItemHandler, "item_table") else {}
    if not item_ids:
        for value in vars(items.ItemHandler).values():
            if isinstance(value, list):
                for data in value:
                    if hasattr(data, "game_id") and hasattr(data, "name"):
                        item_ids[data.name] = data.game_id
    event_ids = {e.name: e.id for e in EventHandler.event_table}

    region_names = sorted({name for edge in edges for name in edge[:2]}
                          | {e.region for e in EventHandler.event_table})
    region_index = {name: i for i, name in enumerate(region_names)}

    nodes = []       # (op, a, b): op 0 true, 1 has(item a, count b), 2 started(ev a),
                     # 3 cleared(ev a), 4 region(a), 5 and(first child list index a, count b), 6 or,
                     # 7 AP money >= a thousand, 8 ability bits a set (8009BCEC),
                     # 9 purification bits a set (8009C62B)
    child_list = []
    unknown = set()

    def emit(rule):
        k = rule.kind
        if k == "true":
            nodes.append((0, 0, 0))
        elif k == "has":
            name, count = rule.args
            if name in AP_THRESHOLDS:
                nodes.append((7, AP_THRESHOLDS[name], 0))
            elif name in ABILITY_BITS:
                nodes.append((8, ABILITY_BITS[name], 0))
            elif name in PURIFIED_BITS:
                nodes.append((9, PURIFIED_BITS[name], 0))
            elif name not in item_ids:
                unknown.add(("item", name))
                nodes.append((0, 0, 0))
            else:
                nodes.append((1, item_ids[name], count))
        elif k == "loc":
            name = rule.args[0]
            for suffix, op in ((" Started", 2), (" Cleared", 3)):
                if name.endswith(suffix) and name[: -len(suffix)] in event_ids:
                    nodes.append((op, event_ids[name[: -len(suffix)]], 0))
                    break
            else:
                unknown.add(("location", name))
                nodes.append((0, 0, 0))
        elif k == "region":
            name = rule.args[0]
            if name not in region_index:
                region_index[name] = len(region_names)
                region_names.append(name)
            nodes.append((4, region_index[name], 0))
        else:
            kids = [emit(child) for child in rule.args[0]]
            start = len(child_list)
            child_list.extend(kids)
            nodes.append((5 if k == "and" else 6, start, len(kids)))
        return len(nodes) - 1

    edge_rows = []
    for s_name, t_name, rule, entrance in edges:
        door = door_by_entrance.get(entrance, (0xFF, 0xFF, 0xFF))
        edge_rows.append((region_index[s_name], region_index[t_name], emit(rule)) + door)

    # (area, section) -> region, for the section Tomba is in and for where a
    # randomized door leads. Purified copies count as the section they restore.
    section_rows = []
    for section in Sections.all_sections():
        name = sections.purified_sections.get(section, section).name
        if name in region_index:
            section_rows.append((section.area_id, section.section_id, region_index[name]))
    event_rows = []
    for e in EventHandler.event_table:
        start_rule = emit(to_rule(e.started_rule))
        clear_rule = emit(to_rule(e.cleared_rule))
        area = region_area.get(e.region, 0x0F)
        event_rows.append((e.id, e.name, e.region, area, start_rule, clear_rule))

    # Item locations (chests, pickups, rewards): what the Check Tracker lists
    # besides the events. The "Cleared" event locations are the events.
    location_rows = []
    for loc in locations.LocationHandler.location_table:
        if not isinstance(loc, locations.ItemLocData):
            continue
        if loc.region not in region_index:
            unknown.add(("region", loc.region))
            continue
        rule = to_rule(loc.rule)
        # A reward of an event is sent when the event is cleared: completable
        # by the event's own clear rule too (the Mixer's Bananas are gone once
        # they are juice, but the Banana Juice in hand still clears the event)
        # ...and only once the event can start (Win the Race: its rule alone says
        # nothing of Ready, Set, Go!'s start)
        loc_region = loc.region
        if loc.event is not None:
            ev = EventHandler.by_name[loc.event]
            rule = (rule & to_rule(ev.started_rule)) | to_rule(ev.cleared_rule)
            # listed where the event is done, not where the apworld files it
            if ev.region in region_index:
                loc_region = ev.region
        rule = emit(rule)
        kind = 1 if loc.is_chest() else 0
        bonus = 1 if loc.is_bonus() else 0
        address = (0x80000000 | loc.at.address) if loc.at is not None else 0
        mask = loc.at.mask if loc.at is not None else 0
        area = region_area.get(loc_region, 0x0F)
        location_rows.append((loc.id, loc.base_name, region_index[loc_region], area, rule, kind, bonus,
                              address, mask, loc.item.game_id if loc.item else 0))

    for kind, name in sorted(unknown):
        print(f"warning: unknown {kind} {name!r} (treated as always true)")

    item_names = {v: k for k, v in item_ids.items()}
    lines = [
        "// Generated by tools/archipelago/gen_event_helper.py from the apworld in",
        "// tools/archipelago/tomba_recomp. Do not edit: change the apworld and run it again.",
        "",
        "namespace teh {",
        "",
        "enum RuleOp : uint8_t { OP_TRUE, OP_HAS, OP_STARTED, OP_CLEARED, OP_REGION, OP_AND, OP_OR, OP_AP_K, OP_ABILITY, OP_PURIFIED };",
        "struct RuleNode { uint8_t op; uint16_t a; uint16_t b; };",
        "struct Edge { uint16_t from, to, rule; uint8_t door_area, door_section, door_entrance; };",
        "struct SectionRegion { uint8_t area, section; uint16_t region; };",
        "struct EventRow { uint8_t id; const char* name; uint16_t region; uint8_t area; uint16_t start_rule, clear_rule; };",
        "struct AreaRow { uint8_t id; const char* name; };",
        "// kind 0 item (pickup, reward), 1 chest; at: collected flag (0 none); vanilla: the item it holds in the game",
        "struct LocationRow { uint16_t ap_id; const char* name; uint16_t region; uint8_t area; uint16_t rule;",
        "                     uint8_t kind, bonus; uint32_t at; uint8_t at_mask, vanilla; };",
        "struct ItemName { uint8_t id; const char* name; };",
        "",
        f"constexpr uint16_t kMenuRegion = {region_index['Menu']};",
        "",
        "constexpr const char* kRegionNames[] = {",
    ]
    lines += [f"    {c_string(name)}," for name in region_names]
    lines += ["};", "", "constexpr uint8_t kRegionArea[] = {"]
    lines += [f"    0x{region_area.get(name, 0x0F):02X},  // {name}" for name in region_names]
    lines += ["};", "", "constexpr RuleNode kRules[] = {"]
    lines += [f"    {{ {op}, {a}, {b} }}," for op, a, b in nodes]
    lines += ["};", "", "constexpr uint16_t kRuleChildren[] = {"]
    for i in range(0, len(child_list), 16):
        lines.append("    " + ", ".join(str(c) for c in child_list[i:i + 16]) + ",")
    lines += ["};", "", "constexpr Edge kEdges[] = {"]
    lines += [f"    {{ {s}, {t}, {r}, 0x{a:02X}, 0x{sc:02X}, 0x{e:02X} }}," for s, t, r, a, sc, e in edge_rows]
    lines += ["};", "", "constexpr SectionRegion kSectionRegions[] = {"]
    lines += [f"    {{ 0x{a:02X}, 0x{sc:02X}, {r} }}," for a, sc, r in section_rows]
    lines += ["};", "", "constexpr EventRow kEvents[] = {"]
    lines += [f"    {{ 0x{i:02X}, {c_string(n)}, {region_index[r]}, 0x{a:02X}, {s}, {c} }},"
              for i, n, r, a, s, c in event_rows]
    lines += ["};", "", "constexpr LocationRow kLocations[] = {"]
    lines += [f"    {{ {i}, {c_string(n)}, {r}, 0x{a:02X}, {ru}, {k}, {b}, 0x{ad:08X}, 0x{m:02X}, 0x{v:02X} }},"
              for i, n, r, a, ru, k, b, ad, m, v in location_rows]
    lines += ["};", "", "constexpr uint8_t kListedAreas = 0x40;   // listed area ids are below this",
              "", "// Area the game is in (8009BCC8) -> area it is listed under", "constexpr uint8_t kAreaAlias[0x20] = {"]
    lines.append("    " + ", ".join(f"0x{AREA_ALIASES.get(a, a):02X}" for a in range(0x20)) + ",")
    lines += ["};", "", "constexpr AreaRow kAreas[] = {"]
    lines += [f"    {{ 0x{i:02X}, {c_string(AREA_NAMES[i])} }}," for i in AREA_ORDER]
    lines += ["};", "", "constexpr ItemName kItemNames[] = {"]
    lines += [f"    {{ 0x{i:02X}, {c_string(n)} }}," for i, n in sorted(item_names.items())]
    lines += ["};", "", "}  // namespace teh", ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print(f"wrote {OUT}: {len(event_rows)} events, {len(region_names)} regions, "
          f"{len(edge_rows)} edges, {len(nodes)} rule nodes, {len(location_rows)} locations")


if __name__ == "__main__":
    main()
