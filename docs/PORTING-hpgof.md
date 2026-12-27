# How the port was made: Harry Potter and the Goblet of Fire

**Status:** version 0.2.2. The first levels were played, to the lessons and the forest; the Triwizard tasks are not tested.

Each problem of this port, its cause, the fix as it is in the code, and the lesson. Facts about the game's program are for
the USA disc only. Short facts and addresses: [game notes](games/hpgof.md). Settings rows: [settings audit](settings-audit-hpgof.md).

## 1. The game

- **Disc:** `default.xbe` of 3,371,008 bytes, SHA-1 `494e91e24b789a2f87698d7b987b7b44a20301aa`, title id `0x45410077`, XDK 5849,
  entry `0xF3863`, 13 sections. All stored section digests match their data.
- **Sections:** `.text` at `0x11000` (2,632,484 bytes on disc, `0x282B24` in memory), `XGRPH` `0x293B40`, `D3D` `0x295BE0`,
  `D3DX` `0x2A9700`, `DSOUND` `0x2A9D00`, `XPP` `0x2B30E0`, `.rdata` `0x2BADA0`, `.data` `0x305D60`, `DOLBY`, `$$XTINFO`,
  `$$XTIMAGE`, `$$XSIMAGE`, `.XTLID`. The installer checks them (`games/hpgof/game.json`, `mac/xbe_check.py`).
- **Engine:** RenderWare, as the RenderWare Studio game framework (`RWS::`, `RenderWare::ClassFactory`, stream `.str`
  files) on top of EA UK's own packages, not the classic RenderWare scene graph (no `RpWorld`, `RpClump`). Packages:
  `eauk_shadercore` and `eauk_renderframework` (rendering), `eauk_lion` (effects), `eauk_rcmp` (VP6 video),
  `eauk_gameframework`, Havok (`hkWorld`), Apt 0.19.03 (menus and HUD), RealCore 6.27. It is not the engine of the other
  Harry Potter games: take no addresses or hooks from them.
- **Data:** `data.big` holds the `.str` streams and `English/`; `music.big` 38 `.mus`; `movies.big` 21 `.vp6` videos,
  21 `.asf` sound tracks and 13 `.stf` subtitle files; `speech.big` 149 `.sdt`.
- **Movies** are decoded by the game's own code on the CPU, so the port needs no video decoder of its own.
- **Missing files that are normal:** `DEBUG.ON`, `audio\patch\map.txt`, `contentmeta.xbx`, the `.stf` of the logo movies,
  and `SaveMeta.xbx` before the first save.

## 2. Translating the program

**XDK library.** The overrides are in `games/hpgof/hooks.c`; their bodies are in `engine/src/xdk`. Each address was found
with `tools/sigmatch.py` from another program built with XDK 5849 and compared instruction by instruction:

| What | Address |
|---|---|
| `memmove`, linked twice | `0x276A70`, `0x279710` |
| D3D wait for a fence | `0x29A840` (device pointer at `0x2A6CC8`) |
| Vblank handler; PGRAPH handler | `0x2A2190`; `0x2A2700` |
| Load the DAC palette | `0x2A01D6` |
| DirectSound DSP command | `0x2AC1C2` |
| AC'97 reset | `0x2B1BBB` (NABM table `0x2B2808`) |

**Instructions the game needs from the lifter.** All `cmpps` and `cmpss` predicates, `ldmxcsr` and `stmxcsr`, SSE2 word
operations on XMM registers (a 16-bit loop at `0x26FA90`), `pxor`, `pand`, `por` on XMM registers, `sqrtps`, `rsqrtps`,
`rcpps` in all four lanes, and MMX `pmulhuw`. Tests: `engine/xboxrecomp/tools/recomp/test_lifter_sse.py`.
Lesson: a missing instruction can be silent. Some of these did nothing instead of failing.

**A seed inside an instruction.** A function at `0x1B2F0` follows a switch's byte table. The table was decoded as code, so
the seed looked like "mid-instruction" and was refused; the function stayed a stub. Fix: a seed that a run or a review
vouches for is decoded again (`_place_seed` in `engine/xboxrecomp/tools/disasm/disasm.py`).

**Seed tools.** `tools/stubcheck.py` (no stub may be real code), `tools/immscan.py` (functions named only by an immediate),
`tools/seed_icalls.sh <run log>` (indirect targets seen in a run), `tools/seedcheck.py` (check one address),
`tools/switchaudit.py`. `tools/ptrscan.py` lists data words that point at code without a function; it is too noisy to seed
from without review. The seeds are in `games/hpgof/seed_functions.json`, each with its reason.

**Left unimplemented:** data decoded as code, `in al, dx` at `0x2A220D` (D3D reads which field the TV shows), `out dx, al`
and `wbinvd`.

## 3. Faults while starting

**3a. A crash in the event dispatcher.** `sub_000973A0` walks a handler list; a node of list `0x4302B8` held the handler
`0xFFFFFFFD`. Cause: a wrong seed, not game code. `0x8FFF0` is the head of a loop inside `sub_0008FFD0`. The seed cut the
function in two. A conditional jump into the second half (`je 0x90013`) became a call to a stub that only did `ret 16`, so
the epilogue's four pops were lost and `esi` came back as 1 much higher up the call chain.

- Fix: 118 seeds that lay inside a function were removed. A conditional jump into another function's inside now becomes an
  alias entry, never a stub (`_pass_cond_branch_orphans` in `engine/xboxrecomp/tools/disasm/functions.py`, test
  `test_cond_branch_alias.py`). `tools/stubcheck.py` counts `ret N` stubs and tells harmless alias back-edges from real gaps.
- How it was found: temporary hooks that checked the handler, then the saved registers and the stack around each callee.
  A callee that returns with a wrong `esp` is the frame of the bug.
- Lesson: seed only functions that sit in gaps, never inside a function.

**3b. A crash in the movie player some seconds after the start.** It appeared once the kernel's timers worked. Cause: the
timer callback `0x1EE939` (a `jmp` to `0x1F0D60`) sits right after a `ret 4`, so the translator folded it into the function
before it, and the indirect call to it was skipped. The call site `0x1D4DDB` (in `sub_001D4D95`) pushes two arguments that
the **caller** pops two instructions later. The skip treated it as a callee that pops, so `esp` ended 8 bytes high and the
game read a vtable address (`0x2C1880`) as its clock object.

- Fix: `tools/immscan.py` also takes targets after `ret N`. `0x1EE939` and more callbacks are seeds. The call site is on a
  list of checked sites (`games/hpgof/icall_caller_pop.json`), where a skipped call pops only its return address. The list
  names the SHA-1 of the program it was checked against; the lifter refuses another program.
- Lesson: whether the caller pops cannot be told from the code. List each site after reading it.

**3c. An empty menu frame after Start.** Cause: the save-scan thread routine `0xECE51` had no function. Fix: a seed.

**3d. A pad that was plugged in too early was never opened.** The pad manager's `XGetDevices` call (return address
`0x1D9E01`) stores the result at `0x439C64`, which nothing reads. Fix: that one call goes through
`xdk_xapi_get_devices` (`sub_002B409D` in `hooks.c`).

**3e. A GDT write.** XAPI `0xFA9F0` writes a code segment into the GDT, which the Mac does not have. It is replaced by a
function that logs once and does nothing.

**3f. The picture was a third too wide.** The runtime answered that the TV is 16:9. Fix: `XGetVideoFlags` (`0xF4929`)
answers without the widescreen bit (`hooks.c`). The game's own 16:9 mode draws the same 4:3 view and stretches it; section 6
has the port's wide picture.

## 4. The clock

**How the game keeps time.** The main loop (`0x9AB30`) has no sleep and no vblank wait: loader steps (`0xCDB00`), then the
clock pump `0x48870`. The pump reads milliseconds through `0x486F0` (`GetTickCount` minus an epoch) and runs at most one
50 ms world step and one picture per pass. A picture is due every 1/59.94 s. A late pass drops the missed steps. So the world
moves 20 times a second whatever the picture rate, and 60 pictures a second are the game's own speed. A lower frame rate
would only show fewer pictures, so there is no frame rate setting.

**Havok.** The world step `0x217D90` always gets 0.05 s. It sets `MXCSR.FZ` around each step, so the lifter applies
flush-to-zero for this game (`SSE_FZ=1` in `games/hpgof/lift.env`).

**The step lock** (`games/hpgof/clock.c` on `engine/src/common/steplock.c`):

- Time moves one NTSC vblank (1001/60 ms) per picture of the game's frame end `0xA7980`.
- `GetTickCount` answers lock time only where it decides the game's state: the pump and the menu script's reads. Loading and
  audio threads read the Mac's clock.
- A pass with no step and no picture would freeze the time, so the lock then jumps to the next step's deadline. Not while a
  load is queued (`0x422634`): loading runs at the Mac's pace.
- The 100 Hz counters (`0x438BA8`, `0x438BAC`: movie clock, sound time, pad time stamps) follow the lock. The timer thread
  that counts them is parked.
- The movie player waits in a busy loop (`0x6BFA8` to `0x6BFC1`); each poll moves the lock to the next 100 Hz tick.
- The sound sequencer's time-stamp reads (`0x48C80`, `0x48FF0`, `0x49060`) read the lock's counter, because the end of a
  sequence decides on which step a scripted thing changes.
- After 2 s without a picture or a wait, the lock follows real time, so no wait can hang.

**The game slowed to about 40 fps when nobody saw its window.** Cause: macOS App Nap. Fix: the game asks for full speed
while it runs (`apple_no_app_nap` in `engine/src/apple/apple_window.m`). Lesson: test the installed app, not only the build
started from a terminal.

**Limits of the proofs.** A replay compares the game's state per world step.

- Do not compare the 100 Hz counters or the audio random generator between runs: the sound library paces itself by the
  Mac's clock. In a long recording, two draws of one render pass (from `0x157EF0`, on the main thread) can land before or
  after the step's log line; the next step is equal again. The cause of that is not found.
- The campsite level depends on the step it starts at. A few runs with the same input took another branch; what makes the
  front end longer is not known. Compare only runs that start the level at the same step.
- The logo movies follow the sound's clock. Set `HPGOF_SKIP_LOGOS=1` in proof runs.
- `HPGOF_SEED` fixes the random state at a level load and moves the 100 Hz counters to a round number, because fire and
  particles follow them.

## 5. Movies

**Facts.** The opener `0x68080` takes the manager `[0x37AD14]` and a name such as `AVea.VP6`, and returns early when a movie
is already there. The update `0x6BEF0` gets the player; a movie plays while its byte `+0x49` is 1. Every movie on the disc is
VP6 at 25 pictures a second, so on a 60 Hz screen pictures stay for 2 or 3 refreshes, as on an NTSC Xbox. After the Warner
Bros. logo the game holds its picture for some seconds by its own timer. The game has no skip of its own: A and Start do
nothing in the campsite movie.

**Skip** (`games/hpgof/tweaks.c`, rules in `movie_logic.h`, test `games/hpgof/tests/test_movies.c`):

- **Left out:** the opener returns without a player, which the game sees as "no movie". This is used for the logos and, with
  the last choice of Skip Cutscenes, for the level movies.
- **Ended by a press:** the skip leaves exactly the state of the movie's own last picture (`+0x48 = 1`, `+0x49 = 0`,
  `al = 1`). The game's cleanup then runs once.

**5a. The loading screen never ended after a skipped movie.** Cause: the skip called the cleanup (`0x6BE60`) itself, and the
movie's owner released the player a second time. It depended on timing. Fix: set the end state only, never call the
cleanup. Calling the movie object's stop is not an option: it only pauses. Lesson: end a thing the way it ends by itself.

**5b. A Start held since before a movie ended it.** The settings menu's chord guard passes a press on 120 ms late, so an
old press looked new. Fix: the first ten looks only note what is held. Start and Back together never skip. Left: a press
made in those first ten looks does not end the movie.

**5c. The logo movies froze for about a second.** The game showed new pictures, but the screen did not change. Cause: a
movie is a 512×512 linear texture, and the texture cache checked it by samples only, which a dark slow picture did not
change. Fix: a linear image is hashed in full at its first use in a frame (`mu_tex_check` in
`engine/xboxrecomp/src/nv2a_metal/mtl_util.c`). Lesson: a sampled hash misses small changes in pictures that the CPU writes.

**5d. The first pictures of a movie sat in the top-left corner** right after the switch to full screen. Cause: the renderer
laid out by the layer's size, which was still the window's, while the drawable was already the screen's. Fix: it lays out in
the drawable's own size (`engine/xboxrecomp/src/nv2a_metal/mtl_render.m`). Scripted runs render offscreen and cannot show
this.

**5e. A movie could stop:** it stands still, without sound, and the game does not go on. Not seen in normal
play of this port.

- Cause, in the shared sound chip code (`engine/xboxrecomp/src/apu/apu_vp.c`): the chip's thread walks the list of voices and
  reports one that is off, at the end of its frame. DirectSound believes the report and takes the voice out of the list. A
  voice that the game switched on in between was reported too: it was taken out while it should play, and the movie, timed
  by that voice, stood still.
- Fix: the voice is looked at again right before the report, and no method of the game comes between the look and the
  report. Test: `engine/tests/test_apu_idle_report.c`.
- Evidence, test builds that hold the moment open (3 ms while a voice is switched on, 9 ms before the report), 12 starts
  each: without the fix 5 stopped in the first movie; with it 0. With the fix, 13 starts through the movies, with and
  without button presses: none stopped. A play-test recording of 12,374 steps gave the same game state with and without
  the fix.

## 6. The wide picture

The game draws 640×480 (4:3). For 16:9 and Screen the renderer shows it at that shape and the port asks the game for a wider
view: the height stays, more shows at the sides (`games/hpgof/view.c`).

**One constant.** The render camera's update `0xB7B80` copies the 4/3 at `0x2C6D5C` into each view (`view+0x328`, stored by
`0xCF260`). The culling planes (`0xCF8F0`) and the projection (`0xAF460`, from `0xB7610`) are both made from that field. The
port widens the constant only. The camera of the game's logic (`[0x338A50]+0x3C0`, which picks entities and events) and the
director's field of view are not touched.

**6a. Squeezed picture, objects missing at the edges.** A crate in the campsite and the classroom windows came and went near
the left edge. Cause: the port itself widened the constant **and** the projection's argument. The picture covered
4:3 × w × w and was squeezed into 4:3 × w, while the culling covered 4:3 × w. Fix: widen the constant only.

- Proof: a play-test recording of 11,235 steps, replayed at Screen and at 16:9, gave the same game state as the recording.
  In the classroom the old picture showed sky through a missing wall and lacked a chair at the left edge; the fixed one has
  both.
- Lesson: find every reader of a value before you widen a second one.

**What stays.** The scenery was built for a 4:3 view. In one place in the forest the ground ends inside the wide picture, and
the light veil at the end of the classroom level stops short of the left edge. Pictures drawn into a texture of their own
(view flag 8, set at `0x1A5B30` and `0x15F6A0`) would get the wide aspect and look narrow; no menu that was looked at draws
such a view.

**Flat pictures** (menus, HUD, text) have no name in the game. The CPU writes their corners as final screen positions into a
vertex ring, between the mesh begin `0xA8D30` and one of three submits (`0xA9820`, `0xA9950`, `0xA9A90`). The port moves
only the ring's copy, and picks the rule by the return address of the call that draws:

- HUD meters, in play and in the pause, go to the picture's edges;
- menus, the pause screen, popups, text boxes and subtitles stay in the 4:3 middle;
- everything else (glow and light quads, smaller targets) is left alone. Movies are shown 4:3 for ten presents after their
  last picture.

The game's own layout values stay stock. The port writes guest memory in two places: the aspect constant, and vertices the
game has just written for a mesh not yet submitted. A probe in a replay saw all calls on one thread.

## 7. What the buttons do

- **Where it comes from.** `InputMaps.xim` maps 20 logical buttons (PS2 order) to the pad: 0-7 = X, B, Y, A, White, Black,
  L, R; 8 Back; 9 and 10 = L and R again; 11 Start; 12-15 = up, right, down, left. The interface script
  (`GOF_LVL_BASE.apt`, platform `XBX`) names the icon of each action: AccioButton Y, CharmButton X, JinxButton A,
  SuperMagicButton B, AccelerateButton R, BrakeButton L; in menus ShowInfo X, CardShop Y, Accept A, Decline B, next and
  previous card set R and L. The hints in the levels name the action by number (1 accelerate, 2 charm, 3 stick, 4 jinx,
  5 Magicus Extremos, 6 brake, 7 Accio).
- **White, Black, Back.** No hint names them. The code asks for White and Black only together (`0x106820`) and in a class no
  level places (`PadComboEventSender`), and for Back only in the chord R + Black + Back (`0xFE000`). The menu says "No use
  found" for White and Black, and "Skips movies (Tweaks)" for Back: the Skip Cutscenes row listens to it.
- **Keyboard:** Return (Enter) is A only and P is Start. With Start on Return too, a jinx also opened the pause menu. The
  title screen takes Start only, so the keyboard help names P for it (`games/hpgof/tests/test_controls.py`).
- **White and Black** held in the campsite, alone and together: the game state of 1,381 world steps is the same as without
  them. The left stick in the same place changes it within a few steps, so the test sees input.
- **Right stick:** sideways the camera moves to the side, up it comes nearer; the game state stays the same.
- **Magicus Extremos** (two players by script): jinxes fill the meter, the game asks all players to press together, B held
  by both turns on the light round the three and the meter runs down.
- Not seen in a played scene: the broom's R and L.

## 8. Flat pictures that needed a rule of their own

**8a. The menus' gold frame ended in the air** in a wide picture. The frame is made of Apt shapes of two triangles
(submit return address `0x651AD`) at fixed places on the 640×480 screen: corners, plain beam tiles, a carved band in the
middle, bottom ornaments, a thin rod and the text bar. Fix (`games/hpgof/frame_logic.h`, test `test_frame.c`): corners and
ornaments go to the edges with their shape kept, the beam tiles span the whole width, the rods reach the ornaments. The beam
texture is clamped, so a longer last tile only smears the rope. The rod's picture is see-through at both ends, so the longer
rod draws its solid middle only. The title and the autosave question keep the 4:3 frame on black.

**8b. The save cards' text stood beside the tilted cards.** That text is drawn with a rotation matrix (third argument of
`0xA9A90`), so its corners are local to the matrix. Fix: move the local point so that the matrix puts it in the 4:3 middle
with the card (`frame_middle_local`).

**8c. A picked-up bean jumped sideways** on its way to the counter, because its quads were moved by the third of the screen
they were in. Fix: the bean (`0x1C1D60`) flies from the character's place in the 3D picture to the counter's place in the HUD
(`bean_x`, tested). The game's own fault stays: a bean picked up by someone behind the camera starts at a nonsense place,
because the game does not look at the "behind the camera" answer of `0x104020`.

## 9. The settings menu's pause and the controllers

Opening the settings menu in play also opens the game's own pause menu (`games/hpgof/pause.c`, rule in `pause_logic.h`,
test `test_pause.c`). The game manager `[0x338A60]` has its state at `+8`: 6 running, 4 paused, 7 to 10 and 12 loading. The
pad update `0x1DA324` calls `XInputGetState` once per pad. Start on a second pad joins a player, so the port presses Start
on pad 1's port only.

| Problem | Fix |
|---|---|
| The pause could come after the menu was closed again, or while Start was still held | each opening has a number; Start is held only for the opening that asked, and closing lets it go |
| No pause came when the menu was opened during a load or a movie, and a pause cut short by one was not tried again | the port waits for play and presses then, if the menu is still open |
| A game that takes no pause would get Start for ever | it gets 12 polls and is left alone until the menu is opened again |

## 10. Picture effects

The Bloom row is **hidden** and Off (`effects_visible` in `options.cpp`). The renderer finds the 3D scene by counting
depth-tested draws; this game draws fewer than the default, so `game.c` asks for 40 (21 while warm). During the campsite's
opening explosion the renderer reports that the effect ran, but the picture is the same as with Off: it picked a surface
that is not shown, and a later change to the real scene can make the glow appear at once. Lesson: a scene detector that goes
by votes alone needs proof in every kind of scene before a row is shown.

## 11. Updating from 0.1.0

0.1.0 kept the game's saves in the data folder (`UDATA`, `TDATA`) and wrote `settings.ini` with other keys. Rebuild moves the
saves to `saves/xboxrecomp` without overwriting, and carries over the settings the player had changed
(`games/hpgof/installer/migrate.sh`, `migrate_settings.py`, test `games/hpgof/tests/test_migrate_settings.py`).

| Problem | Fix |
|---|---|
| A settings upgrade run a second time overwrote what the player had chosen since | a file that already has the new keys is left alone |
| A value such as `inf` for the scale ended the upgrade | values that cannot be read are left out |
| An install that stopped before the app was swapped left an old copy of the settings, which won over later changes | while `settings.ini` still has the old form, it is the newer one (`snapshot`) |

Known and left: a settings upgrade that failed and runs again cannot tell a setting put back to its default from one never
touched, so the old value comes back.

## 12. Known limits and what is not proven

- The Triwizard tasks, the broom, the maze, the graveyard and the end of the game are not tested.
- Two players were tested by script only, not with two real controllers.
- The installer accepts a program with some changed bytes in `.text`, but the lifter needs the exact SHA-1 (3b): such a disc
  image passes the check and stops at the translation.
- After a stall of more than 2 s the step lock adds real time; a replay can leave its recording there.
- Resolution Scale above 5x and Macs other than the ones named in [troubleshooting](troubleshooting.md#known-issues) are not
  measured.
- Room echo in the sound is not computed.
- The renderer does not act on some graphics commands (243 kinds in one run). They were looked at only by their last value,
  in the levels played, where no drawing was missing. A later level may need one of them.
