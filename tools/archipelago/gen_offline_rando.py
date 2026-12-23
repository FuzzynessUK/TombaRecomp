"""Writes src/mods/tomba_offline_rando_data.inc from the apworld in tools/archipelago/tomba_recomp.

The Offline Randomizer mod (src/mods/tomba_offline_rando.cpp) shuffles Tomba's
items without an Archipelago server. It needs the apworld's whole logic: the
regions and doors, every location with its rule, the item pool, the starting
items and the goal. This script runs the apworld's own create_regions,
create_items and set_rules against a small stand-in for Archipelago that only
records what they build, once per combination of the options the mod offers,
and writes the result as flat tables the game's native fill reads:

    python tools/archipelago/gen_offline_rando.py

Every other option takes the value tools/archipelago/Tomba!.yaml recommends.
Archipelago itself is not needed.
"""
import ast
import importlib
import itertools
import os
import re
import sys
import types
from enum import IntFlag

HERE = os.path.dirname(os.path.abspath(__file__))
APWORLD = os.path.join(HERE, "tomba_recomp")
YAML = os.path.join(HERE, "Tomba!.yaml")
OUT = os.path.join(HERE, "..", "..", "src", "mods", "tomba_offline_rando_data.inc")

# The options the mod offers, in the order of the config index bits.
CONFIG_OPTIONS = ["open_world", "start_with_baron", "start_with_parasol"]


# ---- rules, recorded as trees ----

class R:
    """("has", item, count) / ("loc", name) / ("region", name) / ("and", kids) / ("or", kids) / ("true",)"""

    def __init__(self, kind, *args):
        self.kind = kind
        self.args = args

    def _join(self, kind, other):
        other = to_rule(other)
        kids = []
        for part in (self, other):
            if part.kind == kind:
                kids.extend(part.args[0])
            else:
                kids.append(part)
        return R(kind, kids)

    def __and__(self, other):
        return self._join("and", other)

    def __or__(self, other):
        return self._join("or", other)

    __rand__ = __and__
    __ror__ = __or__

    def __bool__(self):
        raise TypeError("a rule was tested for truth (python or/and/not/if): it cannot be recorded")


def Has(item, count=1, *args, **kwargs):
    return R("has", item, count)


def CanReachLocation(name, *args, **kwargs):
    return R("loc", name)


def CanReachRegion(name, *args, **kwargs):
    return R("region", name)


def True_(*args, **kwargs):
    return R("true")


class FakeState:
    def has(self, item, player=None, count=1):
        return R("has", item, count)

    def can_reach_location(self, name, player=None):
        return R("loc", name)

    def can_reach_region(self, name, player=None):
        return R("region", name)


class _BoolToBits(ast.NodeTransformer):
    """`a or b` -> `a | b`, `a and b` -> `a & b`: Python's own `or`/`and` cannot
    be recorded (they test the first rule's truth and drop the rest)."""

    def visit_BoolOp(self, node):
        self.generic_visit(node)
        op = ast.BitOr() if isinstance(node.op, ast.Or) else ast.BitAnd()
        out = node.values[0]
        for value in node.values[1:]:
            out = ast.BinOp(left=out, op=op, right=value)
        return ast.copy_location(out, node)


_lambda_cache = {}


def _recordable(fn):
    """The rule function with or/and in its lambda body made recordable."""
    code = fn.__code__
    if fn.__name__ != "<lambda>":
        return fn
    key = code
    if key in _lambda_cache:
        return _lambda_cache[key]
    tree = ast.parse(open(code.co_filename, encoding="utf-8").read())
    found = [n for n in ast.walk(tree) if isinstance(n, ast.Lambda) and n.lineno == code.co_firstlineno]
    if len(found) != 1:
        raise RuntimeError(f"{code.co_filename}:{code.co_firstlineno}: {len(found)} lambdas on the line")
    lam = _BoolToBits().visit(found[0])
    expr = ast.Expression(body=lam)
    ast.fix_missing_locations(expr)
    scope = dict(fn.__globals__)
    for name, cell in zip(code.co_freevars, fn.__closure__ or ()):
        scope[name] = cell.cell_contents
    new = eval(compile(expr, code.co_filename, "eval"), scope)
    _lambda_cache[key] = new
    return new


def to_rule(rule):
    if rule is None:
        return R("true")
    if isinstance(rule, R):
        return rule
    if callable(rule):
        return to_rule(_recordable(rule)(FakeState()))
    raise TypeError(f"unknown rule {rule!r}")


# ---- a stand-in for the parts of Archipelago the apworld uses ----

class IC(IntFlag):
    filler = 0
    progression = 1
    useful = 2
    trap = 4
    skip_balancing = 8
    progression_skip_balancing = 9


class LocationProgressType:
    DEFAULT = 1
    PRIORITY = 2
    EXCLUDED = 3


class EntranceType:
    ONE_WAY = 1
    TWO_WAY = 2


class Item:
    game = None

    def __init__(self, name, classification, code, player):
        self.name = name
        self.classification = classification
        self.code = code
        self.player = player


class Location:
    game = None

    def __init__(self, player, name="", address=None, parent=None):
        self.player = player
        self.name = name
        self.address = address
        self.parent_region = parent
        self.item = None
        self.locked = False
        self.rule = R("true")
        self.progress_type = LocationProgressType.DEFAULT

    def place_locked_item(self, item):
        self.item = item
        self.locked = True


class Entrance:
    def __init__(self, name, parent, target, rule):
        self.name = name
        self.parent_region = parent
        self.connected_region = target
        self.rule = rule
        self.randomization_type = EntranceType.ONE_WAY


class Region:
    def __init__(self, name, player, multiworld, hint=None):
        self.name = name
        self.player = player
        self.multiworld = multiworld
        self.locations = []
        self.exits = []

    def add_locations(self, locations, location_type=None):
        for name, address in locations.items():
            loc = (location_type or Location)(self.player, name, address, self)
            self.locations.append(loc)

    def add_event(self, location_name, item_name=None, rule=None, location_type=None, item_type=None,
                  show_in_spoiler=True):
        loc = (location_type or Location)(self.player, location_name, None, self)
        loc.place_locked_item(Item(item_name or location_name, IC.progression, None, self.player))
        if rule is not None:
            loc.rule = to_rule(rule)
        self.locations.append(loc)
        return loc

    def connect(self, target, name=None, rule=None):
        e = Entrance(name or f"{self.name} -> {target.name}", self, target, to_rule(rule))
        self.exits.append(e)
        return e


class MultiWorld:
    def __init__(self):
        self.regions = []
        self.itempool = []

    def register_indirect_condition(self, region, entrance):
        pass

    def get_locations(self, player=None):
        return [loc for region in self.regions for loc in region.locations]

    def get_unfilled_locations(self, player=None):
        return [loc for loc in self.get_locations() if loc.item is None]


class World:
    def __init__(self, options):
        self.player = 1
        self.multiworld = MultiWorld()
        self.options = options
        self.precollected = []
        self.completion = None
        self.random = None

    def get_region(self, name):
        for r in self.multiworld.regions:
            if r.name == name:
                return r
        raise KeyError(name)

    def get_location(self, name):
        for loc in self.multiworld.get_locations():
            if loc.name == name:
                return loc
        raise KeyError(name)

    def push_precollected(self, item):
        self.precollected.append(item)

    def set_rule(self, location, rule):
        location.rule = to_rule(rule)

    def set_completion_rule(self, rule):
        self.completion = to_rule(rule)

    def create_filler(self):
        return self.create_item(FILLER)


class _Anything:
    def __init__(self, *args, **kwargs):
        pass

    def __call__(self, *args, **kwargs):
        return _Anything()

    def __getattr__(self, name):
        return _Anything()


def _module(name, **attrs):
    module = types.ModuleType(name)
    module.__dict__.update(attrs)
    module.__getattr__ = lambda attr: _Anything
    sys.modules[name] = module
    return module


class _Option:
    """Options' class attributes are read (option_x, default, range); a value is set per run."""

    def __init__(self, value=None):
        self.value = value

    def __bool__(self):
        return bool(self.value)

    def __eq__(self, other):
        return self.value == (other.value if isinstance(other, _Option) else other)

    def __hash__(self):
        return hash(self.value)


class Toggle(_Option):
    default = 0


class DefaultOnToggle(Toggle):
    default = 1


class Choice(_Option):
    default = 0


class Range(_Option):
    default = 0


class OptionSet(_Option):
    default = frozenset()


def dataclass_passthrough(cls=None, **kwargs):
    return cls if cls is not None else (lambda c: c)


_module("BaseClasses", Item=Item, Location=Location, Region=Region, Entrance=Entrance,
        CollectionRule=object, ItemClassification=IC, LocationProgressType=LocationProgressType,
        MultiWorld=MultiWorld)
_module("rule_builder")
_module("rule_builder.rules", Has=Has, CanReachLocation=CanReachLocation, CanReachRegion=CanReachRegion,
        Rule=R, True_=True_)
_module("entrance_rando", EntranceType=EntranceType, randomize_entrances=None,
        disconnect_entrance_for_randomization=None)
_module("CommonClient", logger=_Anything())
_module("Options", PerGameCommonOptions=object, ProgressionBalancing=Range, Toggle=Toggle,
        DefaultOnToggle=DefaultOnToggle, Choice=Choice, Range=Range, OptionSet=OptionSet)
_module("worlds")
_module("worlds.AutoWorld", World=World, WebWorld=object)
_module("Utils", visualize_regions=lambda *a, **k: None)

for name, path in [("tomba_recomp", APWORLD), ("tomba_recomp.client", os.path.join(APWORLD, "client"))]:
    package = types.ModuleType(name)
    package.__path__ = [path]
    sys.modules[name] = package

constants = importlib.import_module("tomba_recomp.constants")
options_mod = importlib.import_module("tomba_recomp.options")
items_mod = importlib.import_module("tomba_recomp.items")
events_mod = importlib.import_module("tomba_recomp.events")
regions_mod = importlib.import_module("tomba_recomp.regions")
locations_mod = importlib.import_module("tomba_recomp.locations")
rules_mod = importlib.import_module("tomba_recomp.rules")
open_world_mod = importlib.import_module("tomba_recomp.open_world")

ItemHandler = items_mod.ItemHandler
LocationHandler = locations_mod.LocationHandler

# Fillers are picked by the game when it fills a seed (the apworld's weights,
# recorded here): the item pool records how many it needs.
FILLER = "<filler>"
filler_weights = {}


def _record_filler(choices, random=None):
    filler_weights.clear()
    filler_weights.update(choices)
    return ItemHandler.by_name[next(iter(choices))]


ItemHandler._get_random_filler_item = staticmethod(_record_filler)
_real_create_item = ItemHandler.create_item


def _create_item(world, name):
    if name == FILLER:
        ItemHandler.get_random_filler_item(world)   # records this config's weights
        return Item(FILLER, IC.filler, None, 1)
    return _real_create_item(world, name)


ItemHandler.create_item = staticmethod(_create_item)


# ---- options ----

def yaml_defaults():
    """The most weighted value of each option in Tomba!.yaml."""
    values = {}
    current = None
    best = -1
    with open(YAML, encoding="utf-8-sig") as f:
        for raw in f:
            line = raw.split("#", 1)[0].rstrip()
            if not line.strip():
                continue
            indent = len(line) - len(line.lstrip())
            text = line.strip()
            if indent == 2 and text.endswith(":"):
                current, best = text[:-1], -1
            elif indent == 4 and current and ":" in text:
                key, weight = text.rsplit(":", 1)
                key = key.strip().strip("'\"")
                try:
                    weight = int(weight)
                except ValueError:
                    continue
                if weight > best:
                    best = weight
                    values[current] = key
    return values


def option_value(cls, text):
    if text is None:
        return cls.default
    if issubclass(cls, (Toggle,)):
        return 1 if text in ("true", "1", "on") else 0
    if issubclass(cls, Choice):
        attr = "option_" + text
        if hasattr(cls, attr):
            return getattr(cls, attr)
        return int(text)
    if issubclass(cls, OptionSet):
        return frozenset() if text in ("[]", "") else frozenset(re.findall(r"'([^']+)'", text))
    try:
        return int(text)
    except ValueError:
        return cls.default


class Options:
    pass


def make_options(overrides):
    yaml = yaml_defaults()
    opts = Options()
    fields = options_mod.TombaOptions.__annotations__
    for name, cls in fields.items():
        if isinstance(cls, str):
            cls = getattr(options_mod, cls, None) or getattr(sys.modules["Options"], cls, Range)
        value = overrides[name] if name in overrides else option_value(cls, yaml.get(name))
        setattr(opts, name, cls(value))
    # Not offered offline: the doors stay where they are
    opts.entrance_randomization = Toggle(0)
    return opts


# ---- one run of the apworld ----

def run(overrides):
    world_mod = importlib.import_module("tomba_recomp.world")
    TombaWorld = world_mod.TombaWorld
    world = TombaWorld.__new__(TombaWorld)
    World.__init__(world, make_options(overrides))
    world.create_regions()
    world.create_items()
    world.set_rules()
    return world


# ---- tables ----

class Tables:
    def __init__(self):
        self.nodes = []          # (op, a, b)
        self.node_index = {}
        self.children = []
        self.symbols = []        # logic items: real items, then logic events
        self.symbol_index = {}
        self.regions = []
        self.region_index = {}
        self.location_names = []   # every location name seen, so "loc" rules can name it
        self.location_name_index = {}

    def symbol(self, name):
        if name not in self.symbol_index:
            self.symbol_index[name] = len(self.symbols)
            self.symbols.append(name)
        return self.symbol_index[name]

    def region(self, name):
        if name not in self.region_index:
            self.region_index[name] = len(self.regions)
            self.regions.append(name)
        return self.region_index[name]

    def loc_name(self, name):
        if name not in self.location_name_index:
            self.location_name_index[name] = len(self.location_names)
            self.location_names.append(name)
        return self.location_name_index[name]

    def node(self, key):
        if key not in self.node_index:
            self.node_index[key] = len(self.nodes)
            self.nodes.append(key)
        return self.node_index[key]

    def emit(self, rule):
        k = rule.kind
        if k == "true":
            return self.node((0, 0, 0))
        if k == "has":
            name, count = rule.args
            return self.node((1, self.symbol(name), int(count)))
        if k == "loc":
            return self.node((2, self.loc_name(rule.args[0]), 0))
        if k == "region":
            return self.node((3, self.region(rule.args[0]), 0))
        kids = tuple(self.emit(c) for c in rule.args[0])
        if len(kids) == 1:
            return kids[0]
        # children lists are shared when equal
        key = ("kids", kids)
        if key not in self.node_index:
            start = len(self.children)
            self.children.extend(kids)
            self.node_index[key] = start
        start = self.node_index[key]
        return self.node((4 if k == "and" else 5, start, len(kids)))


def c_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


CLASS_PROGRESSION, CLASS_USEFUL, CLASS_FILLER = 0, 1, 2


def item_class(classification):
    if classification & IC.progression:
        return CLASS_PROGRESSION
    if classification & IC.useful:
        return CLASS_USEFUL
    return CLASS_FILLER


def main():
    t = Tables()
    # Real items first, so symbol index == item table index for them
    for data in ItemHandler.item_table:
        t.symbol(data.name)
    real_items = len(t.symbols)

    configs = []
    for bits in range(1 << len(CONFIG_OPTIONS)):
        overrides = {name: (bits >> i) & 1 for i, name in enumerate(CONFIG_OPTIONS)}
        world = run(overrides)
        for r in world.multiworld.regions:
            t.region(r.name)
        locs = []
        for r in world.multiworld.regions:
            for loc in r.locations:
                t.loc_name(loc.name)
        for r in world.multiworld.regions:
            for loc in r.locations:
                locked = -1
                cls = 0
                if loc.item is not None:
                    locked = t.symbol(loc.item.name)
                    cls = item_class(loc.item.classification)
                locs.append(dict(
                    name=t.loc_name(loc.name),
                    ap_id=loc.address or 0,
                    region=t.region(r.name),
                    rule=t.emit(loc.rule),
                    locked=locked,
                    locked_class=cls,
                    excluded=1 if loc.progress_type == LocationProgressType.EXCLUDED else 0,
                ))
        exits = []
        for r in world.multiworld.regions:
            for e in r.exits:
                exits.append((t.region(r.name), t.region(e.connected_region.name), t.emit(e.rule)))
        pool = {}
        fillers = 0
        for it in world.multiworld.itempool:
            if it.name == FILLER:
                fillers += 1
                continue
            key = (t.symbol(it.name), item_class(it.classification))
            pool[key] = pool.get(key, 0) + 1
        precollected = [t.symbol(it.name) for it in world.precollected]
        weights = [(t.symbol(name), w) for name, w in filler_weights.items()]
        # slot data the game reads beyond the options
        slot = dict(
            open_world_cleared_events=[events_mod.EventHandler.by_name[n].id
                                       for n in open_world_mod.start_cleared_events(world)],
            open_world_started_events=[events_mod.EventHandler.by_name[n].id
                                       for n in open_world_mod.start_started_events(world)],
            open_world_pants=open_world_mod.start_pants(world),
            open_world_abilities=open_world_mod.start_abilities(world),
            open_world_purified=open_world_mod.start_purified(world),
            chicks_required=open_world_mod.chicks_required(world),
        )
        configs.append(dict(bits=bits, locs=locs, exits=exits, pool=pool, fillers=fillers,
                            precollected=precollected, weights=weights, slot=slot,
                            goal=t.emit(world.completion), options=world.options))
        print(f"config {bits} {overrides}: {len(locs)} locations, {len(exits)} exits, "
              f"{sum(pool.values())} pool items + {fillers} fillers, start {len(precollected)}")

    # "loc" rules name a location: the generator needs each name's location row
    # per config; unknown names are an error.
    for cfg in configs:
        names = {l["name"] for l in cfg["locs"]}
        for op, a, b in t.nodes:
            if op == 2 and a not in names:
                print(f"warning: config {cfg['bits']}: rule names a missing location "
                      f"{t.location_names[a]!r} (never reachable)")

    item_rows = []
    for data in ItemHandler.item_table:
        item_rows.append((data.id, data.game_id, item_class(data.classification), data.name))

    # Location facts for the game (sprites): vanilla item's game id, has a pickup flag
    loc_facts = {}
    for loc in LocationHandler.location_table:
        if getattr(loc, "id", None):
            vanilla = loc.item.game_id if getattr(loc, "item", None) is not None else 0
            loc_facts[loc.id] = (vanilla, 1 if getattr(loc, "at", None) is not None else 0)

    # The slot-data options every config shares (the YAML's), as the game reads them
    shared = configs[0]["options"]
    shared_keys = ["bell_warp", "keep_blackjack", "optional_randomized", "bonus_chests_randomized",
                   "cleared_event_rewards", "chick_amount", "leaf_butterflies_randomized",
                   "leaf_butterflies_required", "leaf_butterfly_spawn_chance", "bunk_flowers_required",
                   "god_mode", "fast_motocross_retry", "warp_indoors", "archipelago_sprites"]

    L = [
        "// Generated by tools/archipelago/gen_offline_rando.py from the apworld in",
        "// tools/archipelago/tomba_recomp. Do not edit: change the apworld and run it again.",
        "",
        "namespace tor {",
        "",
        "// op 0 true, 1 has(symbol a, count b), 2 can reach location name a, 3 can reach region a,",
        "// 4 and(children a.., b of them), 5 or",
        "struct Node { uint8_t op; uint16_t a; uint16_t b; };",
        "// class 0 progression, 1 useful, 2 filler",
        "struct ItemRow { uint16_t ap_id; uint8_t game_id; uint8_t cls; const char* name; };",
        "struct LocRow { uint16_t name; uint16_t ap_id; uint16_t region; uint16_t rule; int16_t locked; uint8_t locked_cls; uint8_t excluded; };",
        "struct ExitRow { uint16_t from, to, rule; };",
        "struct PoolRow { uint16_t symbol; uint8_t cls; uint8_t count; };",
        "struct WeightRow { uint16_t symbol; uint16_t weight; };",
        "struct LocFact { uint16_t ap_id; uint8_t vanilla; uint8_t has_at; };",
        "struct Config {",
        "    const LocRow* locs; uint16_t nlocs;",
        "    const ExitRow* exits; uint16_t nexits;",
        "    const PoolRow* pool; uint16_t npool; uint16_t fillers;",
        "    const uint16_t* start; uint16_t nstart;",
        "    const WeightRow* weights; uint16_t nweights;",
        "    uint16_t goal;",
        "    const uint8_t* cleared_events; uint8_t ncleared;",
        "    const uint8_t* started_events; uint8_t nstarted;",
        "    uint8_t pants, abilities, purified, chicks_required;",
        "};",
        "",
        f"constexpr const char* kConfigOptions[] = {{ {', '.join(c_string(n) for n in CONFIG_OPTIONS)} }};",
        f"constexpr uint16_t kRealItems = {real_items};",
        f"constexpr uint16_t kMenuRegion = {t.region_index['Menu']};",
        f"constexpr uint16_t kOriginRegion = {t.region_index[regions_mod.Regions.VILLAGE_OF_ALL_BEGINNINGS] if hasattr(regions_mod, 'Regions') else t.region_index['Menu']};",
        "",
        "// The YAML's values for the options the mod does not offer: name, value",
        "struct SharedOption { const char* name; int value; };",
        "constexpr SharedOption kSharedOptions[] = {",
    ]
    for key in shared_keys:
        v = getattr(shared, key).value
        L.append(f"    {{ {c_string(key)}, {int(v)} }},")
    L += ["};", "", "constexpr const char* kSymbols[] = {"]
    L += [f"    {c_string(s)}," for s in t.symbols]
    L += ["};", "", "constexpr const char* kRegions[] = {"]
    L += [f"    {c_string(s)}," for s in t.regions]
    L += ["};", "", "constexpr const char* kLocationNames[] = {"]
    L += [f"    {c_string(s)}," for s in t.location_names]
    L += ["};", "", "constexpr ItemRow kItems[] = {"]
    L += [f"    {{ {i}, 0x{g:02X}, {c}, {c_string(n)} }}," for i, g, c, n in item_rows]
    L += ["};", "", "constexpr Node kNodes[] = {"]
    L += [f"    {{ {op}, {a}, {b} }}," for op, a, b in t.nodes]
    L += ["};", "", "constexpr uint16_t kChildren[] = {"]
    for i in range(0, len(t.children), 16):
        L.append("    " + ", ".join(str(c) for c in t.children[i:i + 16]) + ",")
    L += ["};", "", "constexpr LocFact kLocFacts[] = {"]
    L += [f"    {{ {i}, 0x{v:02X}, {a} }}," for i, (v, a) in sorted(loc_facts.items())]
    L += ["};", ""]
    for cfg in configs:
        b = cfg["bits"]
        L.append(f"constexpr LocRow kLocs{b}[] = {{")
        L += [f"    {{ {l['name']}, {l['ap_id']}, {l['region']}, {l['rule']}, {l['locked']}, {l['locked_class']}, {l['excluded']} }},"
              for l in cfg["locs"]]
        L += ["};", f"constexpr ExitRow kExits{b}[] = {{"]
        L += [f"    {{ {f}, {to}, {r} }}," for f, to, r in cfg["exits"]]
        L += ["};", f"constexpr PoolRow kPool{b}[] = {{"]
        L += [f"    {{ {s}, {c}, {n} }}," for (s, c), n in sorted(cfg["pool"].items())]
        L += ["};", f"constexpr uint16_t kStart{b}[] = {{ {', '.join(str(s) for s in cfg['precollected']) or '0'} }};"]
        L += [f"constexpr WeightRow kWeights{b}[] = {{ {', '.join(f'{{ {s}, {w} }}' for s, w in cfg['weights'])} }};"]
        sd = cfg["slot"]
        ce = sd["open_world_cleared_events"]
        se = sd["open_world_started_events"]
        L += [f"constexpr uint8_t kCleared{b}[] = {{ {', '.join(f'0x{e:02X}' for e in ce) or '0'} }};"]
        L += [f"constexpr uint8_t kStarted{b}[] = {{ {', '.join(f'0x{e:02X}' for e in se) or '0'} }};", ""]
    L.append("constexpr Config kConfigs[] = {")
    for cfg in configs:
        b = cfg["bits"]
        sd = cfg["slot"]
        L.append(f"    {{ kLocs{b}, {len(cfg['locs'])}, kExits{b}, {len(cfg['exits'])}, kPool{b}, {len(cfg['pool'])}, "
                 f"{cfg['fillers']}, kStart{b}, {len(cfg['precollected'])}, kWeights{b}, {len(cfg['weights'])}, "
                 f"{cfg['goal']}, kCleared{b}, {len(sd['open_world_cleared_events'])}, kStarted{b}, "
                 f"{len(sd['open_world_started_events'])}, {sd['open_world_pants']}, {sd['open_world_abilities']}, "
                 f"{sd['open_world_purified']}, {sd['chicks_required']} }},")
    L += ["};", "", "}  // namespace tor", ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L))
    print(f"wrote {OUT}: {len(t.symbols)} symbols ({real_items} items), {len(t.regions)} regions, "
          f"{len(t.nodes)} nodes, {len(t.location_names)} location names")


if __name__ == "__main__":
    main()
