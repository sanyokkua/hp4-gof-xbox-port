# Development

Build, run, test and release. How the parts fit together: [Architecture](architecture.md). Rules: [AGENTS.md](../AGENTS.md).

## What you need

- A Mac with Apple Silicon, macOS 15 or newer, Apple's Command Line Tools and [Homebrew](https://brew.sh).
- Your own disc image of a supported version ([game notes](games/hpgof.md#supported-discs)).

## Build and run

From the root of the repository. Disc files go to the ignored folder `game/<id>/`.

```sh
brew install cmake ninja
python3 -m venv .venv && .venv/bin/pip install 'capstone<6' pytest
tools/build_deps.sh                                          # SDL into build/deps
/usr/bin/python3 -IB mac/copy_disc.py --game hpgof <disc image> game/hpgof
GAME_XBE=game/hpgof/default.xbe tools/build_release.sh hpgof   # translate and build
HOME=<throwaway folder> tools/play.sh hpgof                   # play this build
```

After a change to the seeds or the translator:

```sh
tools/relift.sh hpgof                                         # full translation again (after a first build), stub check, rebuild
RECOMP_GEN_DIR="$PWD/build/gen/hpgof" .venv/bin/python tools/stubcheck.py hpgof
.venv/bin/python tools/switchaudit.py hpgof
```

## Tests

```sh
ctest --test-dir build/release/hpgof
RECOMP_NO_DIALOG=1 tools/smoke.sh hpgof 75                    # start the game; look at the pictures it saves
tools/record_play.sh hpgof <folder>                           # record a session
tools/record_play.sh --replay hpgof <folder>                  # IDENTICAL, or where it differs or stopped
installer/test.sh
.venv/bin/python -IB -m unittest discover -s tests -p 'test_*.py'      # needs capstone
.venv/bin/python -IB -m unittest discover -s games/hpgof/tests -p 'test_*.py'
(cd engine/xboxrecomp && ../../.venv/bin/python -m pytest tools/recomp tools/disasm)
```

A replay compares the state of the game, not the pictures. Compare builds or settings one change at a time. How the proof tools work:
the comment at the top of `engine/src/common/steplock.c`, and `games/hpgof/clock.c` for this game. Set `HPGOF_SKIP_LOGOS=1` in
proof runs: the logo movies follow the sound's clock.

## Diagnostics

| Variable | What it does |
|---|---|
| `HPGOF_NO_UI=1` | the installer without a window |
| `HPGOF_IMPORT_ISO`, `HPGOF_INSTALL_DIR`, `HPGOF_DATA_DIR` | its disc image, app folder, data folder |
| `HPGOF_ACTION` | `install`, `rebuild` or `remove` |
| `HPGOF_DELETE_SAVES=1` | `remove` also deletes saves and settings |
| `HPGOF_STOP_AFTER=<step>` | stop after an install step (only without a window) |
| `HPGOF_OVERLAY_SCRIPT="<seconds>:<action>,..."` | drive the settings menu |
| `HPGOF_OVERLAY_SHOT=<prefix>` | start of the file names for its `shot` actions |
| `RECOMP_NO_DIALOG=1` | a fatal message goes to the error output, not to a window |
| `RECOMP_GAME_DIR` | the folder with the game's files (a test run) |
| `RECOMP_WINDOW=<w>x<h>`, `RECOMP_FULLSCREEN=0` | window size in points; start in a window |
| `RECOMP_SMOKE_SECONDS=<n>` | quit by itself after n seconds (1 to 600) |
| `RECOMP_SHOT_EVERY=<seconds>`, `RECOMP_SHOT_DIR=<folder>` | save the picture again and again; with `RECOMP_SHOT_PRESENTED=1` as the player sees it |
| `RECOMP_GL_DUMP=<prefix>,<every n>` | save every n-th frame; movies are counted on their own |
| `RECOMP_FPS_LOG=1`, `RECOMP_FRAME_CSV=<file>` | frame times |
| `RECOMP_HITCH_PROF=<file>` | samples what each thread did in slow frames; read it with `tools/hitch_report.py` |
| `RECOMP_PAD_SCRIPT`, `RECOMP_PAD_PRESS` | scripted controller input |
| `HPGOF_SEED=<hex>` | fixed random state at the start of a level, for proofs only; loading keeps the Mac's pace |
| `HPGOF_STEP_LOG=<file>` | one line per world step |
| `HPGOF_PAD_STEPS`, `HPGOF_PAD_RECORD`, `HPGOF_PAD_REPLAY`, `HPGOF_PAD_FROM` | scripted, recorded and replayed controller |
| `HPGOF_PAD_MS=1` | the times in `HPGOF_PAD_STEPS` are milliseconds |
| `HPGOF_PAD2_STEPS` | scripted input for a second controller that is connected or made with `RECOMP_PAD2_SCRIPT` |
| `HPGOF_SHOT_STEPS=<steps>`, `HPGOF_SHOT_DIR=<folder>` | pictures at these steps; with `RECOMP_SHOT_PRESENTED=1` as the player sees them |
| `HPGOF_STALL=<step>:<ms>` | a forced pause at a step |
| `HPGOF_CLOCK_PROBE`, `HPGOF_LOAD_STATS` | log the clock and the loading (`games/hpgof/clock.c`) |
| `HPGOF_VIEW_PROBE` | log the first flat picture that is drawn (`games/hpgof/view.c`) |

With a throwaway `HOME` the installer refuses `/Applications`: set `HPGOF_INSTALL_DIR` too.

## Make the installer

```sh
tools/make_dmg.sh <disc image>   # into build/dmg/; checks that no game code is inside
```

It needs a finished release build of the current, committed state.

## Release

1. Change the version in `VERSION`, `installer/installer.json` and `README.md`, and write `CHANGELOG.md`.
2. `python3 tools/kit_check.py .` and `tools/publish_check.sh`.
3. In the porting kit: `/usr/bin/python3 -IB tools/docs_check.py --release <this repo>`.
4. Make the installer, install from it with a throwaway `HOME` and `HPGOF_INSTALL_DIR`, play.
5. Push, tag and release only after explicit approval.

The full list: the porting kit's [release-and-installer.md](https://github.com/sanyokkua/porting-kit/blob/main/docs/release-and-installer.md).
