#include "menus_internal.h"

#include "input.h"
#include "ui.h"

#include <stdio.h>

/* The settings screen and the accessibility screen it opens. Both are
   lists of rows built from the same kinds: a choice stepped with left and
   right, a volume, an on and off toggle, or a link to another screen. */

typedef enum {
  OPT_DIFFICULTY,
  OPT_SFX,
  OPT_BEAT,
  OPT_SCANLINES,
  OPT_FULLSCREEN,
  OPT_CONTROLS,
  OPT_ACCESS,
  OPT_SHAKE,
  OPT_FLASHING,
  OPT_COLOUR,
  OPT_OUTLINE,
  OPT_TOUCH_SIZE,
  OPT_TOUCH_HAND,
  OPT_BACK,
} Option;

typedef enum {
  KIND_CHOICE,
  KIND_VOLUME,
  KIND_TOGGLE,
  KIND_LINK,
  KIND_BACK,
} Kind;

static const Option SETTINGS_ROWS[] = {
    OPT_DIFFICULTY, OPT_SFX,      OPT_BEAT,   OPT_SCANLINES,
    OPT_FULLSCREEN, OPT_CONTROLS, OPT_ACCESS, OPT_BACK,
};

static const Option ACCESS_ROWS[] = {
    OPT_SHAKE,      OPT_FLASHING,   OPT_COLOUR, OPT_OUTLINE,
    OPT_TOUCH_SIZE, OPT_TOUCH_HAND, OPT_BACK,
};

enum {
  SETTINGS_ROW_COUNT = (int)(sizeof(SETTINGS_ROWS) / sizeof(SETTINGS_ROWS[0])),
  ACCESS_ROW_COUNT = (int)(sizeof(ACCESS_ROWS) / sizeof(ACCESS_ROWS[0])),
};

typedef struct {
  const char *title;
  Rectangle panel;
  const Option *rows;
  int count;
} Page;

static const Page SETTINGS_PAGE = {
    "SETTINGS",
    {UI_WIDTH_F / 2.0f - 320.0f, 60.0f, 640.0f, 600.0f},
    SETTINGS_ROWS,
    SETTINGS_ROW_COUNT,
};

/* Wider, for its longer labels. */
static const Page ACCESS_PAGE = {
    "ACCESSIBILITY",
    {UI_WIDTH_F / 2.0f - 400.0f, 60.0f, 800.0f, 600.0f},
    ACCESS_ROWS,
    ACCESS_ROW_COUNT,
};

static Kind option_kind(Option option) {
  switch (option) {
  case OPT_DIFFICULTY:
  case OPT_TOUCH_SIZE:
  case OPT_TOUCH_HAND:
    return KIND_CHOICE;
  case OPT_SFX:
  case OPT_BEAT:
    return KIND_VOLUME;
  case OPT_CONTROLS:
  case OPT_ACCESS:
    return KIND_LINK;
  case OPT_BACK:
    return KIND_BACK;
  case OPT_SCANLINES:
  case OPT_FULLSCREEN:
  case OPT_SHAKE:
  case OPT_FLASHING:
  case OPT_COLOUR:
  case OPT_OUTLINE:
    break;
  }
  return KIND_TOGGLE;
}

static const char *option_label(Option option) {
  switch (option) {
  case OPT_DIFFICULTY:
    return "Difficulty";
  case OPT_SFX:
    return "Sound effects";
  case OPT_BEAT:
    return "Beat & music";
  case OPT_SCANLINES:
    return "Scanlines";
  case OPT_FULLSCREEN:
    return "Fullscreen";
  case OPT_CONTROLS:
    return "Controls";
  case OPT_ACCESS:
    return "Accessibility";
  case OPT_SHAKE:
    return "Screen shake";
  case OPT_FLASHING:
    return "Reduce flashing";
  case OPT_COLOUR:
    return "Colour-blind mode";
  case OPT_OUTLINE:
    return "Outline enemy shots";
  case OPT_TOUCH_SIZE:
    return "Touch buttons";
  case OPT_TOUCH_HAND:
    return "Touch fire button";
  case OPT_BACK:
    break;
  }
  return "Back";
}

/* The setting a toggle row turns on and off. */
static bool *option_toggle(Settings *s, Option option) {
  switch (option) {
  case OPT_SCANLINES:
    return &s->scanlines;
  case OPT_FULLSCREEN:
    return &s->fullscreen;
  case OPT_SHAKE:
    return &s->screen_shake;
  case OPT_FLASHING:
    return &s->reduce_flashing;
  case OPT_COLOUR:
    return &s->colour_blind;
  case OPT_OUTLINE:
    return &s->outline_shots;
  case OPT_TOUCH_HAND:
    return &s->touch_left_handed;
  default:
    return NULL;
  }
}

static int clamp_volume(int v) {
  return v < 0 ? 0 : v > SETTINGS_VOLUME_MAX ? SETTINGS_VOLUME_MAX : v;
}

static void change_option(App *a, Option option, int dir) {
  Settings *s = &a->settings;
  bool *toggle = option_toggle(s, option);
  switch (option) {
  case OPT_DIFFICULTY:
    s->difficulty =
        (Difficulty)(((int)s->difficulty + (int)DIFFICULTY_COUNT + dir) %
                     (int)DIFFICULTY_COUNT);
    if (a->settings_from == SCREEN_PLAY) {
      app_message(a, "The difficulty changes from the next game");
    }
    break;
  case OPT_TOUCH_SIZE:
    s->touch_size =
        (TouchSize)(((int)s->touch_size + (int)TOUCH_SIZE_COUNT + dir) %
                    (int)TOUCH_SIZE_COUNT);
    break;
  case OPT_SFX:
    s->sfx_volume = clamp_volume(s->sfx_volume + dir);
    break;
  case OPT_BEAT:
    s->beat_volume = clamp_volume(s->beat_volume + dir);
    break;
  default:
    if (toggle == NULL) {
      return;
    }
    *toggle = !*toggle;
    break;
  }
  app_apply_settings(a);
  app_save_settings(a);
  assets_play(&a->assets, option == OPT_BEAT ? SFX_BEAT : SFX_UI_MOVE);
}

/* ---- Layout ---- */

static Rectangle option_row(const Page *page, int i) {
  Rectangle p = page->panel;
  return (Rectangle){p.x + 30.0f, p.y + 66.0f + (float)i * 62.0f,
                     p.width - 60.0f, 54.0f};
}

/* The left and right arrow areas of a row's control. */
static Rectangle arrow_rect(const Page *page, int row, int side) {
  Rectangle r = option_row(page, row);
  float right = r.x + r.width - 12.0f;
  float x = side < 0 ? right - 300.0f : right - 40.0f;
  return (Rectangle){x, r.y + 7.0f, 40.0f, 40.0f};
}

/* Rows a click or Confirm changes, rather than left and right only. */
static bool steps_on_click(Option option) {
  Kind kind = option_kind(option);
  return kind == KIND_CHOICE || kind == KIND_TOGGLE;
}

/* ---- Moving between the screens ---- */

static void open_screen(App *a, Screen screen) {
  assets_play(&a->assets, SFX_UI_SELECT);
  if (screen == SCREEN_CONTROLS) {
    controls_open(a);
    return;
  }
  a->access_cursor = 0;
  a->screen = screen;
}

static int row_of(const Page *page, Option option) {
  for (int i = 0; i < page->count; i++) {
    if (page->rows[i] == option) {
      return i;
    }
  }
  return 0;
}

static void back_to_settings(App *a, Option from) {
  assets_play(&a->assets, SFX_UI_BACK);
  a->settings_cursor = row_of(&SETTINGS_PAGE, from);
  a->screen = SCREEN_SETTINGS;
}

void settings_return_to_controls(App *a) {
  back_to_settings(a, OPT_CONTROLS);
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

static void leave_page(App *a, const Page *page) {
  if (page == &ACCESS_PAGE) {
    back_to_settings(a, OPT_ACCESS);
  } else {
    leave_settings(a);
  }
}

/* ---- Updating ---- */

static void update_page(App *a, const Page *page, int *cursor) {
  menus_move_cursor(a, cursor, page->count);
  Option current = page->rows[*cursor];

  if (input_pressed(ACTION_BACK) ||
      ui_clicked(a, menus_back_button(page->panel)) ||
      (current == OPT_BACK && input_pressed(ACTION_CONFIRM))) {
    leave_page(a, page);
    return;
  }

  for (int i = 0; i < page->count; i++) {
    Option o = page->rows[i];
    if (option_kind(o) != KIND_LINK) {
      continue;
    }
    if (ui_clicked(a, option_row(page, i)) ||
        (current == o &&
         (input_pressed(ACTION_CONFIRM) || input_pressed(ACTION_RIGHT)))) {
      *cursor = i;
      open_screen(a, o == OPT_CONTROLS ? SCREEN_CONTROLS : SCREEN_ACCESS);
      return;
    }
  }

  if (input_device() == DEVICE_MOUSE) {
    for (int i = 0; i < page->count; i++) {
      Option o = page->rows[i];
      Kind kind = option_kind(o);
      if (kind == KIND_BACK || kind == KIND_LINK) {
        if (kind == KIND_LINK &&
            CheckCollisionPointRec(ui_mouse(a), option_row(page, i))) {
          *cursor = i;
        }
        continue;
      }
      if (CheckCollisionPointRec(ui_mouse(a), option_row(page, i))) {
        *cursor = i;
      }
      if (ui_clicked(a, arrow_rect(page, i, -1))) {
        change_option(a, o, -1);
      } else if (ui_clicked(a, arrow_rect(page, i, 1)) ||
                 (steps_on_click(o) && ui_clicked(a, option_row(page, i)))) {
        change_option(a, o, 1);
      }
    }
  }

  current = page->rows[*cursor];
  if (input_pressed(ACTION_LEFT)) {
    change_option(a, current, -1);
  } else if (input_pressed(ACTION_RIGHT) ||
             (steps_on_click(current) && input_pressed(ACTION_CONFIRM))) {
    change_option(a, current, 1);
  }
}

void settings_update(App *a) {
  update_page(a, &SETTINGS_PAGE, &a->settings_cursor);
}

void access_update(App *a) {
  update_page(a, &ACCESS_PAGE, &a->access_cursor);
}

/* ---- Drawing ---- */

static void draw_arrow(const App *a, Rectangle r, int dir, bool lit) {
  bool hover =
      input_device() == DEVICE_MOUSE && CheckCollisionPointRec(ui_mouse(a), r);
  Color c = hover ? UI_ACCENT : lit ? UI_INK : (Color){81, 95, 107, 255};
  ui_arrow(r.x + r.width / 2, r.y + r.height / 2, dir, c);
}

/* What a choice row shows, and in what colour. */
static const char *choice_text(const Settings *st, Option option,
                               Color *color) {
  *color = UI_INK;
  switch (option) {
  case OPT_DIFFICULTY:
    *color = st->difficulty == DIFFICULTY_EASY   ? UI_GREEN
             : st->difficulty == DIFFICULTY_HARD ? UI_RED
                                                 : UI_INK;
    return waves_difficulty_name(st->difficulty);
  case OPT_TOUCH_SIZE:
    return settings_touch_size_name(st->touch_size);
  case OPT_TOUCH_HAND:
    return st->touch_left_handed ? "Left" : "Right";
  default:
    return "";
  }
}

static void draw_page(App *a, const Page *page, int cursor) {
  const Assets *s = &a->assets;
  Rectangle p = page->panel;
  if (a->settings_from == SCREEN_PLAY) {
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 160});
  }
  ui_header_panel(s, p, page->title);

  for (int i = 0; i < page->count; i++) {
    Option o = page->rows[i];
    Kind kind = option_kind(o);
    if (kind == KIND_BACK) {
      continue;
    }
    Rectangle r = option_row(page, i);
    bool selected = cursor == i;
    if (selected) {
      DrawRectangleRec(r, (Color){226, 102, 91, 60});
      DrawRectangleLinesEx(r, 3.0f, (Color){226, 102, 91, 255});
    }
    ui_text(option_label(o), r.x + 21.0f, r.y + 13.0f, 30,
            selected ? UI_INK : UI_INK_DIM);

    if (kind == KIND_LINK) {
      /* Opens a screen of its own. */
      Rectangle right = arrow_rect(page, i, 1);
      draw_arrow(a, right, 1, selected);
      ui_text_right(o == OPT_CONTROLS ? "Change keys" : "More", right.x - 8.0f,
                    r.y + 13.0f, 30, selected ? UI_INK : UI_INK_DIM);
      continue;
    }

    Rectangle left = arrow_rect(page, i, -1);
    Rectangle right = arrow_rect(page, i, 1);
    draw_arrow(a, left, -1, selected);
    draw_arrow(a, right, 1, selected);
    float mid_x = left.x + left.width + 8.0f;
    float mid_w = right.x - 8.0f - mid_x;
    const Settings *st = &a->settings;
    if (kind == KIND_CHOICE) {
      Color c;
      const char *text = choice_text(st, o, &c);
      ui_text_centered(text, mid_x + mid_w / 2, r.y + 13.0f, 30, c);
    } else if (kind == KIND_VOLUME) {
      int v = o == OPT_SFX ? st->sfx_volume : st->beat_volume;
      ui_bar((Rectangle){mid_x, r.y + 16.0f, mid_w - 54.0f, 24.0f},
             (float)v / (float)SETTINGS_VOLUME_MAX,
             o == OPT_SFX ? UI_BAR_BLUE : UI_BAR_GREEN);
      char text[8];
      snprintf(text, sizeof(text), "%d", v);
      ui_text_right(text, mid_x + mid_w, r.y + 13.0f, 30, UI_INK);
    } else {
      /* The UI pack's green and red buttons, with the word beside them. */
      const bool *toggle = option_toggle(&a->settings, o);
      bool on = toggle != NULL && *toggle;
      float x = mid_x + mid_w / 2 - 66.0f;
      ui_icon(s, on ? TEX_TOGGLE_ON : TEX_TOGGLE_OFF, x, r.y + 3.0f, 48.0f);
      ui_text(on ? "ON" : "OFF", x + 60.0f, r.y + 13.0f, 30,
              on ? UI_GREEN : UI_RED);
    }
  }

  int back = page->count - 1;
  if (ui_button(a, "Back", menus_back_button(p), cursor == back)) {
    if (page == &ACCESS_PAGE) {
      a->access_cursor = back;
    } else {
      a->settings_cursor = back;
    }
  }

  static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_ADJUST, PROMPT_BACK};
  static const char *const HINTS[] = {"Choose", "Change", "Back"};
  ui_hints(s, PROMPTS, HINTS, 3, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
}

void settings_draw(App *a) {
  draw_page(a, &SETTINGS_PAGE, a->settings_cursor);
}

void access_draw(App *a) {
  draw_page(a, &ACCESS_PAGE, a->access_cursor);
}
