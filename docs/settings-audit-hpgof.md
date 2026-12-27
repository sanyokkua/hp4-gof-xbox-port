# Settings audit (Harry Potter and the Goblet of Fire, Xbox, Mac port)

One line per row of the settings menu (`games/hpgof/options.cpp`; the kit's core adds the Controls table and test, the
folders, About and Reset). The rule: a setting may only make the game better, never worse; what cannot be proven is
off by default, hidden or not offered; the original stays; choices rise from left to right, the original or off first
(checked for every row by `game_table_test`). Status words: `proven`, `partly` (what is missing is named), `hidden`.
**Status:** version 0.2.2. Measured on an M1 Pro MacBook Pro, macOS 27.

## 1. Method

- **Throwaway HOME** and an APFS clone of the game files for every run; `RECOMP_NO_DIALOG=1`; a timer closes the
  window.
- **The seeded route on the step lock:** the pad script runs on the game's own clock (`HPGOF_PAD_STEPS` with
  `HPGOF_PAD_MS=1`: milliseconds of the lock's time since the last level start), so the menus take the same game
  time in every run. Start presses into a new game, character select, then the campsite with the intro movie left
  out (`HPGOF_SKIP_CUTSCENES=2`), `HPGOF_SEED=1234`. The script's A presses also act in the campsite (the same in
  every run).
- **Step log** (`HPGOF_STEP_LOG`): one line per Havok world step (20 a second): game tick, RNG A, RNG D, the 100 Hz
  counters, island and body counts, a hash over every body's position and velocities, and three bodies' addresses and
  positions. Runs are compared over the campsite (the last level start) with RNG D and the 100 Hz counters left out:
  - RNG D (the audio LCG) is drawn only inside the sound library, which paces itself by the host's clock. Three runs of one
    recording drew the same numbers in the same order, up to 25 draws earlier or later, with every body identical;
  - the 100 Hz counters follow the lock (5 a step) from a start the front end leaves 1-3 apart; seeded runs move them
    to a round count at each level load.
- **Pictures at fixed steps:** `HPGOF_SHOT_STEPS=300,400,800` with `RECOMP_SHOT_PRESENTED=1` (the window's drawable
  as the player sees it). The campsite's fire, smoke and their flicker on the scene are drawn with randomness of their
  own that does not follow the lock: two runs at the same settings differ in 30-50% of the pixels there, while the
  characters and bodies are in the same places. Each row's effect is therefore judged on crops and side-by-side
  shots, not by a pixel count.

## 2. Replay results (logic unchanged)

Each row at a non-default value against the default run (Resolution Scale 2x, every other row at its default), the
campsite segment, step logs as above:

| Row changed (value) | Compared steps | Result |
|---|---|---|
| Bloom (hidden) | 847 | identical |
| Gamma (Modern) | 847 | identical |
| Gamma (Warm) | 847 | identical |
| Anti-Aliasing (Off) | 847 | identical |
| Anisotropic Filtering (Off) | 847 | identical |
| Resolution Scale (1x) | 847 | identical |
| Resolution Scale (4x) | 847 | identical |
| Aspect Ratio (16:9: 3D widened, HUD to the edges, menus in the middle) | 847 | identical |
| Master Volume (0%) and Vibration (Off) | 847 | identical |

A second set added Resolution Scale 3x and Aspect Ratio Screen, 1,383 steps each, all identical. Two players (the second joins
at character select, walks and casts): three of four runs are identical over the 1,852 ticks they share in play. The fourth
left character select one tick earlier (play began at tick 1134, not 1135) and differs from the third tick of play on. The
campsite depends on the tick it starts at; one-player runs that start at another tick split at the same place.

## 3. Rows

| Row | Default | Status | Evidence |
|---|---|---|---|
| Display mode | Full Screen | proven (shared) | the kit's host |
| Resolution Scale | the display's best step, at most 4x | partly | 1x surface measured 640x480 (pitch 2560); game state identical at 1x, 3x and 4x over 1,383 steps. The cap (`GAME_SCALE_SMOOTH_MAX`, `game.cmake`), GPU ms average / worst / fps. 4:3, menu: 3x 6.36 / 11.80 / 59.6, 4x 6.90 / 10.84 / 59.5, 5x 8.82 / 12.08 / 59.5; by the fire: 3x 7.69 / 11.84 / 60.0, 4x 7.95 / 9.51 / 60.0, 5x 10.57 / 12.10 / 60.0. 5x at Screen: 250 s of a play-test recording 7.4-9.1 ms in play, worst 13.9, 59-60 fps (51-56 while a level loads, as at 3x); two players by the fire 8 ms, worst 17.5 (one frame), 59.6 fps. So 5x has no room to spare and the default stops at 4x. Not measured: 4x at Screen, other chips; the 1x and 4x pictures were not compared step by step |
| Aspect Ratio | 4:3 | partly | 16:9: the one aspect of the drawing camera (`0x2C6D5C`) widened, which makes both the projection and the culling planes; the camera of the game's logic stock. The 4:3 middle of the 16:9 picture has the shape and place of the 4:3 picture, the sides show more of the scene (step 300); game state identical over 1,383 steps (Screen too), and over 11,235 ticks of a play-test recording at Screen and 16:9. HUD portraits and bars at the edges; menus' text, panels and faces unstretched in the 4:3 middle, their gold frame and the 3D scene behind them over the full width (title, autosave question and movies keep black sides). Seen in the campsite and the classroom. Not seen: other levels' HUD |
| Show FPS, FPS Corner, FPS Size | Off | proven (shared) | the kit's counter |
| Anti-Aliasing | On | proven | logic identical; a seeded pair with step shots at equal frame distances and the same flames: 6-7% of the pixels change, along edges |
| Anisotropic Filtering | 16x | proven | logic identical; a seeded pair with step shots at equal frame distances: the ground looks the same up close, sharper further away |
| Gamma | Original | proven | logic identical; the title's own ramp applied at present (r/g/b at 128: 127/130/134). Modern, step shots with the same flames: at most 20 of 255 levels of change, brightness only; Warm by eye (its flames differ): warmer, slightly darker |
| Bloom | Off | hidden | the scene is found with 40 depth-tested draws (21 warm, `game.c`). Logic identical. Character select: a soft glow on the goblet and windows, the 2D frame sharp; pause: the panel unchanged; loading picture and movies unchanged. Hidden because during the campsite's opening explosion (world steps 1-120, HUD on screen) the renderer reports it ran in 554 of 600 frames while every shot is identical to Off (mean difference 0.00): the detector picks a surface that is not shown, and a later switch to the real scene (visible at step 300: 9% of pixels) can appear at once at full strength |
| Sharpening | Off | proven | picture test in the kit (`tests/post/run.sh`): at the default every result has the same checksum as before; other values equal the formula to 1 of 255. At one moment of play (step 1,000) 100 % makes the edges about 11 % stronger; kept after a restart |
| Saturation | 100 % | proven | picture test in the kit (`tests/post/run.sh`): at the default every result has the same checksum as before; other values equal the formula to 1 of 255. At one moment of play (step 1,000) 200 % changes 35 % of the pixels; kept after a restart |
| Warmth | +0 | proven | picture test in the kit (`tests/post/run.sh`): at the default every result has the same checksum as before; other values equal the formula to 1 of 255. At one moment of play (step 1,000) +100 changes 12 % of the pixels; kept after a restart |
| HDR | Off | experimental | formula checked in the same test; not yet judged by eye on an HDR screen |
| Master Volume | 100% | proven (shared) | logic identical at 0% |
| Mute | Off | proven | table test: the row calls the mute and keeps the volume; 40 s of play with Mute On are silent, picture unchanged; kept after a restart |
| Vibration | On | proven (shared); On felt with a PS4 controller over Bluetooth | logic identical Off |
| Skip Logo Movies | Off | proven | the logo movies are left out and the title comes at once, in every scripted run |
| Skip Cutscenes | Off | proven | the campsite's movie: a press of Back 1.4 s and 5 s into it, or of Start, ends it and the level loads; Back held from before it for 20 s does not; the choice with No level movies leaves it out |
| Keyboard as Controller | Without a controller | proven (shared) | the kit's key map |

## 4. Other checks

- **Streaming while walking:** the load queue `[0x422634]` was busy only during
  the level load (102 untimed passes, 1 timed at the first frame of play) and never in 65 s of walking, turning and
  taking fire damage in the campsite. Stick up (`ly=32767`) walks Harry forward.
- **Run-to-run differences:** 2 of about 14 seeded runs took another branch at campsite step 2 (two Havok bodies). It goes
  with the length of the front end: in 23 step logs the 20 runs that start the campsite at the same game tick are identical,
  the 3 that start it earlier branch. The tick number itself is not the cause (shifting it alone gives no branch); what
  the front end leaves behind, and why its length varies, is not known. All comparisons above are within the common branch.
