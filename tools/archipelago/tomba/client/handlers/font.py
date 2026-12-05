"""Popup font matching: build each area's character table from the glyphs it has loaded.

Every area loads its own popup font (inside the popup WFM) holding only the glyphs that
area's text uses, in its own order, and a popup's text is written as glyph numbers
(0x8000 + index). Hand-made tables exist for a few areas only (popup_mappings).

The glyph images themselves are the same font everywhere, so a glyph can be recognised by
its pixels. Whenever an area with a hand-made table is loaded, the pixels of each of its
characters are remembered (a fingerprint per character); in any other area the loaded
glyphs are fingerprinted and matched against those, giving that area's table.

The hand-made tables use stand-ins for glyphs an area lacks: q is drawn with Q's glyph, 0
with O's, * with 5's, ? with the space (Village: Z, z, ? and space all share one). So a
character learned from a glyph it shares with others in its table is only weak evidence; one
with a glyph of its own is strong. Each fingerprint records which areas showed it, and how;
matching picks the best-supported fingerprint present in the current font.

Fingerprints are kept in the Archipelago user folder (tomba_popup_glyphs_v2.json) and in
popup_mappings/glyphs.json inside the apworld, which can be filled from a learned file so
new players need not visit a mapped area first.
"""

import hashlib
import json
import os
import pkgutil

from CommonClient import logger

from ..emulators.emulator import Emulator
from ..popup_mappings import CHARMAPS

WFM_HEADER_SIZE = 144
GLYPH_HEADER_SIZE = 8
MAX_GLYPHS = 0x100
GLYPH_CODE = 0x8000

USER_FILE = "tomba_popup_glyphs_v2.json"
STRONG = 10  # one area where the character has a glyph of its own outweighs any number of stand-ins


def _user_file() -> str | None:
    try:
        import Utils

        return Utils.user_path(USER_FILE)
    except Exception:
        return None


class FontInfo:
    """The glyphs of one loaded popup font"""

    def __init__(self, address: int, fingerprints: list[str | None]):
        self.address = address
        self.fingerprints = fingerprints
        # First index wins when two glyphs look the same
        self.index_of: dict[str, int] = {}
        for index, fingerprint in enumerate(fingerprints):
            if fingerprint is not None and fingerprint not in self.index_of:
                self.index_of[fingerprint] = index


class FontMapper:
    # character -> fingerprint -> {"unique": [area ids], "shared": [area ids]}
    known: dict[str, dict[str, dict[str, list[int]]]]

    def __init__(self):
        self.known = {}
        self.font: FontInfo | None = None
        self.font_key: tuple | None = None
        self.charmap: dict[str, int] = {}
        self.area_id: int | None = None
        self._load()

    def _load(self):
        try:
            raw = pkgutil.get_data(__name__.rsplit(".", 2)[0] + ".popup_mappings", "glyphs.json")
            if raw:
                self._merge(json.loads(raw.decode("utf-8")))
        except Exception:
            pass

        path = _user_file()
        if path and os.path.exists(path):
            try:
                with open(path, "r", encoding="utf-8") as f:
                    self._merge(json.load(f))
            except Exception as e:
                logger.warning(f"Could not read {path}: {e}")

    def _merge(self, data: dict):
        for character, fingerprints in data.items():
            if not isinstance(fingerprints, dict):
                continue
            known = self.known.setdefault(character, {})
            for fingerprint, evidence in fingerprints.items():
                entry = known.setdefault(fingerprint, {"unique": [], "shared": []})
                for kind in ("unique", "shared"):
                    for area in evidence.get(kind, []):
                        if area not in entry[kind]:
                            entry[kind].append(area)

    @staticmethod
    def _score(evidence: dict[str, list[int]]) -> int:
        return STRONG * len(evidence["unique"]) + len(evidence["shared"])

    def _lookup(self, font: FontInfo, character: str) -> int | None:
        """The glyph index of the best-supported look of character in this font"""
        best, best_score = None, 0
        for fingerprint, evidence in self.known.get(character, {}).items():
            index = font.index_of.get(fingerprint)
            score = self._score(evidence)
            if index is not None and score > best_score:
                best, best_score = index, score
        return best

    def _save(self):
        path = _user_file()
        if not path:
            return
        try:
            with open(path, "w", encoding="utf-8") as f:
                json.dump(dict(sorted(self.known.items())), f, indent=1, ensure_ascii=False)
        except Exception as e:
            logger.warning(f"Could not write {path}: {e}")

    @staticmethod
    async def read_font(psx: Emulator, address: int) -> FontInfo | None:
        """Fingerprint every glyph of the WFM at address"""
        count = int.from_bytes(await psx.read_memory_block(address + 14, 2), "little")
        if count <= 0 or count > MAX_GLYPHS:
            return None

        table = await psx.read_memory_block(address + WFM_HEADER_SIZE, count * 2)
        offsets = [int.from_bytes(table[i * 2 : i * 2 + 2], "little") for i in range(count)]
        valid = [o for o in offsets if o >= WFM_HEADER_SIZE]
        if not valid:
            return None

        # One read covering every glyph: from the first to the end of the last
        first, last = min(valid), max(valid)
        last_header = await psx.read_memory_block(address + last, GLYPH_HEADER_SIZE)
        last_size = int.from_bytes(last_header[2:4], "little") * int.from_bytes(last_header[4:6], "little")
        if last - first + GLYPH_HEADER_SIZE + last_size > 0x40000:
            return None
        block = await psx.read_memory_block(address + first, last - first + GLYPH_HEADER_SIZE + last_size)

        fingerprints: list[str | None] = []
        for offset in offsets:
            start = offset - first
            if offset < WFM_HEADER_SIZE or start + GLYPH_HEADER_SIZE > len(block):
                fingerprints.append(None)
                continue
            height = int.from_bytes(block[start + 2 : start + 4], "little")
            width = int.from_bytes(block[start + 4 : start + 6], "little")
            # 4 bits a pixel; width and height alone are part of the fingerprint too
            pixels = bytes(block[start + GLYPH_HEADER_SIZE : start + GLYPH_HEADER_SIZE + width * height // 2])
            digest = hashlib.sha1(width.to_bytes(2, "little") + height.to_bytes(2, "little") + pixels)
            fingerprints.append(digest.hexdigest()[:16])

        return FontInfo(address, fingerprints)

    async def get_charmap(self, psx: Emulator, wfm_address: int, area_id: int) -> dict[str, int]:
        """The character table for the popup font loaded now (re-read when the font changes)"""
        header = bytes(await psx.read_memory_block(wfm_address + 14, 2)) + bytes(
            await psx.read_memory_block(wfm_address + WFM_HEADER_SIZE, 8)
        )
        key = (wfm_address, area_id, header)
        if key == self.font_key:
            return self.charmap

        font = await self.read_font(psx, wfm_address)
        if font is None:
            # Could not read the font: the hand-made table (or Forest's) as before
            from ..popup_mappings import DEFAULT_CHARMAP

            return CHARMAPS.get(area_id, DEFAULT_CHARMAP)

        hand = CHARMAPS.get(area_id)
        if hand is not None:
            self._learn(font, hand, area_id)

        charmap: dict[str, int] = {}
        for character in self.known:
            index = self._lookup(font, character)
            if index is not None:
                charmap[character] = GLYPH_CODE | index
        if hand is not None:
            # The hand-made table is the authority where it has an entry
            charmap.update(hand)
        # Still missing: the other case of the letter (the hand-made tables do the same)
        for character in list(self.known):
            other = character.swapcase()
            if character not in charmap and other != character and other in charmap:
                charmap[character] = charmap[other]
        if hand is None and not charmap:
            from ..popup_mappings import DEFAULT_CHARMAP

            logger.info(
                f"Popup font: area 0x{area_id:02X} has no table and no glyphs are known yet; "
                "visit Village of All Beginnings once to learn them"
            )
            charmap = dict(DEFAULT_CHARMAP)

        self.font, self.font_key, self.charmap, self.area_id = font, key, charmap, area_id
        logger.debug(f"Popup font for area 0x{area_id:02X}: {len(font.fingerprints)} glyphs, {len(charmap)} characters")
        return charmap

    def _learn(self, font: FontInfo, hand: dict[str, int], area_id: int):
        users: dict[int, int] = {}
        for code in hand.values():
            users[code] = users.get(code, 0) + 1

        changed = False
        for character, code in hand.items():
            index = code & 0xFF
            if index >= len(font.fingerprints) or font.fingerprints[index] is None:
                continue
            fingerprint = font.fingerprints[index]
            kind = "unique" if users[code] == 1 else "shared"
            known = self.known.setdefault(character, {})
            entry = known.setdefault(fingerprint, {"unique": [], "shared": []})
            if area_id not in entry[kind]:
                if kind == "unique" and any(e["unique"] for f, e in known.items() if f != fingerprint):
                    # The same letter drawn differently in two areas: both are kept
                    logger.info(f"Popup font: '{character}' is drawn differently in area 0x{area_id:02X}")
                entry[kind].append(area_id)
                changed = True
        if changed:
            logger.info(f"Popup font: learned {len(self.known)} characters (area 0x{area_id:02X})")
            self._save()
