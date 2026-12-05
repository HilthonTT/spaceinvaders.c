#include "menus.h"

#include "input.h"
#include "play.h"
#include "render.h"
#include "ui.h"
#include "version.h"
#include "web.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
  MENU_PLAY,
  MENU_DAILY,
  MENU_SCORES,
  MENU_HELP,
  MENU_SETTINGS,
  MENU_QUIT,
  MENU_COUNT,
  /* A page cannot close itself, so in the browser there is no Quit. */
  MENU_SHOWN = WEB_BUILD ? MENU_QUIT : MENU_COUNT,
};

enum {
  SET_DIFFICULTY,
  SET_SFX,
  SET_BEAT,
  SET_SHAKE,
  SET_SCANLINES,
  SET_FULLSCREEN,
  SET_CONTROLS,
  SET_BACK,
  SET_COUNT,
};

/* Rows of the controls screen: one per binding, then two buttons. */
enum {
  CONTROLS_RESET = BIND_COUNT,
  CONTROLS_BACK,
  CONTROLS_COUNT,
};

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

static void back_to_menu(App *a, int cursor) {
  assets_play(&a->assets, SFX_UI_BACK);
  a->menu_cursor = cursor;
  go(a, SCREEN_MENU);
}

static bool move_cursor(App *a, int *cursor, int count) {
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

/* A Back button at the bottom of a panel. */
static Rectangle back_button(Rectangle panel) {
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
  move_cursor(a, &a->menu_cursor, MENU_SHOWN);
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

/* ---- High scores ---- */

static const Rectangle SCORES_PANEL = {UI_WIDTH_F / 2.0f - 300.0f, 40.0f,
                                       600.0f, 640.0f};

/* The arrows either side of the panel that turn between the top ten and
   the lasting stats. */
static Rectangle page_arrow(int side) {
  Rectangle p = SCORES_PANEL;
  float x = side < 0 ? p.x - 66.0f : p.x + p.width + 18.0f;
  return (Rectangle){x, p.y + p.height / 2 - 24.0f, 48.0f, 48.0f};
}

static void update_scores(App *a) {
  if (input_pressed(ACTION_BACK) || input_pressed(ACTION_CONFIRM) ||
      ui_clicked(a, back_button(SCORES_PANEL))) {
    a->new_rank = -1;
    a->scores_page = 0;
    back_to_menu(a, MENU_SCORES);
    return;
  }
  if (input_pressed(ACTION_LEFT) || input_pressed(ACTION_RIGHT) ||
      ui_clicked(a, page_arrow(-1)) || ui_clicked(a, page_arrow(1))) {
    a->scores_page = 1 - a->scores_page;
    assets_play(&a->assets, SFX_UI_MOVE);
  }
}

static void draw_page_arrows(App *a) {
  float nudge = roundf(sinf(a->time * 7.0f) * 1.0f) * 3.0f;
  for (int side = -1; side <= 1; side += 2) {
    Rectangle r = page_arrow(side);
    bool hover = input_device() == DEVICE_MOUSE &&
                 CheckCollisionPointRec(ui_mouse(a), r);
    if (hover) {
      a->hovering = true;
    }
    ui_arrow(r.x + r.width / 2 + (float)side * nudge, r.y + r.height / 2, side,
             hover ? UI_ACCENT : UI_WHITE);
  }
}

static void format_duration(char *out, size_t size, int seconds) {
  int h = seconds / 3600;
  int m = seconds / 60 % 60;
  if (h > 0) {
    snprintf(out, size, "%dh %02dm", h, m);
  } else {
    snprintf(out, size, "%dm %02ds", m, seconds % 60);
  }
}

static void draw_stats_page(App *a) {
  const Stats *st = &a->stats;
  Rectangle p = SCORES_PANEL;
  ui_header_panel(&a->assets, p, "YOUR STATS");

  char values[8][32];
  snprintf(values[0], sizeof(values[0]), "%d", st->games);
  snprintf(values[1], sizeof(values[1]), "%d", st->best_wave);
  snprintf(values[2], sizeof(values[2]), "%d", st->total_score);
  snprintf(values[3], sizeof(values[3]), "%d", st->aliens);
  snprintf(values[4], sizeof(values[4]), "%d", st->motherships);
  snprintf(values[5], sizeof(values[5]), "%d", st->bosses);
  /* As hits out of shots: the font's percent sign reads badly. */
  snprintf(values[6], sizeof(values[6]), "%d / %d", st->hits, st->shots);
  format_duration(values[7], sizeof(values[7]), st->seconds);
  static const char *const LABELS[8] = {
      "Games played",     "Best wave",          "Total score",
      "Aliens destroyed", "Motherships downed", "Hive Queens beaten",
      "Hits / shots",     "Time played",
  };

  float left = p.x + 54.0f;
  float right = p.x + p.width - 54.0f;
  for (int i = 0; i < 8; i++) {
    float row = p.y + 74.0f + (float)i * 54.0f;
    if (i % 2 == 0) {
      DrawRectangleRec(
          (Rectangle){p.x + 27.0f, row - 11.0f, p.width - 54.0f, 50.0f},
          (Color){255, 255, 255, 14});
    }
    ui_text(LABELS[i], left, row, 30, UI_INK_DIM);
    ui_text_right(values[i], right, row, 30, i == 1 ? UI_ACCENT : UI_INK);
  }
  ui_text_centered("Best wave counts games started at wave 1.",
                   p.x + p.width / 2, p.y + 516.0f, 20, UI_INK_DIM);
}

static void draw_scores(App *a) {
  const Assets *s = &a->assets;
  Rectangle p = SCORES_PANEL;
  draw_page_arrows(a);
  if (a->scores_page == 1) {
    draw_stats_page(a);
    ui_button(a, "Back", back_button(p), true);
    return;
  }
  ui_header_panel(s, p, "HIGH SCORES");

  float left = p.x + 54.0f;
  float right = p.x + p.width - 54.0f;
  float y = p.y + 60.0f;
  ui_text("RANK", left, y, 20, UI_INK_DIM);
  ui_text("NAME", left + 102.0f, y, 20, UI_INK_DIM);
  ui_text_right("SCORE", right - 120.0f, y, 20, UI_INK_DIM);
  ui_text_right("WAVE", right, y, 20, UI_INK_DIM);

  static const char *const PLACES[] = {"1ST", "2ND", "3RD"};
  static const Color PLACE_COLORS[] = {
      {255, 214, 92, 255}, {200, 214, 232, 255}, {222, 150, 96, 255}};
  for (int i = 0; i < a->scores.count; i++) {
    const HighScore *e = &a->scores.entries[i];
    float row = y + 36.0f + (float)i * 45.0f;
    Rectangle band = {p.x + 27.0f, row - 9.0f, p.width - 54.0f, 42.0f};
    if (i == a->new_rank) {
      bool on = fmodf(a->time * 4.0f, 2.0f) < 1.0f;
      DrawRectangleRec(band, on ? (Color){226, 102, 91, 200}
                                : (Color){142, 63, 56, 200});
    } else if (i % 2 == 0) {
      DrawRectangleRec(band, (Color){255, 255, 255, 14});
    }

    Color ink = i < 3 ? UI_INK : UI_INK_DIM;
    char text[32];
    if (i < 3) {
      snprintf(text, sizeof(text), "%s", PLACES[i]);
    } else {
      snprintf(text, sizeof(text), "%dTH", i + 1);
    }
    ui_text(text, left, row, 30, i < 3 ? PLACE_COLORS[i] : UI_INK_DIM);
    ui_text(e->name, left + 102.0f, row, 30, ink);
    if (e->difficulty != DIFFICULTY_NORMAL) {
      /* Easy and hard scores are tagged so the table stays fair. */
      bool easy = e->difficulty == DIFFICULTY_EASY;
      ui_text(easy ? "EASY" : "HARD",
              left + 112.0f + ui_text_width(e->name, 30), row + 6.0f, 20,
              easy ? UI_GREEN : UI_RED);
    }
    snprintf(text, sizeof(text), "%d", e->score);
    ui_text_right(text, right - 120.0f, row, 30, ink);
    snprintf(text, sizeof(text), "%d", e->wave);
    ui_text_right(text, right, row, 30, ink);
  }

  ui_button(a, "Back", back_button(p), true);
}

/* ---- How to play ---- */

static const Rectangle HELP_PANEL = {36.0f, 45.0f, UI_WIDTH_F - 72.0f, 645.0f};

static void update_help(App *a) {
  if (input_pressed(ACTION_BACK) || input_pressed(ACTION_CONFIRM) ||
      ui_clicked(a, back_button(HELP_PANEL))) {
    back_to_menu(a, MENU_HELP);
  }
}

/* A dark slot with a slate rim behind a sprite. */
static void sprite_tile(const Assets *s, Tex sheet, Rectangle src, float x,
                        float y, float size, float scale) {
  DrawRectangleRec((Rectangle){x, y, size, size}, (Color){81, 95, 107, 255});
  DrawRectangleRec((Rectangle){x + 3, y + 3, size - 6, size - 6},
                   (Color){14, 16, 30, 255});
  float w = src.width * scale;
  float h = src.height * scale;
  ui_sprite(s, sheet, src, floorf(x + (size - w) / 2),
            floorf(y + (size - h) / 2), scale, WHITE);
}

static void section(const char *title, float x, float y) {
  ui_text(title, x, y, 30, UI_ACCENT);
  DrawRectangle((int)x, (int)(y + 39.0f), 297, 3, (Color){81, 95, 107, 255});
}

/* The controls on the help screen, as keys or gamepad buttons. */
static void draw_help_keys(const Assets *s, float col1, float top) {
  static const struct {
    Prompt prompt;
    const char *label;
  } CONTROLS[] = {
      {PROMPT_MOVE, "Move"},
      {PROMPT_FIRE, "Fire (hold)"},
      {PROMPT_PAUSE, "Pause"},
  };
  for (int i = 0; i < 3; i++) {
    float y = top + 54.0f + (float)i * 62.0f;
    /* Rebound keys can need two keycaps, so the label follows them. */
    float w = ui_prompt(s, CONTROLS[i].prompt, col1, y, 48.0f);
    ui_text(CONTROLS[i].label, col1 + fmaxf(66.0f, w + 14.0f), y + 9.0f, 30,
            UI_INK);
  }
  /* Every key bound, which Settings > Controls changes. */
  static const struct {
    const char *label;
    Binding binding;
  } KEYS[] = {{"Fire:", BIND_FIRE}, {"Pause:", BIND_PAUSE}};
  char line[96];
  char left[32];
  char right[32];
  input_binding_keys(BIND_LEFT, left, sizeof(left));
  input_binding_keys(BIND_RIGHT, right, sizeof(right));
  snprintf(line, sizeof(line), "Move: %s / %s", left, right);
  ui_text(line, col1, top + 236.0f, 20, UI_INK_DIM);
  for (int i = 0; i < 2; i++) {
    char keys[40];
    input_binding_keys(KEYS[i].binding, keys, sizeof(keys));
    snprintf(line, sizeof(line), "%s %s", KEYS[i].label, keys);
    ui_text(line, col1, top + 266.0f + (float)i * 30.0f, 20, UI_INK_DIM);
  }
  ui_text("Change keys in Settings.", col1, top + 326.0f, 20, UI_INK_DIM);
}

static void draw_help(App *a) {
  const Assets *s = &a->assets;
  Rectangle p = HELP_PANEL;
  ui_header_panel(s, p, "HOW TO PLAY");

  float top = p.y + 70.0f;
  float col1 = p.x + 48.0f;
  float col2 = p.x + 384.0f;
  float col3 = p.x + 728.0f;

  /* Controls. */
  section("CONTROLS", col1, top);
  if (input_touch_shown()) {
    static const char *const TOUCH[][2] = {
        {"Move", "Hold the left side"},
        {"Fire", "Hold the right side"},
        {"Pause", "Tap the top corner"},
    };
    for (int i = 0; i < 3; i++) {
      float y = top + 54.0f + (float)i * 62.0f;
      ui_text(TOUCH[i][0], col1, y, 30, UI_INK);
      ui_text(TOUCH[i][1], col1, y + 34.0f, 20, UI_INK_DIM);
    }
    ui_text("Keys and gamepads", col1, top + 266.0f, 20, UI_INK_DIM);
    ui_text("work too.", col1, top + 296.0f, 20, UI_INK_DIM);
  } else {
    draw_help_keys(s, col1, top);
  }

  /* Enemies. */
  section("ENEMIES", col2, top);
  struct {
    Tex sheet;
    Rectangle src;
    float scale;
    const char *name;
    const char *points;
  } enemies[] = {
      {TEX_ALIENS, render_alien_frame(ALIEN_DART, (int)(a->time * 6.0f)), 3.0f,
       "Dart", "30 pts, dives"},
      {TEX_ALIENS, render_alien_frame(ALIEN_CRAB, (int)(a->time * 6.0f)), 3.0f,
       "Crab", "20 pts, dives"},
      {TEX_ALIENS, render_alien_frame(ALIEN_BRUTE, (int)(a->time * 6.0f)), 3.0f,
       "Brute", "10 pts, armoured"},
      {TEX_ALIENS, render_ufo_frame((int)(a->time * 8.0f)), 1.0f, "Mothership",
       "50-300 pts"},
      {TEX_INVADERS, render_boss_frame(), 2.0f, "Hive Queen", "1000+ pts"},
  };
  for (int i = 0; i < 5; i++) {
    float y = top + 54.0f + (float)i * 66.0f;
    Rectangle src = enemies[i].src;
    if (enemies[i].sheet == TEX_ALIENS && src.width == 32.0f) {
      /* The alien frames have empty space on both sides. */
      src.x += 8.0f;
      src.width = 16.0f;
    }
    sprite_tile(s, enemies[i].sheet, src, col2, y, 57.0f, enemies[i].scale);
    ui_text(enemies[i].name, col2 + 72.0f, y + 3.0f, 30, UI_INK);
    ui_text(enemies[i].points, col2 + 72.0f, y + 36.0f, 20, UI_INK_DIM);
  }

  /* Power-ups. */
  section("POWER-UPS", col3, top);
  static const char *const DESCRIPTIONS[POWER_COUNT] = {
      "Fire much faster",
      "Three shots at once",
      "Blocks one hit",
      "One more ship",
  };
  for (int i = 0; i < POWER_COUNT; i++) {
    float y = top + 54.0f + (float)i * 66.0f;
    sprite_tile(s, TEX_INVADERS, render_power_frame((PowerKind)i), col3, y,
                57.0f, 4.0f);
    ui_text(game_power_name((PowerKind)i), col3 + 72.0f, y + 3.0f, 30, UI_INK);
    ui_text(DESCRIPTIONS[i], col3 + 72.0f, y + 36.0f, 20, UI_INK_DIM);
  }
  ui_text("Dropped by aliens", col3, top + 324.0f, 20, UI_INK_DIM);
  ui_text("and the mothership.", col3, top + 354.0f, 20, UI_INK_DIM);

  /* Rules. */
  float rules = top + 400.0f;
  DrawRectangle((int)(p.x + 45.0f), (int)(rules - 18.0f),
                (int)(p.width - 90.0f), 3, (Color){81, 95, 107, 255});
  ui_text_centered("Clear every alien to finish a wave. Every fifth wave, "
                   "the Hive Queen attacks.",
                   p.x + p.width / 2, rules, 20, UI_INK);
  ui_text_centered("Don't let the formation land. Extra ship every 5000 "
                   "points.",
                   p.x + p.width / 2, rules + 30.0f, 20, UI_INK);
  ui_text_centered("Hits in a row build up to a x4 multiplier. Divers, close "
                   "kills and grazes pay extra.",
                   p.x + p.width / 2, rules + 60.0f, 20, UI_ACCENT);

  ui_button(a, "Back", back_button(p), true);
}

/* ---- Settings ---- */

static const Rectangle SETTINGS_PANEL = {UI_WIDTH_F / 2.0f - 320.0f, 60.0f,
                                         640.0f, 600.0f};

static Rectangle setting_row(int i) {
  Rectangle p = SETTINGS_PANEL;
  return (Rectangle){p.x + 30.0f, p.y + 66.0f + (float)i * 62.0f,
                     p.width - 60.0f, 54.0f};
}

/* The left and right arrow areas of a row's control. */
static Rectangle arrow_rect(int row, int side) {
  Rectangle r = setting_row(row);
  float right = r.x + r.width - 12.0f;
  float x = side < 0 ? right - 300.0f : right - 40.0f;
  return (Rectangle){x, r.y + 7.0f, 40.0f, 40.0f};
}

static bool is_volume(int row) {
  return row == SET_SFX || row == SET_BEAT;
}

/* Rows a click or Confirm changes, rather than left and right only. */
static bool steps_on_click(int row) {
  return !is_volume(row) && row != SET_CONTROLS && row != SET_BACK;
}

static void change_setting(App *a, int row, int dir) {
  Settings *s = &a->settings;
  switch (row) {
  case SET_DIFFICULTY:
    s->difficulty =
        (Difficulty)(((int)s->difficulty + (int)DIFFICULTY_COUNT + dir) %
                     (int)DIFFICULTY_COUNT);
    if (a->settings_from == SCREEN_PLAY) {
      app_message(a, "The difficulty changes from the next game");
    }
    break;
  case SET_SFX:
    s->sfx_volume += dir;
    break;
  case SET_BEAT:
    s->beat_volume += dir;
    break;
  case SET_SHAKE:
    s->screen_shake = !s->screen_shake;
    break;
  case SET_SCANLINES:
    s->scanlines = !s->scanlines;
    break;
  case SET_FULLSCREEN:
    s->fullscreen = !s->fullscreen;
    break;
  default:
    return;
  }
  if (s->sfx_volume < 0) {
    s->sfx_volume = 0;
  }
  if (s->sfx_volume > SETTINGS_VOLUME_MAX) {
    s->sfx_volume = SETTINGS_VOLUME_MAX;
  }
  if (s->beat_volume < 0) {
    s->beat_volume = 0;
  }
  if (s->beat_volume > SETTINGS_VOLUME_MAX) {
    s->beat_volume = SETTINGS_VOLUME_MAX;
  }
  app_apply_settings(a);
  app_save_settings(a);
  assets_play(&a->assets, row == SET_BEAT ? SFX_BEAT : SFX_UI_MOVE);
}

static void open_controls(App *a) {
  assets_play(&a->assets, SFX_UI_SELECT);
  a->controls_cursor = 0;
  a->controls_slot = 0;
  a->rebinding = false;
  a->screen = SCREEN_CONTROLS;
}

static void leave_settings(App *a) {
  assets_play(&a->assets, SFX_UI_BACK);
  if (a->settings_from == SCREEN_PLAY) {
    a->screen = SCREEN_PLAY;
  } else {
    a->menu_cursor = MENU_SETTINGS;
    a->screen = SCREEN_MENU;
  }
}

static void update_settings(App *a) {
  int *cursor = &a->settings_cursor;
  move_cursor(a, cursor, SET_COUNT);

  if (input_pressed(ACTION_BACK) ||
      ui_clicked(a, back_button(SETTINGS_PANEL)) ||
      (*cursor == SET_BACK && input_pressed(ACTION_CONFIRM))) {
    leave_settings(a);
    return;
  }

  if (ui_clicked(a, setting_row(SET_CONTROLS)) ||
      (*cursor == SET_CONTROLS &&
       (input_pressed(ACTION_CONFIRM) || input_pressed(ACTION_RIGHT)))) {
    open_controls(a);
    return;
  }

  if (input_device() == DEVICE_MOUSE) {
    for (int i = 0; i < SET_BACK; i++) {
      if (CheckCollisionPointRec(ui_mouse(a), setting_row(i))) {
        *cursor = i;
      }
      if (i == SET_CONTROLS) {
        continue;
      }
      if (ui_clicked(a, arrow_rect(i, -1))) {
        change_setting(a, i, -1);
      } else if (ui_clicked(a, arrow_rect(i, 1)) ||
                 (steps_on_click(i) && ui_clicked(a, setting_row(i)))) {
        change_setting(a, i, 1);
      }
    }
  }

  if (input_pressed(ACTION_LEFT)) {
    change_setting(a, *cursor, -1);
  } else if (input_pressed(ACTION_RIGHT) ||
             (steps_on_click(*cursor) && input_pressed(ACTION_CONFIRM))) {
    change_setting(a, *cursor, 1);
  }
}

static void draw_arrow(const App *a, Rectangle r, int dir, bool lit) {
  bool hover =
      input_device() == DEVICE_MOUSE && CheckCollisionPointRec(ui_mouse(a), r);
  Color c = hover ? UI_ACCENT : lit ? UI_INK : (Color){81, 95, 107, 255};
  ui_arrow(r.x + r.width / 2, r.y + r.height / 2, dir, c);
}

static void draw_settings(App *a) {
  const Assets *s = &a->assets;
  Rectangle p = SETTINGS_PANEL;
  if (a->settings_from == SCREEN_PLAY) {
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 160});
  }
  ui_header_panel(s, p, "SETTINGS");

  static const char *const LABELS[SET_BACK] = {
      "Difficulty", "Sound effects", "March beat", "Screen shake",
      "Scanlines",  "Fullscreen",    "Controls",
  };
  const Settings *st = &a->settings;
  bool toggles[SET_BACK] = {
      false,         false,          false, st->screen_shake,
      st->scanlines, st->fullscreen, false};

  for (int i = 0; i < SET_BACK; i++) {
    Rectangle r = setting_row(i);
    bool selected = a->settings_cursor == i;
    if (selected) {
      DrawRectangleRec(r, (Color){226, 102, 91, 60});
      DrawRectangleLinesEx(r, 3.0f, (Color){226, 102, 91, 255});
    }
    ui_text(LABELS[i], r.x + 21.0f, r.y + 13.0f, 30,
            selected ? UI_INK : UI_INK_DIM);

    if (i == SET_CONTROLS) {
      /* Opens a screen of its own. */
      Rectangle right = arrow_rect(i, 1);
      draw_arrow(a, right, 1, selected);
      ui_text_right("Change keys", right.x - 8.0f, r.y + 13.0f, 30,
                    selected ? UI_INK : UI_INK_DIM);
      continue;
    }

    Rectangle left = arrow_rect(i, -1);
    Rectangle right = arrow_rect(i, 1);
    draw_arrow(a, left, -1, selected);
    draw_arrow(a, right, 1, selected);
    float mid_x = left.x + left.width + 8.0f;
    float mid_w = right.x - 8.0f - mid_x;
    if (i == SET_DIFFICULTY) {
      Color c = st->difficulty == DIFFICULTY_EASY   ? UI_GREEN
                : st->difficulty == DIFFICULTY_HARD ? UI_RED
                                                    : UI_INK;
      ui_text_centered(waves_difficulty_name(st->difficulty), mid_x + mid_w / 2,
                       r.y + 13.0f, 30, c);
    } else if (is_volume(i)) {
      int v = i == SET_SFX ? st->sfx_volume : st->beat_volume;
      ui_bar((Rectangle){mid_x, r.y + 16.0f, mid_w - 54.0f, 24.0f},
             (float)v / (float)SETTINGS_VOLUME_MAX,
             i == SET_SFX ? UI_BAR_BLUE : UI_BAR_GREEN);
      char text[8];
      snprintf(text, sizeof(text), "%d", v);
      ui_text_right(text, mid_x + mid_w, r.y + 13.0f, 30, UI_INK);
    } else {
      /* The UI pack's green and red buttons, with the word beside them. */
      bool on = toggles[i];
      float x = mid_x + mid_w / 2 - 66.0f;
      ui_icon(s, on ? TEX_TOGGLE_ON : TEX_TOGGLE_OFF, x, r.y + 3.0f, 48.0f);
      ui_text(on ? "ON" : "OFF", x + 60.0f, r.y + 13.0f, 30,
              on ? UI_GREEN : UI_RED);
    }
  }

  if (ui_button(a, "Back", back_button(p), a->settings_cursor == SET_BACK)) {
    a->settings_cursor = SET_BACK;
  }

  static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_ADJUST, PROMPT_BACK};
  static const char *const HINTS[] = {"Choose", "Change", "Back"};
  ui_hints(s, PROMPTS, HINTS, 3, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
}

/* ---- Controls ---- */

static const Rectangle CONTROLS_PANEL = {UI_WIDTH_F / 2.0f - 390.0f, 60.0f,
                                         780.0f, 600.0f};

static Rectangle binding_row(int i) {
  Rectangle p = CONTROLS_PANEL;
  return (Rectangle){p.x + 30.0f, p.y + 70.0f + (float)i * 70.0f,
                     p.width - 60.0f, 58.0f};
}

static Rectangle key_slot(int row, int slot) {
  Rectangle r = binding_row(row);
  const float w = 117.0f;
  const float gap = 12.0f;
  float x =
      r.x + r.width - 9.0f - (float)(SETTINGS_KEYS - slot) * (w + gap) + gap;
  return (Rectangle){x, r.y + 6.0f, w, 46.0f};
}

static Rectangle reset_button(void) {
  return (Rectangle){UI_WIDTH_F / 2.0f - 180.0f, CONTROLS_PANEL.y + 432.0f,
                     360.0f, 56.0f};
}

static void controls_changed(App *a) {
  app_save_settings(a);
  assets_play(&a->assets, SFX_UI_SELECT);
}

static void leave_controls(App *a) {
  assets_play(&a->assets, SFX_UI_BACK);
  a->rebinding = false;
  a->settings_cursor = SET_CONTROLS;
  a->screen = SCREEN_SETTINGS;
}

/* Binds the next key pressed to the selected slot. Escape, the gamepad's
   Back button or a click elsewhere cancels. */
static void read_rebind(App *a) {
  int key = input_key_pressed();
  if (key == 0) {
    if (input_pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
      assets_play(&a->assets, SFX_UI_BACK);
      a->rebinding = false;
    } else if (input_click_pressed()) {
      a->rebinding = false;
    }
    return;
  }
  if (key == KEY_ESCAPE) {
    assets_play(&a->assets, SFX_UI_BACK);
    a->rebinding = false;
    return;
  }
  if (input_key_reserved(key)) {
    char text[MESSAGE_MAX];
    snprintf(text, sizeof(text), "%s is kept for the menus",
             input_key_name(key));
    app_message(a, text);
    assets_play(&a->assets, SFX_UI_BACK);
    return;
  }

  Binding binding = (Binding)a->controls_cursor;
  int before = settings_binding_for(&a->settings, key);
  settings_bind(&a->settings, binding, a->controls_slot, key);
  if (before >= 0 && before != (int)binding) {
    char text[MESSAGE_MAX];
    snprintf(text, sizeof(text), "%s moved from %s", input_key_name(key),
             input_binding_label((Binding)before));
    app_message(a, text);
  }
  a->rebinding = false;
  controls_changed(a);
}

static void update_controls(App *a) {
  if (a->rebinding) {
    read_rebind(a);
    return;
  }

  int *cursor = &a->controls_cursor;
  move_cursor(a, cursor, CONTROLS_COUNT);

  if (input_pressed(ACTION_BACK) ||
      ui_clicked(a, back_button(CONTROLS_PANEL)) ||
      (*cursor == CONTROLS_BACK && input_pressed(ACTION_CONFIRM))) {
    leave_controls(a);
    return;
  }

  if (ui_clicked(a, reset_button()) ||
      (*cursor == CONTROLS_RESET && input_pressed(ACTION_CONFIRM))) {
    Settings defaults = settings_default();
    memcpy(a->settings.keys, defaults.keys, sizeof(KeyBindings));
    controls_changed(a);
    app_message(a, "Keys reset to the defaults");
    return;
  }

  for (int row = 0; row < BIND_COUNT; row++) {
    for (int slot = 0; slot < SETTINGS_KEYS; slot++) {
      if (ui_clicked(a, key_slot(row, slot))) {
        *cursor = row;
        a->controls_slot = slot;
        a->rebinding = true;
        assets_play(&a->assets, SFX_UI_SELECT);
        return;
      }
    }
  }

  if (*cursor >= BIND_COUNT) {
    return;
  }
  if (input_pressed(ACTION_LEFT) && a->controls_slot > 0) {
    a->controls_slot--;
    assets_play(&a->assets, SFX_UI_MOVE);
  } else if (input_pressed(ACTION_RIGHT) &&
             a->controls_slot < SETTINGS_KEYS - 1) {
    a->controls_slot++;
    assets_play(&a->assets, SFX_UI_MOVE);
  } else if (input_pressed(ACTION_CONFIRM)) {
    a->rebinding = true;
    assets_play(&a->assets, SFX_UI_SELECT);
  } else if (IsKeyPressed(KEY_DELETE)) {
    settings_bind(&a->settings, (Binding)*cursor, a->controls_slot, 0);
    controls_changed(a);
  }
}

static void draw_controls(App *a) {
  const Assets *s = &a->assets;
  Rectangle p = CONTROLS_PANEL;
  if (a->settings_from == SCREEN_PLAY) {
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 160});
  }
  ui_header_panel(s, p, "CONTROLS");

  Vector2 mouse = ui_mouse(a);
  bool pointing = input_device() == DEVICE_MOUSE;
  for (int row = 0; row < BIND_COUNT; row++) {
    Rectangle r = binding_row(row);
    bool selected = a->controls_cursor == row;
    if (selected) {
      DrawRectangleRec(r, (Color){226, 102, 91, 60});
      DrawRectangleLinesEx(r, 3.0f, (Color){226, 102, 91, 255});
    }
    ui_text(input_binding_label((Binding)row), r.x + 21.0f, r.y + 15.0f, 30,
            selected ? UI_INK : UI_INK_DIM);

    for (int slot = 0; slot < SETTINGS_KEYS; slot++) {
      Rectangle k = key_slot(row, slot);
      bool here = selected && a->controls_slot == slot;
      bool hover = pointing && CheckCollisionPointRec(mouse, k);
      if (hover) {
        a->hovering = true;
      }
      bool waiting = here && a->rebinding;
      DrawRectangleRec(k, (Color){81, 95, 107, 255});
      DrawRectangleRec((Rectangle){k.x + 3, k.y + 3, k.width - 6, k.height - 6},
                       waiting ? (Color){90, 40, 44, 255}
                               : (Color){14, 16, 30, 255});
      if (here || hover) {
        DrawRectangleLinesEx(k, 3.0f, waiting ? UI_ACCENT : UI_INK);
      }
      int key = a->settings.keys[row][slot];
      const char *name =
          waiting    ? (fmodf(a->time * 3.0f, 2.0f) < 1.0f ? "Press" : "")
          : key != 0 ? input_key_name(key)
                     : "-";
      ui_text_centered(name, k.x + k.width / 2, k.y + 13.0f, 20,
                       waiting    ? UI_ACCENT
                       : key != 0 ? UI_INK
                                  : UI_INK_DIM);
    }
  }

  ui_text_centered("Escape always pauses. Enter, F11, Backspace and",
                   p.x + p.width / 2, p.y + 356.0f, 20, UI_INK_DIM);
  ui_text_centered("Delete stay with the menus. Delete clears a key.",
                   p.x + p.width / 2, p.y + 384.0f, 20, UI_INK_DIM);

  if (ui_button(a, "Reset to defaults", reset_button(),
                a->controls_cursor == CONTROLS_RESET)) {
    a->controls_cursor = CONTROLS_RESET;
  }
  if (ui_button(a, "Back", back_button(p),
                a->controls_cursor == CONTROLS_BACK)) {
    a->controls_cursor = CONTROLS_BACK;
  }

  if (a->rebinding) {
    static const Prompt PROMPTS[] = {PROMPT_BACK};
    static const char *const HINTS[] = {"Press a key to bind, or cancel"};
    ui_hints(s, PROMPTS, HINTS, 1, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
  } else {
    static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_ADJUST,
                                     PROMPT_CONFIRM, PROMPT_BACK};
    static const char *const HINTS[] = {"Choose", "Slot", "Bind", "Back"};
    ui_hints(s, PROMPTS, HINTS, 4, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
  }
}

/* ---- Dispatch ---- */

/* Whether the screen is a settings screen opened from the pause menu, which
   shows the paused game behind it instead of the demo. */
static bool over_paused_game(const App *a) {
  return (a->screen == SCREEN_SETTINGS || a->screen == SCREEN_CONTROLS) &&
         a->settings_from == SCREEN_PLAY;
}

void menus_update(App *a) {
  if (!over_paused_game(a)) {
    update_demo(a);
  }
  assets_update_hum(&a->assets, false);

  switch (a->screen) {
  case SCREEN_MENU:
    update_menu(a);
    break;
  case SCREEN_SCORES:
    update_scores(a);
    break;
  case SCREEN_HELP:
    update_help(a);
    break;
  case SCREEN_SETTINGS:
    update_settings(a);
    break;
  case SCREEN_CONTROLS:
    update_controls(a);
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
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 120});
    draw_scores(a);
    break;
  case SCREEN_HELP:
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 120});
    draw_help(a);
    break;
  case SCREEN_SETTINGS:
    if (a->settings_from != SCREEN_PLAY) {
      DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 120});
    }
    draw_settings(a);
    break;
  case SCREEN_CONTROLS:
    if (a->settings_from != SCREEN_PLAY) {
      DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 120});
    }
    draw_controls(a);
    break;
  case SCREEN_PLAY:
    break;
  }
}
