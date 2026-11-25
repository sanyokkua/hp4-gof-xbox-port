# GoF port log

Harry Potter and the Goblet of Fire (Xbox, USA), step by step: the decisions and what went wrong. The Azkaban port's log is
[archive/PORTING-poa.md](archive/PORTING-poa.md), its hook list [archive/hp-poa-hooks.md](archive/hp-poa-hooks.md).

**Current state:** 0.0.1, the tree is renamed and the disc facts are in; the game has not been lifted or run. Next: the hooks in
`engine/src/recomp_manual.c` (still the Azkaban addresses), the seeds, the first lift and boot.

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
