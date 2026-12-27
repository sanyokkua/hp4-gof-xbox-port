# Game notes: Harry Potter and the Goblet of Fire (Xbox)

Facts about this game for developers and AI agents. How each was found: [the log](../PORTING-hpgof.md).

## The game

| | |
|---|---|
| Developer, publisher | EA UK, Electronic Arts ([reference](https://en.wikipedia.org/wiki/Harry_Potter_and_the_Goblet_of_Fire_(video_game))) |
| Year | 2005 (same reference) |
| Engine | RenderWare Studio, EA UK's libraries, Havok physics (porting kit: `docs/engines/renderware-studio-hp4.md`) |
| Original picture and speed | 640×480, 4:3; 59.94 pictures and 20 world steps a second |
| Files on the disc | `default.xbe` (the program), `data.big`, `music.big`, `movies.big`, `speech.big`; 1.1 GB |

## Supported discs

| Version | Works | Program | SHA-1 or SHA-256 of the program |
|---|---|---|---|
| Xbox, USA, title id `0x45410077` | yes | `default.xbe`, 3,371,008 bytes | SHA-1 `494e91e24b789a2f87698d7b987b7b44a20301aa` |
| Xbox, Europe | no | not checked | |

How the installer recognises the disc: the title id and the size and digest of 13 sections of the program
([`games/hpgof/game.json`](../../games/hpgof/game.json), `mac/xbe_check.py`). The check accepts a program with
some changed bytes in `.text`, but the translator needs exactly the SHA-1 above (`games/hpgof/icall_caller_pop.json`): such a disc
image passes the check and stops later.

## What is special in this game

- **Clock.** Each pass of the main loop runs at most one world step of 50 ms and one picture; a late pass drops the missed steps. The
  port gives the loop one television picture of time for each picture; loading runs as fast as the Mac can. No setting changes the steps.
- **60 pictures a second** are the game's own speed. 30 would only show fewer of them, so there is no frame rate setting.
- **Picture shape.** Culling and projection share one constant (`0x2C6D5C`). The port widens it for the drawing camera and leaves the
  camera of the game's logic alone.
- **Flat pictures** have no name in the game. The port knows them by the return address of the call that draws them, and moves the
  small pictures of play to the edges.
- **Movies** are VP6 files. A skip sets the state that the last picture of a movie leaves; the game then cleans up by itself.
- **Saves:** after each level, three profiles. Files: `saves/xboxrecomp/UDATA/45410077`. After an update from 0.1.0,
  Rebuild moves them from `game/UDATA`.

## Traps

| What happens | Why | What to do |
|---|---|---|
| Crash or a stub with `ret 16` after a new seed | The seed lies in a loop inside a function and cuts it | Use `.venv/bin/python tools/seedcheck.py` first, [3a](../PORTING-hpgof.md#3-faults-while-starting) |
| Squeezed wide picture; objects vanish at the edges | The view was widened twice | Widen the constant only, [6a](../PORTING-hpgof.md#6-the-wide-picture) |
| Two runs with the same input and another start of the campsite | The front end took another length; the cause is not known | Compare only runs that start the level at the same step |
| A replay leaves its recording in the menus | The logo movies follow the sound's clock | Set `HPGOF_SKIP_LOGOS=1` |
| The loading screen never ends after a movie skip | The skip cleaned up, and the game did it again | Set the end state only, [5a](../PORTING-hpgof.md#5-movies) |
| The game believes in a wide television | Its own 16:9 mode only stretches the picture | Report a 4:3 television, [3f](../PORTING-hpgof.md#3-faults-while-starting) |

## Addresses and hooks

Valid only for the program above. How we know: read in the code, seen in a run, or concluded. The full list is in the comments of
`games/hpgof/*.c`.

| What | Address | How we know |
|---|---|---|
| Clock of the main loop | `0x48870` | seen in a run |
| End of a picture; show it (Swap) | `0xA7980`; `0x297DF0` | seen in a run |
| Physics step | `0x217D90` | seen in a run |
| Game manager (state at +8: 4 pause, 6 play) | `0x338A60` | seen in a run |
| World steps run | `0x37C618` | seen in a run |
| Loading queue | `0x422634` | seen in a run |
| Random numbers of play | `0x338A54` | seen in a run |
| Aspect of the drawing camera | `0x2C6D5C` | seen in a run |
| Draw flat pictures: begin; text | `0xA8D30`; `0xC7C50` | read in the code |
| Movie open; movie update | `0x68080`; `0x6BEF0` | seen in a run |
| Pad read (`XInputGetState`) | `0x2BACA9` | seen in a run |

## Fixes

| Problem | Cause | Fix | Log |
|---|---|---|---|
| Crash at start | a wrong seed cut a function in two | 118 wrong seeds removed | [3a](../PORTING-hpgof.md#3-faults-while-starting) |
| Loading never ended after a skipped movie | the movie was cleaned up twice | the skip sets the end state only | [5a](../PORTING-hpgof.md#5-movies) |
| Wide picture squeezed | the view was widened twice | the shared constant is widened once | [6a](../PORTING-hpgof.md#6-the-wide-picture) |
| Gold frame of the menus ended in the middle | its tiles are fixed in place | corners move out, the beam is stretched | [8a](../PORTING-hpgof.md#8-flat-pictures-that-needed-a-rule-of-their-own) |
| A jinx opened the pause menu | Return was A and Start | Return is A only, P is Start | [7](../PORTING-hpgof.md#7-what-the-buttons-do) |
