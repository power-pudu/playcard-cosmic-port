# Playcard Cosmic: a native port for Windows, Linux and macOS

<a href="https://recomplauncher.com/game/cosmic-pocket-playcard"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

Play **Cosmic** (Cube / Playcard, 2000), the Windows 95 space shoot-'em-up from
*Pocket Playcard Game #11*, on today's computers. This port was rebuilt from the
original game so it runs natively on **Windows, Linux and macOS**, with a
settings menu, gamepad support, fullscreen and window scaling, and smooth
movement at any frame rate.

**[⬇ Download the latest release](https://github.com/power-pudu/playcard-cosmic-port/releases/latest)**

> [!IMPORTANT]
> **The game files are not included.** This project contains none of the 2000
> release's code, graphics, sounds or video. You need your own copy of the
> original disc, which is preserved on the Internet Archive:
> **[Pocket Playcard Game: The Complete Collection](https://archive.org/details/pocket_playcard_games)**
> (file `ISO Files/Pocket Playcard Game #11 - Cosmic.iso`).

> [!NOTE]
> **Made with AI tools.** The reverse engineering (static analysis, Ghidra
> decompilation review), the C++ source code and this documentation were
> produced with the help of AI tools (Anthropic's Claude) and then tested
> against the original game. Expect the occasional inaccuracy; issues and
> corrections are welcome.

---

## Quick start

You need two things: the **port** and the **game's disc image**.

1. **Get the disc image.** Download `Pocket Playcard Game #11 - Cosmic.iso`
   (about 25 MB) from the *ISO Files* folder of
   [the Internet Archive collection](https://archive.org/details/pocket_playcard_games).
   Keep it as it is: there's nothing to unpack.
2. **Get the port.** Open the
   [latest release](https://github.com/power-pudu/playcard-cosmic-port/releases/latest)
   and download the file for your computer:

   | Your computer | Download |
   |---|---|
   | Windows (64-bit) | `cosmic-<version>-windows-x64.zip` |
   | Linux (x86-64) | `cosmic-<version>-linux-x64.tar.gz` |
   | macOS (Apple Silicon or Intel) | `cosmic-<version>-macos-universal.zip` |

3. **Play**, using one of the options below.

### Easiest: RecompLauncher

Install Cosmic from **[RecompLauncher](https://recomplauncher.com/game/cosmic-pocket-playcard)**,
pick the `.iso` when it asks for your copy of the game, and press Play. The
launcher checks the disc image, keeps the game up to date, shows the settings
on the game's page, and backs up your high score.

### Windows

Unzip the download anywhere, then drag the `.iso` onto `cosmic.exe`, or start
it from a terminal:

```bat
cosmic.exe --game "C:\Games\Pocket Playcard Game #11 - Cosmic.iso"
```

### Linux

Unpack the download and start the game with the disc image:

```bash
tar -xzf cosmic-*-linux-x64.tar.gz
```

```bash
./cosmic-*-linux-x64/cosmic --game "Pocket Playcard Game #11 - Cosmic.iso"
```

### macOS

Unzip the download. The app isn't signed, so the first time macOS blocks it:
open **System Settings > Privacy & Security** and press **Open Anyway** (on
older macOS, right-click `cosmic.app` and choose **Open**). Then start it with
the disc image:

```bash
./cosmic.app/Contents/MacOS/cosmic --game "Pocket Playcard Game #11 - Cosmic.iso"
```

### Without typing the path every time

Make a folder called `data` next to the program and put the disc's
`cosmic.exe` and `intro.avi` in it (open the `.iso` with a double-click on
Windows and macOS, or `7z x` on Linux, to copy them out). The game then finds
them by itself. It looks in, in order:

1. `--game <disc image or folder>` on the command line (or the older
   `--data <folder>`), or `[data] dir = ...` in `cosmic.ini`
2. the `COSMIC_DATA` environment variable
3. `./data`, then the current folder
4. `data` next to the program, then the program's own folder
5. `data` in the user folder (see [Where your files are](#where-your-files-are))

File names are matched in any case, so `COSMIC.EXE` straight from the CD works
on Linux and macOS too.

---

## Playing

| | Keyboard (default) | Gamepad |
|---|---|---|
| Move | Arrow keys / WASD | D-pad / left stick |
| Fire (one volley per press) | Ctrl / Space | A (South) / RB / RT |
| Confirm | Enter | A / Start |
| Pause & settings | Esc, F1 or Tab | B (East) / Back |
| Fullscreen | F11 or Alt+Enter | |
| Screenshot | F12 | |

Every control can be changed under **Settings > Controls**.

**How to play.** Pick a planet on the star chart and press Enter. Shoot aliens
until the station opens. Destroy its two turrets, then its core, and pick up
the prize. The first four planets of each sector hold wormhole keys; the others
upgrade your weapon (twin cannon, then an orbiting mine, then a rear gun, then
side guns). Four keys reveal the wormhole. Three sectors later you reach
Earth's final defender.

### Settings

The original game had no options at all. Press **Esc** (or F1) for:

* **Display**: windowed, borderless fullscreen or exclusive fullscreen (with a
  resolution picker); window size presets plus free resizing; *Fit* (4:3 with
  black bars), *Integer* (pixel-perfect) or *Stretch* scaling; sharp or smooth
  filtering; internal resolution 1x to 4x for HD texture packs; VSync.
* **Performance**: uncapped frame rate or a 30 to 360 fps cap (used when VSync
  is off), precise frame pacing, physics step size, FPS counter.
* **Audio**: Master, Music and Effects volume; mute while in the background.
* **Controls**: rebind every action for keyboard and gamepad (Enter to rebind,
  Delete to clear), stick dead zone, optional auto-fire (off by default, like
  the original), reset to defaults.
* **Gameplay**: *Fix original bugs* (on by default; see
  [ARCHITECTURE.md](docs/ARCHITECTURE.md)) and *Skip intro*.

Settings are saved to `cosmic.ini` when the menu closes.

### Where your files are

| Platform | User folder |
|---|---|
| Windows | `%APPDATA%\CosmicPort\Cosmic\` |
| Linux | `~/.local/share/CosmicPort/Cosmic/` |
| macOS | `~/Library/Application Support/CosmicPort/Cosmic/` |

It holds `cosmic.ini` (settings), `hiscore.txt`, `cosmic.log`, `screenshots/`
and, if you make one, `mods/`. When RecompLauncher starts the game, all of
these go in the game's own `recompdata` folder instead, so the launcher can
back them up and move them with the game. On Windows, a high score from the
original game is imported the first time you play.

### Mods and HD texture packs

Make a `mods` folder in the user folder (or next to the program):

```
mods/bitmaps/<id>.png   (or .bmp)   replaces picture <id>
mods/sounds/<id>.wav                replaces sound <id> (8/16-bit PCM)
```

Replacement pictures can be any size: they're drawn at the original sprite's
size, so a 2x or 4x pack lines up by itself. Set **Display > Internal
resolution** to 1280x960 or higher to see the extra detail. PNGs with
transparency are used as they are; pictures without it get the original's
transparent colour (the top-left pixel's). [RESOURCES.md](docs/RESOURCES.md)
says what each id is, and `cosmic-extract` (below) exports them all to start
from.

### Command line

```
cosmic [--game <disc image or folder>] [--config <cosmic.ini>] [--windowed | --fullscreen] [--skip-intro]
       [--warp boss|ending|level2] [--autoplay <script>]
```

`--warp` jumps straight to a late part of the game, and `--autoplay` replays a
timed input script and can save screenshots, for testing and demos. The script
format is described in `src/core/Engine.cpp` (`LoadAutoplay`).

---

## For developers

* [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md): static analysis of the
  binary, recovered data structures and rules, original bugs, porting strategy,
  and a function-by-function map from the original addresses to the port.
* [`docs/RESOURCES.md`](docs/RESOURCES.md): what every embedded picture and
  sound is used for.

### Extracting the assets

The port decodes everything on demand straight from `cosmic.exe`. To look at or
edit the assets, use the bundled extractor (included in every release):

```bash
cosmic-extract path/to/cosmic.exe extracted --intro path/to/intro.avi --keyed --raw
```

| Output | Contents |
|---|---|
| `extracted/bitmaps/<id>.png` | all 423 pictures as RGBA PNG (`--keyed`: transparent colour turned into alpha) |
| `extracted/bitmaps/<id>.bmp` | the original DIB, byte for byte (`--raw`) |
| `extracted/sounds/<id>.wav` | the 21 original WAVE resources, byte for byte |
| `extracted/intro/NNN.png` | decoded intro frames |
| `extracted/manifest.txt` | id, type, dimensions / audio format |

### Building

The game data is only needed to play; building doesn't need it.

Requirements: **CMake 3.24 or later**, a **C++20** compiler (MSVC 2022, GCC 11+,
Clang 14+, Apple Clang 14+) and Git. SDL3 (`release-3.4.16`) is downloaded and
built automatically, and linked statically by default. To use an installed SDL3
instead, pass `-DCOSMIC_VENDOR_SDL=OFF` (or use the `system-sdl` preset).

Presets live in [`CMakePresets.json`](CMakePresets.json):

| Preset | Builds on, for |
|---|---|
| `windows-msvc` | Windows, newest installed Visual Studio (2022 or later), x64 |
| `windows-mingw` | Windows, MinGW-w64 / LLVM-MinGW |
| `linux` | Linux native |
| `macos` | macOS universal (arm64 + x86_64), 11.0+ |
| `cross-windows-x64` | Linux/macOS, for Windows x64 (MinGW-w64 toolchain file) |
| `cross-linux-arm64` | Linux x64, for Linux arm64 (`aarch64-linux-gnu` toolchain file) |
| `system-sdl` | native, against an installed SDL3 |

Binaries are written to `build/<preset>/`.

#### Windows

Visual Studio 2022 or later with the *Desktop development with C++* workload
(CMake picks the newest installed version):

```bash
cmake --preset windows-msvc
```

```bash
cmake --build --preset windows-msvc
```

The result is `build\windows-msvc\Release\cosmic.exe`. MinGW-w64 or
[LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw) also work; with
`make`/`clang` on `PATH`, use the `windows-mingw` preset. MinGW builds link the
C++ runtime statically, so the `.exe` needs no extra DLLs.

#### Linux

Install a compiler and SDL3's build dependencies. On Debian/Ubuntu:

```bash
sudo apt install build-essential cmake git libasound2-dev libpulse-dev libpipewire-0.3-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev libwayland-dev libxkbcommon-dev wayland-protocols libegl1-mesa-dev libgl1-mesa-dev libdbus-1-dev libudev-dev
```

```bash
cmake --preset linux && cmake --build --preset linux -j
```

On Fedora, install the matching `-devel` packages
(`alsa-lib-devel pulseaudio-libs-devel pipewire-devel libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXi-devel libXScrnSaver-devel libXtst-devel wayland-devel libxkbcommon-devel mesa-libEGL-devel mesa-libGL-devel dbus-devel systemd-devel`).

#### macOS

Install the Xcode command-line tools (`xcode-select --install`) and CMake
(`brew install cmake`):

```bash
cmake --preset macos && cmake --build --preset macos -j
```

This produces a universal `cosmic.app`.

#### Cross-compiling

Linux or macOS, for Windows (MinGW-w64 from your package manager, or
LLVM-MinGW on `PATH`):

```bash
cmake --preset cross-windows-x64 && cmake --build --preset cross-windows-x64 -j
```

Linux x64, for Linux arm64 (install `g++-aarch64-linux-gnu` and an arm64
sysroot containing SDL3's dependencies):

```bash
cmake --preset cross-linux-arm64 -DCOSMIC_SYSROOT=/path/to/arm64-sysroot && cmake --build --preset cross-linux-arm64 -j
```

#### Build options

| Option | Default | Meaning |
|---|---|---|
| `COSMIC_VENDOR_SDL` | `ON` | fetch and build SDL3; `OFF` uses `find_package(SDL3)` |
| `COSMIC_STATIC_SDL` | `ON` | link the fetched SDL3 statically |
| `COSMIC_BUILD_TOOLS` | `ON` | build `cosmic-extract` |

CI ([`build.yml`](.github/workflows/build.yml)) builds Windows, Linux and macOS
on every push. Pushing a `v*` tag runs [`release.yml`](.github/workflows/release.yml),
which builds all three, packs them with `recomplauncher.json`, `README.md` and
`LICENSE`, and attaches them to the GitHub release.

### Code layout

```
CMakeLists.txt, CMakePresets.json, cmake/toolchains/   build system
recomplauncher.json   RecompLauncher setup, settings and saves (shipped in every release)
src/core/     Engine core: main loop, timing and frame pacing, config, paths, logging
src/assets/   PE resource, ISO 9660, DIB/WAV/AVI/Cinepak readers, AssetManager with mod overrides
src/render/   Rendering: 640x480 logical canvas, scaling, display modes
src/audio/    Audio mixer: 70 DirectSound-style slots, Music/SFX/Master buses
src/input/    Input: actions, keyboard, gamepads, repeat, rebinding
src/ui/       Pause / settings overlay
src/game/     Game state machine and gameplay (Game, Map, Combat, Boss, World, HiScore)
tools/        cosmic-extract
docs/         reverse-engineering notes and resource map
```

Start with `core/Engine.cpp` for the frame loop, then `game/Game.h` for the
state machine and the list of original functions each method replaces.
Gameplay code keeps the original's entity indices, timers and constants, and
each function names the address it was reconstructed from, so behaviour can be
checked against the binary.

### Timing model

The original measured time with `timeGetTime()` (1 ms resolution) and ran one
logic step per rendered frame with no limiter. On today's hardware that means
frame times of 0 to 1 ms and juddering motion. The port:

* measures frame time in nanoseconds and advances a game clock that stops
  while the game is paused, minimised or unfocused;
* splits each frame into sub-steps of at most *Physics sub-step* ms, so
  movement, collisions and missile steering behave the same at 30 fps or
  500 fps;
* replaces every blocking `Sleep()` with a timed state, so the window stays
  responsive;
* renders as fast as allowed: VSync, a frame cap with precise pacing, or
  uncapped.

---

## License and disclaimer

The source code in this repository is licensed under the
**GNU General Public License v3.0**: see [`LICENSE`](LICENSE).

This is an unofficial, non-commercial fan project. It is not affiliated with or
endorsed by Cube, Playcard or any rights holder of the original game. It
contains **no code or data from the original game**: it reads the original
files you supply at run time. *Cosmic* and all of its original assets are ©
their respective authors (Cube / Playcard, 2000).

This project was created with the assistance of AI tools.
