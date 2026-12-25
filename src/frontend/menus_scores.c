#include "menus_internal.h"

#include "input.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

/* The top ten, and the lasting stats on a second page. */

enum { STAT_ROWS = 9 };

static const Rectangle SCORES_PANEL = {UI_WIDTH_F / 2.0f - 300.0f, 40.0f,
                                       600.0f, 640.0f};

/* The arrows either side of the panel that turn between the top ten and
   the lasting stats. */
static Rectangle page_arrow(int side) {
  Rectangle p = SCORES_PANEL;
  float x = side < 0 ? p.x - 66.0f : p.x + p.width + 18.0f;
  return (Rectangle){x, p.y + p.height / 2 - 24.0f, 48.0f, 48.0f};
}

void scores_update(App *a) {
  if (input_pressed(ACTION_BACK) || input_pressed(ACTION_CONFIRM) ||
      ui_clicked(a, menus_back_button(SCORES_PANEL))) {
    a->new_rank = -1;
    a->scores_page = 0;
    menus_back_to_menu(a, MENU_SCORES);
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

  char values[STAT_ROWS][32];
  snprintf(values[0], sizeof(values[0]), "%d", st->games);
  snprintf(values[1], sizeof(values[1]), "%d", st->best_wave);
  snprintf(values[2], sizeof(values[2]), "%d", st->total_score);
  snprintf(values[3], sizeof(values[3]), "%d", st->aliens);
  snprintf(values[4], sizeof(values[4]), "%d", st->motherships);
  snprintf(values[5], sizeof(values[5]), "%d", st->bosses);
  /* As hits out of shots: the font's percent sign reads badly. */
  snprintf(values[6], sizeof(values[6]), "%d / %d", st->hits, st->shots);
  snprintf(values[7], sizeof(values[7]), "%d", st->best_combo);
  format_duration(values[8], sizeof(values[8]), st->seconds);
  static const char *const LABELS[STAT_ROWS] = {
      "Games played",     "Best wave",          "Total score",
      "Aliens destroyed", "Motherships downed", "Bosses beaten",
      "Hits / shots",     "Best combo",         "Time played",
  };

  float left = p.x + 54.0f;
  float right = p.x + p.width - 54.0f;
  for (int i = 0; i < STAT_ROWS; i++) {
    float row = p.y + 72.0f + (float)i * 48.0f;
    if (i % 2 == 0) {
      DrawRectangleRec(
          (Rectangle){p.x + 27.0f, row - 9.0f, p.width - 54.0f, 45.0f},
          (Color){255, 255, 255, 14});
    }
    ui_text(LABELS[i], left, row, 30, UI_INK_DIM);
    ui_text_right(values[i], right, row, 30, i == 1 ? UI_ACCENT : UI_INK);
  }
  ui_text_centered("Best wave counts games started at wave 1.",
                   p.x + p.width / 2, p.y + 516.0f, 20, UI_INK_DIM);
}

void scores_draw(App *a) {
  const Assets *s = &a->assets;
  Rectangle p = SCORES_PANEL;
  draw_page_arrows(a);
  if (a->scores_page == 1) {
    draw_stats_page(a);
    ui_button(a, "Back", menus_back_button(p), true);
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
      bool on = ui_blink(a->time, 2.0f);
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

  ui_button(a, "Back", menus_back_button(p), true);
}
