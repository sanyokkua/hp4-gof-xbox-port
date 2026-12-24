# GoF port log

Harry Potter and the Goblet of Fire (Xbox, USA), step by step: the decisions and what went wrong. The Azkaban port's log is
[archive/PORTING-poa.md](archive/PORTING-poa.md), its hook list [archive/hp-poa-hooks.md](archive/hp-poa-hooks.md).

**Current state (2026-12-24):** 0.2.1 carries the porting kit's shared code (section 12); the owner's last play test found no fault. Sections 0-6 are the log of
0.1.0 (its engine, hooks, menu and file names; that tree is gone), sections 7-11 are 0.2.0's,
section 12 is 0.2.1's. Open: two players with real
controllers, the later levels, in-engine cutscene skip (not offered).

## 0. The import (from hppoa-xbox-port 8da71b2)

This tree began as a verbatim copy of `hppoa-xbox-port` at `8da71b2` (Prisoner of Azkaban, v0.1.0), in one commit, so that
the Azkaban port's engine, renderer and runtime fixes come along. The next commit renames it:

- **Names:** `HPPOA_` to `HPGOF_` (environment variables, macros), `hppoa` to `hpgof` (the binary, the CMake project and target
  `hpgof_recomp`, `overlay/hpgof_options.c`, `hpgof.log`, the bundle ids `io.github.sanyokkua.hpgof` and `.hpgof.installer`, the
  icon), "Harry Potter Prisoner of Azkaban" to "Harry Potter Goblet of Fire" in code, scripts and installer, and the player folder
  `~/Library/Application Support/Harry Potter Goblet of Fire`. The repository link is `sanyokkua/hp4-gof-xbox-port`. The engine's
  `NFSU2_` and `RECOMP_` variables and CMake options are unchanged.
- **Disc facts** (from `game/extracted/default.xbe`, USA): size 3,371,008, SHA-1 `494e91e24b789a2f87698d7b987b7b44a20301aa`,
  title `0x45410077`, XDK 5849, entry `0xF3863`, 13 sections (all stored digests match their data: a pristine image).
  `.text` `0x11000` (2,632,484 raw, `0x282B24` virtual), `XGRPH` `0x293B40`, `D3D` `0x295BE0` (`0x13B04`), `D3DX` `0x2A9700`
  (`0x5E8`), `DSOUND` `0x2A9D00` (37,220 raw, 37,844 virtual), `XPP` `0x2B30E0` (`0x7CB0`), `.rdata` `0x2BADA0`, `.data` `0x305D60`,
  `DOLBY`, `$$XTINFO`, `$$XTIMAGE`, `$$XSIMAGE`, `.XTLID`. Applied in `engine/src/region_profile.h`, `mac/xbe_check.py` (title id and
  the section digest table), `tools/stubcheck.py` (code range `0x11000..0x2BAD90`; bytes past a section's raw data and the gaps count as
  data), `tools/difftest.py` (default entry), `engine/xboxrecomp/src/kernel/kernel_bridge.c` (fallback title id).
- **The disc's files** are `.big .str .mus .vp6 .asf .stf .sdt .int` plus `default.xbe`; `tests/dmg_no_game_code.sh` and
  `tools/publish_check.sh` refuse them (the two lists are kept the same).
- **Not done on purpose:** `engine/src/recomp_manual.c` and `engine/src/overlay/hpgof_options.c` only had names changed (the hooks are
  Azkaban's addresses and are to be rewritten); `engine/config/seed_functions.json` is empty; `engine/tools/patch_gen.py` has no fixes;
  the Azkaban screenshots were deleted.

## 1. What GoF is (research, 2026-11-25)

- **Not PoA's engine.** The owner's table said RenderWare for PoA and GoF; PoA turned out to be EA UK's own engine. GoF *is*
  RenderWare-based, but as the **RenderWare Studio game framework** (`RWS::`, `RenderWare::ClassFactory`, `RWS_DESIGN_LEVEL`, stream
  `.str` files, "Core built at Aug 12 2004") on top of EA UK's own packages, not the classic RW Graphics scene graph (no `RpWorld`,
  `RpClump`, `Rt*`): `eauk_shadercore` / `eauk_renderframework` (rendering, `.xsh`/`.xpm`), `eauk_lion` (effects, particles,
  post), `eauk_rcmp` (VP6 video), `eauk_gameframework`, Havok ("Havok Prime", `hkWorld`), Apt 0.19.03 (PoA: 0.14), RealCore 6.27
  `big_vfs`. Debug path `D:\Dev\GOF\goblet_of_fire\executables\gof_runtime\...\gof_runtime_f.exe`.
- PoA's "Tb" is EA UK's **audio library** (`TbFile`, `TbSoundManager`, `MapStreamer`, `CBank`); GoF has a newer copy. That and Apt
  are the only shared non-SDK code: about 2-4% of `.text` matches PoA, all SDK/CRT/audio. **No PoA game hook carries over.**
- **Disc:** 5 files. `data.big` (152 RenderWare `.str` streams named by GUID, `RWS_GlobalFolder.str`, `English/`), `music.big`
  (38 `.mus`), `movies.big` (21 `.vp6` EA VP6 video + 21 `.asf` EA audio + 13 `.stf` subtitles), `speech.big` (149 `.sdt`).
  Movies are decoded by game code on the CPU (ON2 VP6 6.1.0.5 in the XBE): no host decoder needed, only speed.
- **References** (facts only, shallow clones in the ignored `upstream/`): no GoF recomp exists. Closest: MiddleDucky
  HP-POA-Xbox-Recomp (EA, XDK 5849, a newer xboxrecomp lifter), TGP482 007FRWL- and BLACK-XBERecomp (EA, XDK 5849, Havok),
  sp00nznet burnout3 (Criterion RenderWare on xboxrecomp; `docs/boot.md` lists 23 root causes), elpetese black-macos-recomp. Lessons
  taken: all SSE compare predicates (Burnout 3 lost its world to a missing `cmpltss`), x87 precision control, Havok at 60 fps needs
  the world step and `tau` scaled, vblank-paced video, the field-parity port.
- PC version: a different build (D3D9, `gof_f.exe`); the community "HP4 Modern Fix" is a d3d9 wrapper (aspect, FOV, fps), so no
  addresses carry over. TCRF's GoF pages carried prompt-injection text: not used.

## 2. XDK glue and the first lift

- **XDK 5849 glue** found with `tools/sigmatch.py` against PoA's XBE (`xdis.py` side by side, identical apart from addresses):
  memmove `0x276A70`/`0x279710`; BlockOnTime `0x29A840` (device `0x2A6CC8`); vblank `0x2A2190`; PGRAPH `0x2A2700`; DSP post
  `0x2AC1C2`; AC'97 reset `0x2B1BBB` (NABM table `0x2B2808`, lock `0x2A9D30`/`0x2A9D52`, re-arm `0x2B19C5`); XInputInit `0x2B33CC`
  (type records `0x2B30E4..EC`, gamepad type `0x2B3194`), Open `0x2BAC47`, Close `0x2BAC9D`, GetState `0x2BACA9`, SetState
  `0x2BAD1C`. GoF does not link `XInputGetCapabilities`. PoA's game hooks (clock, cutscenes, movies, Apt, dev aids) were removed.
- **Lifter gaps GoF reaches** (all were `RECOMP_UNIMPL` or a bare comment): `cmpltss` x10 and `cmpnleps` x16 (now every
  `cmpps`/`cmpss` predicate, `XMM_CMPSS`), `ldmxcsr`/`stmxcsr` (`g_mxcsr`; GoF toggles FZ around a Havok call), SSE2 word ops on
  xmm (`movdqa`/`movdqu`/`paddw`/`psubw`/`pmulhuw`/`psraw`, a 16-bit loop at `0x26FA90`), `pxor`/`pand`/`por` on xmm (were no-ops),
  `sqrtps`/`rsqrtps`/`rcpps` (low lane only before), MMX `pmulhuw`. Tests in `tools/recomp/test_lifter_sse.py`. The other 89
  unimplemented sites are data decoded as code (`in`, `arpl`, `bound`...) apart from `in al, dx` at `0x2A220D` (D3D reads port
  `0x80C0`, the field parity) and `wbinvd`.
- **Disassembler fix:** a trusted (observed) seed whose address an earlier pass had already decoded was rejected as
  "mid-instruction" (`decode_at` answers 0 there). GoF `0x1B2F0` (a function right after its neighbour's switch byte table, called
  from three places) stayed a stub. `tools/disasm/disasm.py` now keeps it.
- **Seeds:** stub audit rounds (79 + 40 + 4 + 1), `immscan` (5), runtime ICALL targets (`tools/seed_icalls.sh <run.log>`: D3D's
  function table at `0x2A4878` had three entries the static pass missed, `0x27A301` follows a no-return call). `tools/ptrscan.py`
  lists data words that point at unlifted code; too noisy to seed from blindly (review only).
- Lift 105 s, build ~20 s; 17,880 functions. (The stubcheck figure here was wrong: see section 3.)

## 3. First boots

> 0.1.0. Names, files and rows here are of that version; 0.2.0 replaced them (section 10).

- XAPI init, `TDATA`/`UDATA` `45410077`, threads, D3D device (GPU semaphore at `0x83250000`), APU, then `\Device\CdRom0\data.big`,
  `speech.big`, `movies.big`, `music.big`, `audio\patch\map.txt`, `DEBUG.ON` (absent on the disc too). The RWS message system
  registers its string-hashed events (`iMsgStartSystem`, `SimManager_Unload`, `AudioGUIEvent`, ... map `0x37BFAC`, FNV in
  `sub_000974D0`).
- **Fixed: crash in the event dispatcher** `sub_000973A0` (walks a handler list and calls `handler->vtbl[1]`): a node in list
  `0x4302B8` (`iMsgRunningTick`) held handler `0xFFFFFFFD`. Cause: a bad seed, not game code. The stub audit had seeded
  `0x8FFF0`, the loop head of `sub_0008FFD0` (after a `lea esp,[esp]` pad), which split it; its `je 0x90013` into the second half
  became a call to a stub that only did `ret 16`, skipping the epilogue's four pops. Up the chain `sub_00070EC0` came back with
  esi = 1, `sub_00040ED0` computed `this - 4` = `0xFFFFFFFD` and `LinkMsg`'d it (`sub_00097370` -> `sub_000971C0`). Found with
  temporary hooks: a bad-handler check in `sub_000971C0`, then callee-saved and esp-delta checks around callees (a callee that
  returns with esp off is the bug's frame).
  - **Disassembler fix:** a jcc into another function's interior now becomes an alias entry (as a jmp already did), never a stub
    (`tools/disasm/functions.py`, `_pass_cond_branch_orphans`; test `tools/disasm/test_cond_branch_alias.py`).
  - **Seeds:** 118 of the 123 stub-audit seeds lay inside a function body and split it (the audit had counted only "not detected"
    stubs, not the `ret N` stubs the splits made). Removed; the 5 in gaps stay. `tools/stubcheck.py` now counts `ret N` stubs,
    tells alias back-edges (harmless unless the alias runs) from real gaps, and says never to seed inside a body.
  - Now: 240 s boots, no crash, no unresolved ICALL; the title screen ("Press START") from ~60 s on. The test script cannot
    press pad buttons yet, so the run stops there (next: a scripted Start press, or a play-test).
  - Seeded from runs: `0xDA900` (after int3 padding, inside `sub_000DA7E0`'s measured end), `0x272D35`, `0x273426` (after a ret).
- **Fixed: crash in the movie player ~15-25 s in** (`sub_000DAF60` + 148, guest VA `0xE8560974`), once `NtSetTimerEx` worked
  (b2493a3) and the 100 Hz tick thread ran its timer callbacks. Cause: a missed seed. The callback `0x1EE939` (`jmp 0x1F0D60`,
  registered at 100 ms by `push 0x1EE939` at `0x1EEA7A`) sits right after a `ret 4`, so the static pass folded it into
  `sub_001EE92F` and `immscan` (which only looked after `cc`/`c3`) missed it. The unresolved ICALL at `0x1D4DDB` (in
  `sub_001D4D95`, run on the main thread too) was skipped with esp put back before the two pushed args, but the caller cleans up
  with `pop ecx; pop ecx` two instructions later (not `add esp` at the return address, which is all `recomp_icall_skip_esp`
  recognises): esp ended 8 bytes high, `pop esi` took a stack word, and `sub_0006BEF0` used `0x2C1880` (a vtable) as the clock
  object -> clock -420,000 ms -> wild stream pointer. Not the timer code: it was right; it only made the callback run.
  - `tools/immscan.py` now also takes targets after `ret N`. New seeds: `0x1EE939`, `0x23A4E0` (after `ret 8`), `0x89960`,
    `0x115580` (after int3 padding, swallowed by bogus starts `0x89802`/`0x115532`: `mov edi, edi` + switch-table data), and
    `0xECE51` (observed: the save-scan thread routine after Start; without it the menu frame stayed empty).
  - Now: EA, WB logos, GoF logo, "Press START" at ~20 s (was ~60 s), attract movie; `RECOMP_PAD_SCRIPT` Start + A + A reaches
    the campsite level (in game, HUD, a creature fight) with no crash and no unresolved ICALL.
  - The `AVea.stf` open failure (0xC0000034) is normal: movies.big has no subtitle file for the logo movies.
  - The tick runs at ~88 Hz, not 100: the thread re-arms a one-shot -10 ms timer after each wake, so host wake latency adds to
    every period. The clock is audio-synced (`obj+0x4C` offset absorbs it); revisit only if game speed looks off.
- Dev aid: the crash report now prints the faulting host pc (`[CRASH] ... host pc = sub_X + off`); a leaf or tail-called lifted
  function has no frame in the backtrace, which otherwise names its caller.

## 4. Verification and the first DMG (2026-11-25)

> 0.1.0. Names, files and rows here are of that version; 0.2.0 replaced them (section 10).

- **Scripted play-through** (frozen binary, 9 runs, ~1 h 45 min, shots in `build/t/verify_shots/`): EA/WB/GoF logos and the
  attract movie (VP6 512x512, 25 fps as authored), title, profile and character select (3D models), main menu, Load Game,
  the campsite level for several minutes (fire, smoke, embers, the explosion, blob shadows, HUD, spell effects; no flicker,
  z-fighting, stretched polygons or bad textures in consecutive shots), death and Retry, pause menu, the game's Options
  (Vibration, Subtitles, Autosave), Quit to the Great Hall. Logs: 0 unresolved ICALLs, 0 crashes, 0 shader errors; only the
  benign `[UNIMPL]` sites (`in al,dx` `0x2A220D`, `out dx,al` `0x29D904`, `wbinvd` `0xA799E`/`0x2A0F24`); 124/124 kernel
  imports. Missing files are all expected (`DEBUG.ON`, `audio\patch\map.txt`, `contentmeta.xbx`, logo/attract `.stf`,
  `SaveMeta.xbx` before a save). 58-60 fps in menus and gameplay at 3x scale; movies at their 25 fps.
- **Aspect fixed:** the runtime answered a 16:9 TV by default; GoF ignores the flag and draws 4:3, so the presenter
  stretched the picture a third wider (the A icon measured 1.32:1). `engine/src/main.c` now defaults `RECOMP_WIDESCREEN=0`.
- **Overlay:** the Azkaban port's Frame Rate, Skip Logo Movies and Skip Cutscenes rows were dropped (their hooks were PoA's).
- **DMG:** `tools/make_dmg.sh` -> `build/dmg/Harry-Potter-Goblet-of-Fire-0.0.1.dmg` (5.0 MB). `tests/dmg_no_game_code.sh`
  passes; its code-window sample was raised from 64 to 1024 because a 16 KB `.text` slice slipped through (a 12 KB slice now
  fails). Clean install from the DMG in a throwaway HOME (`HPGOF_NO_UI=1`, the USA ISO): 3 min 10 s, the app runs to the title.
- **Not verified by script:** past the campsite fire (the AI walks into it), other levels, the Pensieve, saving after a level
  and loading it, two-player Join, in-engine cutscenes, audio by ear (the title screen is silent in the logs: check), LB/RB
  and the stick range with a real pad.

## 5. Play test 1 and the tweaks (2026-11-26)

> 0.1.0. Names, files and rows here are of that version; 0.2.0 replaced them (section 10).

The owner played from the title through the campsite level, saved, and reached the Pensieve and the DADA lesson: "in
general everything is ok". Reported: always 30 fps, slow pad, floating beans not smooth, the first intro frames wrong.

- **The "30 fps" was the settings.** `HPGOF_FLIP_LOG=1` (flips a second) shows 60/s in menus and levels: GoF asks for a flip
  every vblank (Present's trap word `6B000121`, interval 1), and the Azkaban port's 2->1 rewrite never fired. The owner's
  settings (4x scale + Ambient Occlusion) held 42-44 fps in the Great Hall (3x + AO and 4x + Bloom: 60). Uneven 60/30 frame
  pacing is what felt like 30 fps, slow input and jerky beans. Not the trap handoff (`RECOMP_TRAP_STATS=1`: ~490 traps/s,
  0.02 ms each). A smaller AO buffer at 4x did not help (reverted): the extra cost is the whole AO path at 2560x1920.
- **The game clock follows real time.** Forcing 30 fps (`HPGOF_FPS=30`: the trap rewrite 1 -> 2 vblanks) leaves the Great
  Hall camera at the same place at the same moment as at 60. So 60 is the title's own rate; no clock or Havok hook needed.
- **Widescreen:** `sub_000A3E80` sets the camera aspect `0x30DAA0` to 16/9 (`0x2C5308`) when the present flags carry
  `D3DPRESENTFLAG_WIDESCREEN` (`0x10`), else width/height. With `RECOMP_WIDESCREEN=1` the 3D is right (square pixels in the
  renderer); menus and the HUD are 4:3 art stretched, as on a 16:9 Xbox. The 0.0.1 note "GoF ignores the flag" was wrong
  (judged by a HUD icon, which stretches either way). Movies are 4:3 pictures: `sub_0006BEF0` (the VP6 player's update,
  `[this+0x49]` = playing) bumps `recomp_movie43_draws`, and `present()` shows those frames 4:3 for 10 frames after the last.
- **Movies:** `sub_00068080` (thiscall, `ret 0xC`; video name with extension, e.g. `AVea.VP6`) opens
  `Movies/<language>/<name>`. Disc movies: logos `AVea`, `AVwbie` (`AVGofLogo` not played at boot), level movies
  `AV<level>Intro/Outro`, `AVAttract`, `AVHarry/Hermione/Ron`, `AVReward`. Returning before the player starts is what a
  missing movie does; the boot and the campsite go on. GoF's movies can't be skipped (A and Start do nothing in the 40 s
  campsite intro), so Skip Cutscenes clears `[this+0x49]` on a fresh Start/Back press: the player's own end path
  (`0x0006BF92`), its stop `sub_0006BE60` releases the decoder and the sound.
- **First intro frames in the top-left:** `present()` read `drawableSize` before `nextDrawable`; going full screen the drawable
  is already the screen's size while the size read is the window's. Now laid out in `target.width/height`. Only visible on a
  real display (scripted runs render offscreen): check in the next play test. Backport candidate (same renderer everywhere).
- **Rows:** Display: Widescreen, Frame Rate (both at start); Tweaks: Skip Logo Movies, Skip Cutscenes (Off / Start or Back /
  No level movies). Checked in scripted runs: logos skipped (title at ~10 s), campsite movie skipped by setting and by Back,
  16:9 + 30 fps + skips into the level and the pause menu, overlay pages by screenshot.
- Not done: in-engine cutscenes (short camera scenes; not checked whether Start skips them), level outro movies (need a
  finished level).

### Play test 2 (2026-11-26)

"No visual issues; gameplay as I remember it." Reported: the EA/WB logos "stuck or wrong", and a hang on the loading
screen at the end.
- **The hang:** after the campsite (intro and outro skipped), the owner chose DADA Lesson One (slot 2) and pressed Start ~1 s
  into `AVdadaIntro`; the loading screen then animated at 30 fps for good, the main loop calling the stream/audio code
  each frame (F12 dump). The skip cleared `[this+0x49]` and ran the update, whose `0x49 == 0` branch is the teardown
  `sub_0006BE60`; but the caller `sub_00067FB0` only updates a player with `0x49 == 1`, so on a natural end the teardown is
  the movie owner's, and the skip released the player twice. Now the skip is the last frame's own exit (`0x48 = 1`,
  `0x49 = 0`, `al = 1`, the update not run). Not reproduced before the fix (8 scripted skips at 0.3-5 s, 4:3 and 16:9 all
  loaded), so it was timing-dependent; after it: DADA Lesson One skipped at 1.4 and 5 s, the campsite with Back, all load.
  The SMPlayer's stop (`vtbl+0x10`, the update's `0x48 && 0x49` branch) only pauses: tried, the movie never ended.
- **Route to DADA Lesson One** (owner's save, slot 2; `RECOMP_PAD_SCRIPT`, skip logos): `11000:start,15000:a,19000:a,
  23000:a,26000:right,28000:a,31000:right,32500:a,36000:a,43000:a,46000:a,49000:a,52000:a,55000:a,58000:a,61000:a`
  (movie at ~61 s). Fragile under load: run one test at a time. zsh: `${t}:start`, not `$t:start` (a modifier).
- **Logo stalls (the real cause):** the owner saw the logos freeze ~1 s and go on, twice. The game advanced the frame 25
  times a second (`HPGOF_MOVIE_LOG=1`: frame pointer `[this+8]` changes), but screenshots every 0.2 s repeated for
  0.6-1 s inside the WB movie, whose source moves throughout (ffmpeg on the extracted `AVwbie.vp6`). The movie is a
  512x512 linear texture (format `0x24`, pitch set); `tex_get` hashed it with `bytes_hash` (256 dwords, one per 4 KB),
  and the dark nebula changed between samples. Linear textures now use `bytes_hash_all`; the same shot test shows every
  frame changing until the movie's own still ending, and levels still flip 60/s. Same bug class as the Azkaban P8
  subtitles; backport candidate (every port's renderer has the sampled hash).
- **Logos:** every movie on the disc is VP6 at 25 fps (`MVhd` rate 819175/32767; `AVea` 4.0 s, `AVwbie` 5.7 s), so on 60 Hz
  frames alternate 2 and 3 vblanks (33/50 ms), as on an NTSC Xbox. After `AVwbie` the WB still stays ~5 s: the game idles at
  60 fps with no disc reads, a timed screen of its own (also there with Skip Logo Movies, ~3 s). Each movie's first
  frame costs ~150 ms (decoder start).

## 6. Overlay audit (2026-11-28)

> 0.1.0. Names, files and rows here are of that version; 0.2.0 replaced them (section 10).

Every row of the settings overlay, proven in the running game (dev build, M1 Pro, 2560x1440 window), in a throwaway HOME
and game copy, the method of hp1-xbox-port's PORTING 3g: rows changed live with `NFSU2_OVERLAY_SCRIPT` or set at launch
(`settings.ini` written before the run), shots of the presented frame (`NFSU2_OVERLAY_SHOT`), sound from
`RECOMP_AUDIO_DUMP`. Scene: the profile screen over the 3D Great Hall (`HPGOF_SKIP_LOGOS=1`, Start x3, A x4), inside the
~30 s before the attract movie starts on its own. "Edge" is the mean |dx| of green in the strip left of the panel.

| Row | How proven | Evidence | Verdict |
|---|---|---|---|
| Display | live Window -> Full Screen -> Window | `[metal] drawable 3456x2234`, then back to a window | works |
| Resolution Scale | log at start (the live path is the one proven in HP1, CoS and PoA on 2026-11-28) | `[MTL] rendering at 3x` from the file's `scale=300` | works (not changed live here) |
| Widescreen | `widescreen=1` in the file | title menu: 4:3 with bars vs 16:9 with more of the Great Hall at the sides, the menu art stretched | works |
| Frame Rate | `fps=30` in the file vs default | `[fps] frame rate: 30`, 30.0 fps vs 59.2-59.9 fps on the same route | works |
| Picture | Fit vs `NFSU2_SCREEN=fill`, title menu | 4:3 with bars vs stretched over the window | works |
| Anti-Aliasing | live On/Off x3 | edge 0.638 / 0.644, lower part 0.702 / 0.712, the same in all three pairs | works (small at 3x) |
| Anisotropic Filtering | live 16x/Off x2 | edge 0.638 / 0.609, lower part 0.70 / 0.66, repeatable | works |
| Effects | live Bloom -> AO -> Off, x2 | `[post] ... ambient occlusion on` / `bloom 0.00`, `scene effects ran in 600 of the last 600 frames`; the floor band under the panel changes 0.1-3 levels per cell vs <=0.5 between unchanged shots. Small in this scene; a level not tried | works (small in the menu scene) |
| Gamma | live Original/Modern/Warm x2 | strip luma 14.97 / 18.48 / 11.81, repeatable | works |
| Master Volume | live 100 -> 0 -> 100 % | output RMS ~2000, down to 0 for 2 s, back to ~2000 | works |
| Vibration | `RECOMP_RUMBLE_TRACE=1` | the game's report reaches `usb_gamepad_output` (`PAD1: rumble 0000 0000`), scaled by the row, then `SDL_GameControllerRumble`; no rumble reached by script | proven to SDL; motors not tried |
| Keyboard as Controller | launch with no pad | `[keyboard] on: arrows/WASD move, ...` (virtual pad on port 0) | kept; keys into the game need a person |
| Skip Logo Movies | `HPGOF_SKIP_LOGOS=1` | `[movie] AVea.VP6 skipped`, `AVwbie.VP6 skipped`, `AVGofLogo.VP6 skipped` | works |
| Skip Cutscenes | default "Start or Back skips a movie": Back in the attract movie | `[movie] AVAttract.VP6`, then `[movie] skipped by the player` | works; "No level movies" not re-run (needs a level start) |
| Performance Overlay | live On, menu closed; Off | box top left `25` fps (the attract movie's own rate) `51` ms; gone after Off | works |
| Logs | live Open (a `logs/` folder next to the run's `player/`) | Finder opened the window "logs" | works |
| settings.ini | `widescreen=1`, `fps=30`, `skip_cutscenes=0` in the file | `[overlay] settings: ... widescreen=1, fps=30, ... skip_cutscenes=0 ...` and the run behaved so | works |

Found: nothing to change. GoF already tells the game a 4:3 TV unless Widescreen is on (`630ab53`); the same fix was
missing in HP1, CoS and PoA (their Picture Fit stretched 4:3 to 16:9) and is in their repos now.

## 7. What the buttons do (2026-12-22)

- **Where it comes from.** `InputMaps.xim` maps 20 logical buttons (PS2 order) to the pad: 0-7 = X, B, Y, A, White, Black, L, R; 8 Back;
  9 and 10 = L and R again; 11 Start; 12-15 = up, right, down, left. The interface script (`GOF_LVL_BASE.apt`, platform `XBX`) names
  the icon of each action: AccioButton Y, CharmButton X, JinxButton A, SuperMagicButton B, AccelerateButton R, BrakeButton L; in
  menus ShowInfo X, CardShop Y, Accept A, Decline B, next and previous card set R and L. The hints in the levels name the action by
  number (1 accelerate, 2 charm, 3 stick, 4 jinx, 5 Magicus Extremos, 6 brake, 7 Accio).
- **White, Black, Back.** No hint names them. The code asks for White and Black only together (`0x106820`) and in a class no level
  places (`PadComboEventSender`), and for Back only in the chord R + Black + Back (`0xFE000`). The menu says "No use found" for White
  and Black, and "Skips movies (Tweaks)" for Back: our Skip Cutscenes row listens to it.
- **Enter** was on A and Start: in play it cast a jinx and opened the pause menu at once. It is A only now, P is Start.
  The title screen takes Start only (four A presses left it standing), so the keyboard help names P for it
  (`games/hpgof/tests/test_controls.py`).
- **White and Black** (2026-12-23): held six times for 1.5 s in the campsite, alone and together: the game state of 1,381 world steps is
  the same as without them. The left stick in the same place changes it within a few steps, so the test sees input.
- **Right stick:** held sideways from world step 500 the camera moves to the side, held up it comes nearer; the game state stays the same.
- **Magicus Extremos** (2026-12-23, two players by script in the second class): jinxes fill the meter, the game shows "All players press
  button together", B held by both turns on the green light round the three and the meter runs down. No error in the log.
- Still to be seen in a played scene: the broom's R and L (its level is locked in the saves at hand).

## 8. Wide pictures: squeezed, and objects missing at the edges (2026-12-22)

- **Seen** in the owner's play test (Picture = Screen, 1.55:1): a crate in the campsite and the windows of the classroom came and went
  within a few percent of the left edge while the camera hardly moved.
- **Cause: our own code.** `0xCF260` stores the culling aspect at `camera+0x1E8`; the camera sits at `view+0x140`, so this is
  `view+0x328`, the field `0xB7610` hands to the projection builder `0xAF460`. The port widened the constant behind it (`0x2C6D5C`)
  AND the builder's argument: the picture covered 4:3 x w x w and was squeezed into 4:3 x w, while the culling covered 4:3 x w.
- **Fix:** only the constant is widened (`view.c`); the hook on `0xAF460` is gone.
- **Proof** (the owner's recording of 11,235 ticks, replayed with the old build at Screen and the new one at Screen and 16:9, a picture
  every 10 steps): all three runs have the same game state as the recording. In the classroom the old picture shows sky through a
  missing wall and lacks a chair at the left edge; the new one has both. Of 1,077 picture pairs the new Screen picture was compared
  with the middle of the 16:9 one: the 24 with the largest differences at an edge were ranked and 8 of them looked at, all smoke, sparks
  or light, which vary from run to run.
- **What stays:** the scenery was built for a 4:3 view. In one place in the forest the ground ends inside the wide picture, and the light veil
  at the end of the classroom level stops short of the left edge.

## 9. Wide pictures: the menus' gold frame and the save cards (2026-12-22)

- **Before:** in a wide picture the whole menu, frame included, sat in the 4:3 middle, so the gold frame ended in the air.
- **What the frame is:** Apt shapes of two triangles each (submit return address `0x651AD`), at fixed x places on the 640x480 screen; opening a
  menu only slides them up or down. Top: a corner of three tiles at each side, thirteen tiles of plain beam behind them, a carved band
  and brackets in the middle. Bottom: an ornament at each side, a thin rod, the text bar.
- **Now** (`frame_logic.h`, `view.c`): corners and ornaments go to the edges with their shape kept; the beam tiles span the whole width; the rods
  reach the ornaments. The texture of the beam does not repeat (it is clamped), so making only the last tile longer smeared the rope; and
  the rod's picture is see-through at both ends, so the longer rod draws the solid middle of it only.
- The title and the autosave question (game state 2) keep the 4:3 frame on black, the movies are not touched, and at 4:3 nothing moves.
- **The save cards' text** stood beside the tilted cards in a wide picture ("Select a slot", "Select a save game profile"). That text is drawn with a
  rotation matrix (`0xA9A90`, third argument), its vertices are local to it, and the port had left them alone. They are now moved so that
  the matrix puts them in the 4:3 middle with the card.

## 10. 0.2.0: the move to the kit's shared tree (2026-12-22 and 23)

- **What changed.** The 0.1.0 tree (other projects' host, renderer, XInput glue and menu, by way of the Azkaban port) was removed and the
  shared tree of the Sorcerer's Stone port put in its place: engine, menu, installer, tools, tests. This game's own part is
  `games/hpgof/`, written from facts about the game. The XInput calls go through the shared USB pad now, not through hooks.
- **The clock.** The main loop (`0x9AB30`) pumps `0x48870`, which reads GetTickCount through `0x486F0`: at most one 50 ms tick of the
  world per pass, any backlog dropped, pictures at 59.94 Hz between them. So the world moves 20 times a second whatever the
  picture rate, and 30 fps in 0.1.0 only showed fewer pictures: the row is gone. The step lock (`clock.c`) gives the pump, the 100 Hz
  counters and the menu script's rdtsc reads one time line.
- **Havok** steps the world in `0x217D90` with a constant 0.05 s; it sets MXCSR.FZ, which the lifter keeps for this game (`SSE_FZ=1`).
- **The indirect call `0x1D4DDB`**, whose caller pops the arguments later, is on a verified list (`icall_caller_pop.json`), not guessed.
- **Movies.** Start or Back ends a movie the way its last frame does (section 5). The logo movie of Warner Bros. follows the sound
  position, so the host's timing decides how many pictures fall between two ticks; scripted proof runs leave the logos out.
- **App Nap.** The installed game fell to about 40 fps half a minute after its start with nobody at the window: macOS slowed it. The
  host now asks for full speed while the game runs.
- **Long run** (2026-12-23): 104 minutes, 77 level loads, about 64 minutes of them in active play: no table full, no unresolved
  indirect call, 54 open files and 25-26 threads throughout, memory 403 MB at 5 minutes, 457 MB at 40, then flat.

## 11. The audit before the play test (2026-12-23)

The whole difference to 0.1.0 was read by two independent reviewers; each finding was checked in the code.

| Finding | Result |
|---|---|
| A picked-up bean jumped sideways on its way to the counter in a wide picture (its quads were moved by the third of the screen they were in) | fixed: it flies from the place of the character to the counter (`bean_x`, tested) |
| The settings menu's pause could come after the menu was closed again, and none came when the menu was opened during a load or a movie | fixed: closing cancels it, and a menu still open when play starts pauses then |
| A Start or Back held since before a movie could end it (the menu's chord guard passes it on 120 ms late) | fixed: the first ten looks only note what is held (tested) |
| A settings upgrade run a second time overwrote what the player had chosen since; `inf` as a scale ended the upgrade | fixed (tested) |
| The disk image carried the Sorcerer's Stone port's read-me | fixed |
| Pictures drawn into a texture of their own (view flag 8, set at `0x1A5B30` and `0x15F6A0`) would get the wide aspect and look narrow | not seen: no menu, card shop included, draws such a view; the card shop is flat art and has the same shape at 4:3 and 16:9. No change |
| A bean picked up by someone behind the camera starts its flight at a nonsense place | the game's own: `0x1C1D60` does not look at the "behind the camera" answer of `0x104020`. No change |
| After a host stall of more than 2 s the step lock adds real time | by design (the shared rule); the game's pump drops a backlog, as on the console |

**Sanitizers:** the whole recording of the owner (11,235 ticks) ran in a build with AddressSanitizer and UndefinedBehaviorSanitizer (without
the alignment, shift, signed overflow and function checks, which the translated code cannot pass): no memory error; one report, an
`offsetof` written as a member of a null pointer in the shared file layer, which is harmless. No unresolved indirect call. The game state was the same but for one
tick, where two draws of a second random stream came just before the log line instead of after it; the next tick is the same again.

**Leaks:** `leaks` on a debuggable copy of the release build found none, one and two minutes into a scripted run up to the campsite; memory
stayed at 318 MB.

**Graphics commands** the executor does not act on (243 kinds in that run): state the renderer reads later, further
entries of arrays, and switches. Only the last value of each was looked at; those of the switches were idle ones (fill, smooth, off). No missing drawing was seen
in the levels played; the later levels may use others.

**The fixes against the recording:** the release build with them replays the owner's recording with the same state on all 11,235 ticks (Screen, 1x),
and the scripted campsite run has the same state at 4:3, 16:9 and Screen. One more run, at 3x with a picture saved every five seconds and other games on the
Mac, stood still for 3.6 s in the class; the lock then follows real time, and the state left the recording four seconds later. Without such a
stall it does not.

**A second review** (2026-12-23) read the fixes above, again by two independent reviewers. Nothing in them reaches the simulation. Fixed:

| Finding | Result |
|---|---|
| Closing the settings menu while Start was held for the pause did not let it go: the pause could still come, up to 12 polls later (in play about 20 polls a second) | fixed: each opening has a number, and Start is held only for the opening that asked (`pause_logic.h`, tested) |
| A pause cut short by a movie or a load was not tried again, though the menu was still open | fixed, same place; a game that takes no pause in 12 polls is left alone until the menu is opened again |
| An install that stopped before the app swap left a copy of the 0.1 settings, which won over what the player changed in 0.1.0 later | fixed: while `settings.ini` is still in 0.1 form it is the newer one (tested) |

Known and left: a settings upgrade that failed and is run again cannot tell a setting put back to its default from one never touched
(the menu does not store defaults), so the 0.1 value comes back; a press in the first ten looks of a movie does not end it.

**The recording again:** the build with these fixes replays all 11,235 ticks with the same state (Screen, 4x), no unresolved call. The pause was
tried by script: in play, during a movie (paused when play starts), closed again before play, opened and closed at once.

**The owner's last play test** (10.6 minutes, the installed app, Screen): 59.3 fps on average, no unresolved call, no sound underrun. All 101
frames of 50 ms and more, and all 22 seconds under 55 fps, are at the start, at a level load or in a 25 fps movie; the longest (165 ms) came
at the title, two seconds after the start. None is in play.

**Threads.** The wide view writes guest memory in two places: the aspect constant (one aligned float, whose only reader is the same function that is
called next) and the vertices the title has just written for its own 2D mesh, before that mesh is submitted. The runtime runs one guest
thread at a time, but may switch threads at a function's start, so this was measured: in a replay of the owner's recording (Screen, 4x) with a
probe, all 4.6 million calls came on one thread, and all 1.16 million meshes looked at lay inside the title's own vertex ring (at most 1,024
vertices each). Nothing else in the port draws 2D from another thread, and the renderer reads a mesh only after it is submitted.

## 12. The shared code from the porting kit (2026-12-24)

- **What changed:** every shared file is the porting kit's (kit commit 6abe594; `kit.lock`, checked by `tools/kit_check.py`). The game's
  own: its part of the settings-table checks (`games/hpgof/tests/game_table_checks.inc`), its app category, and `hpgof_swap`, which now
  reports the frame's end before the lifted Swap (a Picture change travels with its frame).
- **Lift:** the generated C equals 0.2.0's.
- **Replays** against the 0.2.0 build: the owner's recordings of 11,235 and 2,528 ticks, two runs each, the same game state on every tick
  but one (the 100 Hz counters are not compared: they differ between two runs of one build). At tick 2322 of the long one, the second
  word of generator A shows two draws of one render pass just before the log line instead of after it, and is equal again on the next
  tick. 0.2.0 does the same in some runs (1 of 10), so the split moves between runs. The new build shows it more often (about 5 of 9); the cause of that was not found. The draws come from `0x157EF0` on the main thread.
- **Seen:** Picture changed from 4:3 to 16:9 in the main menu and in a fight. At the title nothing moves (it stays 4:3 by design).
- **Installer (0.2.1 DMG, headless):** install, then the save loads in the installed game; Stop leaves nothing; Rebuild and the
  update from 0.2.0 keep saves and settings; Remove with and without the saves; refused while the game runs, for a wrong
  disc and in a copied install.
- **Not checked:** the single frame at the change itself; the installer's window; fullscreen; a physical pad.
