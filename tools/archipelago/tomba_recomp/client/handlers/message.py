from asyncio import Lock

from CommonClient import logger

from . import AbstractHandler
from ...constants import CustomCommand, Music, SFX
from ..emulators.emulator import Emulator
from .font import FontMapper
from ..entity.event_entity import display_cube_message

CHARACTER_WIDTH = 0x08

WFM_POPUP_PTR = 0x1F800398
WFM_EVENT_PTR = 0x1F80039C


class WFMPopup:
    MAGIC_WORD = "WFM3"

    loaded: bool = False

    address: int
    dialog_table_offset: int
    dialog_table: int

    wfm_pointer: int

    def __init__(self, wfm_pointer: int):
        self.wfm_pointer = wfm_pointer

    async def _load_dialog_table(self, psx: Emulator):
        """Load dialog table addresses"""

        raw_dialog_table_offset = await psx.read_memory_block(self.address + 8, 2)
        self.dialog_table_offset = int.from_bytes(raw_dialog_table_offset, byteorder="little")

        self.dialog_table = self.address + self.dialog_table_offset

    async def load(self, psx: Emulator) -> bool:
        """Check the WFM table address and availability"""
        raw_address = await psx.read_memory_block(self.wfm_pointer, 4)
        self.address = int.from_bytes(raw_address, byteorder="little") & 0x0FFFFFFF

        if not await self.has_magic_word(psx):
            return False

        await self._load_dialog_table(psx)

        self.loaded = True

        return True

    async def is_loaded(self, psx: Emulator) -> bool:
        if (
            not await self.has_magic_word(psx)
            or not await self.has_correct_wfm(psx)
            or not await self.has_correct_dialog_table(psx)
        ):
            return False

        if not hasattr(self, "dialog_table"):
            return False

        return self.loaded

    async def has_correct_wfm(self, psx: Emulator) -> bool:
        """Check that we are still using that WFM"""
        raw_address = await psx.read_memory_block(self.wfm_pointer, 4)
        address = int.from_bytes(raw_address, byteorder="little") & 0x0FFFFFFF

        return address == self.address

    async def has_magic_word(self, psx: Emulator) -> bool:
        """Check that the current WFM adress is valid"""
        if not hasattr(self, "address"):
            return False

        wfm_popup = await psx.read_memory_block(self.address, 4)

        try:
            return wfm_popup.decode("utf-8") == self.MAGIC_WORD
        except UnicodeDecodeError:
            return False

    async def has_correct_dialog_table(self, psx: Emulator) -> bool:
        """Check that we are still using that WFM"""
        raw_dialog_table_offset = await psx.read_memory_block(self.address + 8, 2)
        return self.dialog_table_offset == int.from_bytes(raw_dialog_table_offset, byteorder="little")

    async def get_dialog_entry(self, psx: Emulator, dialog_index: int):
        """Compute the address of a particular dialog in the dialog table"""

        # The dialog table is constructed with:
        # * List of offset for each dialog
        # * List of dialogs

        dialog_offset_address = self.dialog_table + dialog_index

        raw_dialog_offset = await psx.read_memory_block(dialog_offset_address, 2)
        dialog_offset = int.from_bytes(raw_dialog_offset, byteorder="little")

        return self.dialog_table + dialog_offset

    async def room_after(self, psx: Emulator, entry: int) -> int | None:
        """Bytes from entry to the next thing in the WFM (another dialog or a glyph),
        or None if nothing follows it inside the WFM's tables"""
        dialog_count = int.from_bytes(await psx.read_memory_block(self.address + 12, 2), "little")
        glyph_count = int.from_bytes(await psx.read_memory_block(self.address + 14, 2), "little")
        starts: list[int] = []
        if 0 < dialog_count <= 0x400:
            raw = await psx.read_memory_block(self.dialog_table, dialog_count * 2)
            starts += [self.dialog_table + int.from_bytes(raw[i * 2 : i * 2 + 2], "little") for i in range(dialog_count)]
        if 0 < glyph_count <= 0x100:
            raw = await psx.read_memory_block(self.address + 144, glyph_count * 2)
            starts += [self.address + int.from_bytes(raw[i * 2 : i * 2 + 2], "little") for i in range(glyph_count)]
        after = [start for start in starts if start > entry]
        return min(after) - entry if after else None

    async def write_message(self, psx: Emulator, charmaps: dict[str, int], address: int, message: str):

        # Set size
        size = (len(message) + 2) * CHARACTER_WIDTH

        # Header
        await psx.write_memory(address, 0xFFFA.to_bytes(2, byteorder="little"))
        await psx.write_memory(address + 2, size.to_bytes(2, byteorder="little"))
        await psx.write_memory(address + 4, 0x001D.to_bytes(2, byteorder="little"))

        # Message content
        index = 6
        for character in message:
            # A character the font has no glyph for becomes a space, not whatever was there before
            value = charmaps.get(character, charmaps.get(" "))
            if value is not None:
                await psx.write_memory(address + index, value.to_bytes(2, byteorder="little"))
            index += 2

        # Footer
        await psx.write_memory(address + index, 0xFFFD.to_bytes(2, byteorder="little"))
        await psx.write_memory(address + index + 2, 0xFFFE.to_bytes(2, byteorder="little"))


class MessageHandler(AbstractHandler):
    """Handle message displays like popup in the bottom of the screen
    or cube event messages
    Handle two separate message queue: one for each message type"""

    wfm: WFMPopup | None = None

    wfm_message_queue: list[str] = []
    event_message_queue: list[tuple[str, bool]] = []

    POPUP_SLOT_1_STATUS = 0x0A39C2
    POPUP_SLOT_2_STATUS = 0x0A39BA
    POPUP_SIZES = 0x07D05C

    lock: Lock = Lock()

    font: FontMapper | None = None

    async def current_charmap(self) -> dict[str, int] | None:
        """The character table of the popup font loaded now, or None when there is none"""
        if self.wfm is None:
            self.wfm = WFMPopup(WFM_POPUP_PTR)
        if self.font is None:
            self.font = FontMapper()
        psx = self.tomba.playstation
        if not await self.wfm.load(psx):
            return None
        return await self.font.get_charmap(psx, self.wfm.address, self.tomba.section.area_id)

    async def update_messages(self):
        await self.update_wfm()
        await self.update_event()

    # (WFM address, entry address, original bytes) of the text a shown popup is covering
    _borrowed: tuple[int, int, bytes] | None = None

    async def _restore_borrowed(self) -> bool:
        """Put back the game text the last popup was written over, once it has closed.
        Popups are written over item 0's name (20 bytes) and run on over the names of the next
        few items; left broken, the game froze when it later drew one of them.
        Returns True when nothing is borrowed any more."""
        if self._borrowed is None:
            return True
        wfm_address, entry, original = self._borrowed
        psx = self.tomba.playstation

        # A different text table loaded (new area): the borrowed bytes went with the old one
        raw = await psx.read_memory_block(WFM_POPUP_PTR, 4)
        if int.from_bytes(raw, "little") & 0x0FFFFFFF != wfm_address:
            self._borrowed = None
            return True
        if bytes(await psx.read_memory_block(wfm_address, 4)) != b"WFM3":
            self._borrowed = None
            return True

        if not await self.has_free_slot():
            return False
        await psx.write_memory(entry, original)
        self._borrowed = None
        return True

    async def update_wfm(self):
        """Display popup notification if possible"""
        async with self.lock:
            if self._borrowed is not None and self.enabled:
                try:
                    await self._restore_borrowed()
                except Exception as e:
                    logger.debug(f"Popup text restore: {e}")

            if len(self.wfm_message_queue) <= 0:
                return

            message = self.wfm_message_queue[0]
            if await self._print(message):
                try:
                    self.wfm_message_queue.pop(0)
                except Exception:
                    pass

    async def update_event(self):
        """Display event message if possible"""
        # Check the game is running
        if not await self.tomba.state_handler.is_playing():
            return False

        async with self.lock:
            if len(self.event_message_queue) <= 0:
                return

            message, is_cleared = self.event_message_queue[0]
            if await display_cube_message(self.tomba.playstation, message, is_cleared):
                if is_cleared:
                    await self.tomba.set_music(Music.EVENT_CLEARED)
                else:
                    await self.tomba.play_sfx(SFX.EVENT_STARTED)

                try:
                    self.event_message_queue.pop(0)
                except Exception:
                    pass

    async def has_free_slot(self) -> bool:
        """Wait for the first slot to be free
        Leave at least one free slot to avoid issue displaying text during cutscenes"""
        # Both slots: every popup is drawn from the same text entry (item 0's), so rewriting it
        # while a popup is still on screen changes its text and box size under it
        for slot in (self.POPUP_SLOT_1_STATUS, self.POPUP_SLOT_2_STATUS):
            status = await self.tomba.playstation.read_memory_block(slot, 2)
            if status != bytes.fromhex("FFFF"):
                return False
        return True

    async def print_event(self, message: str, is_cleared: bool):
        self.event_message_queue.append((message, is_cleared))

        await self.update_event()

    def print_sync(self, message: str):
        self.wfm_message_queue.append(message)

    async def print(self, message: str):
        self.wfm_message_queue.append(message)

        await self.update_wfm()

    _wait_reason: str | None = None

    def _waiting(self, reason: str | None):
        """Log why queued popups are held back, once each time the reason changes"""
        if reason != self._wait_reason:
            self._wait_reason = reason
            if reason is not None:
                logger.info(f"Popup waiting ({len(self.wfm_message_queue)} queued): {reason}")

    enabled: bool = True

    async def _print(self, message: str) -> bool:
        if not self.enabled:
            logger.info(f"Popup (off): {message}")
            return True

        if self.wfm is None:
            self.wfm = WFMPopup(WFM_POPUP_PTR)

        # Check the game is running
        if not await self.tomba.state_handler.is_playing():
            self._waiting("game not in play (menu, cutscene or loading)")
            return False

        # The area picks the font table; right after connecting it is not known yet
        if self.tomba.section.area_id == 0xFF:
            self._waiting("area not known yet")
            return False

        psx = self.tomba.playstation
        if not await self.wfm.load(psx):
            self._waiting("popup text table (WFM) not found in memory")
            return False

        if not await self.has_free_slot():
            self._waiting("popup slots busy")
            return False

        self._waiting(None)

        # First three entries are: Used, Equipped, Acquired! followed by one entry by item
        # Item ID 0 is at position 3 (multiplied by two as it's short)
        dialog_offset = 3 * 2

        dialog_entry = await self.wfm.get_dialog_entry(psx, dialog_offset)

        # Diagnostics: the text is written over item 0's entry; say when it runs past it
        needed = 6 + len(message) * 2 + 4
        room = await self.wfm.room_after(psx, dialog_entry)
        logger.info(
            f"Popup: {message}  [needs {needed} bytes, room {room if room is not None else 'unknown'}"
            + f", entry 0x{dialog_entry:06X}, WFM 0x{self.wfm.address:06X}]"
        )
        # The previous popup's borrowed text must be back before borrowing again
        if not await self._restore_borrowed():
            self._waiting("popup slots busy")
            return False

        charmap = await self.current_charmap() or {}
        original = bytes(await psx.read_memory_block(dialog_entry, needed))
        self._borrowed = (self.wfm.address, dialog_entry, original)
        await self.wfm.write_message(psx, charmap, dialog_entry, message)

        # Set size
        DEFAULT_SIZE = 12  # + 0x60 when param_2 == 0 (size of Acquired!)
        size = max(0, len(message) + 2 - DEFAULT_SIZE) * CHARACTER_WIDTH
        await psx.write_memory(self.POPUP_SIZES, size.to_bytes(2, byteorder="little"))

        await self.tomba.set_command(CustomCommand.SHOW_MESSAGE)

        return True
