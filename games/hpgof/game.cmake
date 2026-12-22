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
# The smooth cap: the highest Resolution Scale step that held 60 fps in the campsite in play, by the fire, under the
# game lock (2026-12-22, docs/settings-audit.md): 1x-3x 60 fps, 4x 50 (min 42), 5x 30, 6x 21. Measured on a Mac
# that was not quiet (load 6-11 from other work, no other game running); to repeat on a quiet Mac in phase 6.
set(GAME_SCALE_SMOOTH_MAX 3)
set(GAME_PAD_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/common/xbox_pad.cpp)
