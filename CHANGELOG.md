# Changelog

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

- **A new engine tree and installer**, shared with the other ports of this series and written for them. The code of other projects that
  0.1.0 carried in the game's hooks, the Mac host, the renderer and the menu is gone.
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
- **Two players:** a second controller joins at character select. Tried by script only.
- **Exit Game** waits for a save that is still being written (up to 15 s).
- Removed: the Frame Rate row (the game draws 60 pictures a second and moves its world 20 times a second, as on the Xbox; 30 fps only
  showed fewer pictures) and the Effects row (bloom and ambient occlusion could not be proven to look right in every scene).
- The game runs on a clock of its own at the Xbox's 59.94 pictures a second: the same recorded play gives the same game at every
  scale, picture shape and setting.
- Fixed: the installed game slowed to about 40 fps when macOS thought that nobody saw its window.
- Fixed in the shared engine: growing input lag at high scales; short stutters when a new effect is first seen; sound and timer races.
- The renderer needs less time per picture, most of all where smoke and fire cover the screen: 4x now holds 60 fps where the build before
  it held about 52.

## 0.1.0 (2026-11-26)

First release: the Xbox USA disc of *Harry Potter and the Goblet of Fire*, built on the player's Mac. Played by the owner from
the logos through the campsite and into Hogwarts (the Pensieve, Defence Against the Dark Arts lessons), saving and loading, with
no visual problems found. Goblet of Fire runs on another engine than the Azkaban port this tree began as (RenderWare Studio,
EA UK's libraries, Havok, VP6 movies), so only the XDK glue, the runtime and the renderer carry over. Details:
`docs/PORTING.md`.

- 60 fps (the game's own rate; it moves by real time) or 30 fps; the game's own 16:9 mode, movies kept 4:3.
- Skip Logo Movies; Skip Cutscenes (Start or Back ends a movie, which the game itself doesn't allow), or no level movies.
- Movies no longer freeze for up to a second; going full screen no longer draws the first frames in a corner.
- Known limits: two-player co-op and the later levels (the Triwizard tasks, the maze, the graveyard) not checked; the movies
  are 25 fps, so on a 60 Hz screen they move unevenly, as on the console; at 4x with ambient occlusion an M1 Max holds ~43 fps.

How it got there:

- Lifter: every SSE compare predicate, `ldmxcsr`/`stmxcsr`, SSE2 word ops and `pxor`/`pand`/`por` on xmm, 4-lane
  `sqrtps`/`rsqrtps`/`rcpps`, MMX `pmulhuw` (with tests).
- Disassembler: a jcc into another function's body becomes an alias (it was a stub that left esp wrong); a trusted seed an
  earlier pass decoded is kept. `tools/stubcheck.py` counts `ret N` stubs; 118 body-splitting audit seeds removed.
- Kernel: `NtSetTimerEx` (was a stub), periodic waitable timers, the timer type of `NtCreateTimer`.
- Metal: screenshots in scripted runs when the display is asleep.
- Tools: `seed_icalls.sh`, `ptrscan.py`, `immscan.py` after `ret N`; the crash report names the faulting host pc;
  `dmg_no_game_code.sh` samples 1024 code windows.
- Overlay: the Azkaban rows replaced by GoF's own (below).

After the owner's first play test (2026-11-26: "always 30 fps, slow pad, the first intro frames wrong"):
- The "30 fps": GoF draws at 60 and moves by the real time; the play test's 4x scale with Ambient Occlusion held only
  ~43 fps on an M1 Max (uneven frames, input lag). Default 3x or Bloom keeps 60. The Effects row now says so.
- Frame Rate row: 60 (the title's own) or 30 (every flip waits 2 vblanks; `HPGOF_FPS=30`).
- Widescreen row: GoF's own 16:9 mode (it honours the Xbox's widescreen flag: wider camera, 3D with square pixels).
  Its movies are shown 4:3 with bars at the sides instead of stretched.
- Skip Logo Movies (EA, Warner Bros.) and Skip Cutscenes: Start or Back ends a movie (GoF's can't be skipped), or
  "No level movies" leaves out the movie before and after each level.
- Metal: each frame is laid out in the drawable's own size; going full screen, the first frames filled only the top-left
  part of the screen (the EA logo).
- Dev: `HPGOF_FLIP_LOG`, `HPGOF_PEEK`, `RECOMP_TRAP_STATS`, `[movie]` log lines.

After the second play test (2026-11-26: "stuck on the loading screen" after skipping the DADA Lesson One movie):
- Skip Cutscenes ends a movie the way its last frame does (ended flag set, playing cleared, the update not run).
  The first version ran the player's teardown itself and the movie's owner then did it again: a timing-dependent
  hang on the loading screen. Checked: DADA Lesson One and the campsite, skipped early and late, both load.
- Movies froze for up to a second and jumped on (the EA and WB logos most): the renderer noticed a changed texture
  by hashing 256 sampled dwords, and the VP6 frame (a 512x512 linear texture) changed mostly where none was sampled.
  Linear textures are now hashed in full. Checked by screenshots every 0.2 s: every logo frame moves; levels keep 60 fps.
- The movies are 25 fps (every movie on the disc): on a 60 Hz screen frames alternate 2 and 3 refreshes, as on the
  console. The WB still after the WB movie is a timed screen of the game's (~5 s, no disc reads).

## Azkaban port, 0.1.0 (2026-11-25), history inherited from the tree this one began as

First release: the Xbox USA disc of *Harry Potter and the Prisoner of Azkaban*, built on the player's Mac. Played from the
logos and the intro movie through New Game, the Hogwarts Express (the corridor, the luggage car, the Flipendo tutorial, the
dementor) and on into Hogwarts (the Gryffindor dormitory and common room, the sixth floor, the library, the Defence Against
the Dark Arts classroom, the Marauder's Map challenge); saving and loading work. The owner's fourth play test found no issues.

- Base: the engine of the Harry Potter and the Chamber of Secrets port (sanyokkua/hpcos-xbox-port), which is the NFS
  Underground 2 port's engine (xboxrecomp, nfsu2-sw, nfsu2-ios's Apple host and Metal renderer, NFSU2Deadware's Mac
  patches) by way of the Sorcerer's Stone port. This game's facts (hidden functions, the XInput functions, the game clock,
  the cutscene manager, the movie player) from HP-POA-Xbox-Recomp and HP3-Recompiled, each checked on this disc. The game
  runs on EA UK's own engine ("Tb"), not RenderWare.
- The game: the logos and the `.mad` movies, the title, New Game, Load Game, cutscenes with speech and subtitles, free play
  with spells, the HUD and the pause menu, the game's Options, music, speech and effects. 30 fps as on the console, or 60
  fps with the game clock at real speed.
- In-game settings menu (Back + Start, F1 or Cmd+,): Display (incl. **Frame Rate**: Original 30 fps or 60 fps), Graphics
  (anti-aliasing, anisotropic filtering, bloom and ambient occlusion, gamma), Audio, Input (vibration, keyboard), Tweaks and
  Advanced. Tweaks: **Skip Logo Movies**, and **Skip Cutscenes** (on by default): press Start or Back in a cutscene; the
  ones the game lets you skip end at once, the others (almost all) play to their own end about six times as fast and
  silent, so every event in them still happens and the story goes on.
- Controller with rumble and keyboard; a radial dead zone on the sticks, and the stick's range learned per direction, so a
  pad that reaches full tilt walks and runs over the whole travel.
- Renderer work found with this game (details in `docs/PORTING.md`): the shadow fade mask and the lock-on ring (inline
  vertex batches in fixed-function mode, 2-vertex lines), per-pixel depth clamp and near-plane cull as on the console's
  chip (no rug or floor patch cut along a straight line, no flat close-up in cutscenes), the polygon-offset slope at higher
  resolutions, reflection/normal/sphere map texture coordinates, subtitles (palette textures rewritten in place are
  uploaded again), the cutscene models' skin colour, Options text without stray "(" glyphs, shaders compiled as Metal 3.0
  (a first-seen effect no longer stalls the frame for half a second).
- Game fixes: the dormitory trunk search no longer hangs (8 functions reached only through state tables are lifted, found
  by the new `tools/immscan.py`); the console's NTSC video region is reported.
- Everything the port is built from is in the repository (`engine/`): no download at build time.
- The app keeps everything in `~/Library/Application Support/Harry Potter Prisoner of Azkaban`; logs in `logs/`.

Known limits: 4:3 only (no widescreen); the USA disc only (no PAL); at 60 fps HP-POA-Xbox-Recomp's lip-sync and ledge-step
fixes are not ported; specular lighting is not computed; character shadows' strength not compared with a console.
