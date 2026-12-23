# Harry Potter Goblet of Fire for Mac

*Harry Potter and the Goblet of Fire* (EA UK / Electronic Arts, 2005), the original Xbox version, running natively on Apple
Silicon Macs.

**Version 0.2.0** (2026-12-23). Experimental, worked on when time allows; **not actively supported**. You need your own
disc image; this repository holds no game code or data.

<p align="center">
  <img src="docs/screenshots/main-menu.webp" width="49%" alt="The title menu in the Great Hall">
  <img src="docs/screenshots/campsite.webp" width="49%" alt="The campsite level after the attack">
</p>

## What it is

The game's own program, translated from the Xbox's x86 code into C and compiled for your Mac. It is not an emulator: there is no
virtual Xbox, the game runs as a normal Mac app, with the disc's own levels, voices, music, cutscenes and movies. On top of that it
has the things that make it play well on a Mac:

- **Resolution** up to 8x the Xbox's. The menu shows each step's size and what it is (HD, Full HD, 2K, 4K). Until you
  choose one, the game starts at the step that suits your display, but no higher than 4x: 5x left no room to spare on an M1 Pro.
- **Picture:** 4:3 (the Xbox's own, the default), 16:9 or Screen (your display's shape, up to 16:9). The wide views show more of
  the world at the sides (Hor+), with the HUD at the screen's edges and the menus unstretched; the game's logic is unchanged (a
  recorded play gave the same game at every shape).
- Anti-aliasing, sharper textures at an angle (anisotropic filtering), gamma.
- **A settings menu over the game** (Back + Start or F1); in play it pauses the game.
- **Controllers and keyboard**, with rumble; two players.
- **Tweaks:** skip the logo movies; end a movie with Start or Back, which the game itself does not allow.
- **An installer app** that checks your disc, builds the game, and can stop, rebuild or remove it. It upgrades a 0.1.0 install
  and moves its saves and changed settings.

**Status (2026-12-23):** playable as far as it was played. The owner played 0.1.0 from the start through the campsite and into
Hogwarts (the Pensieve, Defence Against the Dark Arts, Moody's lessons), and builds of 0.2.0 in the campsite, a class and the
forest, with saving and loading; the last play test, the campsite and a class in the installed app, found no fault. Two players
were tried by script only. The game has **not been played from start to
finish**: the later levels (the Triwizard tasks with the broom, the maze, the graveyard) are untested.

- Apple Silicon and **macOS 15 or newer** only, and only the **Xbox USA disc**; the installer refuses others.

How it was made, step by step: [docs/PORTING.md](docs/PORTING.md). Changes per version: [CHANGELOG.md](CHANGELOG.md).

## Requirements

- An Apple Silicon Mac with macOS 15 or newer.
- Apple's Command Line Tools (the installer checks and tells you how to get them). Xcode is not needed.
- Your own disc image (ISO) of the **USA Xbox release** of *Harry Potter and the Goblet of Fire*.

Measured: a clean install from the DMG took 4 min 2 s on an M1 Pro with other work running (copy of the disc's 1.1 GB, check,
translation, compile, link). The installer asks for 1.6 GB of free space.

## Install and play

Nothing of the game is included: the installer builds it on your Mac from your disc.

1. Download `Harry-Potter-Goblet-of-Fire-<version>.dmg` from [Releases](https://github.com/sanyokkua/hp4-gof-xbox-port/releases)
   (or build it with `tools/make_dmg.sh`, see below), open it. **Harry Potter Goblet of Fire Installer** runs right from the
   disk image: copying it to Applications is not needed. It is not a launcher: once the game is installed you can delete it;
   open it from the DMG again to rebuild or remove the game.
2. **Open it.** The installer isn't notarized by Apple, so the first time macOS refuses. Close that message (don't move it to the
   Trash), go to **System Settings > Privacy & Security**, scroll to the message about it, click **Open Anyway** and confirm.
3. **Drop your disc image** on the window, or click Choose. The installer checks that it is the USA disc before anything is
   written. If Apple's Command Line Tools are missing, macOS offers to install them: click Install, and the installer goes on
   when they are there.
4. **Check where it goes** and press **Install**. It copies the game's files, translates the game's program to C, compiles it and
   builds the app. A window shows how far it is. You can press **Stop** at any time: it removes what it wrote.
5. **Harry Potter Goblet of Fire** is put in Applications (in `~/Applications` when Applications isn't writable). Play it
   from there. You can delete the disc image afterwards. Opening the installer again offers **Rebuild** (keeps your saves and
   settings), **Remove** (keeps your saves and settings unless you tick the box) and **Show info**.
6. **Installed 0.1.0?** Open the new installer: over a 0.1.0 install it shows **Rebuild**, which does not ask for the disc again.
   Your saves move from `game/UDATA` to `saves/xboxrecomp/UDATA`, and only the settings you had changed go to the new settings
   menu; the others take the new defaults (the old file stays as `player/settings-0.1.ini`).

### Controls

**A controller** works as on the Xbox: anything macOS knows (Xbox, PlayStation, MFi), with rumble. Connect it before or while the
game runs. The buttons are the game's own Xbox layout. A modern pad's bumpers stand in for the original controller's White and Black
buttons: **LB is White, RB is Black** (as in xemu). **A second player** joins with Start on a second controller at character select.

**The keyboard** drives the game when no controller is connected (Controls > Keyboard as Controller can make it always or
never). The keys can be changed in the settings menu (Controls):

| Key | Xbox controller | In the game |
|---|---|---|
| W A S D, arrows | left stick (arrows: D-pad too) | walk; menus |
| Space, Enter | A | jinx; select |
| Esc, Backspace | B | Magicus Extremos (all players press it together); back |
| Left Shift | X | charm; info in the menus |
| F | Y | Accio; collector's cards in the menus |
| Z / X | left / right trigger | broom: brake / accelerate |
| P | Start | "Press START" on the title screen; pause; a second player joins |
| Tab | Back | ends a movie when Skip Cutscenes is on |
| Q / E | White / Black | nothing: held in play they changed nothing |
| I J K L | right stick | the camera (sideways, nearer) |

### The settings menu

Open it with **Back + Start** together on a controller, or **F1** (on a MacBook **fn+F1**, unless the F-keys are set as standard
keys) or **Cmd+,**. While the menu is open the game gets no input, and in play the game pauses with its own pause menu. The pages
are Graphics, Sound, Controls, Tweaks and Other. Up and Down choose, Left and Right change, **B** (Esc) goes back. The mouse
reaches everything. Under the list, the chosen setting says what it does, what you will see and what to watch out for. Every
setting changes at once.

| Page | Setting | Choices (default in bold) |
|---|---|---|
| Graphics | Display mode | Window, **Full Screen** (F11 also switches it, for this run) |
| | Resolution Scale | 1x (640×480) to 8x (5120×3840), each with its size and tier; **the best step for your display, at most 4x**; higher steps can be chosen |
| | Picture | **4:3** (the Xbox's), 16:9, Screen (your display's shape, up to 16:9): wider views show more at the sides; the title and the movies stay 4:3 in the middle |
| | Show FPS, FPS Corner, FPS Size | **Off**; Top left; Medium |
| | Anti-Aliasing | Off, **On** |
| | Anisotropic Filtering | Off, 2x, 4x, 8x, **16x** |
| | Gamma | **Original**, Modern (brighter), Warm |
| Sound | Master Volume | 0% to 100%, **100%** |
| Controls | Vibration | Off, **On** |
| | Keyboard as Controller | Off, **Without a controller**, Always |
| | Pad diagram, key list, Test controller and keys, Reset keys | |
| Tweaks | Skip Logo Movies | **Off**, On: no EA, Warner Bros. and Goblet of Fire logo movies at the start |
| | Skip Cutscenes | **Off**, Start or Back (a fresh press ends the movie), Start or Back + No level movies (also leaves out the movie before and after each level, where the story is told) |
| Other | Game files, Saves, Logs; About; Reset all settings; Exit Game | |

There is no Frame Rate row: the game draws 60 pictures a second on its own and moves its world 20 times a second, as on the
Xbox. There is no Effects row: the bloom did not pass its proof in this game (the game has its own glow). The game's own sliders for
music, speech and effects are in its **Options**. Proof for each row: [docs/settings-audit.md](docs/settings-audit.md).

### Saving and quitting

The game saves the way it always did: it asks to turn on autosave the first time, saves after each level into one of three profiles,
and **Load Game** on the title loads one. To quit, use **Exit Game** in the settings menu (it asks first), **Cmd+Q**, or close the
window. Progress since your last save in the game is lost, as when an Xbox is switched off.

### Your files

Everything is in `~/Library/Application Support/Harry Potter Goblet of Fire/` (`game/`, `saves/` and `logs/` can be
elsewhere if you changed them at install; `paths.ini` says where):

| File or folder | What |
|---|---|
| `install.json`, `paths.ini` | the installer's record; where the game's files, saves and logs are |
| `game/` | the disc's files |
| `saves/` | the game's saves (`xboxrecomp/UDATA/`) and the Xbox hard disk the runtime models |
| `player/` | `settings.ini` (the settings menu) |
| `cache/` | the shader cache |
| `logs/` | `hpgof.log` (the last five runs) and the installer's logs (Other > Logs opens the folder) |

To remove the game, open the installer and choose **Remove**.

## Known issues and limits

- **The later levels are untested**: the Triwizard tasks, the broom, the maze, the graveyard. The game has not
  been played from start to finish.
- **Two players** (Magicus Extremos too) were tried by script only, not with two real controllers.
- **Changing Picture** in the settings menu can show one frame in the wrong shape.
- **Wide pictures (16:9, Screen) show places the 4:3 game never did:** in a few spots the ground ends inside the picture or a light effect
  stops before the edge. 4:3 shows the original view.
- **The title, the autosave question and the movies stay 4:3** with black sides in a wide picture. In the menus the gold
  frame goes the full width; text, panels and faces stay unstretched in the middle.
- **The movies are 25 fps**, as on the disc: on a 60 Hz screen they move a little unevenly, as on the console.
- **High Resolution Scales need a fast graphics chip.** On an M1 Pro 5x still held 59-60 fps with hardly any time to spare; steps above
  that were not timed.
- **Only the USA Xbox disc.**

If something breaks, the log (Other > Logs) says where; please attach it to an issue.

## Screenshots

<p align="center">
  <img src="docs/screenshots/pensieve.webp" width="49%" alt="The Pensieve: choosing a lesson">
  <img src="docs/screenshots/character-select.webp" width="49%" alt="Character select">
  <img src="docs/screenshots/dada-lesson.webp" width="49%" alt="Defence Against the Dark Arts, 4:3">
  <img src="docs/screenshots/dada-lesson-wide.webp" width="49%" alt="The same class in the Screen shape: more of the room at the sides">
  <img src="docs/screenshots/main-menu-wide.webp" width="49%" alt="The main menu in the Screen shape: the gold frame spans the width">
  <img src="docs/screenshots/campsite-movie.webp" width="49%" alt="The campsite movie">
  <img src="docs/screenshots/settings-graphics.webp" width="49%" alt="The settings menu, Graphics page">
</p>

## How it works

The Xbox runs the game's program, an x86 file called `default.xbe`, on an Intel CPU with Microsoft's kernel and an NVIDIA
graphics chip. A Mac has none of these, so:

- **The program is translated once, on your Mac.** xboxrecomp's translator (Python) reads `default.xbe`, finds its functions
  (about 17,500) and writes each as a C function. Apple's compiler turns that C into ARM code. The download holds none of the game.
- **A runtime stands in for the Xbox.** What the game asked of the Xbox's kernel (threads, files, saves, timers) is done with
  macOS. The memory layout is the Xbox's own, so the game's pointers work unchanged.
- **Graphics:** the game still writes the Xbox graphics chip's command lists. The runtime reads them and this project's Metal
  renderer draws them on your Mac's GPU at a higher resolution.
- **The game clock (step lock):** the game moves its world in fixed steps of 1/20 s and draws at 59.94 Hz. The port paces its clock
  at that rate, so the game runs the same at every setting.
- **Sound:** the Xbox's audio chip is emulated (xemu's code) and played through SDL. The movies are the game's own VP6 files (25 fps),
  decoded by the game's own player.
- **Hand-written parts:** a few functions are replaced or wrapped by hand in `games/hpgof/` (`hooks.c`, `clock.c`, `view.c`,
  `pause.c`, `tweaks.c`): the wide view, the pause, the step lock, the movie skips. They are written from facts about this game, not
  from other ports' code.

## Architecture

### From your disc to the app (once, when you install)

```mermaid
flowchart LR
    ISO["your disc image<br/>(Xbox, USA)"] -->|"read-only check"| GAME["the disc's files<br/>Application Support"]
    GAME -->|"default.xbe"| LIFT["xboxrecomp's translator<br/>(Python + Capstone)"]
    LIFT --> C["the game's code as C<br/>71 files"]
    C --> CLANG["clang<br/>(Command Line Tools)"]
    KIT["installer kit: the runtime, the Mac host,<br/>the game's hooks and the settings menu, compiled; SDL"] --> CLANG
    CLANG --> APP["Harry Potter Goblet of Fire.app"]
```

### While you play

```mermaid
flowchart TB
    subgraph mac["Mac host (engine/src/apple, overlay/)"]
        EV["main thread: window, keyboard,<br/>controllers (SDL)"]
        MENU["settings menu (overlay/)"]
        PLAYER["player folder, settings.ini"]
    end
    subgraph game["the game (translated to C)"]
        CODE["the game's functions<br/>+ hand-written hooks (games/hpgof)"]
    end
    subgraph runtime["Xbox runtime (engine/xboxrecomp)"]
        KRN["kernel: threads, files, saves, timers"]
        LOCK["step lock (engine/src/common)"]
        PAD["controller (USB pad)"]
        APU["audio chip (from xemu)"]
        PB["graphics command lists"]
    end
    EV --> PAD --> CODE
    EV -->|"Back+Start, F1"| MENU
    CODE --> KRN
    LOCK --> CODE
    CODE --> APU --> OUT["SDL sound"]
    CODE --> PB --> MTL["Metal renderer<br/>+ picture effects"]
    MENU -->|"drawn over the frame"| MTL
    MTL --> SCREEN["your screen"]
```

### The repository

| Folder | What |
|---|---|
| `engine/` | shared code: the runtime and translator (`xboxrecomp/`), the Mac host (`src/apple/`), boot, pad and step lock (`src/common/`), the XDK library hooks (`src/xdk/`). It names no game |
| `games/hpgof/` | this game: hooks, step lock, Picture, pause, tweaks, dev tools, settings table (`options.cpp`), seeds, game facts (`game.json`) |
| `overlay/` | the porting kit's settings menu (Dear ImGui and the Roboto font) |
| `installer/`, `mac/` | the installer app and the scripts it runs on your Mac (disc copy and check, build, icon, app, settings upgrade) |
| `tools/` | for developers: dependencies, release build, boot check, play, recording and replay, the DMG, the publish check |
| `tests/` | the DMG holds no game code or data; the shared engine names no game; tests of the scripts |
| `docs/` | how the port was made, the settings proofs, screenshots |

Everything the port is built from is in this repository; nothing is downloaded at build time but SDL's pinned source and
Capstone (pip). The repository and the DMG hold no game files and no translated code.

### Build from source (macOS, Apple Silicon)

```sh
brew install cmake ninja
python3 -m venv .venv && .venv/bin/pip install 'capstone<6'
python3 mac/copy_disc.py --game hpgof <your .iso> game/hpgof   # the disc's files, checked
tools/build_deps.sh                   # SDL3 + sdl2-compat -> build/deps
GAME_XBE=game/hpgof/default.xbe tools/build_release.sh hpgof   # translate and build -> build/release/hpgof
RECOMP_NO_DIALOG=1 tools/smoke.sh hpgof 75   # boot check with frame dumps
tools/play.sh hpgof                     # play this build (its own player folder)
tools/make_dmg.sh <your .iso>         # the installer DMG, checked by tests/dmg_no_game_code.sh
ctest --test-dir build/release/hpgof    # the game's unit tests
installer/test.sh                     # the installer's tests (temp folders only)
```

Check the exact options of each script at its top. Lift audits after every lift: `tools/stubcheck.py hpgof`,
`tools/switchaudit.py hpgof`. Proof runs (`HPGOF_SEED`, `HPGOF_STEP_LOG`, `HPGOF_PAD_RECORD` / `HPGOF_PAD_REPLAY`,
`tools/record_play.sh hpgof <dir>`) and the other switches are in [AGENTS.md](AGENTS.md) and [docs/PORTING.md](docs/PORTING.md).
The installer without a window: `HPGOF_NO_UI=1` with `HPGOF_IMPORT_ISO=<image>` and `HPGOF_INSTALL_DIR=<folder>`. Disc check:
`python3 mac/xbe_check.py <default.xbe>`.

## Documentation

| Document | What |
|---|---|
| [CHANGELOG.md](CHANGELOG.md) | changes per version |
| [docs/PORTING.md](docs/PORTING.md) | how the port was made: each problem, its cause, the fix and the evidence |
| [docs/settings-audit.md](docs/settings-audit.md) | how each setting was proven in the running game |
| [docs/archive/](docs/archive/) | the Azkaban port's log, which 0.1.0 of this port began from |
| [AGENTS.md](AGENTS.md) | for developers and coding agents working on this repository |
| [porting kit](https://github.com/sanyokkua/porting-kit) | the method, the installer and settings-menu templates, and the lessons from this and the other ports |

## Thanks

This port is built on other people's work. Its shared engine is the one of the
[Sorcerer's Stone port](https://github.com/sanyokkua/hp1-xbox-port) (0.2.0), which came from the
[FlatOut port](https://github.com/sanyokkua/flatout-xbox-port) and the [NFS Underground port](https://github.com/sanyokkua/nfsu-xbox-port).
The Harry Potter games share only the Xbox platform stack: this one runs on another engine (RenderWare Studio, EA UK's libraries,
Havok).

| Project | Author | What it gives this port | License |
|---|---|---|---|
| [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) | sp00nz | the Xbox translator and runtime | MIT |
| [nfsu1-sw](https://github.com/antoxa2584x/nfsu1-sw) | antoxa2584x (Anton Artemov) | how an Xbox game is translated, and the lifter and runtime fixes that remain in the shared engine (the kernel and timing code are rewritten and ours) | no license file; used with credit under this project's GPL-3.0-or-later |
| [nfsu2-ios](https://github.com/myUdav4iik/nfsu2-ios) | myUdav4iik | generic engine changes in `engine/xboxrecomp`, as far as they remain (the renderer and Mac host here are written from scratch). 0.1.0 of this port ran on its Apple host and Metal renderer | no license file; as above |
| [nfsu1-android](https://github.com/cherepavel/nfsu1-android) | cherepavel | ideas behind runtime fixes in the shared engine (our code is written from descriptions) | GPL-3.0-or-later |
| [xemu](https://github.com/xemu-project/xemu) | xemu team | the audio chip in xboxrecomp | LGPL-2.1-or-later |
| [reUndr-ps5](https://github.com/bystritskiy/reUndr-ps5) | bystritskiy | the idea of the disc check by the executable's section digests | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | Omar Cornut | draws the settings menu | MIT |
| [Roboto](https://fonts.google.com/specimen/Roboto) | Google | the settings menu's font | Apache-2.0 |
| [Capstone](https://github.com/capstone-engine/capstone) | Capstone team | reads the x86 code for the translator | BSD-3-Clause |
| [SDL](https://github.com/libsdl-org/SDL), [sdl2-compat](https://github.com/libsdl-org/sdl2-compat) | SDL team | window, input, controllers, sound | Zlib |

Version 0.1.0 also drew on code or facts of these projects, by way of the older ports its tree began from. 0.2.0 replaced that tree,
so none of their code is here; they are named for that version: [nfsu2-sw](https://github.com/antoxa2584x/nfsu2-sw) by antoxa2584x,
[NFSU2Deadware](https://github.com/LeoDeadware/NFSU2Deadware) by LeoDeadware, the settings menu design of
[SpeedBreaker](https://github.com/SpeedBreakerProject) by project(u), [HP-POA-Xbox-Recomp](https://github.com/MiddleDucky/HP-POA-Xbox-Recomp),
[HP-COS-Xbox-Recomp](https://github.com/MiddleDucky/HP-COS-Xbox-Recomp) and [HP-PS-Xbox-Recomp](https://github.com/MiddleDucky/HP-PS-Xbox-Recomp)
by MiddleDucky, [HP3-Recompiled](https://github.com/Barthes-Recompiled/HP3-Recompiled) and
[HP2-Recompiled](https://github.com/Barthes-Recompiled/HP2-Recompiled) by Barthes-Recompiled.

Other ports in this series: [Sorcerer's Stone](https://github.com/sanyokkua/hp1-xbox-port),
[Chamber of Secrets](https://github.com/sanyokkua/hpcos-xbox-port),
[FlatOut](https://github.com/sanyokkua/flatout-xbox-port), [NFS Underground](https://github.com/sanyokkua/nfsu-xbox-port),
[NFS Underground 2](https://github.com/sanyokkua/nfsu2-xbox-port), [NFS Hot Pursuit 2](https://github.com/sanyokkua/nfs-hp2-ps2-port).

The license texts are in [LICENSES/](LICENSES/) and in the installer; details in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

GPL-3.0-or-later as a whole ([LICENSE](LICENSE), [NOTICE](NOTICE)). The installer, the settings menu, `games/hpgof/` and the
parts of `engine/` written for this project (named in [NOTICE](NOTICE)) are MIT. The files of nfsu1-sw and nfsu2-ios that remain
keep their authorship and have no license file upstream. **If you reuse this code, keep the credit to those projects and their
links.** xboxrecomp's xemu parts stay under the LGPL-2.1: the installer links them on your Mac, so they can be relinked with
your own versions.

## Legal notice

Unofficial fan project, not affiliated with or endorsed by Warner Bros., Electronic Arts or Microsoft. Harry Potter characters,
names and related indicia are trademarks of and © Warner Bros. Entertainment Inc.; the game was developed by EA UK and published by Electronic Arts Inc.;
Xbox is a trademark of Microsoft. This repository and its releases contain no game code and no game data: you need your own
legally obtained copy of the game, and the game is built from it on your own Mac.
