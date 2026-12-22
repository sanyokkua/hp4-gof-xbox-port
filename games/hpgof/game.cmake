# SPDX-License-Identifier: MIT
# Harry Potter and the Goblet of Fire (Xbox, USA): what engine/CMakeLists.txt builds for -DGAME=hpgof.
# Migration state (2026-12-22): identity, XDK hooks and the shared rows only. The step lock (shared S5 + clock.c), the
# picture (view.c), the movie tweaks and the pause come in later phases.
set(GAME_TARGET hpgof_recomp)
set(GAME_PREFIX HPGOF)
set(GAME_HOOKS_SRC ${GAME_DIR}/hooks.c)
set(GAME_SOURCES
    ${GAME_HOOKS_SRC}
    ${GAME_DIR}/game.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/boot.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/diag.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/xdk/xdk_hooks.c
)
set(GAME_OPTIONS_SRC ${GAME_DIR}/options.cpp)
# The smooth cap is measured in phase 4 (the busiest replay segment, under the game lock). 0 = no cap yet.
set(GAME_SCALE_SMOOTH_MAX 0)
set(GAME_PAD_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/common/xbox_pad.cpp)
