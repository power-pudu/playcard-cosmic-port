# Project memory

Read this before changing anything. It holds the decisions and rules that must
stay true in every release. Update it when one of them changes.

## What this is

A C++20 / SDL3 reimplementation of **Cosmic** (Cube / Playcard, 2000, *Pocket
Playcard Game #11*), reverse-engineered from the original 32-bit `COSMIC.EXE`
with Ghidra and rebuilt to run natively on Windows, Linux and macOS.

- Repo: `power-pudu/playcard-cosmic-port` (public, GPL-3.0). Local: `D:\Projects\Cosmic`.
- Game data: the player's own disc image, `Pocket Playcard Game #11 - Cosmic.iso`
  from <https://archive.org/details/pocket_playcard_games> (*ISO Files*).
  Plain ISO 9660, 2048-byte sectors; root holds `AUTORUN.INF`, `COSMIC.EXE`
  (24,453,120 bytes, every sprite and sound as Win32 resources) and `INTRO.AVI`
  (Cinepak 400x300, 12 fps).
- RecompLauncher page (planned): <https://recomplauncher.com/game/cosmic-pocket-playcard>.
- Deep details: `docs/ARCHITECTURE.md` (binary analysis, rules, original bugs,
  function map) and `docs/RESOURCES.md` (every bitmap and sound id).

## Hard rules

1. **Never commit or ship game files**: no ISO, `COSMIC.EXE`, `INTRO.AVI`,
   extracted bitmaps/sounds, or screenshots of them. `.gitignore` covers
   `*.exe`, `*.avi`, `data/`, `mods/`, `extracted/`, `build/`.
2. **Git identity is `power-pudu <348400656+power-pudu@users.noreply.github.com>`**
   (set in this repo's local git config). Keep the
   `Co-Authored-By: Claude ...` trailer on commits.
3. **The README keeps**: the disclaimer that no game files are included (with the
   archive.org link), the note that it was made with AI tools, and the
   RecompLauncher badge linking to `https://recomplauncher.com/game/cosmic-pocket-playcard`.
   No em dashes in the README.
4. **Gameplay stays faithful to the original.** Logic mirrors the decompiled
   functions (each one names its `FUN_xxxxxxxx` address), with the original
   entity indices, timers and constants. Fixes to original bugs go behind the
   `fix_original_bugs` setting (on by default), never unconditionally.
   Decompiler output can drop float arguments: check the raw disassembly before
   trusting a call with no arguments.
5. **Without the new arguments, the game behaves as before.** New command-line
   options and the `RECOMPLAUNCHER_*` environment variables only add behaviour.
6. **Don't tag a release for docs-only or CI-only changes** (every release is a
   download for every player).

## Releases

- Tag `vMAJOR.MINOR.PATCH` and push the tag. `.github/workflows/release.yml`
  builds Windows (MSVC), Linux and macOS, packs each into
  `cosmic-<version>-windows-x64.zip`, `-linux-x64.tar.gz`, `-macos-universal.zip`
  with `recomplauncher.json`, `README.md` and `LICENSE` at the top, and uploads
  them to the GitHub release (`gh release create --generate-notes`).
- `.github/workflows/build.yml` runs the same three builds on every push.
  Wait for it to pass before tagging.
- Keep `project(... VERSION x.y.z)` in `CMakeLists.txt` and
  `SDL_SetAppMetadata` in `src/core/Engine.cpp` in step with the tag.
- After a release, download the assets (`gh release download <tag>`) and check
  `recomplauncher.json` is in every archive.
- Releases so far: `v1.0.0` (first), `v1.0.1` (RecompLauncher support).

## RecompLauncher rules

The standard lives in <https://github.com/elripalda/RecompLauncher/tree/main/docs>
(`ADD-SUPPORT.md`, `DEVELOPERS.md`, `recomplauncher.schema.json`). Read it again
before changing the integration; it changes.

- `recomplauncher.json` at the repo root is the source; the release workflow
  copies it into every archive. A copy only in the repo does nothing for players.
- Validate it against the schema after every change (Python `jsonschema`), with
  0 errors.
- Keep it in step with the code: every `start.args` flag must exist, every
  settings key must match `cosmic.ini` (`[section]` / `key`, written as
  `section/key`), every path must be under `{install}` or `{data}`.
- Under the launcher, **everything the game writes goes in `RECOMPLAUNCHER_DATA`**
  (`{data}`): `cosmic.ini`, `cosmic.log`, `hiscore.txt`, `screenshots/`, and mods
  come only from `{data}/mods` (`Paths::UserDir`, `Paths::Discover`). Never write
  next to the program or to `%APPDATA%` when it's set.
- No self-updater, ever (none exists; keep it that way).
- Easy Setup passes the ISO as `--game={input:game}` (one argument). The input
  accepts `.iso` only, checked with `iso9660: COSMIC.EXE`.
- `config.ensure` sets `meta/version = 2`: `Config::Load` forces auto-fire off in
  version-1 files, so a file the launcher creates must say version 2.
- `saves` order is `["{data}/hiscore.txt", "{data}/cosmic.ini"]`. Backups match by
  position: if a place moves, change it in place, same order, never drop or merge.
- `dumps` only with values verified on Redump or No-Intro (none found yet).

## How the game finds its data

`--game <iso or folder>` (also `--game=<path>`, the old `--data <folder>`, or an
`.iso` dropped onto the program), else `[data] dir` in `cosmic.ini`,
`COSMIC_DATA`, `./data`, the current folder, `data` beside the program, the
program's folder, `<user dir>/data`. Only a real 32-bit x86 `COSMIC.EXE` counts
(the Windows port is also named `cosmic.exe`). `--game` from the command line is
never saved to `cosmic.ini`.

## Behaviour already settled (don't regress)

- Fire is **one volley per press** (original `GetAsyncKeyState & 0x8001`), at most
  every 120 ms. Auto-fire is an option, off by default.
- Drifter aliens accelerate **toward the player on both axes**
  (`sign(player - alien)`), not along their own velocity.
- Colour keys follow `ApplyOriginalColorKey` in `src/assets/Dib.cpp`: no key for
  backdrops (193-200, 114, 583), the ending (447-547) and boss beams (425-429);
  explicit RGB(255,0,235) for 177, 384-392, 401-404; top-left pixel otherwise;
  matched after RGB565 quantisation like the 16-bit original.
- Timing: nanosecond clock, sub-steps of at most `max_sim_step_ms`, a game clock
  that pauses with the menu or when unfocused, no blocking `Sleep()`.
- Esc during play opens the pause menu (the original jumped to the title).

## Testing

- Build locally on Windows with portable CMake 4.4.4 + LLVM-MinGW
  (`-G "MinGW Makefiles" -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++`),
  build folder outside the repo with a short path (Windows' 260-character limit).
- Drive the game with `--autoplay <script>` (`<seconds> press|hold|release <action>`,
  `<seconds> shot <file.png>`, `<seconds> quit`; use forward slashes in paths) and
  `--warp boss|ending|level2` to reach late states. Look at the screenshots.
- Test the launcher path by running with `RECOMPLAUNCHER=1`,
  `RECOMPLAUNCHER_DATA=<install>/recompdata` and `--game=<iso>`, then confirm
  nothing was written outside `<install>`. Also run once with no arguments.
- Say plainly what wasn't tested. Linux and macOS builds are only compiled in
  CI, never run.

## Open items

- Linux AppImage beside the tarball, built in an older container (ubuntu:22.04)
  for an older glibc.
- `dumps` for the ISO once verifiable values exist on Redump / No-Intro.
- BIN/CUE and CHD disc images; a folder input in Easy Setup.
- Start fullscreen when `RECOMPLAUNCHER_MODE=bigpicture`.
- Recomp Achievements (<https://github.com/elripalda/RecompAchievements>).
- Unknown: whether RecompLauncher picks `macos-universal` by name.
