"""Open world: story-order gates opened, so items and abilities gate progress
(a metroidvania) instead of the order events happen in.

Every gate listed here is one the game client opens, so logic and game agree:
a gate goes on a list only once the client bypasses it in game.

A gate is opened by setting story events when a new game starts (silently,
like the entrance randomizer's forced events):
- CLEARED_EVENT_GATES clear their events: the "Cleared" checks leave the pool
  and become logic events reachable from the start (so does "Started").
- STARTED_EVENT_GATES only start their events: "Started" is a logic event from
  the start, and the "Cleared" check stays a check.
Each was checked in game: the flag value named here removes the obstacle.
"""
from __future__ import annotations

from typing import TYPE_CHECKING

from .constants import Events, Items

if TYPE_CHECKING:
    from .world import TombaWorld

# Each gate has a YAML name (Open World Exceptions lists the ones a player
# keeps closed) and what opening it means.

# Gate name -> events cleared at the start
CLEARED_EVENT_GATES: dict[str, tuple[str, ...]] = {
    "Swimming": (Events.I_CANT_SWIM,),  # event 0x08 cleared = Tomba can swim
    # Village wind wall to the Forest of All Beginnings (0x02 cleared)
    "Fog": (Events.CLEAR_THE_FOG,),
    # Haunted Mansion doors and Baron's flight (0x31, 0x32 cleared; the client
    # also opens the Baccus Village door, as the entrance randomizer does)
    "Haunted Mansion": (Events.A_DRINK_FOR_GROWNUPS, Events.ROAD_TO_BACCUS_LAKE),
    # The fire in the Lava Caves (PURIFIED_GATES). The Fire Pig Bag (0xAC)
    # can't be done once the fire is gone: it is cleared.
    "Lava Caves Fire": (Events.THE_FIRE_PIG_BAG,),
    # The Watch Tower's elevator (the hollow tree) to the Underground Maze has
    # power (0x4D cleared; the game then starts What's Under the Forest?).
    # The bombed door stays: We Need Power is untouched.
    "Elevator": (Events.THE_CIVILIZATION_MACHINE,),
    # The Masakari Jungle monkey (0x40 cleared). Normally Banana Juice from the
    # Clock Tower's Mixer, after Charles' bridge scene: with swimming open that
    # scene never plays and the monkey stays up his tree. Its reward, the
    # Mixer, is then sent at the start (the client sends an event's rewards
    # when it is cleared), and it only holds junk (EXCLUDED_WITH_GATES).
    "Jungle Monkey": (Events.A_REFRESHING_DRINK,),
}

# Gate name -> locations that only hold junk when it is open: they are
# sent as the gate opens, or their NPC can be out of reach for good
EXCLUDED_WITH_GATES: dict[str, tuple[str, ...]] = {
    "Jungle Monkey": ("Mixer (Clock Tower Engines Room)",),
}

# Gate name -> events started at the start
STARTED_EVENT_GATES: dict[str, tuple[str, ...]] = {
    # Boarded doors of the Forest of 100 Flowers to Wobbly Wharf and the
    # Watch Tower, and the post in front of the spade door (0x11 started)
    "Boarded Doors": (Events.SAVE_THE_DWARVES,),
    # Dwarf blocking the Wobbly Wharf stairs, the Watch Tower's doors, the
    # Dwarf Elder's hut to the prison (0x1A started)
    "Dwarf Guards": (Events.TO_PHOENIX_MOUNTAIN,),
    # Y-Crossing's doors to the Lumberjack Factory and the Iron Castle (0x49
    # started; normally Banana Juice to the monkey, then the Clock Tower's
    # top-floor man). The bombed door stays: bombing it clears the event.
    "Y-Crossing Doors": (Events.WE_NEED_POWER,),
}

# Gate name -> item started with (pants are worn: the client equips them)
START_ITEM_GATES: dict[str, str] = {
    "Dashing Pants": Items.DASHING_PANTS,
    # Opens the door on the right of Ol' Pond
    "Key to Ol' Pond": Items.KEY_TO_OL_POND,
    # Lights the dark areas (the cave past Masakari Jungle, Find Charles)
    "Miner's Hat": Items.MINERS_HAT,
}

# Gate name -> ability bits the client sets at the start (0x8009BCEC). The
# event that normally teaches it is left alone: A Hungry Monkey still wants
# his Bananas, and they still clear it.
ABILITY_GATES: dict[str, int] = {
    "Animal Dash": 0x40,
}

# Gate name -> purification bits the client sets at the start (8009C62B).
# 0x04: the Lava Caves fire is out, normally done by catching the Green pig.
# Lava Caves (0x22) stays as it was: the client's hook keeps the Green pig's
# door in the Laughing Room (it hides while 0x04 is set) until he is caught,
# and catching him clears the event and sends its checks as usual. Logic: a
# "Lava Caves Purified" logic event at the start (the way into the purified
# caves); the Green Evil Pig Bag stays a progression item.
PURIFIED_GATES: dict[str, int] = {
    "Lava Caves Fire": 0x04,
}

# Logic events at the start for the open gates (gate name -> logic event)
ORIGIN_LOGIC_EVENTS: dict[str, str] = {
    "Animal Dash": "Animal Dash",
    "Lava Caves Fire": "Lava Caves Purified",
}

# Pants byte values the client writes (0x8009C61B)
PANTS_IDS: dict[str, int] = {
    Items.DASHING_PANTS: 2,
}


def is_open_world(world: TombaWorld) -> bool:
    return bool(world.options.open_world.value)


def _open_gates(world: TombaWorld, gates: dict[str, str]) -> list[str]:
    if not is_open_world(world):
        return []
    kept = world.options.open_world_exceptions.value
    return [value for gate, value in gates.items() if gate not in kept]


def _open_events(world: TombaWorld, gates: dict[str, tuple[str, ...]]) -> list[str]:
    return [name for names in _open_gates(world, gates) for name in names]


def start_cleared_events(world: TombaWorld) -> list[str]:
    """Events cleared at the start: no "Cleared" check, both logic events at the origin."""
    return _open_events(world, CLEARED_EVENT_GATES)


def start_started_events(world: TombaWorld) -> list[str]:
    """Events started at the start (not the cleared ones): "Started" at the origin."""
    cleared = set(start_cleared_events(world))
    return [name for name in _open_events(world, STARTED_EVENT_GATES) if name not in cleared]


def start_open_events(world: TombaWorld) -> set[str]:
    """Every event whose "Started" logic event is at the origin."""
    return set(start_cleared_events(world)) | set(start_started_events(world))


def chicks_required(world: TombaWorld) -> int:
    """Chicks the 100 Year Old Man needs. Open world: none. Otherwise in game he
    throws Tomba out of his hut until he has them, which keeps the chimney (and
    the rope) shut, so open world would still hang on the Chicks."""
    if is_open_world(world):
        return 0
    return int(world.options.chicks_required.value)


def furious_tornado_removed(world: TombaWorld) -> bool:
    """The Furious Tornado only clears the fog: with the Fog gate open it is
    out of the game (not in the pool, the Mailbox gives a random item)."""
    return Events.CLEAR_THE_FOG in start_cleared_events(world)


def start_purified(world: TombaWorld) -> int:
    """Purification bits the client sets at the start (8009C62B), or 0."""
    bits = 0
    for bit in _open_gates(world, PURIFIED_GATES):
        bits |= bit
    return bits


def start_logic_events(world: TombaWorld) -> list[str]:
    """Logic events reachable from the start for the open gates."""
    return _open_gates(world, ORIGIN_LOGIC_EVENTS)


def start_items(world: TombaWorld) -> list[str]:
    return _open_gates(world, START_ITEM_GATES)


def start_pants(world: TombaWorld) -> int:
    """Pants byte the client equips at the start, or 0 to leave them."""
    for name in start_items(world):
        if name in PANTS_IDS:
            return PANTS_IDS[name]
    return 0


def start_abilities(world: TombaWorld) -> int:
    """Ability bits the client sets at the start (0x8009BCEC), or 0."""
    bits = 0
    for bit in _open_gates(world, ABILITY_GATES):
        bits |= bit
    return bits


def excluded_locations(world: TombaWorld) -> list[str]:
    """Locations that hold junk only, for the open gates (see EXCLUDED_WITH_GATES)."""
    if not is_open_world(world):
        return []
    kept = world.options.open_world_exceptions.value
    return [name for gate, names in EXCLUDED_WITH_GATES.items() if gate not in kept for name in names]
