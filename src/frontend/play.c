#include "play.h"

#include "input.h"
#include "render.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* Seconds after the game ends before the summary opens. */
static const float GAME_OVER_DELAY = 1.4f;
/* Seconds an overlay ignores Confirm for, and the initials every key, so
   keys still going from the game do not pick something by accident. */
static const float OVERLAY_GRACE = 0.5f;

/* The countdown after a pause: how many, and seconds for each. */
enum { COUNTDOWN_FROM = 3 };
static const float COUNTDOWN_BEAT = 0.5f;

enum { PAUSE_RESUME, PAUSE_RESTART, PAUSE_SETTINGS, PAUSE_MENU, PAUSE_COUNT };
enum { OVER_AGAIN, OVER_SCORES, OVER_MENU, OVER_COUNT };

static const char NAME_CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

void play_start(App *a, int wave) {
  game_init(&a->game, app_seed(a), wave, a->settings.difficulty);
  fx_clear(&a->fx);
  a->play = (PlayState){
      .overlay = OVERLAY_NONE, .rank = -1, .start_wave = wave < 1 ? 1 : wave};
  a->screen = SCREEN_PLAY;
  play_sounds(a, &a->game);
}

/* The same seed for everyone playing on date. */
static uint32_t daily_seed(int date) {
  uint32_t x = (uint32_t)date * 2654435761u;
  x ^= x >> 16;
  return x ^ 0xda11u;
}

void play_start_daily(App *a) {
  int date = app_today();
  game_init(&a->game, daily_seed(date), 1, DIFFICULTY_NORMAL);
  fx_clear(&a->fx);
  a->play = (PlayState){.overlay = OVERLAY_NONE,
                        .rank = -1,
                        .start_wave = 1,
                        .daily = true,
                        .daily_date = date};
  a->screen = SCREEN_PLAY;
  play_sounds(a, &a->game);
}

/* Starts the same kind of game again: a daily run or the same wave. */
static void play_again(App *a) {
  if (a->play.daily) {
    play_start_daily(a);
  } else {
    play_start(a, a->play.start_wave);
  }
}

void play_record(App *a) {
  if (a->play.recorded || a->game.time <= 0.0f) {
    return;
  }
  a->play.recorded = true;
  stats_record(&a->stats, &a->game, a->play.start_wave <= 1);
  if (a->play.daily) {
    a->play.daily_record =
        stats_record_daily(&a->stats, a->play.daily_date, a->game.score);
  }
  app_save_stats(a);
}

static void open_overlay(App *a, Overlay overlay) {
  a->play.overlay = overlay;
  a->play.cursor = 0;
  a->play.overlay_time = 0.0f;
}

/* Closes the pause menu and counts down to the game going on. */
static void resume(App *a) {
  open_overlay(a, OVERLAY_NONE);
  a->play.countdown = (float)COUNTDOWN_FROM * COUNTDOWN_BEAT;
}

/* ---- Sound ---- */

void play_sounds(App *a, const Game *g) {
  Assets *s = &a->assets;
  bool killed_this_frame = false;
  for (int i = 0; i < g->event_count; i++) {
    const GameEvent *e = &g->events[i];
    switch (e->type) {
    case EVENT_PLAYER_SHOOT:
      assets_play(s, SFX_SHOOT);
      break;
    case EVENT_ALIEN_SHOOT:
      assets_play_pitched(s, SFX_ALIEN_SHOOT, e->value < 0 ? 0.7f : 1.0f);
      break;
    case EVENT_ALIEN_KILLED:
      if (!killed_this_frame) {
        assets_play_pitched(s, SFX_ALIEN_DIE, 1.15f - 0.1f * (float)e->value);
        killed_this_frame = true;
      }
      break;
    case EVENT_PLAYER_HIT:
    case EVENT_INVADED:
      assets_play(s, SFX_PLAYER_DIE);
      break;
    case EVENT_SHIELD_HIT:
      assets_play(s, SFX_SHIELD_HIT);
      break;
    case EVENT_BUNKER_HIT:
      assets_play(s, SFX_BUNKER_HIT);
      break;
    case EVENT_BULLETS_CLASH:
      assets_play_pitched(s, SFX_BUNKER_HIT, 1.6f);
      break;
    case EVENT_UFO_KILLED:
      assets_play(s, SFX_UFO_DIE);
      break;
    case EVENT_POWERUP_TAKEN:
      assets_play(s, SFX_POWERUP);
      break;
    case EVENT_MARCH_STEP:
      assets_play(s, (Sfx)(SFX_BEAT + e->value));
      break;
    case EVENT_WAVE_START:
      assets_play(s, SFX_WAVE_START);
      break;
    case EVENT_WAVE_CLEAR:
      assets_play_pitched(s, SFX_EXTRA_LIFE, 0.75f);
      break;
    case EVENT_BOSS_WARNING:
      assets_play(s, SFX_WARNING);
      break;
    case EVENT_BOSS_HIT:
      assets_play(s, SFX_BOSS_HIT);
      break;
    case EVENT_BOSS_KILLED:
      assets_play(s, SFX_BOSS_DIE);
      break;
    case EVENT_EXTRA_LIFE:
      assets_play(s, SFX_EXTRA_LIFE);
      break;
    case EVENT_ALIEN_HURT:
      assets_play_pitched(s, SFX_BUNKER_HIT, 0.7f);
      break;
    case EVENT_ALIEN_DIVE:
      assets_play_pitched(s, SFX_ALIEN_SHOOT, 0.55f);
      break;
    case EVENT_GRAZE:
      assets_play_pitched(s, SFX_UI_MOVE, 1.5f);
      break;
    case EVENT_COMBO_UP:
      assets_play_pitched(s, SFX_POWERUP, 1.0f + 0.15f * (float)e->value);
      break;
    case EVENT_COMBO_LOST:
      assets_play_pitched(s, SFX_UI_BACK, 0.8f);
      break;
    case EVENT_LAST_ALIEN:
      assets_play_pitched(s, SFX_WARNING, 1.5f);
      break;
    case EVENT_POINT_BLANK:
    case EVENT_POINTS:
    case EVENT_UFO_APPEAR:
    case EVENT_UFO_GONE:
    case EVENT_GAME_OVER:
      break;
    }
  }
}

/* How long a frame's events freeze the game for: a beat on the big hits. */
static float hitstop_for(const Game *g) {
  float stop = 0.0f;
  for (int i = 0; i < g->event_count; i++) {
    const GameEvent *e = &g->events[i];
    switch (e->type) {
    case EVENT_BOSS_KILLED:
      stop = fmaxf(stop, 0.25f);
      break;
    case EVENT_PLAYER_HIT:
    case EVENT_INVADED:
      stop = fmaxf(stop, 0.12f);
      break;
    case EVENT_ALIEN_KILLED:
      /* The last alien of a formation. */
      if (g->formation.alive == 0 && !g->info.boss) {
        stop = fmaxf(stop, 0.15f);
      }
      break;
    case EVENT_UFO_KILLED:
      stop = fmaxf(stop, 0.06f);
      break;
    default:
      break;
    }
  }
  return stop;
}

/* ---- Autopilot ---- */

GameInput play_autopilot(const Game *g) {
  const Player *p = &g->player;
  float target = p->x;
  bool have_target = false;

  /* Dodge bullets about to land on the ship. */
  for (int i = 0; i < ALIEN_BULLETS_MAX; i++) {
    const Bullet *b = &g->alien_bullets[i];
    if (!b->active) {
      continue;
    }
    float time_to_hit = ((float)PLAYER_Y - b->y) / fmaxf(1.0f, b->vy);
    float land_x = b->x + b->vx * time_to_hit;
    if (time_to_hit > 0.0f && time_to_hit < 0.45f &&
        fabsf(land_x - p->x) < 12.0f) {
      float dir = land_x < p->x ? 1.0f : -1.0f;
      if (p->x < 30.0f) {
        dir = 1.0f;
      } else if (p->x > (float)FIELD_WIDTH - 30.0f) {
        dir = -1.0f;
      }
      return (GameInput){dir, false};
    }
  }

  /* Get out from under diving aliens. */
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      const Alien *a = &g->aliens[r][c];
      if (a->state != ALIEN_DIVING || a->stage != DIVE_ATTACK ||
          a->y < 120.0f) {
        continue;
      }
      if (fabsf(a->x - p->x) < 22.0f) {
        float dir = a->x < p->x ? 1.0f : -1.0f;
        if (p->x < 30.0f) {
          dir = 1.0f;
        } else if (p->x > (float)FIELD_WIDTH - 30.0f) {
          dir = -1.0f;
        }
        return (GameInput){dir, false};
      }
    }
  }

  /* Catch falling power-ups. */
  for (int i = 0; i < POWERUPS_MAX && !have_target; i++) {
    if (g->powerups[i].active && g->powerups[i].y > 120.0f) {
      target = g->powerups[i].x;
      have_target = true;
    }
  }

  if (!have_target && g->boss.active && g->boss.dying <= 0.0f) {
    /* Aim where the boss will be when the shot gets there. */
    float flight = ((float)PLAYER_Y - g->boss.y) / 320.0f;
    target = game_boss_x_ahead(g, flight);
    have_target = true;
  }
  if (!have_target && g->ufo.active && g->ufo.dying <= 0.0f) {
    /* Lead the shot. */
    target = g->ufo.x + g->ufo.dir * 28.0f;
    have_target = true;
  }

  if (!have_target) {
    /* The nearest column with an alien in it. */
    float best = 1e9f;
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      for (int r = 0; r < FORMATION_ROWS; r++) {
        if (g->aliens[r][c].state != ALIEN_ALIVE) {
          continue;
        }
        float x = game_cell_x(g, c);
        float d = fabsf(x - p->x);
        if (d < best) {
          best = d;
          target = x;
          have_target = true;
        }
        break;
      }
    }
  }

  float dx = target - p->x;
  float move = fabsf(dx) < 2.0f ? 0.0f : dx > 0.0f ? 1.0f : -1.0f;
  if (fabsf(dx) < 8.0f) {
    move *= 0.4f;
  }
  bool fire = have_target && fabsf(dx) < 6.0f;
  return (GameInput){move, fire};
}

/* ---- Updating ---- */

/* Puts the score in the table under the initials entered so far. */
static void save_name(App *a) {
  a->new_rank = highscores_insert(&a->scores, a->play.name, a->game.score,
                                  a->game.wave, a->game.difficulty);
  app_save_scores(a);
}

void play_leave(App *a) {
  play_record(a);
  if (a->screen == SCREEN_PLAY && a->play.overlay == OVERLAY_NAME) {
    save_name(a);
  }
}

static void finish_name(App *a) {
  save_name(a);
  assets_play(&a->assets, SFX_UI_SELECT);
  open_overlay(a, OVERLAY_GAME_OVER);
}

/* Steps the selected letter through NAME_CHARS, forward or back. */
static void step_letter(App *a, int step) {
  PlayState *ps = &a->play;
  int n = (int)strlen(NAME_CHARS);
  char *c = &ps->name[ps->name_pos];
  const char *found = *c != '\0' ? strchr(NAME_CHARS, *c) : NULL;
  int index = found != NULL ? (int)(found - NAME_CHARS) : 0;
  *c = NAME_CHARS[(index + step + n) % n];
  assets_play(&a->assets, SFX_UI_MOVE);
}

static void update_name(App *a) {
  PlayState *ps = &a->play;
  char *c = &ps->name[ps->name_pos];
  if (ps->overlay_time <= OVERLAY_GRACE) {
    return;
  }

  char typed = input_typed();
  if (typed != 0) {
    *c = typed;
    assets_play(&a->assets, SFX_UI_MOVE);
    if (ps->name_pos < HIGHSCORE_NAME_LEN - 1) {
      ps->name_pos++;
    }
    return;
  }

  if (input_pressed(ACTION_UP)) {
    step_letter(a, 1);
  } else if (input_pressed(ACTION_DOWN)) {
    step_letter(a, -1);
  } else if (input_pressed(ACTION_LEFT) ||
             (IsKeyPressed(KEY_BACKSPACE) && ps->name_pos > 0)) {
    if (ps->name_pos > 0) {
      ps->name_pos--;
      assets_play(&a->assets, SFX_UI_MOVE);
    }
  } else if (input_pressed(ACTION_RIGHT)) {
    if (ps->name_pos < HIGHSCORE_NAME_LEN - 1) {
      ps->name_pos++;
      assets_play(&a->assets, SFX_UI_MOVE);
    }
  } else if (input_enter_pressed() ||
             input_pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) {
    if (ps->name_pos < HIGHSCORE_NAME_LEN - 1) {
      ps->name_pos++;
      assets_play(&a->assets, SFX_UI_MOVE);
    } else {
      finish_name(a);
    }
  }
}

/* Moves a menu cursor with up and down. */
static void move_cursor(App *a, int *cursor, int count) {
  if (input_pressed(ACTION_UP)) {
    *cursor = (*cursor + count - 1) % count;
    assets_play(&a->assets, SFX_UI_MOVE);
  } else if (input_pressed(ACTION_DOWN)) {
    *cursor = (*cursor + 1) % count;
    assets_play(&a->assets, SFX_UI_MOVE);
  }
}

static void pause_choose(App *a, int item) {
  assets_play(&a->assets, SFX_UI_SELECT);
  switch (item) {
  case PAUSE_RESUME:
    resume(a);
    break;
  case PAUSE_RESTART:
    play_record(a);
    play_again(a);
    break;
  case PAUSE_SETTINGS:
    a->settings_from = SCREEN_PLAY;
    a->settings_cursor = 0;
    a->screen = SCREEN_SETTINGS;
    break;
  case PAUSE_MENU:
  default:
    play_record(a);
    a->screen = SCREEN_MENU;
    a->menu_cursor = 0;
    fx_clear(&a->fx);
    break;
  }
}

static void over_choose(App *a, int item) {
  assets_play(&a->assets, SFX_UI_SELECT);
  switch (item) {
  case OVER_AGAIN:
    play_again(a);
    break;
  case OVER_SCORES:
    a->screen = SCREEN_SCORES;
    a->scores_page = 0;
    fx_clear(&a->fx);
    break;
  case OVER_MENU:
  default:
    a->screen = SCREEN_MENU;
    a->menu_cursor = 0;
    fx_clear(&a->fx);
    break;
  }
}

/* Layout of the buttons on the pause and game over panels. */
static Rectangle overlay_button(int index, float top) {
  return (Rectangle){UI_WIDTH_F / 2.0f - 150.0f, top + (float)index * 66.0f,
                     300.0f, 56.0f};
}

static const float PAUSE_TOP = 270.0f;
static const float OVER_TOP = 470.0f;

/* Mouse clicks on overlay buttons; returns the item clicked or -1. */
static int clicked_item(const App *a, int count, float top) {
  for (int i = 0; i < count; i++) {
    if (ui_clicked(a, overlay_button(i, top))) {
      return i;
    }
  }
  return -1;
}

/* The boss music plays from when a boss arrives, fading as it goes up,
   and holds while the game is paused. */
static void update_music(App *a) {
  const Game *g = &a->game;
  const Boss *b = &g->boss;
  MusicMode mode = MUSIC_OFF;
  if (b->active && g->phase != PHASE_GAME_OVER) {
    bool held = a->play.overlay == OVERLAY_PAUSE || a->play.countdown > 0.0f;
    mode = held ? MUSIC_PAUSED : MUSIC_ON;
  }
  float level = b->dying > 0.0f ? 1.0f - b->dying / 1.5f : 1.0f;
  assets_update_music(&a->assets, mode, level);
}

void play_update(App *a) {
  PlayState *ps = &a->play;
  ps->overlay_time += a->dt;
  /* Every frame, hitstops and pauses included, so the stream keeps up. */
  update_music(a);

  switch (ps->overlay) {
  case OVERLAY_PAUSE: {
    move_cursor(a, &ps->cursor, PAUSE_COUNT);
    int click = clicked_item(a, PAUSE_COUNT, PAUSE_TOP);
    if (click >= 0) {
      pause_choose(a, click);
    } else if (input_pressed(ACTION_CONFIRM)) {
      pause_choose(a, ps->cursor);
    } else if (input_pressed(ACTION_BACK) || input_pressed(ACTION_PAUSE)) {
      assets_play(&a->assets, SFX_UI_BACK);
      resume(a);
    }
    assets_update_hum(&a->assets, false);
    return;
  }
  case OVERLAY_NAME:
    update_name(a);
    if (ps->overlay == OVERLAY_NAME && ps->overlay_time > OVERLAY_GRACE &&
        ui_clicked(a, overlay_button(0, OVER_TOP))) {
      finish_name(a);
    }
    break;
  case OVERLAY_GAME_OVER: {
    move_cursor(a, &ps->cursor, OVER_COUNT);
    /* Clicks wait out the grace too: a finger held on the fire side of a
       touch screen as the game ends can lift over a button. */
    int click = ps->overlay_time > OVERLAY_GRACE
                    ? clicked_item(a, OVER_COUNT, OVER_TOP)
                    : -1;
    if (click >= 0) {
      over_choose(a, click);
      return;
    }
    if (ps->overlay_time > OVERLAY_GRACE && input_pressed(ACTION_CONFIRM)) {
      over_choose(a, ps->cursor);
      return;
    }
    break;
  }
  case OVERLAY_NONE:
    if (input_pressed(ACTION_PAUSE) && a->game.phase != PHASE_GAME_OVER) {
      assets_play(&a->assets, SFX_UI_BACK);
      open_overlay(a, OVERLAY_PAUSE);
      return;
    }
    /* Pause by itself when the window loses focus. */
    if (!IsWindowFocused() && !a->autoplay && !a->fixed_seed &&
        a->game.phase != PHASE_GAME_OVER) {
      open_overlay(a, OVERLAY_PAUSE);
      return;
    }
    if (ps->countdown > 0.0f) {
      float before = ceilf(ps->countdown / COUNTDOWN_BEAT);
      ps->countdown = fmaxf(0.0f, ps->countdown - a->dt);
      if (ceilf(ps->countdown / COUNTDOWN_BEAT) < before) {
        assets_play(&a->assets, SFX_UI_MOVE);
      }
      return;
    }
    break;
  }

  if (ps->hitstop > 0.0f && ps->overlay == OVERLAY_NONE) {
    ps->hitstop -= a->dt;
    return;
  }

  GameInput in = a->autoplay ? play_autopilot(&a->game) : input_game();
  if (ps->overlay != OVERLAY_NONE) {
    in = (GameInput){0.0f, false};
  }
  game_update(&a->game, in, a->dt);
  ps->hitstop = hitstop_for(&a->game);
  play_sounds(a, &a->game);
  fx_events(&a->fx, &a->game, a->settings.screen_shake);
  fx_update(&a->fx, &a->game, a->dt);
  for (int i = 0; i < a->game.event_count; i++) {
    if (a->game.events[i].type == EVENT_INVADED) {
      ps->invaded = true;
    }
  }

  /* The mothership stops where it is when the game ends, and so does its
     hum. */
  bool hum = a->game.ufo.active && a->game.ufo.dying <= 0.0f &&
             a->game.phase != PHASE_GAME_OVER;
  assets_update_hum(&a->assets, hum);

  if (a->game.phase == PHASE_GAME_OVER && ps->overlay == OVERLAY_NONE &&
      a->game.phase_time >= GAME_OVER_DELAY) {
    play_record(a);
    ps->rank = highscores_rank(&a->scores, a->game.score);
    a->new_rank = -1;
    if (ps->rank >= 0) {
      snprintf(ps->name, sizeof(ps->name), "AAA");
      ps->name_pos = 0;
      open_overlay(a, OVERLAY_NAME);
      assets_play(&a->assets, SFX_EXTRA_LIFE);
    } else {
      open_overlay(a, OVERLAY_GAME_OVER);
    }
  }
}

/* ---- Drawing ---- */

void play_draw(const App *a) {
  render_background(a->time);
  render_world(&a->assets, &a->game, &a->fx, a->time, true);
}

static void dim(float amount) {
  DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT,
                (Color){4, 4, 16, (unsigned char)(amount * 255.0f)});
}

static void draw_pause(App *a) {
  dim(0.6f);
  Rectangle panel = {UI_WIDTH_F / 2.0f - 210.0f, 170.0f, 420.0f, 380.0f};
  ui_header_panel(&a->assets, panel, "PAUSED");
  ui_text_centered("Take a breather, pilot.", UI_WIDTH_F / 2.0f,
                   panel.y + 54.0f, 20, UI_INK_DIM);

  static const char *const ITEMS[PAUSE_COUNT] = {"Resume", "Restart",
                                                 "Settings", "Main menu"};
  for (int i = 0; i < PAUSE_COUNT; i++) {
    if (ui_button(a, ITEMS[i], overlay_button(i, PAUSE_TOP),
                  a->play.cursor == i)) {
      a->play.cursor = i;
    }
  }

  static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_CONFIRM,
                                   PROMPT_BACK};
  static const char *const LABELS[] = {"Choose", "Select", "Resume"};
  ui_hints(&a->assets, PROMPTS, LABELS, 3, UI_WIDTH_F / 2.0f, 600.0f, 36.0f,
           UI_WHITE);
}

static void format_time(char *out, size_t size, float seconds) {
  int s = (int)seconds;
  snprintf(out, size, "%d:%02d", s / 60, s % 60);
}

/* The run's numbers, in two columns. */
static void draw_stats(App *a, Rectangle panel, float y) {
  const Game *g = &a->game;
  char score[32];
  char wave[32];
  char kills[32];
  char accuracy[32];
  char combo[32];
  char time[32];
  snprintf(score, sizeof(score), "%d", g->score);
  snprintf(wave, sizeof(wave), "%d", g->wave);
  snprintf(kills, sizeof(kills), "%d", g->kills + g->bosses_beaten);
  /* As hits out of shots: the font's percent sign reads badly. */
  snprintf(accuracy, sizeof(accuracy), "%d / %d", g->hits, g->shots);
  snprintf(combo, sizeof(combo), "%d", g->best_combo);
  format_time(time, sizeof(time), g->time);

  const char *labels[] = {"Score",        "Wave reached", "Aliens destroyed",
                          "Hits / shots", "Best combo",   "Time",
                          "Difficulty"};
  const char *values[] = {score,
                          wave,
                          kills,
                          accuracy,
                          combo,
                          time,
                          a->play.daily ? "Daily run"
                                        : waves_difficulty_name(g->difficulty)};
  float left = panel.x + 48.0f;
  float right = panel.x + panel.width - 48.0f;
  for (int i = 0; i < 7; i++) {
    float row = y + (float)i * 36.0f;
    ui_text(labels[i], left, row, 30, UI_INK_DIM);
    ui_text_right(values[i], right, row, 30, i == 0 ? UI_ACCENT : UI_INK);
  }
}

static void draw_name_entry(App *a) {
  PlayState *ps = &a->play;
  dim(0.65f);
  Rectangle panel = {UI_WIDTH_F / 2.0f - 280.0f, 110.0f, 560.0f, 456.0f};
  ui_header_panel(&a->assets, panel, "NEW HIGH SCORE!");

  char text[64];
  snprintf(text, sizeof(text), "You placed #%d! Enter your initials.",
           ps->rank + 1);
  ui_text_centered(text, UI_WIDTH_F / 2.0f, panel.y + 58.0f, 20, UI_INK_DIM);
  snprintf(text, sizeof(text), "%d", a->game.score);
  ui_text_centered(text, UI_WIDTH_F / 2.0f, panel.y + 90.0f, 60, UI_ACCENT);

  /* Three letter slots. */
  float slot = 84.0f;
  float gap = 21.0f;
  float x0 = UI_WIDTH_F / 2.0f - (3.0f * slot + 2.0f * gap) / 2.0f;
  float y = panel.y + 180.0f;
  for (int i = 0; i < HIGHSCORE_NAME_LEN; i++) {
    Rectangle r = {x0 + (float)i * (slot + gap), y, slot, slot + 12.0f};
    /* Above and below a slot step its letter, where the arrows are, so
       initials can be picked with a mouse or a finger. */
    Rectangle up = {r.x - 10.0f, r.y - 62.0f, slot + 20.0f, 58.0f};
    Rectangle down = {r.x - 10.0f, r.y + r.height + 4.0f, slot + 20.0f, 58.0f};
    Vector2 m = ui_mouse(a);
    if (input_device() == DEVICE_MOUSE &&
        (CheckCollisionPointRec(m, up) || CheckCollisionPointRec(m, down))) {
      a->hovering = true;
    }
    if (ui_clicked(a, r)) {
      ps->name_pos = i;
    } else if (ui_clicked(a, up) || ui_clicked(a, down)) {
      ps->name_pos = i;
      step_letter(a, ui_clicked(a, up) ? 1 : -1);
    }
    bool selected = i == ps->name_pos;
    ui_frame(&a->assets, selected ? TEX_BUTTON_LIT : TEX_BUTTON, r);
    char letter[2] = {ps->name[i], '\0'};
    ui_text_centered(letter, r.x + slot / 2 + 3.0f, r.y + 18.0f, 60,
                     selected ? UI_WHITE : UI_BUTTON_INK);
    if (selected) {
      float bob = fmodf(a->time * 4.0f, 2.0f) < 1.0f ? 0.0f : 3.0f;
      float cx = r.x + slot / 2;
      ui_arrow(cx, r.y - 6.0f - bob, -2, UI_ACCENT);
      ui_arrow(cx, r.y + r.height + 6.0f + bob, 2, UI_ACCENT);
    }
  }

  ui_text_centered(input_touch_shown() ? "Tap the arrows to change a letter"
                                       : "Type a letter, or use up and down",
                   UI_WIDTH_F / 2.0f, y + 132.0f, 20, UI_INK_DIM);

  ui_button(a, "Save", overlay_button(0, OVER_TOP),
            ps->name_pos == HIGHSCORE_NAME_LEN - 1);

  static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_ADJUST,
                                   PROMPT_CONFIRM};
  static const char *const LABELS[] = {"Letter", "Move", "Next / save"};
  ui_hints(&a->assets, PROMPTS, LABELS, 3, UI_WIDTH_F / 2.0f, 640.0f, 36.0f,
           UI_WHITE);
}

static void draw_game_over(App *a) {
  PlayState *ps = &a->play;
  dim(0.65f);
  Rectangle panel = {UI_WIDTH_F / 2.0f - 260.0f, 70.0f, 520.0f, 590.0f};
  ui_header_panel(&a->assets, panel, ps->invaded ? "INVADED!" : "GAME OVER");

  const char *line = ps->invaded ? "The formation landed. Earth has fallen."
                     : a->new_rank >= 0 ? "Your name is in the hall of fame."
                                        : "The hive was too strong this time.";
  char daily[64];
  if (ps->daily) {
    if (ps->daily_record) {
      snprintf(daily, sizeof(daily), "A new best for today!");
    } else {
      snprintf(daily, sizeof(daily), "Today's best: %d", a->stats.daily_best);
    }
    line = daily;
  }
  ui_text_centered(line, UI_WIDTH_F / 2.0f, panel.y + 60.0f, 20, UI_INK_DIM);

  if (a->new_rank >= 0) {
    char rank[48];
    snprintf(rank, sizeof(rank), "High score #%d", a->new_rank + 1);
    bool on = ui_blink(a->time, 1.5f);
    ui_text_centered(rank, UI_WIDTH_F / 2.0f, panel.y + 96.0f, 30,
                     on ? UI_ACCENT : UI_RED);
  }

  draw_stats(a, panel, panel.y + 148.0f);

  static const char *const ITEMS[OVER_COUNT] = {"Play again", "High scores",
                                                "Main menu"};
  for (int i = 0; i < OVER_COUNT; i++) {
    if (ui_button(a, ITEMS[i], overlay_button(i, OVER_TOP), ps->cursor == i)) {
      ps->cursor = i;
    }
  }
}

/* Between the formation and the bunkers, where the wave banner goes. */
static void draw_countdown(const PlayState *ps) {
  if (ps->countdown <= 0.0f) {
    return;
  }
  char text[16];
  snprintf(text, sizeof(text), "%d",
           (int)ceilf(ps->countdown / COUNTDOWN_BEAT));
  ui_text_centered("GET READY", UI_WIDTH_F / 2.0f, 372.0f, 20, UI_WHITE);
  ui_text_centered(text, UI_WIDTH_F / 2.0f, 402.0f, 80, UI_ACCENT);
}

void play_draw_ui(App *a) {
  render_hud(a, &a->game);
  fx_draw_ui(&a->fx);

  switch (a->play.overlay) {
  case OVERLAY_PAUSE:
    draw_pause(a);
    break;
  case OVERLAY_NAME:
    draw_name_entry(a);
    break;
  case OVERLAY_GAME_OVER:
    draw_game_over(a);
    break;
  case OVERLAY_NONE:
    if (a->game.phase == PHASE_GAME_OVER) {
      float t = fminf(1.0f, a->game.phase_time / GAME_OVER_DELAY);
      dim(0.4f * t);
    }
    draw_countdown(&a->play);
    break;
  }
}
