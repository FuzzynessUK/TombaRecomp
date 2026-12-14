from worlds._bizhawk import (
    BizHawkContext,
    connect,
    get_script_version,
    get_hash,
    get_memory_size,
    get_system,
    ConnectionStatus,
    ping,
    SyncError,
    RequestFailedError,
    read,
    write,
)

from CommonClient import logger

from .emulator import Emulator, EmulatorStatus, CORE_TYPE, InvalidEmulatorStateError
from ... import options


SCRATCHPAD_START = 0x1F800000
SCRATCHPAD_SIZE = 0x400
POPUP_POINTER = 0x1F800398  # WFM_POPUP_PTR in handlers/message.py

# (domain name, address given in full rather than as an offset into the domain)
SCRATCHPAD_DOMAINS = [
    ("ScratchPad", False),
    ("Scratchpad", False),
    ("DCache", False),
    ("System Bus", True),
]


class BizHawk(Emulator):
    ID: int = options.Emulator.option_bizhawk
    name: str = "BizHawk"

    ctx: BizHawkContext
    scratchpad: tuple[str, bool] | None

    # Off: scratchpad addresses go to the default domain, as in the original client.
    # Shared by every instance so /scratchpad survives reconnects.
    use_scratchpad: bool = False

    def __init__(self, address, port) -> None:
        self.ctx = BizHawkContext()
        self.scratchpad = None

    async def connect(self) -> bool:
        try:
            return await connect(self.ctx)
        except Exception:
            return False

    async def get_version(self):
        try:
            return str(await get_script_version(self.ctx))
        except Exception:
            raise InvalidEmulatorStateError("BizHawk: Unable to get version")

    async def get_status(self):
        try:
            core_type = await get_system(self.ctx)
            rom_crc = await get_hash(self.ctx)

            status = EmulatorStatus.UNKNOWN
            if self.ctx.connection_status is ConnectionStatus.CONNECTED:
                if rom_crc != "":
                    status = EmulatorStatus.PLAYING
                else:
                    status = EmulatorStatus.CONTENTLESS

            if core_type == "PSX":
                core_type = CORE_TYPE

            return (
                status,
                core_type,
                "?",
                rom_crc,
            )
        except Exception:
            raise InvalidEmulatorStateError("BizHawk: Unable to get status")

    async def keep_alive(self):
        try:
            await ping(self.ctx)
        except (SyncError, RequestFailedError):
            raise InvalidEmulatorStateError("BizHawk: Unable to ping")

    async def _scratchpad_domain(self) -> tuple[str, bool]:
        """Find the memory domain holding the PS1 scratchpad (0x1F800000-0x1F8003FF).

        Reads with no domain name go to BizHawk's default domain, MainRAM (2 MB), which does
        not contain the scratchpad pointers the popup and event messages start from
        (0x1F800398/0x1F80039C) - the likely reason messages hardly ever showed on BizHawk.
        The name differs per core and version, so try the likely ones once and keep the
        first whose size matches.
        Returns (domain, uses_full_address)."""
        if self.scratchpad is not None:
            return self.scratchpad

        for domain, full_address in SCRATCHPAD_DOMAINS:
            # Ask for the domain's size rather than reading from it, so a name BizHawk does
            # not know can never be mistaken for the scratchpad
            try:
                size = await get_memory_size(self.ctx, domain)
            except Exception:
                continue
            if full_address:
                fits = size >= SCRATCHPAD_START + SCRATCHPAD_SIZE
            else:
                fits = size == SCRATCHPAD_SIZE
            if not fits:
                continue
            self.scratchpad = (domain, full_address)
            logger.info(f"BizHawk: scratchpad memory found as '{domain}'")
            return self.scratchpad

        # Fall back to the old behaviour (default domain) rather than failing every read
        logger.warning("BizHawk: no memory domain found for the scratchpad; in-game messages may not show")
        self.scratchpad = ("", True)
        return self.scratchpad

    async def _map(self, address: int) -> tuple[int, str]:
        """Translate a PS1 address into (address within domain, domain)"""
        in_scratchpad = SCRATCHPAD_START <= address < SCRATCHPAD_START + SCRATCHPAD_SIZE
        # The popup text pointer is always read from the real scratchpad: popups need it, and
        # reading it is harmless. Everything else there (game state, character slots) only with
        # /scratchpad on - mapping all of it froze new files at the guide's talk.
        is_popup_pointer = POPUP_POINTER <= address < POPUP_POINTER + 4
        if in_scratchpad and (BizHawk.use_scratchpad or is_popup_pointer):
            domain, full_address = await self._scratchpad_domain()
            return (address if full_address else address - SCRATCHPAD_START), domain
        return address, ""

    async def write_memory(self, address, bytes: bytearray | bytes):
        try:
            mapped, domain = await self._map(address)
            await write(self.ctx, [(mapped, bytes, domain)])
        except Exception:
            raise InvalidEmulatorStateError(f"BizHawk: Unable to write at {hex(address)}")

    async def async_read_memory(self, address: int, size: int = 1) -> bytearray:
        try:
            mapped, domain = await self._map(address)
            result = await read(self.ctx, [(mapped, size, domain)])
            return bytearray(b"".join(result))
        except Exception:
            raise InvalidEmulatorStateError(f"BizHawk: Unable to read at {hex(address)}")
