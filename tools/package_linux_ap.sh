#!/usr/bin/env bash
# Linux AppImage for the Archipelago edition, from a finished Linux build.
#
#   tools/package_linux_ap.sh <build dir> <Windows release stage dir> <out.AppImage> [<linux toolchain stage dir>]
#
# The payload is the same platform-neutral set the Windows zip ships (assets,
# OpenBIOS, licences, docs, game.toml, the YAML and apworld) plus the Linux
# build's mod catalog. Never shipped: a disc or anything extracted from it,
# generated C, a Sony BIOS, an overlay cache (compiled from the disc), or the
# Windows overlay toolchain. The Linux overlay toolchain (from
# psxrecomp/tools/release_stage.py stage_toolchain, platform linux) is bundled
# when given: without it every area overlay runs interpreted (slow on weaker
# CPUs). AppRun links it into the data dir; shards compile into the data dir. Writable state lives in
# ${XDG_DATA_HOME:-~/.local/share}/TombaRecomp-Archipelago (packaging/linux/AppRun).
# Needs linuxdeploy and appimagetool in ~/recomp-tools.
set -euo pipefail
BUILD=$(readlink -f "$1"); STAGE=$(readlink -f "$2"); OUT=$3; TK=${4:-}
REPO=$(cd "$(dirname "$0")/.." && pwd)
EXE=Tomba__Recompiled
ID=io.github.fuzzynessuk.TombaRecompArchipelago
TOOLS=$HOME/recomp-tools
export APPIMAGE_EXTRACT_AND_RUN=1

WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
APPDIR=$WORK/AppDir
PAYLOAD=$APPDIR/usr/share/tombarecomp
mkdir -p "$PAYLOAD"

sed "s/@EXE_NAME@/$EXE/; s/^Name=.*/Name=Tomba! Recompiled (Archipelago)/; s/^Icon=.*/Icon=$ID/; s/^Comment=.*/Comment=Tomba! Recompiled with Archipelago multiworld support/" \
    "$REPO/packaging/linux/io.github.mstan.TombaRecomp.desktop" > "$WORK/$ID.desktop"
cp "$STAGE/assets/psxrecomp.png" "$WORK/$ID.png"

"$TOOLS/linuxdeploy" --appdir "$APPDIR" --executable "$BUILD/$EXE" \
    --library "$BUILD/libAPCpp.so" \
    --desktop-file "$WORK/$ID.desktop" --icon-file "$WORK/$ID.png"

for tree in assets bios licenses docs; do cp -a "$STAGE/$tree" "$PAYLOAD/"; done
cp -a "$BUILD/mods" "$PAYLOAD/mods"
for f in game.toml game_options.toml LICENSE README.md START_HERE.txt keybinds.ini \
         "Tomba!.yaml" tomba_recomp.apworld; do
    [ -f "$STAGE/$f" ] && cp -a "$STAGE/$f" "$PAYLOAD/"
done
[ -f "$REPO/packaging/release/input.ini" ] && cp "$REPO/packaging/release/input.ini" "$PAYLOAD/"
if [ -n "$TK" ]; then
    grep -q "PSX_OVERLAY_CODEGEN_HASH" "$TK/overlay_toolchain/include/overlay_codegen_hash.h"
    want=$(grep -ho "0x[0-9a-f]*u" "$BUILD/psxrecomp_codegen_include/overlay_codegen_hash.h")
    have=$(grep -ho "0x[0-9a-f]*u" "$TK/overlay_toolchain/include/overlay_codegen_hash.h")
    [ "$want" = "$have" ] || { echo "toolchain codegen hash $have != runtime $want" >&2; exit 1; }
    cp -a "$TK/overlay_toolchain" "$PAYLOAD/overlay_toolchain"
fi

# linuxdeploy leaves AppRun as a symlink to the executable: writing through it
# would replace the game with this script
rm -f "$APPDIR/AppRun"
sed "s/@EXE_NAME@/$EXE/; s/@VERSION@/ap-linux/; s|data_dir=\$data_home/TombaRecomp\$|data_dir=\$data_home/TombaRecomp-Archipelago|" \
    "$REPO/packaging/linux/AppRun" > "$APPDIR/AppRun"
# keybinds.ini is user-owned after first launch, like input.ini
sed -i 's|^# input.ini and keybinds.ini are user-owned after first launch.|for f in keybinds.ini; do [ -f "$data_dir/$f" ] \|\| { [ -f "$payload/$f" ] \&\& cp "$payload/$f" "$data_dir/$f" \&\& chmod u+rw "$data_dir/$f"; }; done\n&|' "$APPDIR/AppRun"
chmod +x "$APPDIR/AppRun"
grep -q 'TombaRecomp-Archipelago' "$APPDIR/AppRun" || { echo "AppRun data dir not set" >&2; exit 1; }

# Nothing from the disc may ride along
if find "$APPDIR" \( -iname '*.bin' ! -name openbios.bin -o -iname '*.cue' -o -iname '*.iso' -o -iname '*.chd' \
        -o -iname 'SCUS_*' -o -iname '*_full*.c' -o -name cache \) | grep .; then
    echo "refusing to package: disc-derived files above" >&2; exit 1
fi

file -b "$APPDIR/usr/bin/$EXE" | grep -q ELF || { echo "usr/bin/$EXE is not the game executable" >&2; exit 1; }
ARCH=x86_64 "$TOOLS/appimagetool" "$APPDIR" "$OUT"
chmod +x "$OUT"
ls -la "$OUT"
