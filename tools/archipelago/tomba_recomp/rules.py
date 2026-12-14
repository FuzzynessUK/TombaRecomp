from __future__ import annotations

from typing import TYPE_CHECKING, Any

from rule_builder.rules import CanReachRegion, Has, Rule, True_

from .constants import Items, Events, Regions
from .sections import Sections
from .helpers import Cleared, Started, HasCleared, HasStarted
from .locations import LocationHandler, ItemLocData, filter_locations_from_options
from .items import ItemHandler
from .events import EventHandler
from .open_world import chicks_required, start_cleared_events, start_open_events

if TYPE_CHECKING:
    from .world import TombaWorld


def set_all_rules(world: TombaWorld) -> None:
    integrity_checks()
    set_all_location_rules(world)
    set_all_events_rules(world)
    set_completion_condition(world)


def integrity_checks():
    bypass_integrity_checks = [Items.LEAF_BUTTERFLY, Items.AP_CRYSTAL, Items.APPLE]

    used_names = []

    for location in LocationHandler.location_table:
        if getattr(location, "non_inventory", False):
            continue
        if location.item is None:
            if Started(location.name) in used_names:
                raise Exception(f"Trying to re-use the location name {Started(location.name)}")

            if Cleared(location.name) in used_names:
                raise Exception(f"Trying to re-use the location name {Cleared(location.name)}")

            used_names.append(Started(location.name))
            used_names.append(Cleared(location.name))

            continue

        if location.name in used_names:
            raise Exception(f"Trying to re-use the location name {location.name}")

        used_names.append(location.name)

        # Make sure that every location that has a countable items has AREA and SECTION set
        if location.item.countable:
            if (
                location.section is None
                and location.at is None
                and (isinstance(location, ItemLocData) and location.event is None)
            ):
                raise Exception(
                    f"Trying to create a location {location.name} "
                    f"with a countable item {location.item.name} "
                    "but no area/section"
                )

    for item in ItemHandler.item_table:
        if item.name in bypass_integrity_checks:
            continue

        location_ids = LocationHandler.by_item_id[item.id]

        if not item.countable and len(location_ids) > 1:
            raise Exception(f"Unique item {item.name} reused across several locations")


def set_all_location_rules(world: TombaWorld) -> None:
    locations = filter_locations_from_options(world, LocationHandler.location_table)
    for location in locations:
        if location.rule is not None:
            set_rule(world, location.name, location.rule)


def set_all_events_rules(world: TombaWorld) -> None:
    open_cleared = start_cleared_events(world)
    open_started = start_open_events(world)
    for event in EventHandler.event_table:
        # Open world: started at the start, no rule
        if event.name not in open_started:
            set_rule(world, Started(event.name), event.started_rule)

        # Open world: cleared at the start, no rule
        if not world.options.cleared_event_rewards and event.name not in open_cleared:
            set_rule(world, Cleared(event.name), event.cleared_rule)


GOLDEN_BUTTERFLY = "Golden Butterfly (" + Regions.HIDDEN_VILLAGE + ")"


def set_rule(world: TombaWorld, location_name: str, rule: Rule[Any]):
    # Apply specific settings to rules
    if location_name == Cleared(Events.INSIDE_THE_KOKKA_EGGS):
        amount = world.options.chick_amount.value
        if not world.options.chick_randomized:
            amount = 4

        # Chicks the old man needs (the client changes the game's check to match)
        amount = min(amount, chicks_required(world))
        rule = Has(Items.CHICK, amount) if amount > 0 else True_()

    # Leaf Butterflies the Charity Square hand-in needs (the client makes up
    # the rest there)
    if location_name in (Cleared(Events.LEAF_BUTTERFLIES), GOLDEN_BUTTERFLY):
        butterflies = world.options.leaf_butterflies_required.value
        rule = Has(Items.LEAF_BUTTERFLY, butterflies) if butterflies > 0 else True_()

    # Bunk Flowers the Phoenix needs (the client changes the game's check to match)
    bunk_flower_events = {
        Cleared(Events.THE_MASTER_OF_THE_SKIES): CanReachRegion(Sections.PHOENIXS_NEST.name),
        Cleared(Events.THE_PHOENIXS_FAVORITE): HasCleared(Events.LAVA_CAVES),
    }
    if location_name in bunk_flower_events:
        event_name = location_name[: -len(" Cleared")]
        flowers = world.options.bunk_flowers_required.value
        rule = HasStarted(event_name) & bunk_flower_events[location_name]
        if flowers > 0:
            rule = rule & Has(Items.BUNK_FLOWER, flowers)

    world.set_rule(world.get_location(location_name), rule)


def set_completion_condition(world: TombaWorld) -> None:
    world.set_completion_rule(HasCleared(Events.A_REAL_EVIL_PIG))
