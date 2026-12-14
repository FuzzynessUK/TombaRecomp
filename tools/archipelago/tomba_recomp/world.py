from collections.abc import Mapping
from typing import Any

from entrance_rando import randomize_entrances, disconnect_entrance_for_randomization, EntranceType
from worlds.AutoWorld import World

from . import constants
from . import locations, regions, rules, web_world
from . import (
    options as tomba_options,
)
from .constants import Regions
from .locations import LocationHandler
from .items import ItemHandler, TombaItem
from .regions import get_randomizable_doors
from .events import EventHandler
from BaseClasses import LocationProgressType
from .open_world import chicks_required, excluded_locations, start_abilities, start_purified, start_cleared_events, start_pants, start_started_events


class TombaWorld(World):
    """
    Tomba! is a platform/adventure/puzzle game for the PSX
    """

    game = constants.GAME
    web = web_world.APQuestWebWorld()

    options_dataclass = tomba_options.TombaOptions
    options: tomba_options.TombaOptions

    location_name_to_id = LocationHandler.name_to_id
    item_name_to_id = ItemHandler.name_to_id

    origin_region_name = Regions.VILLAGE_OF_ALL_BEGINNINGS

    entrance_pairings: dict[str, dict[int, tuple[int, int, int]]]

    explicit_indirect_conditions = True

    def create_regions(self) -> None:
        regions.create_and_connect_regions(self)
        locations.create_all_locations(self)
        for name in excluded_locations(self):
            location = self.get_location(name)
            location.progress_type = LocationProgressType.EXCLUDED

    def set_rules(self) -> None:
        rules.set_all_rules(self)

    def create_items(self) -> None:
        ItemHandler.create_all_items(self)

    def create_item(self, name: str) -> TombaItem:
        return ItemHandler.create_item(self, name)

    def connect_entrances(self):
        self.entrance_pairings = {}
        if self.options.entrance_randomization:
            doors = get_randomizable_doors(self.player)
            by_name = {door.name: door for door in doors} | {door.back_name: door for door in doors}

            # Disconnects existing entrances
            for door in doors:
                one_way_target_name = None

                entrance = self.get_entrance(door.name)
                entrances = [entrance]

                if entrance.randomization_type is EntranceType.TWO_WAY:
                    # We disconnect the return edge too
                    entrances.append(self.get_entrance(door.back_name))
                else:
                    one_way_target_name = door.back_name

                for entrance in entrances:
                    disconnect_entrance_for_randomization(entrance, one_way_target_name=one_way_target_name)

            placement = randomize_entrances(self, coupled=True, target_group_lookup={0: [0]})

            for pairing in placement.pairings:
                source, target = pairing

                # print(f"{source} -> {target}")

                # Fetch the paired doors
                source_door = by_name[source]
                target_door = by_name[target]

                # Fetch the correct source section and exit ID
                # Depending on if the source is the forward or backward direction from its door
                source_section = source_door.source
                start_id = source_door.start_id
                if not source_door.is_forward(source):
                    source_section = source_door.target
                    start_id = source_door.back_start_id

                # Fetch the correct target section and entry ID
                # Depending on if the target is the forward or backward direction from its door
                target_section = target_door.source
                end_id = target_door.back_end_id
                if not target_door.is_forward(target):
                    target_section = target_door.target
                    end_id = target_door.end_id

                assert start_id is not None
                assert end_id is not None

                section_key = source_section.network_key()
                if section_key not in self.entrance_pairings:
                    self.entrance_pairings[section_key] = {}

                self.entrance_pairings[section_key][start_id] = (
                    target_section.area_id,
                    target_section.section_id,
                    end_id,
                )

            # print("RE output:")
            # print(self.entrance_pairings)

        from Utils import visualize_regions

        visualize_regions(self.get_region("Menu"), "output/tomba_er_debug.dot")

    def get_filler_item_name(self) -> str:
        return ItemHandler.get_random_filler_item_name(self)

    def item_sprites(self) -> list[list[int]]:
        sprites: list[list[int]] = []
        for location in self.multiworld.get_locations(self.player):
            data = LocationHandler.by_name.get(location.name)
            if data is None or data.at is None or data.item is None or location.item is None:
                continue
            item = location.item
            if item.game == self.game and item.name in ItemHandler.by_name:
                sprite = ItemHandler.by_name[item.name].game_id
            else:
                sprite = 0x100
            sprites.append([location.address, sprite, data.item.game_id])
        return sprites

    def fill_slot_data(self) -> Mapping[str, Any]:
        slot_data = self.options.as_dict(
            "bell_warp",
            "keep_blackjack",
            "optional_randomized",
            "bonus_chests_randomized",
            "cleared_event_rewards",
            "chick_amount",
            "chicks_required",
            "leaf_butterflies_randomized",
            "leaf_butterflies_required",
            "leaf_butterfly_spawn_chance",
            "bunk_flowers_required",
            "deathlink",
            "god_mode",
            "entrance_randomization",
            "fast_motocross_retry",
            "start_with_baron",
            "start_with_parasol",
            "warp_indoors",
            "archipelago_sprites",
            "open_world",
        )

        # Open world needs no Chicks (the client lowers the old man's count to match)
        slot_data["chicks_required"] = chicks_required(self)

        slot_data["world_version"] = self.world_version.as_simple_string()
        slot_data["emulator"] = 0  # BizHawk; the option is gone (the recomp needs none)

        slot_data["entrance_pairings"] = self.entrance_pairings

        # Open world: event ids the client clears when a new game starts
        slot_data["open_world_cleared_events"] = [
            EventHandler.by_name[name].id for name in start_cleared_events(self)
        ]
        # Open world: event ids the client starts when a new game starts
        slot_data["open_world_started_events"] = [
            EventHandler.by_name[name].id for name in start_started_events(self)
        ]
        # Open world: pants byte to equip at the start (0 = leave them)
        slot_data["open_world_pants"] = start_pants(self)
        # Open world: ability bits to set at the start (0x8009BCEC; 0x40 = Animal Dash)
        slot_data["open_world_abilities"] = start_abilities(self)
        # Open world: purification bits to set at the start (8009C62B; 0x04 = Lava Caves fire out)
        slot_data["open_world_purified"] = start_purified(self)
        # Archipelago sprites: [location id, sprite, vanilla item game id] for pickups and
        # chests (located by their "at" flag); sprite is a Tomba item's game id or 0x100 for
        # another game's item (the Archipelago logo)
        slot_data["item_sprites"] = self.item_sprites() if self.options.archipelago_sprites else []

        return slot_data
