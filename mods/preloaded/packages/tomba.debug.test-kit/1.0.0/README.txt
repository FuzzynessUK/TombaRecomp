Test Kit

Debug helpers for setting up save states quickly. Both are off by default.

All Items: every item is put in the item menu (added at the end of the list),
and stackable items (Charity Wings, Healing Mushrooms, Lunch Boxes, ...) are
kept at 9 or more. Items used or given away come back after a moment, so a
quest can be set up or repeated. Saving keeps everything. Not meant for an
Archipelago game.

All Warp Spots: every place Charity Wings and Baron can fly to is unlocked.

Both act only in free play (HUD shown, no menu open, not loading).

The implementation is trusted code compiled into TombaRecomp
(src/mods/tomba_test_kit_plugin.c). This package contains only metadata
selecting the tomba.all-items and tomba.all-warps plugin ids.
