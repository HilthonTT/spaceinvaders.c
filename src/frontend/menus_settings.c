#include "menus_internal.h"

#include "input.h"
#include "ui.h"

#include <stdio.h>

/* The settings: difficulty, volumes, display and a link to the keys. */

/* Rows of the settings screen. */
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
  controls_open(a);
}

void settings_return_to_controls(App *a) {
  assets_play(&a->assets, SFX_UI_BACK);
  a->settings_cursor = SET_CONTROLS;
  a->screen = SCREEN_SETTINGS;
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

void settings_update(App *a) {
  int *cursor = &a->settings_cursor;
  menus_move_cursor(a, cursor, SET_COUNT);

  if (input_pressed(ACTION_BACK) ||
      ui_clicked(a, menus_back_button(SETTINGS_PANEL)) ||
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

void settings_draw(App *a) {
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

  if (ui_button(a, "Back", menus_back_button(p),
                a->settings_cursor == SET_BACK)) {
    a->settings_cursor = SET_BACK;
  }

  static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_ADJUST, PROMPT_BACK};
  static const char *const HINTS[] = {"Choose", "Change", "Back"};
  ui_hints(s, PROMPTS, HINTS, 3, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
}
