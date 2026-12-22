// SPDX-License-Identifier: MIT
// Copyright (c) 2026 sanyokkua and contributors
//
// options.cpp: Harry Potter and the Goblet of Fire's table for the settings overlay (overlay/overlay_options.h; spec:
// porting-kit docs/settings-overlay.md). Migration state (2026-12-22): only the rows that act on the shared renderer,
// host and audio (games/common/engine_rows.inc). The game's own rows (Picture, the movie tweaks), its Controls text
// and the measured Resolution Scale base come in later phases, each proven in docs/settings-audit.md.
#include <cstdlib>
#include <string>
#include "overlay.h"
#include "overlay_options.h"
#include "core/resolution_scale.h"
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

// ---- Resolution Scale ----
// The base is the game's own 3D size, measured in the running game at 1x (docs/settings-audit.md): a 640x480 colour
// surface (pitch 2560), shown 4:3; a 1x shot is 640x480.
enum { BASE_W = 640, BASE_H = 480, MAX_SCALE = 8, ROW_SCALE_AT = 1 };
static const char *k_gof_scale[MAX_SCALE] = {"1x", "2x", "3x", "4x", "5x", "6x", "7x", "8x"};   // sizes added each frame
static const char *const k_gof_scale_v[] = {"100", "200", "300", "400", "500", "600", "700", "800"};
static int scale_row_update(void);
static void apply_gof_scale(int choice, int) { nv2a_vk_scale_pct = 100 * (choice + 1); }

// The picture's shape the Picture row asks for (RECOMP_SCREEN; Screen follows the display, from 4:3 up to 16:9).
static void picture_shape(int dw, int dh, int *aw, int *ah) {
  const char *s = std::getenv("RECOMP_SCREEN");
  std::string v = s ? s : "4:3";
  if (v == "4:3") { *aw = 4; *ah = 3; return; }
  if (v == "fit" || dw <= 0 || dh <= 0 || (long)dw * 9 >= (long)dh * 16) { *aw = 16; *ah = 9; return; }
  if ((long)dw * 3 <= (long)dh * 4) { *aw = 4; *ah = 3; return; }
  *aw = dw; *ah = dh;
}

static void vibration_apply(int choice, int) { xbox_pad_set_vibration(choice); }
// Effects stays hidden (Off) until its proof passes: character select, pause over play, menus with 3D, the loading
// screen and camera cuts (docs/settings-audit.md).
static int effects_visible(void) { return 0; }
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
  {OV_GRAPHICS, 0, "Resolution Scale",
   "Draws the game's 3D, the HUD and the menus at a multiple of the Xbox's own size (640×480): real extra detail, "
   "not a stretched picture.",
   "Sharper edges and text.",   /* rewritten each frame by scale_row_update */
   "Each step costs more graphics power. In the burning campsite an M1 Pro MacBook Pro kept 60 frames a second up to "
   "5x; a smaller chip may need a lower step. Steps above the best one for your display only smooth edges. Movies "
   "keep their own size.",
   k_gof_scale, MAX_SCALE, 2, 0, 0, "HPGOF_SCALE", k_gof_scale_v, apply_gof_scale, 0, 0, 0, 0, scale_row_update},
  {OV_GRAPHICS, 0, "Picture",
   "Chooses the shape of the picture. 4:3 is the Xbox's own; 16:9 and Screen show more of the world at the sides.",
   "16:9 and Screen widen the 3D view (the height stays as on the Xbox). Screen matches your display, up to 16:9.",
   "The game's own choices and what it does are the same at every shape: only the drawing is wider.",
   k_screen, COUNT(k_screen), 0, 0, 0, "RECOMP_SCREEN", k_screen_v, apply_picture, 0, 0, 0, 0, 0},
  ROW_SHOW_FPS
  ROW_FPS_CORNER
  ROW_FPS_SIZE
  {OV_GRAPHICS, "Quality", "Anti-Aliasing",
   "Smooths the jagged edges of the picture.",
   "Cleaner edges on the characters, tents, trees and walls; at 1x the most, from 3x up hardly at all.",
   "A little slower on older Macs. Small text in the HUD gets a touch softer.",
   k_off_on, COUNT(k_off_on), 1, 0, 0, "HPGOF_FXAA", k_01, apply_fxaa, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Anisotropic Filtering",
   "Keeps textures sharp when you see them at a slant.",
   "The ground and paths further away stay clearer, most of all at 1x and 2x. Textures the game made without smaller "
   "copies do not change.",
   "16x costs a little speed on older Macs.",
   k_aniso, COUNT(k_aniso), 4, 0, 0, "HPGOF_ANISO", k_aniso_v, apply_aniso, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, "Look", "Gamma",
   "Changes how bright the whole picture is.",
   "Original is the Xbox's look, with the game's own screen curve. Modern is brighter, so night scenes are easier to "
   "see. Warm is yellower and darker.",
   "Movies and menus change too.",
   k_gamma, COUNT(k_gamma), 0, 0, 0, "RECOMP_GAMMA", k_gamma_v, apply_gamma, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Effects",
   "Bloom adds a soft glow around bright things: fires, lamps, spells and the sky.",
   "A soft haze round fires and bright spells, on top of the game's own glow; a dark scene hardly changes. The HUD, "
   "the menus and the movies do not change.",
   "Costs a little speed, mostly at big scales.",
   k_fx, COUNT(k_fx), 0, 0, 0, "RECOMP_EFFECTS", k_fx_v, apply_fx, 0, 0, 0, 0, effects_visible},
  {OV_SOUND, 0, "Master Volume",
   "Sets how loud the whole game is.", "Music, speech and sound effects all change together, movies too.",
   "None. The game's own volume options still work on top.",
   k_pct, COUNT(k_pct), 10, 0, 0, "RECOMP_VOLUME", k_pct_v, apply_volume, 0, 0, 0, 0, 0},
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
  ROW_KEYBOARD("Arrows or WASD move and steer the menus; Enter selects, Esc goes back, P is Start: it leaves the title screen and pauses. The full list is under Controls.")
};

static void hpgof_paths(OverlayPaths *out) {
  out->game = getenv("RECOMP_GAME_DIR");
  out->saves = getenv("XDG_DATA_HOME");
}
static const OverlayGameInfo g_info = {"Harry Potter Goblet of Fire", "Xbox", OV_PAD_XBOX, hpgof_paths, 0};

// Default keys by pad position. The actions are the ones the game's own hint screens show for these buttons: its interface
// script gives A to jinx, X to charm, Y to Accio, B to Magicus Extremos, R and L to accelerate and brake (docs/PORTING.md, section 7).
// No hint, no level script and no player code uses White, Black or Back alone (Back: our Skip Cutscenes tweak).
// Enter is A only: with Start on it too, a jinx would also open the pause menu.
static const OverlayControl g_controls[] = {
  {XB_A, "Jinx; menus: select", "Space|Return|Keypad Enter", nullptr},
  {XB_B, "Magicus Extremos; back", "Escape|Backspace", nullptr},
  {XB_X, "Charm; menus: info", "Left Shift", nullptr},
  {XB_Y, "Accio; menus: cards", "F", nullptr},
  {XB_WHITE, "No use found", "Q", nullptr},
  {XB_BLACK, "No use found", "E", nullptr},
  {XB_L, "Broom: brake", "Z", nullptr},
  {XB_R, "Broom: accelerate", "X", nullptr},
  {XB_START, "Pause; player 2 joins", "P", nullptr},
  {XB_BACK, "Skips movies (Tweaks)", "Tab", nullptr},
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

// Read every frame: each step's size in its choice, and the chosen step's size, tier and the best step for the display.
static int scale_row_update(void) {
  static std::string labels[MAX_SCALE], see;
  int dw = 0, dh = 0, aw = 4, ah = 3, square = nv2a_vk_square != 0;
  if (!overlay_host_display_pixels(&dw, &dh)) dw = dh = 0;
  picture_shape(dw, dh, &aw, &ah);
  for (int s = 1; s <= MAX_SCALE; s++) {
    labels[s - 1] = scale_choice_label(BASE_W, BASE_H, s, aw, ah, square);
    k_gof_scale[s - 1] = labels[s - 1].c_str();
  }
  int scale = nv2a_vk_scale_pct / 100;
  if (scale < 1) scale = 1;
  if (scale > MAX_SCALE) scale = MAX_SCALE;
  see = scale_help(BASE_W, BASE_H, scale, MAX_SCALE, dw, dh, aw, ah, GAME_SCALE_SMOOTH_MAX, square);
  g_rows[ROW_SCALE_AT].see = see.c_str();
  return 1;
}

namespace ov {
bool settings_save();
}

extern "C" {
void game_settings_flush(void) { ov::settings_save(); }
// Resolution Scale starts at the best step for the display the game opens on, no higher than the step this game held
// 60 fps at in its heaviest scene measured (GAME_SCALE_SMOOTH_MAX, game.cmake), when the player has saved no choice.
const OverlayRow *overlay_game_rows(int *count) {
  int dw = 0, dh = 0, aw = 4, ah = 3;
  if (!overlay_host_display_pixels(&dw, &dh)) dw = dh = 0;
  picture_shape(dw, dh, &aw, &ah);
  g_rows[ROW_SCALE_AT].def = default_scale_choice(BASE_H, MAX_SCALE, 1, dw, dh, aw, ah, GAME_SCALE_SMOOTH_MAX);
  *count = COUNT(g_rows);
  return g_rows;
}
const OverlayGameInfo *overlay_game_info(void) { return &g_info; }
const OverlayControl *overlay_game_controls(int *count) { *count = COUNT(g_controls); return g_controls; }
const char *const *overlay_game_about(void) { return g_about; }
}
