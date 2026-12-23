# TombaRecomp

> _This recompilation is a **byproduct of developing
> [psxrecomp](https://github.com/mstan/psxrecomp)** — the games are the proving ground, the framework is the goal.
> **These are in-development previews, not finished ports — expect rough
> edges**, and depth will keep landing over months, not days. My time for any
> one title is limited, so I ask for your patience. Contributions are welcome —
> testing, issues, and PRs to the game or framework all help and will
> accelerate this game's polish. More on the why at:
> [Recomp + AI: 5 Months Later »](https://1379.tech/recomp-ai-5-months-later/)_

## Archipelago edition (this fork)

This fork adds [Archipelago](https://archipelago.gg) multiworld support to the
USA build of Tomba!. The client is built into the game, so you do not need
BizHawk, an emulator or a separate client program. These instructions are for
the **Release download**. You do not need to build anything.

The Archipelago world and the client logic are based on
[T4g1's Tomba! Archipelago v1.6.1](https://github.com/T4g1/ArchipelagoTomba/releases/tag/v1.6.1)
(T4g1 and bosshunter), the original BizHawk version. Thank you!

**[Options page](https://fuzzynessuk.github.io/TombaRecomp/)**: make your player
YAML in the browser (hover over any option to see what it does), and see the
recommended mods.

### What you need

- **Your own official copy of Tomba! (USA), SCUS-94236**, ripped as a
  **.BIN + .CUE** pair (for example `Tomba! (USA).bin` and
  `Tomba! (USA).cue`). The game is not included. European and Japanese discs,
  ISO/CHD images, hacks and patched discs are not supported.
- Windows 10 or 11, 64-bit.
- [Archipelago](https://github.com/ArchipelagoMW/Archipelago/releases) 0.6.7 or
  newer, to generate seeds (or a host who generates for you).

### Download

From this fork's [Releases](https://github.com/FuzzynessUK/TombaRecomp/releases/latest),
download:

| File | What it is |
| --- | --- |
| `TombaRecomp-USA-Archipelago-Windows.zip` | The game, with the Archipelago client and all the mods below |
| `tomba_recomp.apworld` | The world for Archipelago: the game **Tomba! Recomp** |
| `Tomba.yaml` | The recommended player settings (also inside the ZIP as `Tomba!.yaml`) |

The apworld and YAML are also in this repository at
[`tools/archipelago/`](tools/archipelago/).

### Setup

1. Extract the ZIP to its own folder (for example `C:\Games\TombaRecomp`).
   Keep every file together.
2. Run `TombaRecomp.exe`. When asked, select your `Tomba! (USA).cue`. The `.bin`
   must be in the same folder as the `.cue`.
3. Open **Mods** and set them as in [Recommended mods](#recommended-mods).
4. Install the apworld: double-click `tomba_recomp.apworld`, or copy it into
   Archipelago's `custom_worlds` folder. Its game is called **Tomba! Recomp**,
   so it installs alongside T4g1's BizHawk world (`tomba.apworld`, the game
   "Tomba!"): keep that one if you also play Tomba! in BizHawk. A YAML for this
   edition says `game: Tomba! Recomp`.

   Rooms generated as "Tomba!" before this change still work: the game
   connects as "Tomba! Recomp" first and, if the room refuses that, again as
   "Tomba!".
5. Make your YAML on the [options page](https://fuzzynessuk.github.io/TombaRecomp/),
   or use `Tomba.yaml` and change `name:` to your slot name. Put it in
   Archipelago's `Players` folder. Then generate the seed (or send the YAML to
   your host).
6. In the launcher, press **Archipelago** and enter the server (for example
   `archipelago.gg:12345`), your slot name and the password, if any. Then press
   **Launch**.

Items arrive and checks are sent while you play. Saves are in `saves/` inside
the game folder.

### Solo Randomizer (no Archipelago server)

You can also play a randomized Tomba! on your own, with no Archipelago server,
apworld or YAML. The game makes the seed itself, with the same logic as the
Archipelago world, so every seed can be finished and every location reached.

1. In the launcher's **Mods** page, turn on **Solo Randomizer**. The
   Archipelago mod can be on or off.
2. Press **Solo Randomizer** at the top of the launcher. Choose your options
   (**Open World**, **Start with Baron**, **Start with Funky Parasol**), then
   press **Random** for a random seed, or type a seed number. Press
   **Generate**.
3. Press **Launch** and start a **New Game**. That new game plays the seed.

- Each save remembers its own seed, so you can keep several solo games and
  load any of them later. A save without a seed plays the normal game.
- Finding an item shows its name in the game's own text box, as it does in
  Archipelago.
- Every seed writes a **spoiler log** to the `Spoiler Log` folder in the game
  folder: the starting items, the playthrough step by step, and every
  location's item. **Show spoiler log** in the Solo Randomizer window shows it.
  A new seed replaces the old log.
- With no seed set, each new game plays a new random seed with the options you
  chose.
- If you connect to an Archipelago room, the room takes over and the Solo
  Randomizer stays off.

### Recommended mods

Set these in the launcher's **Mods** page. The
[options page's Mods tab](https://fuzzynessuk.github.io/TombaRecomp/#mods) lists
them too, with what each setting does.

| Mod | Setting | Why |
| --- | --- | --- |
| **Archipelago** | On | Required: the multiworld client. |
| **Solo Randomizer** | On to play a [solo seed](#solo-randomizer-no-archipelago-server) | Plays seeds without a server. An Archipelago connection takes over from it. |
| **Check Tracker** | On | A window listing every event, chest and item by area, coloured by whether you can reach it. **F2** shows or hides it; **F4** opens its settings. |
| **Fast Tomba** | On, with all options on, including **Fast cutscenes** | Cuts the waiting out of event scenes and NPC talks. |
| **Hold X to Skip Text** | On | Text appears at once; hold Cross to turn pages. |
| **Warp Anywhere** | On | Charity Wings and Baron work inside buildings too. Pig boss rooms stay closed. |
| **Hybrid Controller** | On | Switches between D-pad and analog movement automatically. |
| **Low Input Latency** | On | Fresher input. |
| **Enhanced Audio**, **Audio Sync Fix**, **Seamless Loading** | On (the default) | |
| **Widescreen**, **HD Texture Packs**, **Bezel Artwork** | Your choice | Visual only. |
| **Skip FMVs** | Off | Optional. |
| **Test Kit** (All Items, All Warp Spots) | **Off** | Debug cheats: these give you every item and break the randomizer. |
| **Warp Menu**, **TCP Debug Server**, **Input Recording** | Off | Debugging only. Not needed for Archipelago. |

### Recommended YAML

[`tools/archipelago/Tomba!.yaml`](tools/archipelago/Tomba!.yaml) uses these
settings (they are also the apworld's defaults).

**Play with Open World on (`open_world: open`).** It turns Tomba! into a
Metroidvania: the story gates are open from the start, so only the items and
abilities you find decide where you can go. It also stops the common wait at
the start of a seed, when the normal story order leaves you stuck in the first
areas until someone else sends your items.


| Option | Value |
| --- | --- |
| `open_world` | `open` (recommended): story gates are open, only items and abilities gate progress |
| `start_with_baron` | `true` |
| `warp_indoors` | `true` |
| `archipelago_sprites` | `true`: pickups show the item they give |
| `chick_randomized` / `chicks_required` | `true` / `0` |
| `furious_tornado_randomized` | `true` |
| `optional_randomized` / `bonus_chests_randomized` | `true` / `true` |
| `cleared_event_rewards` | `true` |
| `leaf_butterflies_randomized` / `leaf_butterflies_required` | `false` / `1` |
| `leaf_butterfly_spawn_chance` | `half` |
| `bunk_flowers_required` | `1` |
| `god_mode` | `true`: no game over |
| `fast_motocross_retry` | `true` |
| `bell_warp`, `keep_blackjack`, `start_with_parasol`, `status_alteration`, `deathlink`, `entrance_randomization` | `false` |

`entrance_randomization` is experimental and can break the game. Leave it off.

### Credits

The original Tomba! apworld and Archipelago client, for BizHawk, are by T4g1 and
bosshunter: [T4g1/ArchipelagoTomba](https://github.com/T4g1/ArchipelagoTomba).
This edition is based on their [v1.6.1](https://github.com/T4g1/ArchipelagoTomba/releases/tag/v1.6.1).
Its apworld (`tomba_recomp`, the game "Tomba! Recomp") is a modified version by
Fuzzyness, as are the recomp port, the built-in client and the mods. Please
report problems with this edition here, not to T4g1 or bosshunter. The
recompilation itself is [mstan/TombaRecomp](https://github.com/mstan/TombaRecomp);
everything below is the upstream README.


Tomba! (USA, SCUS-94236) and Tombi! (Europe, SCES-01330 Rev 1 and
SCES-01331 Rev 1) statically recompiled to three separate native PC executables with
[PSXRecomp](https://github.com/mstan/psxrecomp).

The European target lives in `eu/` and supports the En/Fr/De/It/Nl Rev 1 disc.
See [US/EU build integration](docs/EU_INTEGRATION.md) for supported disc inputs,
the common build entry point, and scoped validation results.

Download the matching Windows ZIP from
[Releases](https://github.com/mstan/TombaRecomp/releases/latest):

| ZIP label | Disc | Game languages |
| --- | --- | --- |
| **TombaRecomp-USA** | SCUS-94236 | English |
| **TombiRecomp-Europe-SCES01330-Rev1** | SCES-01330 Rev 1 | English, French, German, Italian, Dutch |
| **TombiRecomp-Europe-SCES01331-Rev1** | SCES-01331 Rev 1 | English, Spanish, Portuguese, Swedish, Danish |

All three include optional adaptive **Widescreen**, Geometry Optimization,
Seamless Loading and audited native opening overlays. The current USA prerelease
enables Widescreen with Fit to Window for fresh settings; saved choices are
preserved. Choose a fixed ratio or disable the mod in Mods. EU2 FMV Skip
remains unavailable. See the [SCES-01331 guide](eu2/README.md) for its exact
original-disc inputs and scoped validation.

[![PSXRecomp demo](https://img.youtube.com/vi/CID9oVhgCyY/maxresdefault.jpg)](https://www.youtube.com/watch?v=CID9oVhgCyY)

## What This Is

This repository contains the game-specific configuration, seeds, tools, and
build glue for running Tomba on the PSXRecomp framework. Tomba's MIPS code is
machine-translated ("recompiled") ahead of time into native C, then compiled
into a real Windows/macOS/Linux program that runs the game's own logic on a
faithful simulation of the PS1 hardware (GPU, SPU, GTE, memory cards) plus the
real, recompiled PS1 BIOS. The game-owned Seamless Loading mod replaces selected
asset-loading and initialization routines with native equivalents.

It does **not** contain the Tomba disc image, a retail PS1 BIOS, generated game
code, or any decompiled Tomba C. Release builds include the MIT-licensed
OpenBIOS from PCSX-Redux; game data and an optional retail BIOS come from your
own legally obtained assets.

Important files:

- [Archipelago and local debugging](docs/ARCHIPELAGO.md): enable the optional
  TCP debug server in release builds and connect local tools.
- [Original-disc AOT overlays](docs/AOT_OVERLAYS.md): pre-shard Tomba's 25 known
  overlay images, verify source-byte guards, and run gameplay spot checks.
- [HD texture packs](docs/HD_TEXTURE_PACKS.md): install compatible DuckStation
  PNG/JPEG/WebP packs or capture original textures through the Mods launcher.
- [Widescreen integration](docs/WIDESCREEN.md): renderer, camera, HUD and
  validation contracts for the USA and Europe builds.
- [Optional texture example](examples/hd-texture-pack/README.md): drop-in
  synthetic checkerboards and a Tomba-specific pack-directory README.
- `game.toml`: Tomba runtime / recompiler / video / controller / widescreen config.
- `game_options.toml`: in-game OPTION settings that persist across launches.
- `seeds/`: Ghidra-derived function starts and game-specific seed data.
- `tools/regen.sh` (macOS/Linux) / `tools/regen.ps1` (Windows): regenerates the
  Tomba recompiled C output by invoking the framework recompiler.
- `packaging/release.toml`: title configuration for the shared release command.
- `tools/package_regions.py --channel public`: uses the shared builder for USA,
  EU1, EU2 (original or Rev 1), and Japanese Windows players
  from release builds and their original-disc AOT audit receipts.
- `packaging/linux/`: metadata for the experimental Linux AppImage.
- `psxrecomp/`: the [PSXRecomp](https://github.com/mstan/psxrecomp) framework,
  pulled in as a **git submodule** pinned to a known-good commit.
- [Releases](https://github.com/mstan/TombaRecomp/releases): version changes,
  downloads and release-specific validation limits.
- [GitHub issues](https://github.com/mstan/TombaRecomp/issues): bug reports.

## Status

The game is playable from BIOS boot through gameplay. Latest release:
**v0.23.0-alpha**, with separate USA, SCES-01330 Rev 1, SCES-01331 Rev 1 and Japan (SLPS-01144) Windows builds.

| Area | State |
|---|---|
| PS1 BIOS boot | Works (real recompiled BIOS) |
| Disc-detect / license screen | Works |
| Whoopee Camp + intro FMV | Works (intro skippable; optional auto-skip) |
| Title menu / OPTIONS | Works (settings persist across launches) |
| NEW GAME / LOAD GAME | Works |
| Memory-card save & load | Works (standard `.mcd`, emulator-compatible) |
| Gameplay | Playable; report problems through [GitHub issues](https://github.com/mstan/TombaRecomp/issues) |
| Renderers | Software **and** OpenGL (GPU); OpenGL is the default |
| Adaptive widescreen | Experimental, opt-in (fit to window through 34:9) |
| Controller | Analog / D-Pad modes; optional Hybrid Controller mod |

The USA native cache covers its 25 configured area/support images. Europe
includes 66 audited native modules from the opening/support inventory and
retains fallback for later code. Europe runs at the original PAL speed.
English/German and US gameplay received sampled validation; campaign-wide
Widescreen content and an integrated-EU-build Memory Card roundtrip remain
follow-ups. See the release page for the evidence attached to each version.

## Features

- **Native geometry batches.** The release replaces three costly polygon
  loops while preserving the widescreen renderer's full widescreen scene.
  Developers can build the maintained reference with
  `-DTOMBA_GEOMETRY_IMPL=LLE`; HLE is selected at build time and ships by default.
- **Two renderers.** A CPU software rasterizer and a GPU-authoritative OpenGL
  backend (default). OpenGL moves rasterization and supersampling onto the GPU
  so fill-heavy scenes (e.g. the mushroom forest) hold 59.94 fps. Falls back to
  software automatically if GL init fails.
- **Internal resolution and anti-aliasing.** Fresh settings use 4x. Choose
  1x through 32x under Settings / Display, subject to GPU texture and memory
  limits. Saved choices are retained; present filtering remains optional.
- **Optional texture filtering.** Nearest (native PSX look) or bilinear.
- **FMV skip modes.** Skip every movie, or enable **Preserve title and
  ending FMVs (Any%)** to keep the opening before the title, post-final-pig
  cutscene, and credits. The exception setting is off by default.
- **Adaptive Widescreen.** Enabled by default in the current USA prerelease.
  Fit to Window follows the window's aspect
  ratio through 34:9, with fixed 16:9, 21:9 and 32:9 choices. Terrain, objects and HUD adapt
  to the expanded view. Extreme widths and all-area coverage remain experimental.
- **Controller modes.** Choose Analog (DualShock, variable stick movement) or
  D-Pad (digital movement) in the normal controller settings. The default-off
  **Hybrid Controller** mod switches to digital when the D-pad
  is touched and back to analog when the stick is moved. Adjustable deadzone.
- **Persistent in-game settings.** Your OPTION choices — text speed, sound,
  vibration, screen adjust — are saved and restored on every launch.
- **Graphical launcher.** OpenBIOS works out of the box. Pick your disc and
  memory cards, optionally select your own verified retail BIOS, and configure
  renderer / supersampling / widescreen / controller before launching.
- **CHD discs.** MAME-compatible `.chd` images mount directly, including their
  embedded track table; raw-sector fingerprints remain compatible with mods.
- **Steam disc images.** Steam's `t_data_u.car` is an extension-renamed raw
  PlayStation image and can be selected directly without renaming it to `.bin`.
- **Seamless Loading, enabled by default.** Prepares about 71 MiB of disc assets
  once, then keeps them in memory for menu loads and area transitions at normal
  game and audio speed. Disable it on the Mods page to restore retail loading.
  Stock SCUS-94236 assets are required; asset replacement mods and whole-game
  transition coverage remain outside the validated scope.
- **Self-growing native cache.** Areas you visit are converted to fast native
  code as you play and reused on later launches (see "Help make your game
  faster" below).

## Setup

### Windows Release Package

1. Download the **USA** or **Europe** Windows ZIP matching your disc and extract it.
2. Run `TombaRecomp.exe` (USA) or `TombiRecompEU.exe` (Europe). A **launcher window** opens.
3. OpenBIOS is selected automatically. Optionally select your legally obtained
   `SCPH1001.BIN` in the BIOS row.
4. Set the game **disc**: select your own matching regional disc image.
   Europe requires Tombi! (Europe) (En,Fr,De,It,Nl) (Rev 1), SCES-01330,
   BIN SHA-1 `2505d958b4439d04844cadd3f968fc7432a48e00`.
   The launcher verifies the ISO9660 header, region, and serial.
5. Optionally adjust renderer, supersampling, screen look, and controller
   settings. Widescreen, FMV skipping, the Hybrid
   Controller, and the Warp Debug Menu are on the **Mods** page. Then press
   **Launch**; your choices are remembered. **Seamless Loading** is already on
   and prepares its data cache on first launch. The executable is prebuilt;
   players do not need a compiler, Python, or a Generate step. Keep the disc
   available for movies and other original data.

Accepted disc formats: `.cue` + `.bin` (preferred — pick the `.cue`), direct
`.bin`, `.img`, `.iso`, Steam `.car`, and `.chd`. If the header or game ID does
not match `SCUS-94236`, the launcher warns and tries to run the image anyway.

Selected paths persist next to the executable (`disc.cfg` and `settings.toml`).
Clear the BIOS row to return from an optional retail selection to OpenBIOS.

### Experimental Linux AppImage

Download `TombaRecomp-v*-linux-x86_64.AppImage`, make it executable, and run it:

```sh
chmod +x TombaRecomp-v*-linux-x86_64.AppImage
./TombaRecomp-v*-linux-x86_64.AppImage
```

The AppImage payload is read-only. Settings, memory cards, installed mods,
keybinds, caches, and launcher state persist under
`${XDG_DATA_HOME:-$HOME/.local/share}/TombaRecomp`, so they survive relaunches,
AppImage upgrades, and moving the AppImage itself. Set
`TOMBA_RECOMP_DATA_DIR=/some/path` before launch to use another writable root.

The Linux build is experimental and currently targets x86-64 with OpenGL. It
does not include the game or a Sony BIOS; OpenBIOS is bundled.

### Building From Source

Builds on **Windows (MSVC/MinGW)**, **macOS (Apple Silicon & Intel)**, and **Linux**.

Requirements:

- A C/C++ toolchain (MSVC/MinGW, Apple Clang, or Clang/GCC) and CMake 3.20+.
- Tomba! (USA, SCUS-94236) disc image (`.cue` + `.bin`, `.bin`, `.img`, `.iso`,
  Steam `.car`, or `.chd`). Not included.
- Optional Sony SCPH1001 BIOS ROM (`SCPH1001.BIN`). Not included.
- SDL2: bundled on Windows (MSYS2 `mingw-w64-x86_64` toolchain); `brew install sdl2 pkg-config ninja` on macOS; `libsdl2-dev` + `ninja` on Linux.
- The `psxrecomp` framework, which comes in as a **git submodule** at
  `psxrecomp/` (clone with `--recurse-submodules`, below). The framework bundles
  OpenBIOS and uses it by default, so **no external BIOS is required**.
  Supplying and recompiling a Sony BIOS is optional and covered in the
  framework's `docs/BUILDING.md`.

Clone with the framework submodule:

```sh
git clone --recurse-submodules https://github.com/mstan/TombaRecomp.git
# or, in an existing clone:
git submodule update --init --recursive
```

Example local layout:

```sh
TombaRecomp/psxrecomp/            # framework submodule (pinned commit)
TombaRecomp/psxrecomp/bios/SCPH1001.BIN # optional retail dump
TombaRecomp/tomba/tomba.cue
TombaRecomp/tomba/tomba.bin
```

> **Sharing one framework checkout across games (optional dev setup).** If you
> hack on several game repos plus the framework at once, replace each game's
> `psxrecomp/` submodule directory with a junction/symlink to a single shared
> framework checkout so you don't keep N copies — see the framework's
> [`docs/BUILDING.md`](https://github.com/mstan/psxrecomp/blob/master/docs/BUILDING.md#linking-the-framework).

Then follow these steps **in order**. Steps 1–3 produce the recompiled C that
the build in step 4 compiles — **skipping them makes the build fail** with a
missing-file error like `cc1: fatal error: generated/SCUS_942.36_full.c: No such
file or directory`. (If you do skip one, the build now stops early with a message
telling you exactly this.)

**Step 1 — Build the framework recompiler tool (one time).** This is a separate
CMake tree from the game and produces the `psxrecomp-game` binary used in step 3:

```sh
cmake -S psxrecomp/recompiler -B psxrecomp/recompiler/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build psxrecomp/recompiler/build
```

**Step 2 — Extract your game's PS-X EXE from your disc.** The recompiler reads
the EXE path from `game.toml`, so the output path here must match what
`game.toml` expects (the defaults below already match the shipped `game.toml`):

```sh
python3 tools/extract_psx_exe.py tomba/tomba.bin SCUS_942.36 tomba/SCUS_942.36
```

**Step 3 — Generate the recompiled C** (`generated/SCUS_942.36_{full,dispatch}.c`).
Re-run this whenever you change the disc/EXE or any gen-time settings (it also
emits the settings-persistence hook and widescreen sites):

```sh
# macOS / Linux:
sh tools/regen.sh
# Windows (PowerShell):
pwsh tools/regen.ps1
# ...or, on any platform, invoke the recompiler directly:
psxrecomp/recompiler/build/psxrecomp-game --config game.toml
```

**Step 4 — Configure and build the game runtime:**

```sh
# macOS / Linux (Ninja)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --target psx-runtime

# Windows (MSYS2/MinGW)
cmake -S . -B build -G "Unix Makefiles" && cmake --build build -j16 --target psx-runtime
```

**Step 5 — Run.** The built executable is `build/Tomba__Recompiled` (Windows:
`build\Tomba__Recompiled.exe`). The build stages OpenBIOS and its MIT notice
beside the executable automatically.

On **macOS/Linux** there is no graphical file picker, so pass the disc on the
command line unless it resolves from `game.toml`. `--bios` is optional:

```sh
./build/Tomba__Recompiled --game game.toml \
  --disc "tomba/tomba.cue"
```

On **Windows**, the launcher asks for the disc on first run and uses OpenBIOS by
default. Its optional BIOS row can select a verified retail dump:

```powershell
.\build\Tomba__Recompiled.exe --game game.toml
```

Build, stage and verify the redistributable Windows player with the shared
release command (including original-disc AOT audit and selective runtime PGO):

```powershell
psxrecomp/tools/package_title_release.ps1 --channel public --platform windows --jobs 1
```

Use `--platform linux` for the experimental Linux AppImage or `--platform all`
for both. Linux compilation and packaging have their own qualification gates;
a Windows pass does not establish Linux runtime coverage. The command writes
artifacts and SHA-256 files to `dist/` and does not publish them. See the pinned
[shared release guide](psxrecomp/docs/RELEASING_A_TITLE.md). Player packages contain
precompiled code; no player-side code generation step is required.

## Configuration

Most options are exposed in the launcher and persist to `settings.toml`. The
underlying defaults live in `game.toml`:

- `[video]` — `renderer` (`opengl` / `software`), `supersampling` (1–4),
  `antialiasing`, `texture_filtering` (`nearest` / `bilinear`), `aspect_ratio`
  (`4:3` / `16:9`), `auto_skip_fmv`.
- `[controller]` — `default_mode` (`analog` / `digital`), `allow_hybrid`,
  `deadzone`.
- `[runtime]` — authentic loading defaults, `fast_boot`, and `overlay_cache`.
  Seamless Loading is enabled by default through Mods. The older loading-speed
  mods are hidden while Seamless Loading covers loads.
- `[widescreen]*` — widescreen projection / culling / backdrop hooks (gen-time;
  changing these requires a regen and overlay-cache rebuild).

## Controls

| PSX button | Keyboard |
|---|---|
| D-Pad Up / Down / Left / Right | Arrow keys |
| Cross | X |
| Square | Z |
| Circle | S |
| Triangle | A |
| L1 / R1 | Q / W |
| L2 / R2 | E / R |
| Start | Enter |
| Select | Right Shift |
| Turbo | Tab (hold) |
| Fullscreen | F11 / Alt+Enter / Cmd+F |

A game controller (Xbox, PlayStation, or any SDL-recognized pad) is supported on
all platforms via SDL when connected. The left analog stick gives variable run
speed and the D-pad works at the same time — no mode toggle.

| PSX button | Xbox controller |
|---|---|
| D-Pad Up / Down / Left / Right | D-pad or left stick |
| Cross | A |
| Circle | B |
| Square | X |
| Triangle | Y |
| L1 / R1 | LB / RB |
| L2 / R2 | LT / RT |
| Start | Menu |
| Select | View / Back |

Release builds include `input.ini` next to `TombaRecomp.exe`. Edit it to change
controller device index, deadzone, or button mapping; the analog deadzone is
also adjustable in the launcher (Settings → Controller).

## Memory Cards

Runtime memory-card files are local artifacts and must not be committed. The
runtime uses raw PS1 memory-card images compatible with DuckStation,
PCSX-Redux, Mednafen, ePSXe, and similar emulators. Cards are stored in the
`saves` directory and managed in the launcher's Player/memory-card cards.

## Help make your game faster — just by playing

**Why isn't the game already at full speed everywhere?** Most of Tomba's
code is converted ("recompiled") into a fast native program ahead of time.
But PlayStation games don't keep all of their code in memory at once — they
stream extra chunks of code off the disc as you reach new areas (these
chunks are called *overlays*). We can't convert a chunk we've never seen,
and the only way to see it is for someone to actually visit that area.
Until then, that area's code runs in a slower compatibility mode.

**Releases ship a head start.** The `cache` folder next to the executable
contains pre-converted native code for every area players have contributed
so far. Those areas run at full speed from the first moment you arrive, and
that work is now **reused across launches** — spots that hitched the first
time run smoothly afterward.

**It grows on its own, just by playing.** While you play, TombaRecomp
quietly notices which areas are still running in the slow mode and records
them into a file next to the executable called `overlay_captures.json`.
Your own cache is built from it automatically, so areas you visit get
faster for you without doing anything.

**Please do not post `overlay_captures.json` publicly.** The file contains
verbatim snapshots of the game's code read from your disc, which is
copyrighted material — keep it on your own machine, alongside your disc
image. A metadata-only contribution format (addresses and checksums, no
game code) is planned so discoveries can be shared safely in the future.

## Development Rules

- Use the real recompiled BIOS and real hardware simulation in PSXRecomp.
- No HLE BIOS shims, no stubs, no fake events, no hand-edited generated files.
- Framework changes go in `mstan/psxrecomp`, not here.
- Game binaries, generated code, memory cards, Ghidra databases, and build
  outputs stay local.
- See `CLAUDE.md` for project-specific rules.

## Contributors and thanks

Special thanks to [michaelm-afk](https://github.com/michaelm-afk) for authoring
the European Tombi! RC4 implementation and developer handoff. His work supplied
the EU language profiles, Seamless Loading, native geometry support and shared
runtime fixes that made the European build possible.

## License

For this project's code covered by the [PolyForm Noncommercial License](LICENSE),
[PERMISSIONS.md](PERMISSIONS.md) grants standing permission for voluntary
donations, sponsorships, and advertising revenue, including support for broader
development initiatives. Payment must not buy access to the software, games
built with it, or their updates, features, or game content, including early access.

Matthew Stanley has authority from the relevant copyright holders to grant
these permissions for the project's PolyForm-covered code. Third-party
components and code explicitly licensed under other terms retain those terms.

PolyForm Noncommercial 1.0.0. See `LICENSE`.

Tomba! is copyright Whoopee Camp / Sony Computer Entertainment. This
repository contains none of Tomba's original binaries or assets. Release
packages include PCSX-Redux OpenBIOS under the MIT notice in
`bios/OpenBIOS.LICENSE`; they contain no retail BIOS, game assets, or disc data.
The release executable and bundled `cache` folder contain statically recompiled
(machine-translated) builds of the game's code.

---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>
