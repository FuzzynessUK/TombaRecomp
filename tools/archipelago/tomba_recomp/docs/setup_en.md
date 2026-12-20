# Tomba! Recomp Setup Guide

Tomba! Recomp is the Archipelago edition of the Tomba! recompilation: a native PC version of Tomba! (USA) with
the Archipelago client built in. You do not need BizHawk, RetroArch or a separate client program.

This world is based on T4g1 and bosshunter's [Tomba! Archipelago](https://github.com/T4g1/ArchipelagoTomba) v1.6.1,
the BizHawk version, which is the game "Tomba!". This edition is the game "Tomba! Recomp", so both can be installed
side by side.

## Required Software

- [Archipelago](https://github.com/ArchipelagoMW/Archipelago/releases) 0.6.7 or newer.
- From the [Tomba! Recomp releases](https://github.com/FuzzynessUK/TombaRecomp/releases/latest):
  - `TombaRecomp-USA-Archipelago-Windows.zip`: the game, with the client and the recommended mods.
  - `tomba_recomp.apworld`: this world.
- Your own official copy of Tomba! (USA), SCUS-94236, ripped as a .BIN + .CUE pair. Other regions, ISO or CHD
  images and patched discs are not supported. The Archipelago community cannot supply you with this.
- Windows 10 or 11, 64-bit.

## Installation Procedures

1. Extract the ZIP to its own folder and keep every file together.
2. Run `TombaRecomp.exe` and select your `Tomba! (USA).cue` when asked (the `.bin` must be next to it).
3. Install the apworld: double-click `tomba_recomp.apworld`, or copy it into Archipelago's `custom_worlds` folder.

## Create a Config (.yaml) File

### What is a config file and why do I need one?

See the guide on setting up a basic YAML at the Archipelago setup
guide: [Basic Multiworld Setup Guide](/tutorial/Archipelago/setup/en)

### Where do I get a config file?

- Use the [options page](https://fuzzynessuk.github.io/TombaRecomp/), which explains every option, or
- use `Tomba.yaml` from the release and change `name:` to your slot name, or
- use the Archipelago Launcher's `Options Creator` and pick Tomba! Recomp.

A YAML for this edition says `game: Tomba! Recomp`. Put it in Archipelago's `Players` folder.

## Generate and Host a Game

1. With your config file(s) in the `Players` folder, start the Archipelago Launcher and select `Generate`.
2. Upload the result from the `output` folder to [Archipelago: Host Game](https://archipelago.gg/uploads), or click
   `Host` in the Launcher to host it locally.

## Joining a MultiWorld Game

1. In the game's launcher, press **Archipelago**.
2. Enter the server address (for example `archipelago.gg:12345`), your slot name and the password, if any.
3. Press **Launch**. Items arrive and checks are sent while you play.

## Problems and Feedback

Report problems with this edition on the [Tomba! Recomp issue tracker](https://github.com/FuzzynessUK/TombaRecomp/issues),
not to the authors of the original BizHawk world.
