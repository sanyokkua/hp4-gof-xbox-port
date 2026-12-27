# AGENTS.md: Harry Potter and the Goblet of Fire (Xbox) for Mac

Instructions for AI agents and developers. Players: see [README.md](README.md).

## This port

| | |
|---|---|
| Game ids | `hpgof` (the folder in `games/`) |
| Platform, engine | Xbox (title id `0x45410077`, XDK 5849), RenderWare Studio with EA UK's libraries and Havok physics (not the engine of the other Harry Potter games) |
| Version, state | see `VERSION` and the top of `CHANGELOG.md` |
| Default branch | `main` |
| Variables | `HPGOF_*` for the game and the installer, `RECOMP_*` for the engine |
| Sibling ports | all Xbox ports share the kit's code; no other one uses this game engine |
| GitHub description | Harry Potter and the Goblet of Fire (Xbox) as a native Apple Silicon Mac app. Unofficial, no game files. |
| GitHub topics | `macos` `apple-silicon` `static-recompilation` `recompilation` `game-port` `xbox` `harry-potter` `harry-potter-and-the-goblet-of-fire` `metal` |

## Read before you work

1. [docs/README.md](docs/README.md): all documents. Always read the notes of the game (`docs/games/hpgof.md`): disc, traps,
   addresses.
2. [docs/troubleshooting.md](docs/troubleshooting.md): what is known to be broken.
3. [docs/development.md](docs/development.md): build, test, diagnostics. [docs/architecture.md](docs/architecture.md): how it works.
4. For the cause and evidence of a fix: `docs/PORTING-hpgof.md`. For a setting: `docs/settings-audit-hpgof.md`.
5. The porting kit (https://github.com/sanyokkua/porting-kit): `docs/shared-code.md`, `docs/documentation-standard.md`,
   `docs/platforms/xbox.md`, `docs/engines/renderware-studio-hp4.md`, `docs/games/hp4-goblet-of-fire-xbox.md`; when something fails,
   `docs/top-issues.md` and `docs/pitfalls.md`.

## Rules

- No game code or data in any commit or release (discs, executables, game files, translated C).
- No physics or gameplay change in the default. A setting may only make the game better; what cannot be proven is off by
  default and marked experimental. Choices rise from left to right, the original first.
- A change that can touch logic, clock, input or graphics commands: a seeded replay must stay identical before and after
  (step logs), and pictures at the same steps must match or each difference be explained.
- Throwaway `HOME` for every run of a built game or the installer (`RECOMP_NO_DIALOG=1` when scripted). Never touch real
  saves. Never run Windows executables. Stop only your own processes, by id, never by name pattern.
- Own code only: no code from other ports; ideas and facts may be used. Draw with Metal directly.
- Small commits on a feature branch. No push, tag, release or repository change without explicit approval, each time. No
  attribution lines in commits.
- Licence: MIT, except xemu's sound chip files (LGPL-2.1-or-later); keep every licence and credit (LICENSE, NOTICE,
  THIRD_PARTY_NOTICES.md).

## Shared code

- The files listed in `kit.lock` are the porting kit's and are **never edited here**.
- A shared fix goes into the kit first, with its test, then to all ports in batches (the kit's `tools/kit_sync.py pull`).
  `tools/publish_check.sh` and `tools/make_dmg.sh` run `tools/kit_check.py`, which fails while a shared file differs.
- This repo owns: `games/hpgof/`, `installer/installer.json`, `docs/`, README, CHANGELOG, VERSION, licences and notices.

## Commands

From the repo root; disc files go to an ignored folder. More: [docs/development.md](docs/development.md).

```sh
GAME_XBE=game/hpgof/default.xbe tools/build_release.sh hpgof   # lift (when stale) and build
tools/relift.sh hpgof                                         # after a first build: full lift again, stub check, rebuild
ctest --test-dir build/release/hpgof
RECOMP_NO_DIALOG=1 tools/smoke.sh hpgof 75                    # boot check with frame dumps
HOME=<scratch> tools/play.sh hpgof                            # play this build
tools/record_play.sh --replay hpgof <folder>                  # IDENTICAL, or where it differs or stopped
installer/test.sh
.venv/bin/python -IB -m unittest discover -s tests -p 'test_*.py'      # needs capstone
.venv/bin/python -IB -m unittest discover -s games/hpgof/tests -p 'test_*.py'
tools/make_dmg.sh <disc image>                               # installer DMG, checked for game code
python3 tools/kit_check.py .
tools/publish_check.sh                                       # before every push
```

## Traps

- Look at the smoke test's frame dumps: a run can pass and still draw the wrong picture.
- A replay counts as progress only while it is identical to its recording.
- One lift at a time, also across games: the toolkit's intermediate output folders are shared.
- After a lift: `RECOMP_GEN_DIR="$PWD/build/gen/hpgof" .venv/bin/python tools/stubcheck.py hpgof` (no stub may be real code) and
  `.venv/bin/python tools/switchaudit.py hpgof`.
- Not the engine of the other Harry Potter games: take no addresses or hooks from them.
- Seed only functions that sit in gaps, never inside a function; check a new seed with `GAME_XBE=game/hpgof/default.xbe .venv/bin/python tools/seedcheck.py <address>`.
- Traps of the game itself: [game notes](docs/games/hpgof.md#traps).

## Done means

Go through this list before you say that a piece of work is done:

- [ ] **Proven:** the problem was reproduced before the fix and is gone after it, at the reported place, in several runs. The evidence
      is in `docs/PORTING-hpgof.md`.
- [ ] **Checked:** tests, `tools/kit_check.py` and `tools/publish_check.sh` pass.
- [ ] **This repo's docs are right:** changelog, player guide, troubleshooting, game notes, settings audit, `.recomp.json`; the
      README only when a player notices the change. Which file for what: the kit's `docs/documentation-standard.md`, section 10.
- [ ] **The porting kit has what you learned:** each finding and fix another port can use, in the kit's `docs/games/`,
      `docs/engines/`, `docs/platforms/`, `docs/top-issues.md` or `docs/lessons-learned.md`. Do it now, not at the end of the project.
- [ ] **Cleaned up:** your build folders, logs, captures, copies of game files, worktrees and merged branches are gone, and
      `git status` is empty. Not yours, or not sure: leave it and say so. Never delete disc images, saves or recordings.
- [ ] **Reported:** what was not checked, and which branches are not pushed.
