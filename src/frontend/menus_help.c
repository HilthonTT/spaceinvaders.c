#include "menus_internal.h"

#include "input.h"
#include "render.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

/* How to play: the controls, the enemies, the power-ups and the rules. */

static const Rectangle HELP_PANEL = {36.0f, 45.0f, UI_WIDTH_F - 72.0f, 645.0f};

void help_update(App *a) {
  if (input_pressed(ACTION_BACK) || input_pressed(ACTION_CONFIRM) ||
      ui_clicked(a, menus_back_button(HELP_PANEL))) {
    menus_back_to_menu(a, MENU_HELP);
  }
}

/* A dark slot with a slate rim behind a sprite. */
static void sprite_tile(const Assets *s, Tex sheet, Rectangle src, float x,
                        float y, float size, float scale, Color tint) {
  DrawRectangleRec((Rectangle){x, y, size, size}, (Color){81, 95, 107, 255});
  DrawRectangleRec((Rectangle){x + 3, y + 3, size - 6, size - 6},
                   (Color){14, 16, 30, 255});
  float w = src.width * scale;
  float h = src.height * scale;
  ui_sprite(s, sheet, src, floorf(x + (size - w) / 2),
            floorf(y + (size - h) / 2), scale, tint);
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

void help_draw(App *a) {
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
    bool left = a->settings.touch_left_handed;
    const char *const TOUCH[][2] = {
        {"Move", left ? "Hold the right side" : "Hold the left side"},
        {"Fire", left ? "Hold the left side" : "Hold the right side"},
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
    Color tint;
  } enemies[] = {
      {TEX_ALIENS, render_alien_frame(ALIEN_DART, (int)(a->time * 6.0f)), 3.0f,
       "Dart", "30 pts, dives", WHITE},
      {TEX_ALIENS, render_alien_frame(ALIEN_CRAB, (int)(a->time * 6.0f)), 3.0f,
       "Crab", "20 pts, dives", WHITE},
      {TEX_ALIENS, render_alien_frame(ALIEN_BRUTE, (int)(a->time * 6.0f)), 3.0f,
       "Brute", "10 pts, armoured", WHITE},
      {TEX_ALIENS, render_ufo_frame((int)(a->time * 8.0f)), 1.0f, "Mothership",
       "50-300 pts", WHITE},
      /* The two bosses take turns here as they do in the game. */
      {TEX_INVADERS, render_boss_frame(), 2.0f, "Hive Queen", "Boss, 1000+ pts",
       WHITE},
  };
  if (fmodf(a->time, 6.0f) >= 3.0f) {
    enemies[4].sheet = TEX_ALIENS;
    enemies[4].src = render_ufo_frame((int)(a->time * 6.0f));
    enemies[4].scale = 1.0f;
    enemies[4].name = waves_boss_name(BOSS_DREADNOUGHT);
    /* Redder than the mothership it is a giant version of. */
    enemies[4].tint = (Color){255, 190, 200, 255};
  }
  for (int i = 0; i < 5; i++) {
    float y = top + 54.0f + (float)i * 66.0f;
    Rectangle src = enemies[i].src;
    if (enemies[i].sheet == TEX_ALIENS && src.width == 32.0f) {
      /* The alien frames have empty space on both sides. */
      src.x += 8.0f;
      src.width = 16.0f;
    }
    sprite_tile(s, enemies[i].sheet, src, col2, y, 57.0f, enemies[i].scale,
                enemies[i].tint);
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
                57.0f, 4.0f, WHITE);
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
                   "a boss attacks.",
                   p.x + p.width / 2, rules, 20, UI_INK);
  ui_text_centered("Don't let the formation land. Extra ship every 5000 "
                   "points.",
                   p.x + p.width / 2, rules + 30.0f, 20, UI_INK);
  ui_text_centered("Hits in a row build up to a x4 multiplier. Divers, close "
                   "kills and grazes pay extra.",
                   p.x + p.width / 2, rules + 60.0f, 20, UI_ACCENT);

  ui_button(a, "Back", menus_back_button(p), true);
}
