from dataclasses import dataclass

from Options import PerGameCommonOptions, ProgressionBalancing, Toggle, DefaultOnToggle, Choice, Range, OptionSet


class TombaProgressionBalancing(ProgressionBalancing):
    """
    ==== Tomba! Recompiled: it is advised to open Mods and Enable ====
    - Check Tracker
    - Fast Tomba
    - Hold X to Skip Text
    - Low Input Latency
    - Warp Anywhere
    - Seamless Loading
    ===================================================================

    A system that can move progression earlier, to try and prevent the player from getting stuck and bored early.

    A lower setting means more getting stuck. A higher setting means less getting stuck.
    """


class Deathlink(Toggle):
    """
    Toggle to synchronize death across the multi world
    """

    display_name = "Deathlink"


class BellWarp(Toggle):
    """
    Allow sequence break using the bells.
    """

    display_name = "Bell Warp"


class KeepBlackjack(Toggle):
    """
    Toggle if the player starts with a starting weapon
    """

    display_name = "Keep Blackjack ?"


class StatusAlteration(Toggle):
    """
    Toggle if the player can receive status alteration as a handicap
    """

    display_name = "Random status alteration ?"


class FastMotocrossRetry(DefaultOnToggle):
    """
    Toggle to warp back to the Motcross start after leaving the Mermaid Beach
    If disabled, player will be warped to the start of the Masakari Jungle
    This setting is ignored if entrance randomization is enabled
    """

    display_name = "Faster Motocross Retry ?"


class EntranceRandomization(Toggle):
    """
    WARNING: THIS IS HIGHLY EXPERIMENTAL, IT WILL BREAK YOUR GAME
    Toggle if the door should be randomized too
    WARNING: THIS IS HIGHLY EXPERIMENTAL, IT WILL BREAK YOUR GAME
    """

    display_name = "Entrance randomization enabled ?"


class GodMode(DefaultOnToggle):
    """
    Toggle this if you want to never run out of lifes
    """

    display_name = "No Game Over"


class OptionalItemsRandomized(DefaultOnToggle):
    """
    Toggle if the optional items like Pipe and Broken Vase,
    which are not required to complete their respective events, should be randomized too
    If this is on: Picking the item in the world will give a randomized item
    If this is off: Picking the item in the world will give the original item (Pipe or Broken Vase in this example)
    """

    display_name = "Optional randomized ?"


class BonusChestsRandomized(DefaultOnToggle):
    """
    Toggle if chests containing AP Crystals or Apples, should give a random item too.
    If this is on: Picking the AP Crystals/Apples from these chests will also give a randomized item too
    If this is off: Picking the AP Crystals/Apples from these chests will NOT give a randomized item too.
    """

    display_name = "Bonus Chests randomized ?"


class ClearedLocation(DefaultOnToggle):
    """
    Toggle if event cleared should count as a location check or not
    If on: You will get random rewards when clearing event
    If off: Clearing events will give you nothing
    """

    display_name = "Cleared event rewards"


class ChickAmount(Range):
    """Allows to control how many chick will be available
    This is usefull to prevent being stuck in the first area early.
    You only require 4 of those so a higher number means you're more likely
    to be able to pass the count check early.
    Note: This is not used if chick are not randomized"""

    range_start = 4
    range_end = 50
    default = 4

    display_name = "Chick amount"


class ChicksRequired(Range):
    """
    How many Chicks the 100 Year Old Man needs (Inside the Kokka Eggs).
    0 = none at all. The Chicks are still in the item pool, as junk items.
    With Open World on this is always 0.
    Needs the Tomba Recomp client (it changes the count the game checks).
    """

    display_name = "Chicks Required"

    range_start = 0
    range_end = 4
    default = 0


class LeafButterfliesRandomized(Toggle):
    """
    Whether catching each of the 29 Leaf Butterflies (Forest of 100 Flowers and
    Masakari Jungle) is a check.
    If this is off: catching them is not a check and gives nothing; the Leaf
    Butterflies the Charity Square hand-in needs (Leaf Butterflies Required)
    are in the item pool instead.
    Needs the Tomba Recomp client.
    """

    display_name = "Leaf Butterflies randomized"


class LeafButterfliesRequired(Range):
    """
    How many Leaf Butterflies the caged-butterfly hand-in at Charity Square
    needs (Leaf Butterflies), 0 to 29. 0: the hand-in needs none.
    Needs the Tomba Recomp client (in Charity Square it makes up the rest).
    """

    display_name = "Leaf Butterflies Required"

    range_start = 0
    range_end = 29
    default = 1


class LeafButterflySpawnChance(Choice):
    """
    How often a Leaf Butterfly appears where one can (Forest of 100 Flowers:
    1 in 16 in the normal game; Masakari Jungle: 1 in 4).
    vanilla: as in the normal game. quarter: 1 in 4. half: 1 in 2. always: every time.
    Needs the Tomba Recomp client.
    """

    display_name = "Leaf Butterfly Spawn Chance"

    option_vanilla = 0
    option_quarter = 1
    option_half = 2
    option_always = 3

    default = 2


class BunkFlowersRequired(Range):
    """
    How many Bunk Flowers the Phoenix needs (The Master of the Skies, The Phoenix's
    Favorite). 0 = none at all. Five Bunk Flowers are still in the item pool.
    Needs the Tomba Recomp client (it changes the count the game checks).
    """

    display_name = "Bunk Flowers Required"

    range_start = 0
    range_end = 5
    default = 1


class ChickRandomized(DefaultOnToggle):
    """
    Toggle wether or not the Chick should be randomized.
    Enabling this means you can get blocked and have to wait until all the Chick are found in the multiworld
    """

    display_name = "Chick randomized ?"


class FuriousTornadoRandomized(DefaultOnToggle):
    """
    Toggle wether or not the Furious Tornado should be randomized.
    Enabling this means you can get blocked and have to wait until the tornado is found in the multiworld
    """

    display_name = "Furious Tornado randomized ?"


class OpenWorld(Choice):
    """
    Open the world up: story-order gates are opened so that only items and
    abilities gate progress.
    off: the normal game.
    open: every gate the game client knows how to open is open from the start
    (see Open World Exceptions for the list), except the ones you keep.
    Needs the Tomba Recomp client (it opens the gates in game).
    With open on, the 100 Year Old Man needs no Chicks (Chicks Required is 0, the
    Chicks are junk items), and the Furious Tornado is not in the game when the
    fog is open (the Mailbox gives a random item).
    """

    display_name = "Open World"

    option_off = 0
    option_open = 1

    default = 1


class OpenWorldExceptions(OptionSet):
    """
    Open world gates to keep closed (they stay as in the normal game).
    Only used when Open World is on.
    "Swimming": start able to swim (I Can't Swim... cleared at the start).
    Diving still needs the Mermaid's Necklace.
    "Dashing Pants": start with the Dashing Pants, worn.
    "Key to Ol' Pond": start with the Key to Ol' Pond (the door on the right of Ol' Pond).
    "Miner's Hat": start with the Miner's Hat (lights the dark areas).
    "Fog": the wind wall between the Village and the Forest of All Beginnings
    is gone (Clear the Fog cleared at the start).
    "Haunted Mansion": the Haunted Mansion's doors are open and Baron can fly
    (A Drink for Grownups and Road to Baccus Lake cleared at the start).
    "Lava Caves Fire": the fire in the Lava Caves is gone (The Fire Pig Bag cleared
    at the start). The Green pig is still there: his door in the Laughing Room
    appears with the Green Evil Pig Bag, and catching him clears Lava Caves.
    "Elevator": the Watch Tower's elevator to the Underground Maze has power (The
    Civilization Machine cleared at the start); the door you bomb still needs a Bomb.
    "Boarded Doors": the boarded doors of the Forest of 100 Flowers to Wobbly
    Wharf and the Watch Tower are open, and the post in front of the spade door
    is gone (Save the Dwarves started at the start).
    "Dwarf Guards": the dwarves blocking Wobbly Wharf's stairs and the Watch
    Tower's doors step aside (To Phoenix Mountain started at the start).
    "Y-Crossing Doors": Y-Crossing's doors to the Lumberjack Factory and the
    Iron Castle are open (We Need Power started at the start); the door you
    bomb still needs a Bomb.
    "Jungle Monkey": the monkey in the Masakari Jungle has had his drink (A Refreshing
    Drink cleared at the start), so the Clock Tower man's Mixer is not needed; the Mixer
    is sent at the start and only holds a junk item.
    "Animal Dash": Tomba can dash from the start. A Hungry Monkey is not cleared: he still
    wants Bananas, and giving them clears the event as usual.
    A cleared event's check is not in the pool; a started event's check stays.
    """

    display_name = "Open World Exceptions"

    valid_keys = {"Swimming", "Dashing Pants", "Fog", "Haunted Mansion", "Lava Caves Fire", "Elevator", "Key to Ol' Pond", "Miner's Hat", "Boarded Doors", "Dwarf Guards", "Y-Crossing Doors", "Jungle Monkey", "Animal Dash"}

    default = frozenset()


class StartWithBaron(DefaultOnToggle):
    """
    Recommended. Lets you warp at any time.
    Start the game with Baron, so you can fly to any place you have been from the start.
    With the Tomba Recomp client Baron flies right away (the game normally waits until
    A Drink for Grownups and Road to Baccus Lake are cleared).
    The three checks for showing items to the man after saving Baron
    (Delicious Knowledge Fruit, Seaweed for Your Health, Baron's Strength) stay checks,
    and the Baron location gives a random item instead of Baron.
    Charity Wings are then useless: none are put in the item pool, junk items take their place.
    """

    display_name = "Start with Baron (Recommended)"


class StartWithParasol(Toggle):
    """
    Start the game with the Funky Parasol. It is needed (in logic) for the Lava Caves'
    chests and Bunk Flowers and the floating chests, which are hard without it.
    Its own location (Give back the Pants) then gives a random item instead.
    """

    display_name = "Start with Parasol"


class WarpIndoors(DefaultOnToggle):
    """
    Charity Wings and Baron can be used inside buildings too (the Haunted Mansion's rooms,
    the Underground Prison). Still not in the pig (boss) rooms.
    Needs the Tomba Recomp client (the same as its Warp Anywhere mod).
    """

    display_name = "Warp inside buildings"


class ArchipelagoSprites(DefaultOnToggle):
    """
    Item pickups and chest contents in the world show what they really hold: a Tomba item's
    own icon, or the Archipelago logo for an item from another game.
    Needs the Tomba Recomp client (other clients ignore it).
    """

    display_name = "Archipelago sprites"


@dataclass
class TombaOptions(PerGameCommonOptions):
    progression_balancing: TombaProgressionBalancing
    bell_warp: BellWarp
    keep_blackjack: KeepBlackjack
    chick_randomized: ChickRandomized
    furious_tornado_randomized: FuriousTornadoRandomized
    optional_randomized: OptionalItemsRandomized
    bonus_chests_randomized: BonusChestsRandomized
    cleared_event_rewards: ClearedLocation
    chick_amount: ChickAmount
    chicks_required: ChicksRequired
    leaf_butterflies_randomized: LeafButterfliesRandomized
    leaf_butterflies_required: LeafButterfliesRequired
    leaf_butterfly_spawn_chance: LeafButterflySpawnChance
    bunk_flowers_required: BunkFlowersRequired
    status_alteration: StatusAlteration
    deathlink: Deathlink
    god_mode: GodMode
    entrance_randomization: EntranceRandomization
    fast_motocross_retry: FastMotocrossRetry
    start_with_baron: StartWithBaron
    start_with_parasol: StartWithParasol
    warp_indoors: WarpIndoors
    archipelago_sprites: ArchipelagoSprites
    open_world: OpenWorld
    open_world_exceptions: OpenWorldExceptions
