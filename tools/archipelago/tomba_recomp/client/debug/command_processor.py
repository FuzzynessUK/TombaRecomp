from __future__ import annotations
from typing import TYPE_CHECKING
import json

if TYPE_CHECKING:
    from ..client import TombaContext
else:
    TombaContext = object

from CommonClient import ClientCommandProcessor, logger
from MultiServer import mark_raw

from ...constants import EventStatus, Items, SFX, Addresses
from ...items import ItemHandler
from ...events import EventHandler
from ...sections import Sections, Section
from ...locations import LocationHandler, ItemLocData
from ...helpers import codify
from ..handlers.warp import warp_masks
from ..entity.event_entity import display_cube_message


# Research helpers (/snap, /diff): the save-data block holding events, flags and doors
RESEARCH_START = 0x09BC00
RESEARCH_SIZE = 0xB00
research_snapshots: dict[str, bytes] = {}


class TombaCommandProcessor(ClientCommandProcessor):
    ctx: TombaContext

    async def _cmd_deathlink(self):
        """Toggle deathlink on/off"""
        if isinstance(self.ctx, TombaContext):
            self.ctx.deathlink_status = not self.ctx.deathlink_status

    async def _cmd_ap(self):
        """Adds 50,000 AP"""
        if isinstance(self.ctx, TombaContext):
            ap_score = await self.ctx.tomba.get_ap_score()
            await self.ctx.tomba.set_ap_score(ap_score + 50000)

    async def _cmd_fixinventory(self, mode: str = ""):
        """Check the item menu list against its counter; "apply" fixes the counter and duplicates"""
        if isinstance(self.ctx, TombaContext):
            await self.ctx.tomba.inventory_handler.repair_inventory(mode.lower() == "apply")

    async def _cmd_snap(self, name: str = "a"):
        """Research: remember the game's progress memory (0x09BC00-0x09C700) under a name"""
        if isinstance(self.ctx, TombaContext):
            data = await self.ctx.tomba.playstation.read_memory_block(RESEARCH_START, RESEARCH_SIZE)
            research_snapshots[name] = bytes(data)
            logger.info(f"Snapshot '{name}' taken ({RESEARCH_SIZE} bytes). Do the thing, then /diff {name}")

    async def _cmd_diff(self, name: str = "a", note: str = ""):
        """Research: list what changed in the progress memory since /snap <name>; /diff <name> <note> labels it"""
        if not isinstance(self.ctx, TombaContext):
            return
        before = research_snapshots.get(name)
        if before is None:
            logger.info(f"No snapshot '{name}' - take one with /snap {name}")
            return
        after = bytes(await self.ctx.tomba.playstation.read_memory_block(RESEARCH_START, RESEARCH_SIZE))
        changes = [i for i in range(RESEARCH_SIZE) if before[i] != after[i]]
        logger.info(f"=== DIFF '{name}' {note}: {len(changes)} byte(s) changed ===")
        for i in changes:
            address = RESEARCH_START + i
            old, new = before[i], after[i]
            label = ""
            if Addresses.EVENT_FLAGS <= address < Addresses.EVENT_FLAGS + 0x100:
                event_id = address - Addresses.EVENT_FLAGS
                event = EventHandler.by_id.get(event_id)
                label = f"  (event 0x{event_id:02X} {event.name if event else '?'}: state {old} -> {new})"
            logger.info(
                f"  0x{address:06X}: {old:02X} -> {new:02X}  set bits {(new & ~old) & 0xFF:08b}"
                + f" cleared {(old & ~new) & 0xFF:08b}{label}"
            )
        logger.info(f"=== END DIFF '{name}' ===")
        research_snapshots[name] = after

    async def _cmd_fart(self):
        """Fart: This will not be a fart in every area of the game due to how the game handles SFX"""
        if isinstance(self.ctx, TombaContext):
            await self.ctx.tomba.play_sfx(SFX.FART)

    async def _cmd_add(self, game_id: str):
        """Add an item by game ID"""
        if isinstance(self.ctx, TombaContext):
            item = ItemHandler.by_game_id.get(int(game_id, 16), None)
            if item is not None:
                await self.ctx.tomba.inventory_handler.give_item(item)

    async def _cmd_start(self, event_id: str):
        """Start an event"""
        if isinstance(self.ctx, TombaContext):
            event = EventHandler.by_id[int(event_id, 16)]
            await self.ctx.tomba.events_handler.set_event_state(event, EventStatus.STARTED)

    async def _cmd_clear(self, event_id: str):
        """Clear an event"""
        if isinstance(self.ctx, TombaContext):
            event = EventHandler.by_id[int(event_id, 16)]
            await self.ctx.tomba.events_handler.set_event_state(event, EventStatus.CLEARED)

    async def _cmd_forget(self, event_id: str):
        """Forget an event"""
        if isinstance(self.ctx, TombaContext):
            event = EventHandler.by_id[int(event_id, 16)]
            await self.ctx.tomba.events_handler.set_event_state(event, EventStatus.UNDISCOVERED)

    async def _cmd_corrupt(self):
        """Corrupt all areas"""
        if isinstance(self.ctx, TombaContext):
            await self.ctx.tomba.playstation.write_memory(Addresses.PURIFICATION_FLAGS, bytes([0x00]))

    async def _cmd_purify(self):
        """Purify all areas"""
        if isinstance(self.ctx, TombaContext):
            await self.ctx.tomba.playstation.write_memory(Addresses.PURIFICATION_FLAGS, bytes([0xFF]))

    async def _cmd_warp(self):
        """Unlock all warp targets and gives a charity wing"""
        if isinstance(self.ctx, TombaContext):
            for section in warp_masks.keys():
                await self.ctx.tomba.warp_handler.unlock_warp(section)

            item = ItemHandler.by_name[Items.CHARITY_WINGS]
            await self.ctx.tomba.inventory_handler.give_item(item)

    async def _cmd_check(self, location_id: str):
        """Manualy check a location for debug purposes"""
        id = int(location_id)
        await self.ctx.check_locations([id])

    async def _cmd_debug(self):
        """List all locations and IDs"""
        if isinstance(self.ctx, TombaContext):
            for location in LocationHandler.location_table:
                logger.info(f"{location.id}: {location.name}")

    async def _cmd_popup(self):
        """Debug popup message"""
        if isinstance(self.ctx, TombaContext):
            test_string = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
            await self.ctx.tomba.message_handler.print(test_string.upper())
            await self.ctx.tomba.message_handler.print(test_string.lower())
            await self.ctx.tomba.message_handler.print("0123456789*+!?. ,'/")

    @mark_raw
    async def _cmd_texttest(self, text: str = ""):
        """Queue the send/receive popups: /texttest [all|found|received|sent|long|chars] [item] [player]
        Item and player are random when left out. The last word is the player;
        "/texttest received Charity Wings / Some Player" for names with spaces"""
        if not isinstance(self.ctx, TombaContext):
            return
        from ..popup_mappings import CHARMAPS, DEFAULT_CHARMAP

        words = text.split()
        kind = words.pop(0).lower() if words else "all"
        rest = " ".join(words)
        if "/" in rest:
            item_name, player_name = (part.strip() for part in rest.split("/", 1))
        elif len(words) >= 2:
            item_name, player_name = " ".join(words[:-1]), words[-1]
        else:
            item_name, player_name = rest, ""

        if not hasattr(self.ctx.tomba, "playstation"):
            logger.info("Not connected to the emulator yet: the popups are queued and will show once it connects")
        import random

        tomba_items = [item.name for item in ItemHandler.item_table]
        # Things other games send, for the "Sent ... to" popups
        other_items = [
            "Progressive Sword", "Hookshot", "Bomb Upgrade (+10)", "Power Bomb", "Morph Ball",
            "Ice Beam", "Small Key (Forest Temple)", "Heart Container", "Rupees (50)", "Moon Pearl",
            "Earth Orb", "Torn Page", "Mega Mushroom", "Double Jump", "Progressive Glove",
        ]
        longest_item = max(tomba_items, key=len)

        others = [name for slot, name in self.ctx.player_names.items() if slot not in (0, self.ctx.slot)]
        players = others or ["Peggle", "Toe", "alttp", "MegaManX", "Brian_Q64", "Sir Reginald"]
        longest_player = max(players, key=len)

        def any_item(foreign: bool = False) -> str:
            return item_name or random.choice(other_items + tomba_items if foreign else tomba_items)

        def any_player() -> str:
            return player_name or random.choice(players)

        messages: list[str] = []
        if kind in ("all", "found"):
            messages.append(f"Found {any_item()}")
        if kind in ("all", "received"):
            messages.append(f"Received {any_item()} from {any_player()}")
            messages.append(f"Received {any_item()} from Archipelago")
        if kind in ("all", "sent"):
            messages.append(f"Sent {any_item(foreign=True)} to {any_player()}")
            messages.append(f"Sent to {any_player()}")
        if kind in ("all", "long"):
            messages.append(f"Received {longest_item} from {longest_player}")
            messages.append(f"Sent {longest_item} to {longest_player}")
        if kind in ("all", "chars"):
            messages.append("Sent Hookshot & Bow-2 (x3) to P_1: ok")
        if not messages:
            logger.info("Kinds: all, found, received, sent, long, chars")
            return

        # Characters the current area's font has no glyph for are written as spaces
        charmap = None
        if hasattr(self.ctx.tomba, "playstation"):
            charmap = await self.ctx.tomba.message_handler.current_charmap()
        if charmap is None:
            charmap = CHARMAPS.get(self.ctx.tomba.section.area_id, DEFAULT_CHARMAP)
        for message in messages:
            missing = sorted({c for c in message if c not in charmap})
            note = f"  (no glyph for: {''.join(missing)!r})" if missing else ""
            logger.info(f"Text test queued ({len(message)} chars): {message}{note}")
            self.ctx.tomba.message_handler.print_sync(message)

    async def _cmd_popups(self, mode: str = ""):
        """Turn the send/receive popups on or off (off: they are only logged): /popups on|off"""
        if not isinstance(self.ctx, TombaContext):
            return
        handler = self.ctx.tomba.message_handler
        if mode.lower() in ("on", "off"):
            handler.enabled = mode.lower() == "on"
        logger.info(f"Popups are {'on' if handler.enabled else 'off'}")

    async def _cmd_wfmlayout(self):
        """Log the popup text table's layout around the entry popups are written into"""
        if not isinstance(self.ctx, TombaContext) or not hasattr(self.ctx.tomba, "playstation"):
            logger.info("Not connected to the emulator yet")
            return
        from ..handlers.message import WFMPopup, WFM_POPUP_PTR

        psx = self.ctx.tomba.playstation
        wfm = WFMPopup(WFM_POPUP_PTR)
        if not await wfm.load(psx):
            logger.info("Popup text table not found (stand in the field and try again)")
            return
        base = wfm.address
        dialog_count = int.from_bytes(await psx.read_memory_block(base + 12, 2), "little")
        glyph_count = int.from_bytes(await psx.read_memory_block(base + 14, 2), "little")
        header = bytes(await psx.read_memory_block(base, 144))
        logger.info(f"WFM 0x{base:06X}: dialogs {dialog_count} (table +0x{wfm.dialog_table_offset:X}), glyphs {glyph_count}")
        logger.info(f"  header: {header[:32].hex(' ')}")

        things: list[tuple[int, str]] = []
        raw = await psx.read_memory_block(wfm.dialog_table, dialog_count * 2)
        for i in range(dialog_count):
            things.append((wfm.dialog_table + int.from_bytes(raw[i * 2 : i * 2 + 2], "little"), f"dialog {i}"))
        raw = await psx.read_memory_block(base + 144, glyph_count * 2)
        for i in range(glyph_count):
            things.append((base + int.from_bytes(raw[i * 2 : i * 2 + 2], "little"), f"glyph {i}"))
        things.sort()

        def words(data: bytes) -> str:
            return " ".join(f"{int.from_bytes(data[j:j + 2], 'little'):04X}" for j in range(0, len(data), 2))

        # In memory order: the 4 things before dialog 3 and the 8 after it
        position = next(n for n, (_, name) in enumerate(things) if name == "dialog 3")
        for n in range(max(0, position - 4), min(len(things), position + 9)):
            address, name = things[n]
            size = (things[n + 1][0] - address) if n + 1 < len(things) else None
            data = bytes(await psx.read_memory_block(address, min(size or 24, 24)))
            marker = "  <== popups are written here" if name == "dialog 3" else ""
            logger.info(f"  0x{address:06X} {name:10} size {size}: {words(data)}{marker}")
        last_address, last_name = things[-1]
        logger.info(f"  first thing 0x{things[0][0]:06X} ({things[0][1]}), last 0x{last_address:06X} ({last_name})")

    async def _cmd_scratchpad(self, mode: str = ""):
        """BizHawk: use the real PS1 scratchpad (on) or the original client's behaviour (off): /scratchpad on|off"""
        from ..emulators.bizhawk import BizHawk

        if mode.lower() in ("on", "off"):
            BizHawk.use_scratchpad = mode.lower() == "on"
        logger.info(f"Scratchpad mapping is {'on' if BizHawk.use_scratchpad else 'off (original behaviour)'}")

    async def _cmd_font(self):
        """Show which characters the popup font loaded in this area can draw"""
        if not isinstance(self.ctx, TombaContext):
            return
        if not hasattr(self.ctx.tomba, "playstation"):
            logger.info("Not connected to the emulator yet")
            return
        handler = self.ctx.tomba.message_handler
        charmap = await handler.current_charmap()
        area_id = self.ctx.tomba.section.area_id
        if charmap is None or handler.font is None or handler.font.font is None:
            logger.info(f"Area 0x{area_id:02X}: no popup font loaded right now (stand in the field and try again)")
            return
        font = handler.font
        wanted = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789*+!?.,'/ "
        missing = "".join(c for c in wanted if c not in charmap)
        extra = "".join(sorted(c for c in charmap if c not in wanted))
        logger.info(
            f"Area 0x{area_id:02X}: {len(font.font.fingerprints)} glyphs, {len(charmap)} characters usable"
            + f", {len(font.known)} characters known overall"
        )
        logger.info(f"  Missing: {missing!r}" if missing else "  Every letter, digit and symbol is there")
        if extra:
            logger.info(f"  Also: {extra!r}")

    async def _cmd_patch(self):
        """Force re-patch"""
        if isinstance(self.ctx, TombaContext):
            await self.ctx.tomba.patcher._patch()

    async def _cmd_poptracker(self, type: str):
        """Export data for Poptracker"""
        if isinstance(self.ctx, TombaContext):
            if type == "item":
                for item in ItemHandler.item_table:
                    name = codify(item.name)
                    if item.countable:
                        logger.info(f'    [BASE_ITEM_ID + {item.id}] = {{ {{ "{name}", nil, {item.amount} }} }},')
                    else:
                        logger.info(f'    [BASE_ITEM_ID + {item.id}] = {{ {{ "{name}" }} }},')

            elif type == "location":
                for location in LocationHandler.location_table:
                    name = codify(location.name)
                    if not isinstance(location, ItemLocData):
                        name = name.replace("_cleared", "")
                        name = "event_" + name
                    else:
                        name = f"@{location.base_name}/{location.name}"

                    logger.info(f'    [BASE_LOCATION_ID + {location.id}] = {{ {{ "{name}" }} }},')

            elif type == "check":
                locations = []

                for location in LocationHandler.location_table:
                    if not isinstance(location, ItemLocData):
                        continue

                    location_json = {
                        "name": location.base_name,
                        "map_locations": [{"map": "village_of_all_beginnings", "x": 0, "y": 0}],
                        "sections": [{"name": location.name}],
                    }

                    locations.append(location_json)

                for location in locations:
                    logger.info(f"    {json.dumps(location)},")

    async def _cmd_event(self, message: str):
        """Spawn event text"""
        if isinstance(self.ctx, TombaContext):
            await display_cube_message(self.ctx.tomba.playstation, message, is_cleared=True)

    async def _cmd_er(self):
        """Display ER informations"""
        if isinstance(self.ctx, TombaContext):
            logger.info("digraph G {")

            pairings: dict[str, dict[int, tuple[int, int, int]]] = self.ctx.slot_data.get("entrance_pairings", [])
            for section_key, entrances in pairings.items():
                for entrance, target in entrances.items():
                    source_section = Sections.get_by_network_key(section_key)
                    target_section = Sections.get(Section(target[0], target[1]))
                    logger.info(
                        f'    "{source_section.name}" -> "{target_section.name}"; // Door {entrance} to door {target[2]}'
                    )

            logger.info("}")
