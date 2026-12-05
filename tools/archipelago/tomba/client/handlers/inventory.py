from asyncio import Lock

from CommonClient import logger

from . import AbstractHandler
from ...constants import SFX, Addresses, Items, GameState
from ...items import ItemHandler, ItemData
from .player import TombaState

INVENTORY_STACK_SIZE = 0xFF
ITEM_MAX_AMOUNT = 99


class Weapons(int):
    BLACKJACK = 0x00
    NOTHING = 0x01
    WOOD_BOOMERANG = 0x05
    STONE_BOOMERANG = 0x06
    IRON_BOOMERANG = 0x07
    GRAPPLE = 0x08
    GRAPPLEJACK = 0x09


class InventoryHandler(AbstractHandler):
    """Manages in game inventory"""

    inventory_stack_size: int = 0

    # Used to list all items Tomba! has received from external means
    given_items: list[ItemData] = []

    lock: Lock = Lock()

    async def give_item(self, item: ItemData):
        self.given_items.append(item)

        await self.update_given_items()

    async def is_accessible(self):
        return (await self.tomba.playstation.async_read_memory(Addresses.INVENTORY_ACCESSIBLE))[0] != 0x00

    async def update_inventory(self):
        """Monitor inventory changes"""
        new_stack_size = await self.get_inventory_counter()

        if await self.tomba.state_handler.get_status() is GameState.TITLE:
            self.inventory_stack_size = -1
            return

        if self.inventory_stack_size != new_stack_size:
            logger.debug(f"Inventory size changed from {self.inventory_stack_size} to {new_stack_size}")

            self.inventory_stack_size = new_stack_size
            await self.on_inventory_updated()

        await self.update_given_items()

    async def update_given_items(self):
        """Handle given items"""
        async with self.lock:
            if len(self.given_items) > 0:
                item = self.given_items[0]
                if await self.receive_item(item):
                    self.given_items.pop(0)

    async def on_inventory_updated(self):
        # Check first guide interaction state to determine game start
        if (await self.tomba.playstation.read_memory(0x09C212))[0] != 0x00:
            return

        # Check if this is enabled
        if not self.ctx.slot_data["keep_blackjack"]:
            logger.debug("Removing starting Blackjack")

            blackjack = ItemHandler.by_name[Items.BLACKJACK]
            await self.tomba.inventory_handler.remove_item(blackjack)
            await self.tomba.inventory_handler.equip_weapon(Weapons.NOTHING)

        await self.tomba.on_new_game_start()

    async def get_inventory_counter(self) -> int:
        return (await self.tomba.playstation.async_read_memory(Addresses.INVENTORY_COUNTER))[0]

    async def get_inventory_stack(self) -> bytearray:
        return await self.tomba.playstation.read_memory_block(Addresses.INVENTORY_STACK, INVENTORY_STACK_SIZE)

    async def get_item_amount(self, game_id: int) -> int:
        return (await self.tomba.playstation.async_read_memory(Addresses.INVENTORY_ITEM_AMOUNT + game_id))[0]

    async def set_item_amount(self, game_id: int, amount: int):
        amount = max(0, min(amount, 99))

        await self.tomba.playstation.write_memory(Addresses.INVENTORY_ITEM_AMOUNT + game_id, amount.to_bytes())

    async def get_inventory(self) -> list[dict]:
        inventory = []
        inventory_stack = await self.get_inventory_stack()
        inventory_counter = await self.get_inventory_counter()

        item_processed = 0

        for i in range(0, INVENTORY_STACK_SIZE, 4):
            game_id = inventory_stack[i]
            item = ItemHandler.by_game_id.get(game_id, None)
            if item is not None:
                inventory.append(item)

            item_processed += 1
            if item_processed >= inventory_counter:
                return inventory

        return inventory

    async def receive_item(self, item: ItemData, player: int | None = None) -> bool:
        """Give iem to the player

        Returns:
            True: The player now owns the item or the item is impossible to give to the player
            False: The item has not been given and should be retried (game is not ready to receive items)
        """
        if not await self.tomba.state_handler.is_playing():
            return False

        # Hold items while a dialog is open: items arriving during the guide's opening tutorial,
        # each one also removing the Blackjack, are the suspect for new files freezing there
        if await self.tomba.state_handler.get_status() is GameState.DIALOGS:
            if not getattr(self, "_held_logged", False):
                logger.info("Holding received items while a dialog is open")
                self._held_logged = True
            return False
        self._held_logged = False

        # Special items handling
        if item.game_id >= 0xA0:
            return await self.receive_special(item, player)

        inventory_counter = await self.get_inventory_counter()

        # Item stack is limited
        if inventory_counter >= 0xFF:
            logger.warning("Player has too much items: Cannot receive more items")
            return False

        inventory_stack = await self.get_inventory_stack()

        has_item_already = item.game_id.to_bytes() in inventory_stack[:inventory_counter]
        should_display_acquired = False

        new_amount = 1
        if item.countable:
            current_amount = await self.get_item_amount(item.game_id)
            has_item_already = has_item_already or current_amount > 0

            if current_amount < ITEM_MAX_AMOUNT:
                new_amount = current_amount + 1

            should_display_acquired = True

        if item.record_amount:
            await self.set_item_amount(item.game_id, new_amount)

        if not has_item_already:
            # Adding an item means shifting the whole stack to the right
            # and putting the item at the first position
            inventory_stack = item.game_id.to_bytes() + inventory_stack[:-1]

            if inventory_counter != await self.get_inventory_counter():
                logger.warning("Player inventory changed while adding the item, aborting...")
                return False

            inventory_counter += 1

            await self.tomba.playstation.write_memory(Addresses.INVENTORY_STACK, inventory_stack)
            await self.tomba.playstation.write_memory(Addresses.INVENTORY_COUNTER, inventory_counter.to_bytes())

            should_display_acquired = True

        if should_display_acquired:
            await self.notify_acquired(item, player)

        await self.tomba.pickup_handler.handle(item.name)

        return True

    async def notify_acquired(self, item: ItemData, player: int | None):
        message = f"Found {item.name}"
        if player is not None and self.ctx.slot != player:
            # The name as the Archipelago server knows the slot (its alias, if one was set);
            # slot 0 is the server itself, for starting inventory and similar
            player_name = self.ctx.player_names.get(player, "Archipelago")
            message = f"Received {item.name} from {player_name}"

        logger.info(message)
        await self.tomba.message_handler.print(message)
        await self.tomba.play_sfx(SFX.ACQUIRED)

    async def remove_item(self, item: ItemData, amount: int = 1):
        inventory_counter = await self.get_inventory_counter()
        inventory_stack = await self.get_inventory_stack()
        current_amount = await self.get_item_amount(item.game_id)

        new_amount = max(current_amount - amount, 0)
        if new_amount != current_amount:
            await self.tomba.playstation.write_memory(Addresses.INVENTORY_ITEM_AMOUNT + item.game_id, new_amount.to_bytes())

        if new_amount == 0:
            for index in range(inventory_counter):
                if inventory_stack[index] == item.game_id:
                    del inventory_stack[index]
                    inventory_counter -= 1
                    break
            else:
                # Not in the list: write nothing back. This runs on every counter change while
                # 0x09C212 reads 0, which includes the middle of loading a save; writing the
                # values read a moment ago back over the game's freshly loaded ones left the
                # counter far below the list's real length (most of the item menu hidden).
                return

            # Re-check just before writing, as receive_item does
            if inventory_counter + 1 != await self.get_inventory_counter():
                logger.warning("Player inventory changed while removing the item, aborting...")
                return

            await self.tomba.playstation.write_memory(Addresses.INVENTORY_STACK, inventory_stack)
            await self.tomba.playstation.write_memory(Addresses.INVENTORY_COUNTER, inventory_counter.to_bytes())

    async def repair_inventory(self, apply: bool):
        """Report the item menu stack against its counter; with apply, drop duplicate entries
        and set the counter to the real length (a short counter hides the rest of the menu)."""
        async with self.lock:
            counter = await self.get_inventory_counter()
            stack = await self.get_inventory_stack()
            amounts = await self.tomba.playstation.read_memory_block(Addresses.INVENTORY_ITEM_AMOUNT, 0xA0)

            logger.info(f"Inventory counter: {counter}")
            logger.info(f"Stack: {bytes(stack[:64]).hex(' ')}")
            held = [f"{item.name}={amounts[item.game_id]}" for item in ItemHandler.item_table
                    if item.game_id < 0xA0 and amounts[item.game_id] > 0]
            logger.info(f"Amounts: {', '.join(held) or 'none'}")

            # The stack is the item ids in menu order and the counter is its length; when the
            # counter falls short, the menu stops at it, and receive_item (which only searches
            # stack[:counter]) adds a second copy of items further down. 0x00 is a real id
            # (Chick), so the list is taken up to the last non-zero byte, plus a Chick if one is
            # held but not inside that range (it was the last entry).
            end = max(counter, len(stack.rstrip(b"\x00")))
            entries = stack[:end]
            if amounts[0x00] > 0 and 0x00 not in entries:
                entries = entries + b"\x00"
            unique = bytearray()
            for game_id in entries:
                if game_id not in unique:
                    unique.append(game_id)
            names = lambda ids: ", ".join(getattr(ItemHandler.by_game_id.get(i), "name", f"{i:02X}") for i in ids)
            dupes = [i for n, i in enumerate(entries) if i in entries[:n]]

            logger.info(f"Items in the list: {len(entries)}, counter says {counter}")
            if len(entries) > counter:
                logger.info(f"Hidden by the counter: {names(entries[counter:])}")
            if dupes:
                logger.info(f"Listed twice: {names(dupes)}")
            if counter == len(unique) and not dupes:
                logger.info("Nothing to fix")
                return
            if not apply:
                logger.info(f"Nothing changed. '/fixinventory apply' removes the duplicates and sets the counter to {len(unique)}")
                return

            if not await self.tomba.state_handler.is_playing():
                logger.warning("Close the menu and stand in game first, then run it again")
                return
            if await self.get_inventory_counter() != counter:
                logger.warning("The inventory changed meanwhile, run it again")
                return
            new_stack = bytes(unique) + bytes(len(stack) - len(unique))
            await self.tomba.playstation.write_memory(Addresses.INVENTORY_STACK, new_stack)
            await self.tomba.playstation.write_memory(Addresses.INVENTORY_COUNTER, len(unique).to_bytes())
            self.inventory_stack_size = len(unique)
            logger.info(f"Counter set to {len(unique)}; open the item menu to check")

    async def equip_weapon(self, weapon: int):
        await self.tomba.playstation.write_memory(Addresses.TOMBA_WEAPON, weapon.to_bytes())

    async def receive_special(self, item: ItemData, player: int | None = None) -> bool:
        if item.name == Items.ONE_UP:
            await self.tomba.player_handler.add_life()

        elif item.name == Items.MAX_VITALITY_1:
            await self.tomba.player_handler.add_vitality()

        elif item.name == Items.HEAL:
            await self.tomba.player_handler.heal()

        elif item.name == Items.LAUGH:
            await self.tomba.player_handler.set_status(TombaState.LAUGHING)

        elif item.name == Items.CRY:
            await self.tomba.player_handler.set_status(TombaState.CRYING)

        await self.notify_acquired(item, player)

        return True
