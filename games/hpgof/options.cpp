// SPDX-License-Identifier: MIT
// Copyright (c) 2026 sanyokkua and contributors
//
// options.cpp: Harry Potter and the Goblet of Fire's table for the settings overlay (overlay/overlay_options.h; spec:
// porting-kit docs/settings-overlay.md). Migration state (2026-12-22): only the rows that act on the shared renderer,
// host and audio (games/common/engine_rows.inc). The game's own rows (Picture, the movie tweaks), its Controls text
// and the measured Resolution Scale base come in later phases, each proven in docs/settings-audit.md.
#include <cstdlib>
#include "overlay.h"
#include "overlay_options.h"
#ifndef PORT_COMMIT
#define PORT_COMMIT "local"
#endif
using namespace ov;
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
extern "C" {
void nv2a_mtl_post_reload(void);
void xa2_set_master_volume(float v);
extern volatile int nv2a_mtl_fps_overlay, nv2a_mtl_fps_corner, nv2a_mtl_fps_size;
extern volatile int nv2a_vk_scale_pct, nv2a_vk_fxaa, nv2a_vk_aniso, nv2a_vk_square;
void xbox_pad_set_vibration(int on);   // common/xbox_pad.cpp
}
#include "../common/engine_rows.inc"

static void vibration_apply(int choice, int) { xbox_pad_set_vibration(choice); }
extern "C" void game_picture_set(const char *screen);   // apple/mac_main.c
static const char *const k_screen[] = {"4:3", "16:9", "Screen"};
static const char *const k_screen_v[] = {"4:3", "fit", "screen"};
static void apply_picture(int choice, int at_start) {   // at start the host has set the shape already
  if (!at_start) game_picture_set(k_screen_v[choice]);
}
extern "C" {
volatile int hpgof_skip_logos = 0, hpgof_skip_cutscenes = 0;   // read by tweaks.c at each decision; the rows' defaults
}
static void logos_apply(int choice, int) { hpgof_skip_logos = choice; }
static void cutscenes_apply(int choice, int) { hpgof_skip_cutscenes = choice; }
static const char *const k_cutscenes[] = {"Off", "Start or Back", "Start or Back + No level movies"};
static const char *const k_012[] = {"0", "1", "2"};

static OverlayRow g_rows[] = {
  ROW_DISPLAY
  ROW_SCALE("HPGOF")
  {OV_GRAPHICS, 0, "Picture",
   "Chooses the shape of the picture. 4:3 is the Xbox's own; 16:9 and Screen show more of the world at the sides.",
   "16:9 and Screen widen the 3D view (the height stays as on the Xbox). Screen matches your display, up to 16:9.",
   "The game's own choices and what it does are the same at every shape: only the drawing is wider.",
   k_screen, COUNT(k_screen), 0, 0, 0, "RECOMP_SCREEN", k_screen_v, apply_picture, 0, 0, 0, 0, 0},
  ROW_SHOW_FPS
  ROW_FPS_CORNER
  ROW_FPS_SIZE
  ROW_FXAA("HPGOF")
  ROW_ANISO("HPGOF")
  ROW_GAMMA
  ROW_EFFECTS
  ROW_VOLUME
  {OV_CONTROLS, 0, "Vibration",
   "Lets the game rumble your controller.",
   "You feel the pad shake when the game asks for it, as on the Xbox.",
   "None. Off keeps the motors still; the game does not notice. Pads without motors never shake.",
   k_off_on, COUNT(k_off_on), 1, 0, 0, "RECOMP_VIBRATION", k_01, vibration_apply, 0, 0, 0, 0, 0},
  {OV_TWEAKS, 0, "Skip Logo Movies",
   "Leaves out the EA, Warner Bros. and Goblet of Fire logo movies when the game starts.",
   "The game goes straight on to its title screen.",
   "Changes the game: the logos are not shown.",
   k_off_on, COUNT(k_off_on), 0, 0, 1, "HPGOF_SKIP_LOGOS", k_01, logos_apply, 0, 0, 0, 0, 0},
  {OV_TWEAKS, 0, "Skip Cutscenes",
   "Lets Start or Back end a movie that is playing. The last choice also leaves out the story movies before and after a level.",
   "A fresh press of Start or Back on controller 1 ends the movie and the game goes on. A press held when the movie begins does not.",
   "Changes the game. The menu's Back + Start chord never skips. The attract, character and reward movies are only skipped by a press.",
   k_cutscenes, COUNT(k_cutscenes), 0, 0, 1, "HPGOF_SKIP_CUTSCENES", k_012, cutscenes_apply, 0, 0, 0, 0, 0},
  ROW_KEYBOARD("Arrows or WASD move and steer the menus; Enter selects, Esc goes back, P pauses. The full list is under Controls.")
};

static void hpgof_paths(OverlayPaths *out) {
  out->game = getenv("RECOMP_GAME_DIR");
  out->saves = getenv("XDG_DATA_HOME");
}
static const OverlayGameInfo g_info = {"Harry Potter Goblet of Fire", "Xbox", OV_PAD_XBOX, hpgof_paths, 0};

// Default keys by pad position. What each button does is checked in play in a later phase; until then the labels say
// only what the game's own screens show (A selects, B goes back, Start pauses and joins a second player).
static const OverlayControl g_controls[] = {
  {XB_A, "Select", "Space|Return|Keypad Enter", nullptr},
  {XB_B, "Back", "Escape|Backspace", nullptr},
  {XB_X, "Not checked yet", "Left Shift", nullptr},
  {XB_Y, "Not checked yet", "F", nullptr},
  {XB_WHITE, "Not checked yet", "Q", nullptr},
  {XB_BLACK, "Not checked yet", "E", nullptr},
  {XB_L, "Not checked yet", "Z", nullptr},
  {XB_R, "Not checked yet", "X", nullptr},
  {XB_START, "Pause menu; a second player joins", "P|Return|Keypad Enter", nullptr},
  {XB_BACK, "Not checked yet", "Tab", nullptr},
  {XB_UP, "Menus", "Up", nullptr},
  {XB_DOWN, "Menus", "Down", nullptr},
  {XB_LEFT, "Menus", "Left", nullptr},
  {XB_RIGHT, "Menus", "Right", nullptr},
  {XB_LSTICK_X, "Move", "D|Right", "A|Left"},
  {XB_LSTICK_Y, "Move", "W|Up", "S|Down"},
  {XB_RSTICK_X, "Camera", "L", "J"},
  {XB_RSTICK_Y, "Camera", "I", "K"},
};

static const char *const g_about[] = {
  "Built on xboxrecomp (sp00nz, MIT), parts of xemu (LGPL-2.1) and nfsu1-sw (antoxa2584x). Full credits: the README.",
  "Not affiliated with EA UK, Electronic Arts, Warner Bros. or Microsoft. Build " PORT_COMMIT ", macOS arm64, Metal.",
  nullptr,
};

namespace ov {
bool settings_save();
}

extern "C" {
void game_settings_flush(void) { ov::settings_save(); }
const OverlayRow *overlay_game_rows(int *count) { *count = COUNT(g_rows); return g_rows; }
const OverlayGameInfo *overlay_game_info(void) { return &g_info; }
const OverlayControl *overlay_game_controls(int *count) { *count = COUNT(g_controls); return g_controls; }
const char *const *overlay_game_about(void) { return g_about; }
}
