# AGENTS.md: Harry Potter and the Goblet of Fire (Xbox) for Mac

*Harry Potter and the Goblet of Fire* (Xbox, USA, 2005, EA UK / Electronic Arts, XDK 5849, title id `0x45410077`)
as a native Apple Silicon macOS app by static recompilation: xboxrecomp's lifter turns the game's `default.xbe` into C,
a runtime stands in for the Xbox (kernel, NV2A, APU, USB pad), a Metal renderer and a Mac host run it. The player
supplies their own disc image; the DMG holds no game code. Read [README.md](README.md), then
[docs/PORTING.md](docs/PORTING.md) (cause, fix, evidence), [docs/settings-audit.md](docs/settings-audit.md)
(every settings row and its proof) and the porting kit (https://github.com/sanyokkua/porting-kit): `docs/platforms/xbox.md`,
`docs/migration.md`.

The engine of the game is RenderWare Studio with EA UK's libraries, Havok and VP6 movies; the other Harry Potter games on the Xbox have
other engines. Only the platform stack is shared: a fix in `engine/`, `overlay/`, `installer/`, `mac/`, `tools/` or `tests/` goes to
every port that has it and is proven in each. This repository takes shared changes from
[hp1-xbox-port](https://github.com/sanyokkua/hp1-xbox-port); do not edit them here alone.

## Status (2026-12-23, 0.2.0)

| Area | State |
|---|---|
| Boot, movies, menus, saves | work; owner play tests of 0.2.0 builds: the campsite, a class, the forest; the last one (installed app) found no fault |
| Game speed | step lock on by default (`games/hpgof/clock.c`): 20 world steps a second, 59.94 pictures; the owner's recording of 11,235 ticks replays with the same game state |
| Settings rows, Picture 4:3 / 16:9 / Screen | replay-proven (`docs/settings-audit.md`); Resolution Scale starts at the display's best step, at most 4x (`game.cmake`); Effects hidden |
| Tweaks | Skip Logo Movies, Skip Cutscenes (both off by default) |
| Two players | join, walk and cast by script only |
| Installer, DMG | kit SwiftUI installer; upgrade from 0.1.0 (Rebuild) moves saves and changed settings |
| Not tested | the later levels (broom, maze, graveyard), two real controllers (two players and Magicus Extremos by script only) |

## Layout

- `engine/`: shared code. `xboxrecomp/` runtime and lifter; `src/apple/` Mac host; `src/common/` boot, pad, step lock;
  `src/xdk/` XDK library hooks. It names no game (`tests/shared_neutral.sh`).
- `games/hpgof/`: `game.cmake`, `game.json`, `lift.env`, `seed_functions.json`, `stubcheck.json`, `hooks.c` (hand-written
  replacements the lifter reads), `clock.c` (step lock), `view.c` (Picture), `tweaks.c`, `pause.c`, `options.cpp`,
  `icall_caller_pop.json` (verified call sites), `*_logic.h` and their tests.
- `overlay/`, `installer/`, `mac/`, `tools/`, `tests/`, `docs/`.

## Build and test

- Python: `.venv` with `capstone<6`. Lift and build: `GAME_XBE=<xbe> tools/build_release.sh hpgof` (lifts into
  `build/gen/hpgof`, and again when the seeds, `lift.env`, hook declarations, lifter or XBE changed:
  `engine/tools/lift_stamp.py`; one lift or build of a gen folder at a time, `engine/tools/lift_lock.sh`);
  `tools/relift.sh hpgof` lifts again by hand (e.g. after adding or removing a hook in `hooks.c`). Deps: `tools/build_deps.sh`.
  Run one lift per toolkit at a time: the lock is per gen folder, but every game's lift writes its disasm and ABI
  intermediates into the toolkit's `tools/*/output/` (two games lifted at once would mix them). `tools/make_dmg.sh`
  refuses to run with `XBOXRECOMP_DIR` set (a kit packs the vendored toolkit).
- Tests: `ctest --test-dir build/release/hpgof`; `installer/test.sh`; Python tests from the repo root:
  `python3 -IB -m unittest discover -s tests -p 'test_*.py'`, then the game's own:
  `python3 -IB -m unittest discover -s games/hpgof/tests -p 'test_*.py'`; lifter tests: `engine/xboxrecomp/tools/{disasm,recomp}/test_*.py`.
- Smoke: `RECOMP_NO_DIALOG=1 GAME_DIR=<extracted game> tools/smoke.sh hpgof 75`. Look at the frame dumps: a run can pass
  and still draw the wrong picture.
- Lift audits after every lift: `tools/stubcheck.py hpgof` (0 real code), `tools/switchaudit.py hpgof`, `tools/seedcheck.py`,
  `tools/ptrscan.py hpgof` and `tools/immscan.py` (review aids: compare their lists with the last lift's). Seed only functions in gaps,
  never inside a body (PORTING 3).
- Proof runs: `HPGOF_SEED`, `HPGOF_STEP_LOG`, `HPGOF_PAD_RECORD/REPLAY`, `HPGOF_PAD_STEPS` with `HPGOF_PAD_MS=1` (a script on the lock's
  time; while it runs it is the whole pad, sticks too), `HPGOF_PAD2_STEPS`, `HPGOF_SHOT_STEPS` + `HPGOF_SHOT_DIR`
  (`RECOMP_SHOT_PRESENTED=1`); leave the logos out (`HPGOF_SKIP_LOGOS=1`), their clock follows the sound (PORTING 10).
  `tools/record_play.sh hpgof <dir>` records a session, `--replay` compares it live and prints the first differing tick. A replay is
  progress only while identical to its recording. `RECOMP_SMOKE_SECONDS` takes 1 to 600.

## Working rules

- Throwaway `HOME` for every run of a built game or the installer; `RECOMP_NO_DIALOG=1` for scripted runs. No game code
  or data in any commit (`tools/publish_check.sh`). Never run Windows executables.
- Determinism check before merging changes that can touch the game's logic, clock, input or graphics commands: the
  seeded replay must stay identical (step logs) and frames at the same steps must match or every difference be explained.
- No physics or gameplay changes in the default. A setting may only make the game better; what cannot be proven is off
  by default and marked experimental.
- Credits: what came from other projects is listed in README (Thanks) and NOTICE; keep every licence and credit.
- Git: small commits on a feature branch; push, tag, release or a repo change only with the owner's OK, each time.

## Licence

GPL-3.0-or-later as a whole while it holds inherited GPL parts; files written for this project are MIT (SPDX line). See
NOTICE and THIRD_PARTY_NOTICES.md.
