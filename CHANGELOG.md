# Changelog

## 0.2.2 (2026-12-27)

This update adds settings for the picture and the sound. It also fixes a stop on a black screen during movies. The game plays as in 0.2.1.

### Game

- Fixed: the game could stop on a black screen in a movie.

### Settings

- New: **Sharpening**, **Saturation**, **Warmth** and **Mute**. The picture and the sound stay as they were until you change them.
- New: **HDR**, for screens that can show it. It is experimental and off.
- Improved: long button names and descriptions in the table of keys fit their column.
- Changed: **Picture** is now **Aspect Ratio**. What you chose stays.

### Installer

- Fixed: if the new app cannot be copied completely, for example because the disk is full, the old app comes back.

### Technical

- Changed: parts of the engine are written again, and the port uses the newest shared code of the porting kit.
- Changed: the project is now under the MIT license, except xemu's sound chip files (LGPL-2.1-or-later).

## 0.2.1 (2026-12-24)

### Fixes

- A settings change that could not be saved is tried again when you quit.

### Improvements

- Installer: Rebuild and Remove in a copied install no longer touch the files of the original.
- macOS lists the game under adventure games.

### Technical changes

- The engine, settings menu, installer and tools now come from one shared code base (porting-kit), the same in all Xbox ports.
- The game's memory is laid out the same way at every start.

Already installed? Open the new installer and choose **Rebuild**: it does not ask for the disc again. Your saves and settings stay.

## 0.2.0 (2026-12-23)

- The engine and the installer are new and shared with the other ports of this series.
- **The installer** is a Mac app: it shows each step with its time, can be stopped (it then removes what it wrote), and later
  offers Rebuild, Remove (saves and settings stay unless you tick the box) and Show info. Rebuild and Remove refuse while the
  game runs.
- **Installed 0.1.0?** Open the new installer and choose **Rebuild**: it does not ask for the disc again. Your saves move from `game/UDATA`
  to `saves/xboxrecomp/UDATA`, and the settings you had changed are carried over once; the others take the new defaults (the old file stays
  as `player/settings-0.1.ini`).
- **Skip Cutscenes is now off by default.** In 0.1.0 Start or Back ended a movie unless you turned that off; now turn it on in Tweaks. A
  button held since before the movie, and Back + Start for the settings menu, no longer end it.
- **Picture** (4:3, 16:9 or Screen) replaces the Widescreen and Picture rows and changes at once. The wide views show more of the world at
  the sides; the HUD goes to the screen's edges, the menus keep their shape in the middle and their gold frame spans the width. In
  0.1.0 the menus and the HUD were stretched. The default is the Xbox's own 4:3.
- **Resolution Scale** starts at the best step for your display, at most 4x; the menu names each step's size and what it is.
- **The settings menu pauses the game** in play, with the game's own pause menu; opened during a load or a movie, it pauses when play
  starts. New pages, a pad diagram with a test, larger choice of
  frame counter places and sizes, a row to reset everything.
- **Controls:** Enter is A only (it was also Start, so a jinx opened the pause menu); P is Start. The menu names what each button does.
- **Two players:** a second controller joins at character select.
- **Exit Game** waits for a save that is still being written (up to 15 s).
- Removed: the Frame Rate row (the game draws 60 pictures a second and moves its world 20 times a second, as on the Xbox; 30 fps only
  showed fewer pictures) and the Effects row (it did not look right in every scene).
- The game runs on a clock of its own at the Xbox's 59.94 pictures a second: the same recorded play gives the same game at every
  scale, picture shape and setting.
- Fixed: the installed game slowed to about 40 fps when macOS thought that nobody saw its window.
- Fixed in the shared engine: growing input lag at high scales; short stutters when a new effect is first seen; sound and timer races.
- The renderer needs less time per picture, most of all where smoke and fire cover the screen: 4x now holds 60 fps where the build before
  it held about 52.

## 0.1.0 (2026-11-26)

First release, for the Xbox USA disc of *Harry Potter and the Goblet of Fire*. Played from the logos through the campsite to the first lessons at Hogwarts.

- Saving and loading, a controller with vibration, and the keyboard.
- 60 frames a second, and the game's own 16:9 mode. Movies stay 4:3.
- A settings menu over the game: picture, sound, controls, and tweaks to skip logo movies and story movies.
- An installer that builds the game from your own disc image.
- Known limits: two players and the later levels are not checked. The movies have 25 pictures a second, so they move unevenly, as on the Xbox.
