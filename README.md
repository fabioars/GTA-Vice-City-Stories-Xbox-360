![GTA: Vice City Stories - Xbox 360](759189554-fd67bf09-5a38-4213-8360-6b89220ee1fc.png)

# GTA: Vice City Stories for Xbox 360

*[Leia em português](README.pt-BR.md)*

A native Xbox 360 port of the PSP game, running on the console with no emulator. The game's own program is translated to C, compiled for the 360, and joined to a new layer that takes the PSP's place and adds everything else: menus, split screen, multiplayer, online, lighting and more.

**Port by BOXXY**

> The source archive and documentation are in this repository. The packaged build is available under Releases. 60 fps and online play between consoles still need verification for this build.

[Download the game](https://github.com/iamboxxybby/GTA-Vice-City-Stories-Xbox-360/releases/latest) | [Download source code](GTA-VCS-360-source.zip)

## Installation

Requires an Xbox 360 with RGH or JTAG. Extract the release archive, copy the entire `GTA Vice City Stories-XBOX 360` folder to the console's hard drive, and launch `default.xex`. On first launch, select a language.

![Driving through Ocean Beach](docs/city.jpg)

## Features

**Graphics**
- 720p, aiming at 60 fps in single player
- HD textures, wet streets with reflections, rain on the screen
- New vehicle lights and real shadows
- Longer view distance and adjustable field of view

**Two-player campaign**
- The whole story in split screen; the second player can join and leave at any time

**Split-screen multiplayer**
- 11 modes: Free Roam, Deathmatch, Gun Game, Capture the Flag, Race, Van Grab, Tank Keeper, Marked Man, Cops and Robber, Chaos and Survival
- 160 characters and 109 vehicles

**Online and System Link**
- Up to 6 consoles, with the 10 original PSP modes
- Online play connects consoles directly with a room code: no server, no PC, no account
- A room code holds the host's internet address, so share it only with people you know

**Everything else**
- Modern controls with presets and full remapping, first-person view, reworked aiming
- GPS route along the streets, on the radar and on the map
- Cheat menu, autosave, profiles tied to the console's account
- 10 languages: English, Portuguese, Spanish, French, German, Italian, Japanese, Russian, Filipino and Polish

| Co-op campaign | Race |
|---|---|
| ![Co-op](docs/coop.jpg) | ![Race](docs/split.jpg) |
| **New lights** | **Cheat menu** |
| ![Lights](docs/rain.jpg) | ![Cheats](docs/cheats.jpg) |

## Requirements

- To play: an Xbox 360 with RGH or JTAG
- To build: Linux, or WSL on Windows, and your own copy of the game (ULUS10160)

## Building

1. Install `git`, `cmake` 3.25 or newer, `python3`, `g++`, and what building GCC needs.

2. Get the SDK at the version used here and apply the port's changes to it:
   ```bash
   git clone https://github.com/xenosworks/xsdk.git ~/xsdk
   cd ~/xsdk
   git checkout 9e6de98f6b5d737bce0fecd2864edae94bdd2637
   git apply /path/to/this/repo/sdk/xsdk-changes.patch
   ```

3. Build the compiler, once. It takes a long time:
   ```bash
   cp /path/to/this/repo/sdk/build_local.sh ~/xsdk/tools/toolchain/
   bash ~/xsdk/tools/toolchain/build_local.sh
   ```
   Then build the SDK as its own README says.

4. Put `boot.elf` in the root of this repository. It is the decrypted `EBOOT.BIN` of your own copy of the game.

5. Build:
   ```bash
   bash build.sh
   ```
   The result is `build360/default.xex`.

If the SDK or the compiler are somewhere else: `XSDK=/path XSDK_GCC=/path bash build.sh`

The build gives only the program. To run, it also needs the `game` folder with the game's data, which is not part of this repository.

## How it works

`recomp.py` reads the PSP program and writes it out as C, one function for each of the game's. `hooks.py` lists the functions the port replaces with its own. The code in `rt` answers what the game asks of the PSP: files, memory, threads, sound, saves and network. `x360/gx.cpp` turns the PSP's drawing commands into the 360's.

Split screen runs a second copy of the game's code side by side with the first; `twin.py` makes it.

| Folder | What it holds |
|---|---|
| `recomp.py`, `emit.py`, `hooks.py` | The translator from the PSP's program to C |
| `rt` | The port: menus, saves, sound, route, multiplayer, co-op, network, languages |
| `x360` | The Xbox 360 side: graphics, shaders, input, start-up |
| `ui`, `hdtool`, `tools` | Scripts that prepare fonts, art, maps and textures |
| `sdk` | Changes to the SDK and the script that builds the compiler |

Some scripts in `ui`, `hdtool` and `tools` have fixed paths at the top. They are not needed to build.

## Third-party code

- `rt/at3`: ATRAC3 and ATRAC3+ decoders from FFmpeg, LGPL 2.1 or later
- `rt/film/pl_mpeg.h`: PL_MPEG by Dominic Szablewski, MIT
- [xsdk](https://github.com/xenosworks/xsdk): MIT, not included here

## Legal

This is a free fan project, not affiliated with or endorsed by Rockstar Games, Take-Two Interactive, Sony or Microsoft. Grand Theft Auto and Vice City Stories are trademarks of Take-Two Interactive. All rights to the game belong to their owners.
