<p align="center"><img src="docs/screenshots/hpgof/logo.webp" alt="Harry Potter and the Goblet of Fire title screen" width="640"></p>

# Harry Potter and the Goblet of Fire for Mac

*Harry Potter and the Goblet of Fire* (Xbox, 2005) as a native app for Apple Silicon Macs.

**[Download](https://github.com/sanyokkua/hp4-gof-xbox-port/releases/latest)** · [Install](#install) · [Controls and settings](#controls-and-settings) · [Player guide](docs/player-guide.md) · [Problems?](docs/troubleshooting.md)

More games ported to the Mac are on this site: **[Mac Game Ports](https://sanyokkua.github.io/porting-kit/)**

> [!IMPORTANT]
> This is an unofficial fan project, made in free time. No game files are included: you need your own copy of the game.

| | |
|---|---|
| Game | Harry Potter and the Goblet of Fire |
| Developer, publisher | EA UK, Electronic Arts |
| Year, genre | 2005, action-adventure |
| Ported from | Xbox, USA disc |
| Runs on | Macs with Apple Silicon (M1 or newer), macOS 15 or newer |
| Status | **Partly tested**, version 0.2.2: the first levels were played, to the lessons and the forest; the Triwizard tasks are not tested |

## About

You play the fourth year at Hogwarts as Harry, Ron or Hermione, alone or with a friend. You fight with jinxes and charms, collect beans and cards, and take part in the Triwizard Tournament.

This port turns the original Xbox program into a Mac program. It is not an emulator. An installer on your Mac builds the game from your own disc image. The levels, music and movies come from your disc. The default settings do not change how the game plays.

What is added:

- a sharper picture, up to 8 times the original resolution;
- a wide picture if you want it: 16:9 or the shape of your screen, with more to see at the sides;
- smoother edges, sharper ground and walls, and brightness;
- skip the logo movies, and end a story movie with a button;
- a settings menu over the game;
- Xbox, PlayStation and many other controllers, or the keyboard.

The project is worked on when there is free time, so answers and fixes can take a while.

## Screenshots

| | |
|---|---|
| ![The main menu in the Great Hall at night: the game title, the Goblet of Fire with its blue flame, and New Game](docs/screenshots/hpgof/01-menu-main.webp) | ![Two friends lift a rock together with their spells in a dark wood, with a hint to hold the X button](docs/screenshots/hpgof/02-gameplay-lift-rock.webp) |
| Main menu | Lifting a rock together |
| ![Harry, Ron and Hermione fight in the wood, with a red fire behind the trees](docs/screenshots/hpgof/03-gameplay-burning-wood.webp) | ![The settings menu over the main menu, open at Graphics](docs/screenshots/hpgof/04-settings-graphics.webp) |
| The wood beside the burning campsite | Settings menu |

**The macOS security warning.** It comes once ([what to do](docs/troubleshooting.md#macos-blocks-the-installer)). The picture is an example: your installer has another name.

<img src="docs/screenshots/macos/2-open-anyway.webp" width="260" alt="macOS asks whether to open the installer, with the buttons Open Anyway and Done">

**Resolution Scale** (a part of the picture):

| 1x (original) | 2x | 4x |
|---|---|---|
| ![Harry runs past a rock in the dark wood, drawn at 1x](docs/screenshots/hpgof/compare-scale-1x.webp) | ![The same moment at 2x](docs/screenshots/hpgof/compare-scale-2x.webp) | ![The same moment at 4x, with sharper lines](docs/screenshots/hpgof/compare-scale-4x.webp) |

**Aspect Ratio**, the same moment:

| 4:3 (original) | 16:9 | Screen (on a 16:10 display) |
|---|---|---|
| ![A combined spell in the wood; the wide pictures show more on both sides, in 4:3](docs/screenshots/hpgof/compare-picture-4x3.webp) | ![The same moment in 16:9, with more at the sides](docs/screenshots/hpgof/compare-picture-16x9.webp) | ![Screen on a 16:10 display](docs/screenshots/hpgof/compare-picture-16x10.webp) |

## Install

**You need:**

- a Mac with Apple Silicon and macOS 15 or newer;
- your own disc image (ISO) of the **USA** Xbox version, or a folder copied from that disc. Other versions do not work;
- 1.6 GB of free disk space;
- Apple's free Command Line Tools. The installer tells you if they are missing and how to get them.

**Steps:**

1. Download [`Harry-Potter-Goblet-of-Fire.dmg`](https://github.com/sanyokkua/hp4-gof-xbox-port/releases/latest/download/Harry-Potter-Goblet-of-Fire.dmg), always the newest version, and open it. What is new and the checksum: [Releases](https://github.com/sanyokkua/hp4-gof-xbox-port/releases/latest).
2. Open the installer in the window that appears. macOS blocks it the first time, because the app is not checked by Apple. Close the message, open **System Settings > Privacy & Security**, scroll down and click **Open Anyway** ([steps with pictures](docs/troubleshooting.md#macos-blocks-the-installer)).
3. Drop your disc image on the window. The installer shows which game it found. Click **Continue**.
4. Check the folders, click **Install** and wait. It takes about 4 minutes on an M1 Pro; a busy Mac takes longer.
5. Play. **Harry Potter Goblet of Fire** is in your Applications folder.

To update, download the new installer, open it and choose **Rebuild**. To remove the game, open the installer and choose **Remove**. Your saves are kept unless you choose to delete them. More: [Player guide](docs/player-guide.md#update-and-remove).

## Controls and settings

| Action | Controller (Xbox / PlayStation) | Keyboard |
|---|---|---|
| Walk; menus | Left stick | W, A, S, D or arrows |
| Camera | Right stick | I, J, K, L |
| Jinx; select | A (Cross) | Space or Return |
| Charm; info in menus | X (Square) | Left Shift |
| Accio; cards in menus | Y (Triangle) | F |
| Magicus Extremos; back | B (Circle) | Esc |
| Broom: faster, slower | Right, left trigger (R2, L2) | X, Z |
| Pause menu; player 2 joins | Start (Options) | P |
| **Open the settings menu** | **Back + Start** (Share + Options) | **F1** or **Cmd+,** |

On a MacBook, press **fn+F1**.

The settings menu opens over the game, and most changes work at once. Each setting has a short explanation.

| Section | What you can change |
|---|---|
| Graphics | full screen, resolution, picture shape, FPS counter, smoother edges, texture sharpness, brightness, colors, HDR |
| Sound | master volume, mute |
| Controls | vibration, keyboard use and keys, controller test |
| Tweaks | skip logo movies and story movies |
| Other | open the folders with game files, saves and logs; reset all settings |

More: [Player guide](docs/player-guide.md).

## Known issues

- Nobody has played this port to the end yet. The Triwizard tasks, the broom, the maze and the graveyard are not tested, so save often.
- Two players were tested by a script only, not with two real controllers.
- With a wide picture, the ground or a light ends inside the picture in a few places. 4:3 shows the original view.
- The movies do not move evenly: they have 25 pictures a second, as on the disc.

Full list and solutions: [Troubleshooting](docs/troubleshooting.md).

## Build the installer yourself

You need the items from [Install](#install), plus [Homebrew](https://brew.sh).

```sh
git clone https://github.com/sanyokkua/hp4-gof-xbox-port.git
cd hp4-gof-xbox-port
brew install cmake ninja
python3 -m venv .venv && .venv/bin/pip install 'capstone<6'
tools/build_deps.sh
/usr/bin/python3 -IB mac/copy_disc.py --game hpgof <your disc image> game/hpgof
GAME_XBE=game/hpgof/default.xbe tools/build_release.sh hpgof
tools/make_dmg.sh <your disc image>
```

The last command writes the installer (`.dmg`) into `build/dmg/`. Each step, tests and debugging: [Development](docs/development.md).

## What is in this repository

| Folder | What is inside |
|---|---|
| `games/hpgof/` | code and settings made for this game |
| `engine/` | the replacement for the Xbox: system, graphics, sound, controllers |
| `overlay/` | the settings menu |
| `installer/`, `mac/` | the installer and the steps it runs on your Mac |
| `tools/`, `tests/` | build tools and checks |
| `docs/` | documentation |

| Document | For |
|---|---|
| [Player guide](docs/player-guide.md) | all controls and settings, saves, folders, update, remove |
| [Troubleshooting](docs/troubleshooting.md) | known issues, solutions, how to report a problem |
| [Architecture](docs/architecture.md) | how the port works |
| [Development](docs/development.md) | build, run, test, release |
| [Game notes](docs/games/hpgof.md) | supported disc and checksums, facts about the game, fixes |
| [All documents](docs/README.md) | the full list, with the notes about each game |
| [Changelog](CHANGELOG.md) | what changed in each version |

This port is made with the [porting kit](https://github.com/sanyokkua/porting-kit), shared by all ports in this series.

## Credits

| Project | Author | Used for | License |
|---|---|---|---|
| [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) | sp00nz | translating the Xbox program and running it on a Mac | MIT |
| [xemu](https://github.com/xemu-project/xemu) | xemu team | sound chip | LGPL-2.1-or-later |
| [Capstone](https://github.com/capstone-engine/capstone) | Capstone team | reading the Xbox program | BSD-3-Clause |
| [SDL](https://github.com/libsdl-org/SDL), [sdl2-compat](https://github.com/libsdl-org/sdl2-compat) | SDL team | window, sound, controllers | Zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) | Omar Cornut | drawing the settings menu | MIT |
| [Roboto](https://fonts.google.com/specimen/Roboto) | Google | font of the settings menu | Apache-2.0 |

Full list with license texts: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

The project is under the [MIT license](LICENSE), except the sound chip files from xemu, which are under [LGPL-2.1-or-later](LICENSES/LGPL-2.1-xemu.txt). Details: [NOTICE](NOTICE). The license covers this project's code only, not the game.

## Legal notice

This project is not affiliated with or endorsed by Warner Bros., Electronic Arts or Microsoft. Harry Potter characters, names and related indicia are trademarks of and © Warner Bros. Entertainment Inc. Xbox is a trademark of Microsoft. All other trademarks belong to their owners.

This repository and its downloads contain no game code and no game files. You need your own legally obtained copy of the game. Please do not ask for game files.
