# Settings audit (Harry Potter and the Goblet of Fire, Xbox, Mac port)

One line per row of the settings menu (`games/hpgof/options.cpp`; the kit's core adds the Controls table and test, the
folders, About and Reset). The rule: a setting may only make the game better, never worse; what cannot be proven is
off by default, hidden or not offered; the original stays; choices rise from left to right, the original or off first
(checked for every row by `game_table_test`). Status words: `proven`, `partly` (what is missing is named), `hidden`.
Audit of 2026-12-22 and 23 on an M1 Pro MacBook Pro, macOS 27.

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
| Effects (Bloom) | 847 | identical |
| Gamma (Modern) | 847 | identical |
| Gamma (Warm) | 847 | identical |
| Anti-Aliasing (Off) | 847 | identical |
| Anisotropic Filtering (1x) | 847 | identical |
| Resolution Scale (1x) | 847 | identical |
| Resolution Scale (4x) | 847 | identical |
| Picture (16:9: 3D widened, HUD to the edges, menus in the middle) | 847 | identical |
| Master Volume (0%) and Vibration (Off) | 847 | identical |

Repeated on 2026-12-22 with the new engine core (`bae9635`): the same rows plus Resolution Scale 3x and Picture = Screen, 1,383 steps
each, all identical. Two players (the second joins at character select, walks and casts): three of four runs are identical over the 1,852
ticks they share in play. The fourth left character select one tick earlier (play began at tick 1134, not 1135) and differs from the third
tick of play on. The campsite depends on the tick it starts at; one-player runs that start at another tick split at the same place.

## 3. Rows

| Row | Default | Status | Evidence |
|---|---|---|---|
| Display mode | Full Screen | proven (shared) | the kit's host |
| Resolution Scale | the display's best step, at most 4x | partly | 1x surface measured 640x480 (pitch 2560); logic identical at 1x and 4x. Smooth cap, renderer of 6478e96 (S21, S22), under the game lock on an M1 Pro, 2026-12-22/23, GPU ms average / worst / fps. 4:3, menu: 3x 6.36 / 11.80 / 59.6, 4x 6.90 / 10.84 / 59.5, 5x 8.82 / 12.08 / 59.5; by the fire: 3x 7.69 / 11.84 / 60.0, 4x 7.95 / 9.51 / 60.0, 5x 10.57 / 12.10 / 60.0 (the renderer before: 4x 52 and 51 fps, 5x 41 and 44). 5x at Screen: the first 250 s of the owner's recording 7.4-9.1 ms in play, worst 13.9, 59-60 fps (51-56 while a level loads, as at 3x); co-op by the fire 8 ms, worst 17.5 (one frame), 59.6 fps. So 5x has no room to spare and the default stops at 4x. New core: 1x, 3x and 4x game state identical over 1,383 steps. Missing: 4x at Screen under the lock, other chips, the 1x and 4x pictures (shots may be a frame apart) |
| Picture | 4:3 | partly | 16:9: the one aspect of the drawing camera (`0x2C6D5C`) widened, which makes both the projection and the culling planes; the game-side camera manager stock. The 4:3 middle of the 16:9 picture has the shape and place of the 4:3 picture, the sides show more of the scene (step 300, 2026-12-22); game state identical over 1,383 steps (Screen too), and over all 11,235 ticks of the owner's play test at Screen and 16:9. Until then the projection was widened twice: the picture was squeezed (by a quarter at 16:9, 14% on a 1.55:1 screen) and objects at the outer edges came and went, as the owner's play test showed. HUD portraits and bars at the edges; menus' text, panels and faces unstretched in the 4:3 middle, their gold frame and the 3D scene behind them over the full width (title, autosave question and movies keep black sides). Seen in the campsite and the classroom. Missing: other levels' HUD, the default (stays 4:3 until the owner says so) |
| Show FPS, FPS Corner, FPS Size | Off | proven (shared) | the kit's counter |
| Anti-Aliasing | On | proven | logic identical; edges smoother at 2x (step 300-400 shots). 2026-12-22, build with the new engine core: seeded pair, game state identical over 1,383 steps, step shots with equal frame distances and the same flames: 6-7% of the pixels change, along edges |
| Anisotropic Filtering | 16x | proven | logic identical; the ground further away sharper (step 300-400 shots). 2026-12-22, build with the new engine core: seeded pair, game state identical over 1,383 steps, step shots with equal frame distances: the ground looks the same up close, sharper further away |
| Gamma | Original | proven | logic identical; the title's own ramp applied at present (r/g/b at 128: 127/130/134). 2026-12-22, build with the new engine core: seeded pair, game state identical over 1,383 steps, Modern, step shots with the same flames: at most 20 of 255 levels of change, brightness only; Warm by eye (its flames differ): warmer, slightly darker |
| Effects | Off | hidden | bloom needs 40 depth-tested draws (21 warm) to find GoF's scene. Logic identical. Character select: a soft glow on the goblet and windows, the 2D frame crisp; pause: the panel unchanged; loading picture and movies unchanged. Hidden for 0.2.0 because during the campsite's opening explosion (world steps 1-120, HUD on screen) the renderer reports it ran in 554 of 600 frames while every shot is identical to Off (mean difference 0.00): the scene detector picks a surface that is not shown, and a later switch to the real scene (visible at step 300: 9% of pixels) can pop in at full strength. A detector limit of the shared post code (choosing the scene by votes alone), filed as a later shared item; the setter call stays in |
| Master Volume | 100% | proven (shared) | logic identical at 0% |
| Vibration | On | proven (shared) | logic identical Off |
| Skip Logo Movies | Off | proven | 2026-12-23: the logo movies are left out and the title comes at once, in every scripted run |
| Skip Cutscenes | Off | proven | 2026-12-23, the campsite's movie: a press of Back 1.4 s and 5 s into it or of Start ends it and the level loads; Back held from before it for 20 s does not; No level movies leaves it out |
| Keyboard | On | proven (shared) | the kit's map |

## 4. Other checks

- **Streaming while walking** (2026-12-22, run `wk`, S2c stick steps): the load queue `[0x422634]` was busy only during
  the level load (102 untimed passes, 1 timed at the first frame of play) and never in 65 s of walking, turning and
  taking fire damage in the campsite. Stick up (`ly=32767`) walks Harry forward.
- **Run-to-run differences:** 2 of about 14 seeded runs took another branch at campsite step 2 (two Havok bodies). It goes
  with the length of the front end: in 23 step logs the 20 runs that start the campsite at the same game tick are identical,
  the 3 that start it earlier branch. The tick number itself is not the cause (shifting it alone gives no branch); what
  the front end leaves behind, and why its length varies, is not known. All comparisons above are within the common branch.
