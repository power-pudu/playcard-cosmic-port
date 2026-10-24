# Cosmic — reverse-engineering notes and port architecture

This document records what was learned from the original binary and how the
port is organised. Addresses refer to the original `COSMIC.EXE`
(image base `0x400000`); `FUN_xxxxxxxx` names are Ghidra's.

## 1. Static analysis of `COSMIC.EXE`

| Property | Value |
|---|---|
| Format | PE32, i386, Windows GUI subsystem, 4 sections |
| Link date | 2000‑07‑18 08:42:19 UTC |
| Toolchain | Microsoft Visual C++ 6 (static CRT, `__ftol`, SEH frames) |
| Entry point | `0x41385E` (CRT `WinMainCRTStartup`) → `WinMain` = `FUN_0040FA4D` |
| Project name | `solar` (from `C:\Program Files\Microsoft Visual Studio\MyProjects\solar\sound.cpp`) |
| Window class / title | `"cosmic by cube"` / `"Cosmic"` |
| Size | 24 453 120 bytes, of which 24.2 MB is `.rsrc` |

### Sections

| Name | VA | Raw size | Contents |
|---|---|---|---|
| `.text` | `0x1000` | `0x1D000` | game code `0x401000–0x4126C9`, CRT after `0x412724` |
| `.rdata` | `0x1E000` | `0x2000` | imports, float constants (`0x41E1E0–0x41E360`) |
| `.data` | `0x20000` | `0x2000` (+BSS to `0x4429D8`) | strings, globals, entity table |
| `.rsrc` | `0x43000` | `0x1730000` | **all game assets** |

There is no overlay. Apart from `INTRO.AVI` on the CD, every sprite and sound
is a Win32 resource inside the executable.

### Imports

| DLL | Functions | Replaced by |
|---|---|---|
| `DDRAW.dll` | `DirectDrawCreate` (COM: SetCooperativeLevel, SetDisplayMode 640×480×16/24/32, flip chain, BltFast with source colour key) | `render::Renderer` (SDL_Renderer, canvas texture) |
| `DSOUND.dll` | ordinal 1 = `DirectSoundCreate` (one secondary buffer per slot, `DuplicateSoundBuffer` for polyphony) | `audio::Mixer` (SDL audio stream, software mix) |
| `WINMM.dll` | `timeGetTime` | `SDL_GetTicksNS` + game clock |
| `AVIFIL32.dll`, `MSVFW32.dll` | `AVIStreamOpenFromFileA`, `AVIStreamGetFrame`, `DrawDibDraw` … | `assets::ParseAvi` + `assets::CinepakDecoder` |
| `USER32.dll` | window, message pump, `GetAsyncKeyState`, cursor | SDL events, `input::Input` |
| `GDI32.dll` | `LoadImageA` + `BitBlt` into surfaces, `GetPixel`/`SetPixel` for colour keys | `assets::DecodeDib` |
| `ADVAPI32.dll` | `RegQueryValueExA`/`RegSetValueExA` on `HKLM\SOFTWARE\Cube\Cosmic\HiScore` | `game::HiScore` (file in user dir, one-time registry import on Windows) |
| `KERNEL32.dll` | CRT, `FindResourceA`/`LockResource`, `CreateMutexA` (single instance) | `assets::PeResources` |

### Resources

* **423 `RT_BITMAP`** (ids 103–585): packed DIBs, 8‑bit palettised (some
  4‑bit, one 24‑bit). Transparent pixels use the colour of the top-left pixel
  (`DDSetColorKey(surface, CLR_INVALID)` in `FUN_0040D218`), mostly
  `RGB(255,0,235)`, a few cyan/green.
* **21 `"WAVE"`** (ids 104–573): PCM 16‑bit, 22.05 kHz mono and 44.1 kHz stereo.
  556 is the 102 s combat music loop.
* 1 icon, 1 group icon.
* `INTRO.AVI` (external): Cinepak, 400×300, 12 fps, 28 chunks (4 empty = repeat).

The complete id → meaning table is in [`RESOURCES.md`](RESOURCES.md).

## 2. Recovered program structure

```
WinMain (FUN_0040FA4D)
 ├─ single-instance mutex, hide cursor, srand(time)
 ├─ DirectDraw 640x480 (16, then 24, then 32 bpp), DirectSound
 ├─ FUN_0040D591  intro: INTRO.AVI + sound 107
 ├─ FUN_0040D5ED  title (FUN_0040D347) → load everything → level 0
 └─ loop: pump messages (paused while inactive) → FUN_0040D5B9
          state 1 → FUN_00411151  sector map
          state 2 → FUN_0040624C  planet combat
          state 3 → FUN_0040BF6E  final battle
```

### Data layout

* **Surface record** (32 bytes): surface ptr, width, height, width, height,
  resource id, scale (float 1.0), flags.
* **Animation** (`FUN_004010C2`): frame array, current, start time, last
  index, fps (default 10), *wrapped* flag. Frame = `fps·(now−start)/1000 mod n`
  (`FUN_0040119B`). Everything animates by wall-clock time.
* **Entity table** at `0x428130`: 420 records × `0xF4` bytes. Fields used:
  `+0` anim, `+4/+8` x/y (float, top-left), `+0x14` orbit angle, `+0x1C/+0x20`
  last x/y, `+0x2C` visible, `+0x30` active, `+0x34/+0x38` velocity,
  `+0x3C/+0x40` max velocity, `+0x5C` state bits, `+0x60` motion bits,
  `+0x64` hp, `+0x68` timer, `+0x78` counter, `+0x80` hit rectangle.
  Index ranges are listed at the top of `src/game/World.h`.
* **Colour keys**: most sprites use their top-left pixel, but the turrets,
  open station, key pickup and map cursor pass RGB(255,0,235) explicitly, and
  the boss beams have no key. The original preferred a 16-bit mode, so keys
  match after RGB565 quantisation.
* **Sector map** at `0x425640`: 10×10 cells × `0x54` bytes.

### Game rules (summary)

* **3 levels**, each a 10×10 star chart with `8 + 2·level` planets and a hidden
  wormhole. The first four planets hold *wormhole keys*, the others *weapon
  upgrades*. Four keys reveal the wormhole; entering it gives +500 and the
  next level; after level 3 comes the final battle.
* **Planet**: a station ("the eye") flies in and docks on the left edge after
  6 s and spawns aliens: drifters (which accelerate toward the player on
  both axes) every `835 − 120·level − 20·planets` ms,
  homing hunters (3 hp) every `5600 − 400·level − 50·planets` ms. After
  `50 + 50·level` kills it opens, deploys two turrets (11 hits each) that fire
  lasers every 2.73 s, and launches homing missiles every 3.95 s. Once both
  turrets are gone the core (40 hp) can be hit. Destroying it (+100) drops the
  planet's prize; picking it up returns to the map.
* A random **electric arc** in front of the station kills the player after
  1.6 s of continuous contact.
* **Player**: 4-way movement with 0.001 px/ms² acceleration and 0.3 px/ms top
  speed, instant stop. Fire needs a fresh press of Ctrl each time
  (`GetAsyncKeyState(VK_CONTROL) & 0x8001`), at most one volley per 120 ms. Weapon levels 0–3: twin cannon →
  + orbiting mine → + rear shot → + side shots. Losing a life costs one weapon
  level. 5 lives, extra ship every 1000 points. 5 points per alien.
* **Final battle**: hull with two oscillating gun pods (16 hp), two beam
  emitters (25 hp, vulnerable once the lower pod is destroyed) driving energy
  beams on a random 1–3 s on / 4–6 s off cycle, and a core (50 hp, +1005)
  that is vulnerable once all four parts are destroyed. Homing missiles every 5 s.

### Bugs found in the original

These are reproduced exactly when `fix_original_bugs = false`:

1. Picking up a wormhole key replaced the real coordinate digit with
   `rand()%9+1`, so the coordinates shown on the map were wrong (`FUN_004064B5`).
2. Destroying a beam emitter always switched off the *lower* beam; killing the
   upper emitter while its beam was on left that beam on permanently (`FUN_0040AD72`).
3. One bullet volley could kill the same alien several times, counting each
   as a kill and +5 points (`FUN_00407A69`).
4. The "station destroyed" sound (slot 10) could never play: its condition
   was checked after the flag it tests had been cleared.
5. The weapon level was not reset when starting a new game.

### Frame-rate dependency

Movement was already delta-time based (`x += v·dt`), but `dt` came from
`timeGetTime()` with 1 ms resolution and the loop had no limiter. On modern
hardware a frame takes < 1 ms, so `dt` is mostly 0 with an occasional 1. That
makes motion stutter and makes the 300 ms missile-steering blend, which is
computed per frame, behave inconsistently. Blocking `Sleep()` calls
(1 s when entering a planet, 4 s at the wormhole, 2 s on exit) froze the
window.

The port measures time in nanoseconds and splits each frame into sub-steps of
at most `max_sim_step_ms` (default 8 ms). The game clock only advances while
the game is running, so the pause menu stops every timer. `Sleep()` calls
became non-blocking delay states.

### Decompiler pitfalls

Ghidra sometimes drops arguments of `cdecl` calls that take x87 floats (for
example `FUN_0040C620(player.x - x)` appeared as `FUN_0040C620()`). Every such
site in the gameplay code was re-checked against the raw disassembly.

## 3. Port architecture

```
src/
├─ main.cpp
├─ core/        Engine Core
│  ├─ Engine      main loop, sub-stepped simulation, frame pacing, focus/minimise, hotkeys, autoplay
│  ├─ Config      Settings struct + INI load/save, default bindings
│  ├─ Paths       locate COSMIC.EXE / INTRO.AVI / mods, per-user dir
│  └─ Log
├─ assets/      Asset pipeline (no SDL dependency except AssetManager)
│  ├─ PeResources portable PE resource-tree reader
│  ├─ Dib         DIB → RGBA, corner colour key
│  ├─ Wav         RIFF/WAVE → PCM16
│  ├─ Avi, Cinepak  intro demuxer + clean-room Cinepak decoder
│  ├─ PngWriter   tiny PNG encoder for the extractor
│  └─ AssetManager  lazy texture/sound cache with mods/ overrides
├─ render/      Rendering Subsystem — 640×480 logical canvas (optionally 2–4× supersampled),
│               fit/integer/stretch scaling, windowed/borderless/exclusive, vsync
├─ audio/       Audio Mixer — 70 DirectSound-style slots on Music/SFX buses + master
├─ input/       Input Manager — actions, keyboard + SDL gamepad, stick, repeat, rebinding capture
├─ ui/          UI/Settings Overlay — pause + settings pages
└─ game/        Game State Machine and gameplay
   ├─ Game      states (Intro, Title, Map, Combat, Boss, Ending, Playcard, Delay), sounds, anims, HUD
   ├─ Map       FUN_00410822 … FUN_00410BFF
   ├─ Combat    FUN_004060B5, FUN_0040624C, FUN_004064B5 and helpers
   ├─ Boss      FUN_0040AB3E, FUN_0040BF6E, FUN_0040AD72 and helpers
   ├─ World     entity table, animation player, collision, integration
   └─ HiScore
tools/cosmic_extract.cpp   standalone extractor (assets library only)
```

Module dependencies only point downwards. `game` uses `render`, `audio`,
`input` and `assets` through the `Context` struct; nothing below `game`
knows about the game. The asset library does not depend on SDL, so the
extractor builds without it.

### Porting strategy

1. **Data first.** Read assets straight from the untouched original executable
   (`PeResources`), so no repacking step is needed and checksums don't matter.
2. **Behaviour-faithful reconstruction.** The gameplay code mirrors the
   decompiled control flow function by function, keeping the original entity
   indices, timers and constants. Comments point to the source address.
3. **Replace platform layers, not logic.** DirectDraw blits became textured
   quads at the same coordinates (truncated like `__ftol`); DirectSound slots
   became mixer slots with the same play/restart/stop semantics; key polling
   became actions.
4. **Fix timing at the engine level.** High-resolution `dt`, bounded
   sub-steps, a game clock that can pause, and no blocking sleeps.
5. **Additive modernisation.** Settings, rebinding, gamepad, scaling,
   overrides and bug fixes are all optional and default to the original look
   and feel.

### Function map

| Original | Port |
|---|---|
| `FUN_0040FA4D` WinMain | `Engine::Init/Run` |
| `FUN_0040F7C9` WndProc | `Engine::Frame` event handling |
| `FUN_00401733` AVI player | `Game::StartIntro/UpdateIntro` |
| `FUN_0040D347` title | `Game::UpdateTitle` |
| `FUN_004108D7` new game | `Game::NewGame` |
| `FUN_00410822/00410496/00410647` level gen | `Game::GenerateLevel/PlacePlanet/PlaceWormhole` |
| `FUN_00411151/00410A2F/0041095D` map logic | `Game::UpdateMap/EnterCell` |
| `FUN_00410BFF` map draw | `Game::RenderMap` |
| `FUN_004060B5` enter planet | `Game::EnterPlanet` |
| `FUN_00401EF2`, `FUN_004020CF` | `Game::ResetPlayer`, `Game::ResetStation` |
| `FUN_0040624C` combat frame | `Game::UpdateCombat` + `HandleDeathAndExit` |
| `FUN_004064B5` combat rules | `Game::CombatWorld` |
| `FUN_00408730` / `FUN_0040C168` controls | `Game::PlayerControl` |
| `FUN_00408AF1`, `FUN_004025E3` | `Game::Fire`, `Game::SpawnShot` |
| `FUN_004037D5/004038D9` mines | `Game::SpawnMines/RemoveMines` |
| `FUN_00403956`, `FUN_00403AB1` | `Game::SpawnDrifter`, `Game::SpawnHunter` |
| `FUN_00407A69` alien AI | `Game::UpdateAliens` |
| `FUN_0040814C` mines vs aliens | `Game::UpdateMines` |
| `FUN_004022DA`, `FUN_00402416`, `FUN_00402065` | station lasers, missiles, turrets |
| `FUN_00408386/0040854C` missiles | `Game::UpdateStationMissiles/SteerMissile` |
| `FUN_0040748F` integrate + clamp | `Game::Integrate` + `World::Integrate` |
| `FUN_00405F08` draw entities | `World::Draw` |
| `FUN_0040152F`, `FUN_00401DF7` | `World::Collide`, `World::OnScreen` |
| `FUN_0040AB3E/0040BF6E/0040AD72` boss | `Game::EnterBoss/UpdateBoss/BossWorld` |
| `FUN_0040BB47/0040BD0D/0040ACD6` | boss missiles, steering, pod fire |
| `FUN_00409ADF` ending | `Game::StartEnding/RenderEnding` |
| `FUN_00401BAC`, `FUN_004019C2`, `FUN_0041036B` | HUD, score panel, digits |
| `FUN_0040C44E/0040C517` registry | `HiScore` |
| `FUN_004121C8/00412475/0041237F/00412547/00411D17` | `Mixer::Load/Play/PlayIfIdle/Stop/SetSlotGain` |
| `FUN_0040C780` + `FUN_0040D218` | `AssetManager::Bitmap` (+ colour key) |
