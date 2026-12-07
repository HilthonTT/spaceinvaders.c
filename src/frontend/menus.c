#include "menus.h"

#include "input.h"
#include "menus_internal.h"
#include "play.h"
#include "render.h"
#include "ui.h"
#include "version.h"

#include <math.h>
#include <stdio.h>

/* The main menu over a game that plays itself, and the dispatch to the
   other screens, which each have a file of their own. */

static const char *const MENU_ITEMS[MENU_COUNT] = {
    "Play", "Daily run", "High scores", "How to play", "Settings", "Quit",
};

/* ---- The game behind the menus ---- */

static void restart_demo(App *a) {
  game_init(&a->demo, app_seed(a) ^ 0x5eedu, 1, DIFFICULTY_NORMAL);
  a->demo_over_time = 0.0f;
}

void menus_init(App *a) {
  restart_demo(a);
  a->new_rank = -1;
}

static void update_demo(App *a) {
  game_update(&a->demo, play_autopilot(&a->demo), a->dt);
  fx_events(&a->fx, &a->demo, false);
  fx_update(&a->fx, &a->demo, a->dt);
  if (a->demo.phase == PHASE_GAME_OVER || a->demo.wave > 4) {
    a->demo_over_time += a->dt;
    if (a->demo_over_time > 3.0f) {
      restart_demo(a);
      fx_clear(&a->fx);
    }
  }
}

/* ---- Shared helpers ---- */

static void go(App *a, Screen screen) {
  a->screen = screen;
}

void menus_back_to_menu(App *a, int cursor) {
  assets_play(&a->assets, SFX_UI_BACK);
  a->menu_cursor = cursor;
  go(a, SCREEN_MENU);
}

bool menus_move_cursor(App *a, int *cursor, int count) {
  if (input_pressed(ACTION_UP)) {
    *cursor = (*cursor + count - 1) % count;
    assets_play(&a->assets, SFX_UI_MOVE);
    return true;
  }
  if (input_pressed(ACTION_DOWN)) {
    *cursor = (*cursor + 1) % count;
    assets_play(&a->assets, SFX_UI_MOVE);
    return true;
  }
  return false;
}

Rectangle menus_back_button(Rectangle panel) {
  return (Rectangle){panel.x + panel.width / 2 - 120.0f,
                     panel.y + panel.height - 84.0f, 240.0f, 56.0f};
}

/* ---- Main menu ---- */

static Rectangle menu_button(int i) {
  return (Rectangle){UI_WIDTH_F / 2.0f - 160.0f, 300.0f + (float)i * 56.0f,
                     320.0f, 48.0f};
}

static void menu_choose(App *a, int item) {
  assets_play(&a->assets, SFX_UI_SELECT);
  switch (item) {
  case MENU_PLAY:
    play_start(a, 1);
    break;
  case MENU_DAILY:
    play_start_daily(a);
    break;
  case MENU_SCORES:
    go(a, SCREEN_SCORES);
    break;
  case MENU_HELP:
    go(a, SCREEN_HELP);
    break;
  case MENU_SETTINGS:
    a->settings_from = SCREEN_MENU;
    a->settings_cursor = 0;
    go(a, SCREEN_SETTINGS);
    break;
  case MENU_QUIT:
  default:
    a->quit = true;
    break;
  }
}

static void update_menu(App *a) {
  menus_move_cursor(a, &a->menu_cursor, MENU_SHOWN);
  for (int i = 0; i < MENU_SHOWN; i++) {
    if (ui_clicked(a, menu_button(i))) {
      menu_choose(a, i);
      return;
    }
  }
  if (input_pressed(ACTION_CONFIRM)) {
    menu_choose(a, a->menu_cursor);
  }
}

static void draw_title(App *a) {
  float cx = UI_WIDTH_F / 2.0f;
  /* Bobs in whole pixels of the title font. */
  float bob = roundf(sinf(a->time * 1.6f) * 1.0f) * 6.0f;

  ui_text_centered("V O I D", cx, 66.0f + bob, 50, UI_CYAN);

  /* The main word, with a green pixel outline one font pixel wide. */
  const char *word = "INVADERS";
  const float size = 120.0f;
  const float px = size / 10.0f;
  float w = ui_text_width(word, size);
  float x = floorf(cx - w / 2);
  float y = 124.0f + bob;
  Font font = GetFontDefault();
  /* A solid shadow one font pixel down and right, then the face. */
  DrawTextEx(font, word, (Vector2){x + px, y + px}, size, px,
             (Color){0, 70, 46, 255});
  DrawTextEx(font, word, (Vector2){x, y}, size, px, (Color){0, 228, 54, 255});

  ui_text_centered("Hold the line. Save the last bunkers.", cx, 264.0f, 20,
                   UI_DIM);
}

static void draw_menu(App *a) {
  /* Darken the middle so the title and buttons stand out from the demo. */
  DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 110});
  /* Darker still behind the title. */
  DrawRectangleGradientV(0, 40, UI_WIDTH, 270, (Color){4, 4, 16, 150},
                         (Color){4, 4, 16, 0});
  DrawRectangleGradientH(0, 0, UI_WIDTH / 2, UI_HEIGHT, (Color){4, 4, 16, 0},
                         (Color){4, 4, 16, 120});
  DrawRectangleGradientH(UI_WIDTH / 2, 0, UI_WIDTH / 2, UI_HEIGHT,
                         (Color){4, 4, 16, 120}, (Color){4, 4, 16, 0});

  draw_title(a);
  for (int i = 0; i < MENU_SHOWN; i++) {
    if (ui_button(a, MENU_ITEMS[i], menu_button(i), a->menu_cursor == i)) {
      a->menu_cursor = i;
    }
  }

  static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_CONFIRM};
  static const char *const LABELS[] = {"Choose", "Select"};
  ui_hints(&a->assets, PROMPTS, LABELS, 2, UI_WIDTH_F / 2.0f, 648.0f, 36.0f,
           UI_WHITE);

  if (a->scores.count > 0) {
    char best[64];
    snprintf(best, sizeof(best), "Best  %s  %d", a->scores.entries[0].name,
             a->scores.entries[0].score);
    ui_text(best, 24, UI_HEIGHT_F - 48.0f, 20, UI_ACCENT);
  }
  if (a->stats.daily_date != 0 && a->stats.daily_date == app_today()) {
    char daily[64];
    snprintf(daily, sizeof(daily), "Today's best  %d", a->stats.daily_best);
    ui_text_right(daily, UI_WIDTH_F - 24.0f, UI_HEIGHT_F - 78.0f, 20, UI_CYAN);
  }
  ui_text_right(SPACEINVADERS_VERSION, UI_WIDTH_F - 24.0f, UI_HEIGHT_F - 48.0f,
                20, UI_DIM);
}

/* ---- Dispatch ---- */

/* Whether the screen is a settings screen opened from the pause menu, which
   shows the paused game behind it instead of the demo. */
static bool over_paused_game(const App *a) {
  return (a->screen == SCREEN_SETTINGS || a->screen == SCREEN_CONTROLS ||
          a->screen == SCREEN_ACCESS) &&
         a->settings_from == SCREEN_PLAY;
}

void menus_update(App *a) {
  if (!over_paused_game(a)) {
    update_demo(a);
  }
  assets_update_hum(&a->assets, false);
  /* Settings opened from the pause menu hold the boss music too. */
  assets_update_music(&a->assets,
                      over_paused_game(a) ? MUSIC_PAUSED : MUSIC_OFF, 1.0f);

  switch (a->screen) {
  case SCREEN_MENU:
    update_menu(a);
    break;
  case SCREEN_SCORES:
    scores_update(a);
    break;
  case SCREEN_HELP:
    help_update(a);
    break;
  case SCREEN_SETTINGS:
    settings_update(a);
    break;
  case SCREEN_CONTROLS:
    controls_update(a);
    break;
  case SCREEN_ACCESS:
    access_update(a);
    break;
  case SCREEN_PLAY:
    break;
  }
}

void menus_draw(const App *a) {
  render_background(a->time);
  if (over_paused_game(a)) {
    render_world(&a->assets, &a->game, &a->fx, a->time, true);
  } else {
    render_world(&a->assets, &a->demo, &a->fx, a->time, false);
  }
}

void menus_draw_ui(App *a) {
  switch (a->screen) {
  case SCREEN_MENU:
    draw_menu(a);
    break;
  case SCREEN_SCORES:
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, MENUS_DIM);
    scores_draw(a);
    break;
  case SCREEN_HELP:
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, MENUS_DIM);
    help_draw(a);
    break;
  case SCREEN_SETTINGS:
    if (a->settings_from != SCREEN_PLAY) {
      DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, MENUS_DIM);
    }
    settings_draw(a);
    break;
  case SCREEN_CONTROLS:
    if (a->settings_from != SCREEN_PLAY) {
      DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, MENUS_DIM);
    }
    controls_draw(a);
    break;
  case SCREEN_ACCESS:
    if (a->settings_from != SCREEN_PLAY) {
      DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, MENUS_DIM);
    }
    access_draw(a);
    break;
  case SCREEN_PLAY:
    break;
  }
}
