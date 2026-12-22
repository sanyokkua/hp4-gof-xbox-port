# SPDX-License-Identifier: MIT
# Harry Potter and the Goblet of Fire (Xbox, USA): what engine/CMakeLists.txt builds for -DGAME=hpgof.
# Migration state (2026-12-22): identity, XDK hooks, the shared rows and the step lock (clock.c on the shared
# steplock.c), Hor+ (wideview.c, addresses in view.c), the movie tweaks and the pause.
set(GAME_TARGET hpgof_recomp)
set(GAME_PREFIX HPGOF)
set(GAME_HOOKS_SRC ${GAME_DIR}/hooks.c)
set(GAME_SOURCES
    ${GAME_HOOKS_SRC}
    ${GAME_DIR}/game.c
    ${GAME_DIR}/clock.c
    ${GAME_DIR}/pause.c
    ${GAME_DIR}/view.c
    ${GAME_DIR}/tweaks.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/steplock.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/wideview.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/boot.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/diag.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/xdk/xdk_hooks.c
)
set(GAME_OPTIONS_SRC ${GAME_DIR}/options.cpp)
# The smooth cap: the highest Resolution Scale the game starts at by itself. Measured under the game lock on an M1 Pro, 2026-12-22/23
# (docs/settings-audit.md): 3x, 4x and 5x all hold 60 fps in the menu, by the fire and in the owner's recording. 5x left no
# room in co-op (one frame of 17.5 ms GPU time), so the default stops at 4x; 5x and more stay a choice.
set(GAME_SCALE_SMOOTH_MAX 4)
set(GAME_PAD_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/common/xbox_pad.cpp)
