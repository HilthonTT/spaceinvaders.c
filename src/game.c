#include "game_internal.h"

#include <math.h>
#include <string.h>

/* The waves, the phases of a game, and the score. The playfield's parts
   live in game_player.c, game_aliens.c, game_bunkers.c and game_boss.c. */

/* Every update is split into steps this long or shorter, so fast bullets
   cannot pass through thin things. */
static const float STEP = 1.0f / 120.0f;

/* Par for the speed bonus, in seconds of play. */
static const float PAR_TIME = 60.0f;
static const float BOSS_PAR_TIME = 60.0f;

/* ---- Small helpers ---- */

bool box_overlap(Box a, Box b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h &&
         b.y < a.y + a.h;
}

void game_emit(Game *g, GameEventType type, float x, float y, int value) {
  if (g->event_count < GAME_EVENTS_MAX) {
    g->events[g->event_count++] = (GameEvent){type, x, y, value};
  }
}

void game_add_score(Game *g, int points) {
  g->score += points;
  while (g->score >= g->next_life_score) {
    g->next_life_score += EXTRA_LIFE_EVERY;
    if (g->player.lives < LIVES_MAX) {
      g->player.lives++;
      game_emit(g, EVENT_EXTRA_LIFE, g->player.x, (float)PLAYER_Y, 0);
    }
  }
}

static int multiplier_for(int combo) {
  int m = 1 + combo / COMBO_STEP;
  return m < MULTIPLIER_MAX ? m : MULTIPLIER_MAX;
}

int game_multiplier(const Game *g) {
  return multiplier_for(g->combo);
}

void game_break_combo(Game *g, float x, float y) {
  if (g->combo >= COMBO_STEP) {
    game_emit(g, EVENT_COMBO_LOST, x, y, g->combo);
  }
  g->combo = 0;
}

/* A shot of the player's hit something worth points. */
void game_count_hit(Game *g, Bullet *b) {
  if (b->warm_up) {
    g->shots++;
    g->wave_shots++;
  }
  g->hits++;
  g->wave_hits++;
  int before = game_multiplier(g);
  g->combo++;
  if (g->combo > g->best_combo) {
    g->best_combo = g->combo;
  }
  int after = game_multiplier(g);
  if (after > before) {
    game_emit(g, EVENT_COMBO_UP, g->player.x, (float)PLAYER_Y, after);
  }
  /* The rest of its volley cannot break the combo now. */
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    if (g->player_bullets[i].active &&
        g->player_bullets[i].volley == b->volley) {
      g->player_bullets[i].volley_hit = true;
    }
  }
}

bool game_has_target(const Game *g) {
  return g->phase == PHASE_PLAYING &&
         (g->formation.alive > 0 || ufo_hittable(g) || boss_hittable(g));
}

/* A shot of the player's was lost without hitting anything. The combo
   breaks if it was the last of a volley that hit nothing, unless there was
   nothing to hit. */
void game_count_miss(Game *g, Bullet *b) {
  b->active = false;
  if (b->volley_hit || b->warm_up || !game_has_target(g)) {
    return;
  }
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    const Bullet *o = &g->player_bullets[i];
    if (o->active && o->volley == b->volley) {
      return;
    }
  }
  game_break_combo(g, b->x, fmaxf(b->y, 12.0f));
}

float game_phase_length(GamePhase phase) {
  switch (phase) {
  case PHASE_WAVE_INTRO:
  case PHASE_WAVE_CLEAR:
    return 2.2f;
  case PHASE_BOSS_WARNING:
    return 2.6f;
  case PHASE_PLAYING:
  case PHASE_GAME_OVER:
    break;
  }
  return 0.0f;
}

int game_alien_points(AlienKind kind) {
  switch (kind) {
  case ALIEN_DART:
    return 30;
  case ALIEN_CRAB:
    return 20;
  case ALIEN_BRUTE:
  case ALIEN_KIND_COUNT:
    break;
  }
  return 10;
}

float game_power_duration(PowerKind kind) {
  switch (kind) {
  case POWER_RAPID:
  case POWER_SPREAD:
    return 8.0f;
  case POWER_SHIELD:
    return 15.0f;
  case POWER_LIFE:
  case POWER_COUNT:
    break;
  }
  return 0.0f;
}

const char *game_power_name(PowerKind kind) {
  switch (kind) {
  case POWER_RAPID:
    return "Rapid fire";
  case POWER_SPREAD:
    return "Spread shot";
  case POWER_SHIELD:
    return "Shield";
  case POWER_LIFE:
    return "Extra life";
  case POWER_COUNT:
    break;
  }
  return "";
}

float game_accuracy(const Game *g) {
  return g->shots > 0 ? (float)g->hits / (float)g->shots : 0.0f;
}

bool game_player_flying(const Game *g) {
  return g->player.dead_timer <= 0.0f && g->player.lives > 0 &&
         g->phase != PHASE_GAME_OVER;
}

/* ---- Geometry ---- */

float game_cell_x(const Game *g, int col) {
  return g->formation.x + ((float)col + 0.5f) * (float)CELL_WIDTH;
}

float game_cell_y(const Game *g, int row) {
  return g->formation.y + ((float)row + 0.5f) * (float)CELL_HEIGHT;
}

float game_alien_x(const Game *g, int row, int col) {
  const Alien *a = &g->aliens[row][col];
  return a->state == ALIEN_DIVING ? a->x : game_cell_x(g, col);
}

float game_alien_y(const Game *g, int row, int col) {
  const Alien *a = &g->aliens[row][col];
  return a->state == ALIEN_DIVING ? a->y : game_cell_y(g, row);
}

static float alien_width(AlienKind kind) {
  switch (kind) {
  case ALIEN_DART:
    return 10.0f;
  case ALIEN_CRAB:
    return 14.0f;
  case ALIEN_BRUTE:
  case ALIEN_KIND_COUNT:
    break;
  }
  return 16.0f;
}

Box game_alien_box(const Game *g, int row, int col) {
  float w = alien_width(g->aliens[row][col].kind);
  float h = 13.0f;
  return (Box){game_alien_x(g, row, col) - w / 2,
               game_alien_y(g, row, col) - h / 2, w, h};
}

Box game_player_box(const Game *g) {
  return (Box){g->player.x - 7.0f, (float)PLAYER_Y + 5.0f, 14.0f, 9.0f};
}

Box game_bullet_box(const Bullet *b) {
  if (b->kind == BULLET_PLAYER) {
    return (Box){b->x - 2.0f, b->y - 5.0f, 4.0f, 10.0f};
  }
  if (b->kind == BULLET_BOSS) {
    return (Box){b->x - 3.0f, b->y - 3.0f, 6.0f, 6.0f};
  }
  return (Box){b->x - 2.0f, b->y - 4.0f, 4.0f, 8.0f};
}

Box game_ufo_box(const Game *g) {
  return (Box){g->ufo.x - 24.0f, (float)UFO_Y - 6.0f, 48.0f, 12.0f};
}

Box game_boss_box(const Game *g) {
  if (g->boss.kind == BOSS_DREADNOUGHT) {
    return (Box){g->boss.x - 46.0f, g->boss.y - 11.0f, 92.0f, 22.0f};
  }
  return (Box){g->boss.x - 26.0f, g->boss.y - 20.0f, 52.0f, 38.0f};
}

Box game_powerup_box(const Powerup *p) {
  return (Box){p->x - 6.0f, p->y - 6.0f, 12.0f, 12.0f};
}

float game_formation_bottom(const Game *g) {
  float bottom = 0.0f;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      AlienState s = g->aliens[r][c].state;
      if (s == ALIEN_ALIVE || s == ALIEN_SPAWNING) {
        Box b = game_alien_box(g, r, c);
        bottom = fmaxf(bottom, b.y + b.h);
      }
    }
  }
  return bottom;
}

bool game_formation_landed(const Game *g) {
  return game_formation_bottom(g) >= (float)PLAYER_Y + 4.0f;
}
/* ---- Waves ---- */

static void clear_bullets(Game *g) {
  memset(g->player_bullets, 0, sizeof(g->player_bullets));
  memset(g->alien_bullets, 0, sizeof(g->alien_bullets));
}

static void start_wave(Game *g, int wave) {
  g->wave = wave;
  g->info = waves_get(wave, g->difficulty);
  g->phase_time = 0.0f;
  g->wave_shots = 0;
  g->wave_hits = 0;
  g->wave_ships_lost = 0;
  /* Power-ups still falling carry over, such as the boss's extra life. */
  clear_bullets(g);
  memset(g->aliens, 0, sizeof(g->aliens));
  g->boss = (Boss){0};
  g->ufo.active = false;
  g->ufo.dying = 0.0f;
  g->ufo.timer = rng_range(&g->rng, 12.0f, 20.0f);
  bunkers_build(g);

  g->formation = (Formation){
      .x = floorf(((float)FIELD_WIDTH - FORMATION_COLUMNS * CELL_WIDTH) / 2),
      .y = g->info.start_y,
      .dir = 1,
      .step_timer = g->info.step_interval,
      .fire_timer = 1.5f,
      .dive_timer = 2.0f + g->info.dive_interval,
  };

  if (g->info.boss) {
    g->phase = PHASE_BOSS_WARNING;
    game_emit(g, EVENT_BOSS_WARNING, (float)FIELD_WIDTH / 2, 0.0f,
              (int)g->info.boss_kind);
    return;
  }

  g->phase = PHASE_WAVE_INTRO;
  aliens_spawn_wave(g);
  game_emit(g, EVENT_WAVE_START, (float)FIELD_WIDTH / 2, 0.0f, wave);
}

int game_start_lives(Difficulty difficulty) {
  switch (difficulty) {
  case DIFFICULTY_EASY:
    return START_LIVES + 1;
  case DIFFICULTY_HARD:
    return START_LIVES - 1;
  case DIFFICULTY_NORMAL:
  case DIFFICULTY_COUNT:
    break;
  }
  return START_LIVES;
}

void game_init(Game *g, uint32_t seed, int first_wave, Difficulty difficulty) {
  memset(g, 0, sizeof(*g));
  g->rng = rng_seed(seed);
  g->difficulty = difficulty >= 0 && difficulty < DIFFICULTY_COUNT
                      ? difficulty
                      : DIFFICULTY_NORMAL;
  g->next_life_score = EXTRA_LIFE_EVERY;
  g->player = (Player){
      .x = (float)FIELD_WIDTH / 2,
      .lives = game_start_lives(g->difficulty),
  };
  start_wave(g, first_wave < 1 ? 1 : first_wave);
}
/* ---- Phases ---- */

static bool wave_finished(const Game *g) {
  if (g->info.boss) {
    return !g->boss.active;
  }
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state != ALIEN_EMPTY) {
        return false;
      }
    }
  }
  return true;
}

static int round10(float x) {
  return 10 * (int)floorf(x / 10.0f + 0.5f);
}

/* The bonus for the wave just cleared; phase_time is how long it took. */
static WaveResult grade_wave(const Game *g) {
  float unit = 100.0f * (float)g->wave;
  WaveResult r = {.clear = (int)unit};
  if (g->wave_ships_lost == 0) {
    r.no_damage = (int)unit;
  }
  float par = g->info.boss ? BOSS_PAR_TIME : PAR_TIME;
  if (g->phase_time < par) {
    r.speed = round10((par - g->phase_time) / par * unit);
  }
  if (g->wave_shots >= 10) {
    float accuracy = (float)g->wave_hits / (float)g->wave_shots;
    if (accuracy > 0.5f) {
      r.accuracy = round10((accuracy - 0.5f) * 2.0f * unit);
    }
  }
  r.total = r.clear + r.no_damage + r.speed + r.accuracy;
  return r;
}

static void step(Game *g, GameInput in, float dt) {
  g->phase_time += dt;
  if (g->phase == PHASE_GAME_OVER) {
    aliens_animate(g, dt);
    return;
  }
  g->time += dt;

  player_update(g, in, dt);
  powerups_update(g, dt);
  bullets_update_player(g, dt);
  aliens_animate(g, dt);
  if (g->phase == PHASE_GAME_OVER) {
    return;
  }

  bool flying = game_player_flying(g);

  switch (g->phase) {
  case PHASE_BOSS_WARNING:
    if (g->phase_time >= game_phase_length(PHASE_BOSS_WARNING)) {
      g->phase = PHASE_PLAYING;
      g->phase_time = 0.0f;
      boss_start(g);
    }
    break;

  case PHASE_WAVE_INTRO:
    if (g->phase_time >= game_phase_length(PHASE_WAVE_INTRO)) {
      g->phase = PHASE_PLAYING;
      g->phase_time = 0.0f;
    }
    break;

  case PHASE_PLAYING:
    if (flying) {
      aliens_march(g, dt);
      aliens_fire(g, dt);
      aliens_maybe_dive(g, dt);
    }
    aliens_update_divers(g, dt);
    if (g->phase != PHASE_PLAYING) {
      break;
    }
    boss_update(g, dt);
    ufo_update(g, dt);
    bullets_update_alien(g, dt);
    if (wave_finished(g) && g->player.dead_timer <= 0.0f) {
      g->result = grade_wave(g);
      game_add_score(g, g->result.total);
      g->phase = PHASE_WAVE_CLEAR;
      g->phase_time = 0.0f;
      clear_bullets(g);
      game_emit(g, EVENT_WAVE_CLEAR, (float)FIELD_WIDTH / 2, 0.0f,
                g->result.total);
    }
    break;

  case PHASE_WAVE_CLEAR:
    ufo_update(g, dt);
    if (g->phase_time >= game_phase_length(PHASE_WAVE_CLEAR)) {
      start_wave(g, g->wave + 1);
    }
    break;

  case PHASE_GAME_OVER:
    break;
  }
}

void game_update(Game *g, GameInput in, float dt) {
  g->event_count = 0;
  while (dt > 0.0f) {
    float slice = fminf(dt, STEP);
    step(g, in, slice);
    dt -= slice;
  }
}
