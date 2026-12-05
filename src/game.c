#include "game.h"

#include <math.h>
#include <string.h>

/* Every update is split into steps this long or shorter, so fast bullets
   cannot pass through thin things. */
static const float STEP = 1.0f / 120.0f;

static const float PLAYER_SPEED = 130.0f;
static const float PLAYER_MARGIN = 10.0f;
static const float PLAYER_BULLET_SPEED = 320.0f;
static const float FIRE_COOLDOWN = 0.32f;
static const float RAPID_COOLDOWN = 0.11f;
static const float RESPAWN_TIME = 1.8f;
static const float INVULNERABLE_TIME = 2.0f;

static const float MARCH_STEP_X = 3.0f;
static const float MARCH_DROP_Y = 8.0f;
static const float FIELD_MARGIN = 6.0f;
static const float FASTEST_STEP = 1.0f / 60.0f;

static const float SPAWN_STAGGER = 0.025f;
static const float SPAWN_LENGTH = 0.4f;
static const float DEATH_LENGTH = 0.4f;

static const float UFO_SPEED = 55.0f;
static const float UFO_DEATH_LENGTH = 0.7f;

static const float POWERUP_SPEED = 38.0f;
static const float DROP_CHANCE = 0.05f;

/* Diving aliens. */
static const float DIVE_LOOP_TIME = 0.6f;
static const float DIVE_LOOP_RADIUS = 10.0f;
static const float DIVE_SPEED = 105.0f;
static const float DIVE_ACCEL = 220.0f;
static const float DIVE_STEER = 70.0f;
static const float DIVE_RETURN_SPEED = 95.0f;
/* Where a diving alien fires its one shot. */
static const float DIVE_FIRE_Y = 110.0f;

/* Par for the speed bonus, in seconds of play. */
static const float PAR_TIME = 60.0f;
static const float BOSS_PAR_TIME = 60.0f;

static const float BOSS_TOP = 64.0f;
static const float BOSS_ENTER_SPEED = 30.0f;
static const float BOSS_DEATH_LENGTH = 2.0f;

/* ---- Small helpers ---- */

bool box_overlap(Box a, Box b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h &&
         b.y < a.y + a.h;
}

static void emit(Game *g, GameEventType type, float x, float y, int value) {
  if (g->event_count < GAME_EVENTS_MAX) {
    g->events[g->event_count++] = (GameEvent){type, x, y, value};
  }
}

static void add_score(Game *g, int points) {
  g->score += points;
  while (g->score >= g->next_life_score) {
    g->next_life_score += EXTRA_LIFE_EVERY;
    if (g->player.lives < LIVES_MAX) {
      g->player.lives++;
      emit(g, EVENT_EXTRA_LIFE, g->player.x, (float)PLAYER_Y, 0);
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

static void break_combo(Game *g, float x, float y) {
  if (g->combo >= COMBO_STEP) {
    emit(g, EVENT_COMBO_LOST, x, y, g->combo);
  }
  g->combo = 0;
}

/* A shot of the player's hit something worth points. */
static void count_hit(Game *g, Bullet *b) {
  g->hits++;
  g->wave_hits++;
  int before = game_multiplier(g);
  g->combo++;
  if (g->combo > g->best_combo) {
    g->best_combo = g->combo;
  }
  int after = game_multiplier(g);
  if (after > before) {
    emit(g, EVENT_COMBO_UP, g->player.x, (float)PLAYER_Y, after);
  }
  /* The rest of its volley cannot break the combo now. */
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    if (g->player_bullets[i].active &&
        g->player_bullets[i].volley == b->volley) {
      g->player_bullets[i].volley_hit = true;
    }
  }
}

/* A shot of the player's was lost without hitting anything. The combo
   breaks if it was the last of a volley that hit nothing. */
static void count_miss(Game *g, Bullet *b) {
  b->active = false;
  if (b->volley_hit) {
    return;
  }
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    const Bullet *o = &g->player_bullets[i];
    if (o->active && o->volley == b->volley) {
      return;
    }
  }
  break_combo(g, b->x, fmaxf(b->y, 12.0f));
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

/* Whether the formation has reached the ground, which ends the game. */
static bool formation_landed(const Game *g) {
  return game_formation_bottom(g) >= (float)PLAYER_Y + 4.0f;
}

/* ---- Bunkers ---- */

static void build_bunkers(Game *g) {
  float gap = (float)FIELD_WIDTH / (float)BUNKER_COUNT;
  for (int i = 0; i < BUNKER_COUNT; i++) {
    Bunker *b = &g->bunkers[i];
    b->x = floorf(gap * ((float)i + 0.5f) - (float)BUNKER_WIDTH / 2);
    b->y = (float)BUNKER_Y;
    b->version++;
    for (int y = 0; y < BUNKER_HEIGHT; y++) {
      for (int x = 0; x < BUNKER_WIDTH; x++) {
        /* An arch: rounded top corners and a notch underneath. */
        int dx = x < BUNKER_WIDTH / 2 ? x : BUNKER_WIDTH - 1 - x;
        bool corner = y + dx < 5;
        bool notch = y >= BUNKER_HEIGHT - 7 && dx >= 9 &&
                     (y - (BUNKER_HEIGHT - 7)) + (BUNKER_WIDTH / 2 - dx) >= 3;
        b->cells[y][x] = corner || notch ? 0 : 1;
      }
    }
  }
}

/* Clears a ragged circle of cells around (cx, cy), in bunker cells. */
static void carve(Game *g, Bunker *b, int cx, int cy, int radius) {
  for (int y = cy - radius; y <= cy + radius; y++) {
    for (int x = cx - radius; x <= cx + radius; x++) {
      if (x < 0 || y < 0 || x >= BUNKER_WIDTH || y >= BUNKER_HEIGHT) {
        continue;
      }
      int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
      bool edge = d2 > (radius - 1) * (radius - 1);
      if (d2 <= radius * radius && (!edge || rng_int(&g->rng, 2) == 0)) {
        b->cells[y][x] = 0;
      }
    }
  }
  b->version++;
}

/* If box touches solid cells, carves them and returns true. Bullets going
   down carve from their lowest solid cell, going up from their highest. */
static bool hit_bunkers(Game *g, Box box, bool downward, int radius) {
  for (int i = 0; i < BUNKER_COUNT; i++) {
    Bunker *b = &g->bunkers[i];
    Box area = {b->x, b->y, (float)BUNKER_WIDTH, (float)BUNKER_HEIGHT};
    if (!box_overlap(box, area)) {
      continue;
    }

    int x0 = (int)floorf(box.x - b->x);
    int x1 = (int)ceilf(box.x + box.w - b->x);
    int y0 = (int)floorf(box.y - b->y);
    int y1 = (int)ceilf(box.y + box.h - b->y);
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > BUNKER_WIDTH ? BUNKER_WIDTH : x1;
    y1 = y1 > BUNKER_HEIGHT ? BUNKER_HEIGHT : y1;

    for (int k = 0; k < y1 - y0; k++) {
      int y = downward ? y0 + k : y1 - 1 - k;
      for (int x = x0; x < x1; x++) {
        if (b->cells[y][x]) {
          carve(g, b, x, downward ? y + 1 : y - 1, radius);
          emit(g, EVENT_BUNKER_HIT, b->x + (float)x, b->y + (float)y, 0);
          return true;
        }
      }
    }
  }
  return false;
}

/* Aliens that march into a bunker eat through it. */
static void aliens_erode_bunkers(Game *g) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state != ALIEN_ALIVE) {
        continue;
      }
      Box a = game_alien_box(g, r, c);
      for (int i = 0; i < BUNKER_COUNT; i++) {
        Bunker *b = &g->bunkers[i];
        Box area = {b->x, b->y, (float)BUNKER_WIDTH, (float)BUNKER_HEIGHT};
        if (!box_overlap(a, area)) {
          continue;
        }
        bool changed = false;
        for (int y = 0; y < BUNKER_HEIGHT; y++) {
          for (int x = 0; x < BUNKER_WIDTH; x++) {
            Box cell = {b->x + (float)x, b->y + (float)y, 1.0f, 1.0f};
            if (b->cells[y][x] && box_overlap(a, cell)) {
              b->cells[y][x] = 0;
              changed = true;
            }
          }
        }
        if (changed) {
          b->version++;
        }
      }
    }
  }
}

/* ---- Waves ---- */

static void clear_bullets(Game *g) {
  memset(g->player_bullets, 0, sizeof(g->player_bullets));
  memset(g->alien_bullets, 0, sizeof(g->alien_bullets));
}

static AlienKind kind_from_char(char c) {
  return c == 'A' ? ALIEN_DART : c == 'B' ? ALIEN_CRAB : ALIEN_BRUTE;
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
  build_bunkers(g);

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
    emit(g, EVENT_BOSS_WARNING, (float)FIELD_WIDTH / 2, 0.0f, 0);
    return;
  }

  g->phase = PHASE_WAVE_INTRO;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    const char *row = waves_layout_row(g->info.layout, r);
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (row[c] == '.') {
        continue;
      }
      /* Warp in from the bottom row up, sweeping across. */
      int order = (FORMATION_ROWS - 1 - r) * FORMATION_COLUMNS + c;
      AlienKind kind = kind_from_char(row[c]);
      g->aliens[r][c] = (Alien){
          .kind = kind,
          .state = ALIEN_SPAWNING,
          .timer = -SPAWN_STAGGER * (float)order,
          /* The brutes on the front row wear the armour. */
          .hp = kind == ALIEN_BRUTE && r == FORMATION_ROWS - 1
                    ? g->info.brute_hp
                    : 1,
      };
      g->formation.total++;
    }
  }
  g->formation.alive = g->formation.total;
  emit(g, EVENT_WAVE_START, (float)FIELD_WIDTH / 2, 0.0f, wave);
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

/* ---- Player ---- */

static Bullet *free_bullet(Bullet *list, int count) {
  for (int i = 0; i < count; i++) {
    if (!list[i].active) {
      return &list[i];
    }
  }
  return NULL;
}

static int active_bullets(const Bullet *list, int count) {
  int n = 0;
  for (int i = 0; i < count; i++) {
    n += list[i].active ? 1 : 0;
  }
  return n;
}

static void fire_player(Game *g) {
  Player *p = &g->player;
  bool spread = p->spread > 0.0f;
  int max_on_screen = p->rapid > 0.0f ? 6 : 2;
  if (spread) {
    max_on_screen *= 3;
  }
  int shots = spread ? 3 : 1;
  int active = active_bullets(g->player_bullets, PLAYER_BULLETS_MAX);
  /* Rapid spread fire can outrun the bullet pool. Wait for room for the
     whole volley rather than firing part of it, or none with a sound. */
  if (p->cooldown > 0.0f || active >= max_on_screen ||
      active + shots > PLAYER_BULLETS_MAX) {
    return;
  }

  static const float SPREAD_VX[] = {-70.0f, 0.0f, 70.0f};
  g->volleys++;
  for (int i = 0; i < shots; i++) {
    Bullet *b = free_bullet(g->player_bullets, PLAYER_BULLETS_MAX);
    if (b == NULL) {
      break;
    }
    *b = (Bullet){
        .active = true,
        .kind = BULLET_PLAYER,
        .x = p->x,
        .y = (float)PLAYER_Y,
        .vx = spread ? SPREAD_VX[i] : 0.0f,
        .vy = -PLAYER_BULLET_SPEED,
        .volley = g->volleys,
    };
    g->shots++;
    g->wave_shots++;
  }
  p->cooldown = p->rapid > 0.0f ? RAPID_COOLDOWN : FIRE_COOLDOWN;
  emit(g, EVENT_PLAYER_SHOOT, p->x, (float)PLAYER_Y, shots);
}

static void hit_player(Game *g) {
  Player *p = &g->player;
  if (p->invulnerable > 0.0f) {
    return;
  }
  if (p->shield > 0.0f) {
    p->shield = 0.0f;
    p->invulnerable = 0.6f;
    emit(g, EVENT_SHIELD_HIT, p->x, (float)PLAYER_Y + 8.0f, 0);
    return;
  }

  p->lives--;
  g->wave_ships_lost++;
  break_combo(g, p->x, (float)PLAYER_Y);
  p->dead_timer = RESPAWN_TIME;
  p->rapid = 0.0f;
  p->spread = 0.0f;
  memset(g->alien_bullets, 0, sizeof(g->alien_bullets));
  emit(g, EVENT_PLAYER_HIT, p->x, (float)PLAYER_Y + 8.0f, p->lives);
}

static void update_player(Game *g, GameInput in, float dt) {
  Player *p = &g->player;
  p->cooldown = fmaxf(0.0f, p->cooldown - dt);
  p->invulnerable = fmaxf(0.0f, p->invulnerable - dt);
  p->rapid = fmaxf(0.0f, p->rapid - dt);
  p->spread = fmaxf(0.0f, p->spread - dt);
  p->shield = fmaxf(0.0f, p->shield - dt);

  if (p->dead_timer > 0.0f) {
    p->move = 0.0f;
    p->dead_timer -= dt;
    if (p->dead_timer <= 0.0f) {
      p->dead_timer = 0.0f;
      /* A ship won after the formation landed, from a shot still in the
         air, cannot fly out under it. */
      if (p->lives <= 0 || formation_landed(g)) {
        g->phase = PHASE_GAME_OVER;
        g->phase_time = 0.0f;
        emit(g, EVENT_GAME_OVER, p->x, (float)PLAYER_Y, g->score);
      } else {
        p->x = (float)FIELD_WIDTH / 2;
        p->invulnerable = INVULNERABLE_TIME;
      }
    }
    return;
  }

  float move = fmaxf(-1.0f, fminf(1.0f, in.move));
  p->move = move;
  p->x += move * PLAYER_SPEED * dt;
  p->x = fmaxf(PLAYER_MARGIN, fminf((float)FIELD_WIDTH - PLAYER_MARGIN, p->x));

  bool can_fire = g->phase == PHASE_PLAYING || g->phase == PHASE_WAVE_INTRO ||
                  g->phase == PHASE_BOSS_WARNING;
  if (in.fire && can_fire) {
    fire_player(g);
  }
}

/* ---- Power-ups ---- */

static void drop_powerup(Game *g, float x, float y, PowerKind kind) {
  for (int i = 0; i < POWERUPS_MAX; i++) {
    if (!g->powerups[i].active) {
      g->powerups[i] = (Powerup){true, kind, x, y, 0.0f};
      return;
    }
  }
}

static PowerKind random_power(Game *g) {
  /* Extra lives are rarer than the rest. */
  int roll = rng_int(&g->rng, 10);
  return roll < 3   ? POWER_RAPID
         : roll < 6 ? POWER_SPREAD
         : roll < 9 ? POWER_SHIELD
                    : POWER_LIFE;
}

void game_give_power(Game *g, PowerKind kind) {
  Player *p = &g->player;
  switch (kind) {
  case POWER_RAPID:
    p->rapid = game_power_duration(kind);
    break;
  case POWER_SPREAD:
    p->spread = game_power_duration(kind);
    break;
  case POWER_SHIELD:
    p->shield = game_power_duration(kind);
    break;
  case POWER_LIFE:
    if (p->lives < LIVES_MAX) {
      p->lives++;
    } else {
      add_score(g, 500);
    }
    break;
  case POWER_COUNT:
    break;
  }
}

static void update_powerups(Game *g, float dt) {
  Box player = game_player_box(g);
  for (int i = 0; i < POWERUPS_MAX; i++) {
    Powerup *pu = &g->powerups[i];
    if (!pu->active) {
      continue;
    }
    pu->age += dt;
    pu->y += POWERUP_SPEED * dt;
    if (pu->y > (float)FIELD_HEIGHT + 8.0f) {
      pu->active = false;
    } else if (game_player_flying(g) &&
               box_overlap(game_powerup_box(pu), player)) {
      pu->active = false;
      game_give_power(g, pu->kind);
      emit(g, EVENT_POWERUP_TAKEN, pu->x, pu->y, (int)pu->kind);
    }
  }
}

/* ---- Formation ---- */

/* The one alien left, if just one is, as row * FORMATION_COLUMNS + col. */
static int last_alien(const Game *g) {
  if (g->formation.alive != 1) {
    return -1;
  }
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      AlienState s = g->aliens[r][c].state;
      if (s == ALIEN_ALIVE || s == ALIEN_DIVING || s == ALIEN_SPAWNING) {
        return r * FORMATION_COLUMNS + c;
      }
    }
  }
  return -1;
}

/* Removes the alien at r, c. A shot one scores, doubled if it was diving
   and doubled again close to the bunkers, then multiplied by the combo;
   one that crashed into the ship scores nothing. */
static void kill_alien(Game *g, int r, int c, bool shot) {
  Alien *a = &g->aliens[r][c];
  float x = game_alien_x(g, r, c);
  float y = game_alien_y(g, r, c);
  bool diving = a->state == ALIEN_DIVING;
  a->state = ALIEN_DYING;
  a->timer = 0.0f;
  a->x = x;
  a->y = y;
  g->formation.alive--;
  g->kills++;
  emit(g, EVENT_ALIEN_KILLED, x, y, (int)a->kind);

  if (shot) {
    int base = game_alien_points(a->kind);
    int points = diving ? base * 2 : base;
    bool close = y >= (float)POINT_BLANK_Y;
    if (close) {
      points *= 2;
    }
    points *= game_multiplier(g);
    add_score(g, points);
    if (close) {
      emit(g, EVENT_POINT_BLANK, x, y, points);
    } else if (points > base) {
      emit(g, EVENT_POINTS, x, y, points);
    }
    if (rng_float(&g->rng) < DROP_CHANCE) {
      drop_powerup(g, x, y, random_power(g));
    }
  }

  int last = last_alien(g);
  if (last >= 0) {
    int lr = last / FORMATION_COLUMNS;
    int lc = last % FORMATION_COLUMNS;
    emit(g, EVENT_LAST_ALIEN, game_alien_x(g, lr, lc), game_alien_y(g, lr, lc),
         last);
  }
}

/* A player's shot reached the alien at r, c. */
static void shoot_alien(Game *g, Bullet *b, int r, int c) {
  Alien *a = &g->aliens[r][c];
  b->active = false;
  count_hit(g, b);
  a->hp--;
  if (a->hp > 0) {
    a->flash = 0.15f;
    emit(g, EVENT_ALIEN_HURT, game_alien_x(g, r, c), game_alien_y(g, r, c),
         (int)a->kind);
    return;
  }
  kill_alien(g, r, c, true);
}

void game_kill_all_aliens(Game *g) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      AlienState s = g->aliens[r][c].state;
      if (s == ALIEN_ALIVE || s == ALIEN_SPAWNING || s == ALIEN_DIVING) {
        kill_alien(g, r, c, true);
      }
    }
  }
}

static void animate_aliens(Game *g, float dt) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      Alien *a = &g->aliens[r][c];
      a->flash = fmaxf(0.0f, a->flash - dt);
      if (a->state == ALIEN_SPAWNING) {
        a->timer += dt;
        if (a->timer >= SPAWN_LENGTH) {
          a->state = ALIEN_ALIVE;
          a->timer = 0.0f;
        }
      } else if (a->state == ALIEN_DYING) {
        a->timer += dt;
        if (a->timer >= DEATH_LENGTH) {
          a->state = ALIEN_EMPTY;
        }
      }
    }
  }
}

/* Leftmost and rightmost edges of the living aliens. */
static bool formation_extent(const Game *g, float *left, float *right) {
  bool any = false;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state != ALIEN_ALIVE) {
        continue;
      }
      Box b = game_alien_box(g, r, c);
      *left = any ? fminf(*left, b.x) : b.x;
      *right = any ? fmaxf(*right, b.x + b.w) : b.x + b.w;
      any = true;
    }
  }
  return any;
}

static void march(Game *g, float dt) {
  Formation *f = &g->formation;
  if (f->alive <= 0) {
    return;
  }

  float fraction = (float)f->alive / (float)f->total;
  float interval = fmaxf(FASTEST_STEP, g->info.step_interval * fraction);
  f->step_timer -= dt;
  if (f->step_timer > 0.0f) {
    return;
  }
  f->step_timer += interval;
  if (f->step_timer < 0.0f) {
    f->step_timer = interval;
  }

  float left = 0.0f;
  float right = 0.0f;
  if (!formation_extent(g, &left, &right)) {
    return;
  }

  float dx = MARCH_STEP_X * (float)f->dir;
  if (left + dx < FIELD_MARGIN ||
      right + dx > (float)FIELD_WIDTH - FIELD_MARGIN) {
    f->y += MARCH_DROP_Y;
    f->dir = -f->dir;
  } else {
    f->x += dx;
  }
  f->steps++;
  emit(g, EVENT_MARCH_STEP, 0.0f, 0.0f, f->steps % 4);
  aliens_erode_bunkers(g);

  if (formation_landed(g)) {
    g->player.lives = 0;
    g->player.dead_timer = RESPAWN_TIME;
    emit(g, EVENT_INVADED, g->player.x, (float)PLAYER_Y + 8.0f, 0);
  }
}

static void spawn_alien_bullet(Game *g, BulletKind kind, float x, float y,
                               float vx, float vy) {
  Bullet *b = free_bullet(g->alien_bullets, ALIEN_BULLETS_MAX);
  if (b != NULL) {
    *b = (Bullet){
        .active = true, .kind = kind, .x = x, .y = y, .vx = vx, .vy = vy};
  }
}

static void alien_fire(Game *g, float dt) {
  Formation *f = &g->formation;
  f->fire_timer -= dt;
  if (f->fire_timer > 0.0f) {
    return;
  }
  f->fire_timer = g->info.fire_interval * rng_range(&g->rng, 0.5f, 1.5f);
  if (active_bullets(g->alien_bullets, ALIEN_BULLETS_MAX) >=
      g->info.bullets_max) {
    return;
  }

  /* Usually a random column, sometimes the one above the player. */
  int col = -1;
  if (rng_float(&g->rng) < 0.35f) {
    float best = 1e9f;
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      float d = fabsf(game_cell_x(g, c) - g->player.x);
      for (int r = 0; r < FORMATION_ROWS; r++) {
        if (g->aliens[r][c].state == ALIEN_ALIVE && d < best) {
          best = d;
          col = c;
        }
      }
    }
  }
  if (col < 0) {
    int candidates[FORMATION_COLUMNS];
    int n = 0;
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      for (int r = 0; r < FORMATION_ROWS; r++) {
        if (g->aliens[r][c].state == ALIEN_ALIVE) {
          candidates[n++] = c;
          break;
        }
      }
    }
    if (n == 0) {
      return;
    }
    col = candidates[rng_int(&g->rng, n)];
  }

  /* The lowest living alien in the column fires. */
  for (int r = FORMATION_ROWS - 1; r >= 0; r--) {
    const Alien *a = &g->aliens[r][col];
    if (a->state != ALIEN_ALIVE) {
      continue;
    }
    float x = game_cell_x(g, col);
    float y = game_cell_y(g, r) + 8.0f;
    switch (a->kind) {
    case ALIEN_DART:
      spawn_alien_bullet(g, BULLET_ZIGZAG, x, y, 0.0f, 75.0f);
      break;
    case ALIEN_CRAB:
      if (rng_float(&g->rng) < g->info.crab_spread) {
        for (int i = -1; i <= 1; i++) {
          spawn_alien_bullet(g, BULLET_PLASMA, x, y, (float)i * 32.0f, 100.0f);
        }
      } else {
        spawn_alien_bullet(g, BULLET_PLASMA, x, y, 0.0f, 105.0f);
      }
      break;
    case ALIEN_BRUTE:
    case ALIEN_KIND_COUNT:
      spawn_alien_bullet(g, BULLET_HEAVY, x, y, 0.0f, 90.0f);
      break;
    }
    emit(g, EVENT_ALIEN_SHOOT, x, y, (int)a->kind);
    return;
  }
}

/* ---- Dives ---- */

static int count_divers(const Game *g) {
  int n = 0;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      n += g->aliens[r][c].state == ALIEN_DIVING ? 1 : 0;
    }
  }
  return n;
}

static void start_dive(Game *g, int r, int c) {
  Alien *a = &g->aliens[r][c];
  float x = game_cell_x(g, c);
  float y = game_cell_y(g, r);
  a->state = ALIEN_DIVING;
  a->stage = DIVE_LOOP;
  a->dive_time = 0.0f;
  a->x = x;
  a->y = y;
  a->start_x = x;
  a->start_y = y;
  a->vx = 0.0f;
  a->vy = 0.0f;
  a->fired = false;
  emit(g, EVENT_ALIEN_DIVE, x, y, r * FORMATION_COLUMNS + c);
}

/* Now and then a dart or a crab breaks formation; the last alien left dives
   whatever it is, and twice as often. */
static void maybe_dive(Game *g, float dt) {
  Formation *f = &g->formation;
  if (g->info.dive_interval <= 0.0f || f->alive <= 0) {
    return;
  }
  f->dive_timer -= dt;
  if (f->dive_timer > 0.0f) {
    return;
  }
  bool last = f->alive == 1;
  float interval = g->info.dive_interval * (last ? 0.5f : 1.0f);
  f->dive_timer = interval * rng_range(&g->rng, 0.6f, 1.4f);
  if (count_divers(g) >= g->info.divers_max) {
    return;
  }

  int candidates[FORMATION_ROWS * FORMATION_COLUMNS];
  int n = 0;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      const Alien *a = &g->aliens[r][c];
      if (a->state == ALIEN_ALIVE && (last || a->kind != ALIEN_BRUTE)) {
        candidates[n++] = r * FORMATION_COLUMNS + c;
      }
    }
  }
  if (n == 0) {
    return;
  }
  int pick = candidates[rng_int(&g->rng, n)];
  start_dive(g, pick / FORMATION_COLUMNS, pick % FORMATION_COLUMNS);
}

static void dive_fire(Game *g, Alien *a) {
  a->fired = true;
  if (!game_player_flying(g) ||
      active_bullets(g->alien_bullets, ALIEN_BULLETS_MAX) >=
          g->info.bullets_max + 1) {
    return;
  }
  float y = a->y + 8.0f;
  switch (a->kind) {
  case ALIEN_DART:
    spawn_alien_bullet(g, BULLET_ZIGZAG, a->x, y, 0.0f, 150.0f);
    break;
  case ALIEN_CRAB:
    for (int i = -1; i <= 1; i += 2) {
      spawn_alien_bullet(g, BULLET_PLASMA, a->x, y, (float)i * 30.0f, 140.0f);
    }
    break;
  case ALIEN_BRUTE:
  case ALIEN_KIND_COUNT:
    spawn_alien_bullet(g, BULLET_HEAVY, a->x, y, 0.0f, 150.0f);
    break;
  }
  emit(g, EVENT_ALIEN_SHOOT, a->x, y, (int)a->kind);
}

static void update_diver(Game *g, int r, int c, float dt) {
  Alien *a = &g->aliens[r][c];
  a->dive_time += dt;
  switch (a->stage) {
  case DIVE_LOOP: {
    /* Half a circle up and away from the middle of the screen. */
    float side = a->start_x < (float)FIELD_WIDTH / 2 ? -1.0f : 1.0f;
    float t = fminf(1.0f, a->dive_time / DIVE_LOOP_TIME);
    float angle = t * 3.14159265f;
    a->x = a->start_x + side * DIVE_LOOP_RADIUS * (1.0f - cosf(angle));
    a->y = a->start_y - DIVE_LOOP_RADIUS * sinf(angle) * 1.5f;
    if (t >= 1.0f) {
      a->stage = DIVE_ATTACK;
      a->dive_time = 0.0f;
      a->vx = 0.0f;
      a->vy = 20.0f;
    }
    break;
  }
  case DIVE_ATTACK: {
    a->vy = fminf(DIVE_SPEED, a->vy + DIVE_ACCEL * dt);
    /* Steers after the ship until close, then commits. */
    if (a->y < (float)PLAYER_Y - 24.0f && game_player_flying(g)) {
      float want =
          fmaxf(-DIVE_STEER, fminf(DIVE_STEER, (g->player.x - a->x) * 1.5f));
      float dv = want - a->vx;
      float most = 160.0f * dt;
      a->vx += fmaxf(-most, fminf(most, dv));
    }
    a->x += a->vx * dt;
    a->y += a->vy * dt;
    a->x = fmaxf(8.0f, fminf((float)FIELD_WIDTH - 8.0f, a->x));
    if (!a->fired && a->y >= DIVE_FIRE_Y) {
      dive_fire(g, a);
    }

    Player *p = &g->player;
    if (game_player_flying(g) && p->invulnerable <= 0.0f &&
        box_overlap(game_alien_box(g, r, c), game_player_box(g))) {
      /* A crash: the ship takes the hit, or its shield does. */
      kill_alien(g, r, c, false);
      hit_player(g);
      return;
    }

    if (a->y > (float)FIELD_HEIGHT + 12.0f) {
      a->stage = DIVE_RETURN;
      a->dive_time = 0.0f;
      a->x = game_cell_x(g, c);
      a->y = -12.0f;
    }
    break;
  }
  case DIVE_RETURN: {
    float tx = game_cell_x(g, c);
    float ty = game_cell_y(g, r);
    float dx = tx - a->x;
    float dy = ty - a->y;
    float d = sqrtf(dx * dx + dy * dy);
    float move = DIVE_RETURN_SPEED * dt;
    if (d <= move) {
      a->state = ALIEN_ALIVE;
    } else {
      a->x += dx / d * move;
      a->y += dy / d * move;
    }
    break;
  }
  }
}

static void update_divers(Game *g, float dt) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state == ALIEN_DIVING) {
        update_diver(g, r, c, dt);
      }
    }
  }
}

/* ---- Mothership ---- */

static void update_ufo(Game *g, float dt) {
  Ufo *u = &g->ufo;
  if (u->dying > 0.0f) {
    u->dying += dt;
    if (u->dying >= UFO_DEATH_LENGTH) {
      u->dying = 0.0f;
      u->active = false;
    }
    return;
  }

  if (!u->active) {
    if (g->phase != PHASE_PLAYING || g->formation.alive < 8) {
      return;
    }
    u->timer -= dt;
    if (u->timer <= 0.0f) {
      u->active = true;
      u->dir = rng_int(&g->rng, 2) == 0 ? 1.0f : -1.0f;
      u->x = u->dir > 0.0f ? -32.0f : (float)FIELD_WIDTH + 32.0f;
      u->timer = rng_range(&g->rng, 18.0f, 28.0f);
      emit(g, EVENT_UFO_APPEAR, u->x, (float)UFO_Y, 0);
    }
    return;
  }

  u->x += u->dir * UFO_SPEED * dt;
  if (u->x < -40.0f || u->x > (float)FIELD_WIDTH + 40.0f) {
    u->active = false;
    emit(g, EVENT_UFO_GONE, u->x, (float)UFO_Y, 0);
  }
}

/* ---- Boss ---- */

static const float BOSS_WEAVE_SPEED = 0.6f;
static const float BOSS_WEAVE_WIDTH = 120.0f;

/* 1 at full health, rising as the boss is hurt. */
static float boss_rage(const Boss *b) {
  return 1.0f + 0.8f * (1.0f - (float)b->hp / (float)b->hp_max);
}

float game_boss_x_ahead(const Game *g, float seconds) {
  const Boss *b = &g->boss;
  if (b->y < BOSS_TOP) {
    return b->x;
  }
  float phase = b->phase + seconds * BOSS_WEAVE_SPEED * boss_rage(b);
  return (float)FIELD_WIDTH / 2 + sinf(phase) * BOSS_WEAVE_WIDTH;
}

static void update_boss(Game *g, float dt) {
  Boss *b = &g->boss;
  if (!b->active) {
    return;
  }
  b->flash = fmaxf(0.0f, b->flash - dt);

  if (b->dying > 0.0f) {
    b->dying += dt;
    if (b->dying >= BOSS_DEATH_LENGTH) {
      b->active = false;
    }
    return;
  }

  b->t += dt;
  if (b->y < BOSS_TOP) {
    b->y = fminf(BOSS_TOP, b->y + BOSS_ENTER_SPEED * dt);
    return;
  }

  /* Weaves side to side, faster when hurt. */
  float rage = boss_rage(b);
  b->phase += dt * BOSS_WEAVE_SPEED * rage;
  b->x = (float)FIELD_WIDTH / 2 + sinf(b->phase) * BOSS_WEAVE_WIDTH;
  b->y = BOSS_TOP + sinf(b->t * 1.3f) * 6.0f;

  if (!game_player_flying(g)) {
    return;
  }

  b->burst_timer -= dt;
  if (b->burst_timer <= 0.0f) {
    b->burst_timer = 1.5f / rage;
    float dx = g->player.x - b->x;
    float dy = (float)PLAYER_Y - b->y;
    float angle = atan2f(dy, dx);
    for (int i = -1; i <= 1; i++) {
      float a = angle + (float)i * 0.16f;
      spawn_alien_bullet(g, BULLET_BOSS, b->x, b->y + 14.0f, cosf(a) * 110.0f,
                         sinf(a) * 110.0f);
    }
    emit(g, EVENT_ALIEN_SHOOT, b->x, b->y + 14.0f, -1);
  }

  b->fan_timer -= dt;
  if (b->fan_timer <= 0.0f) {
    b->fan_timer = 3.4f / rage;
    for (int i = 0; i < 7; i++) {
      float a = 3.14159265f * (0.22f + 0.56f * (float)i / 6.0f);
      spawn_alien_bullet(g, BULLET_BOSS, b->x, b->y + 14.0f, cosf(a) * 80.0f,
                         sinf(a) * 80.0f);
    }
    emit(g, EVENT_ALIEN_SHOOT, b->x, b->y + 14.0f, -1);
  }
}

static void hurt_boss(Game *g) {
  Boss *b = &g->boss;
  b->hp--;
  b->flash = 0.08f;
  add_score(g, BOSS_HIT_POINTS * game_multiplier(g));
  if (b->hp > 0) {
    emit(g, EVENT_BOSS_HIT, b->x, b->y, b->hp);
    return;
  }
  b->dying = 0.001f;
  g->bosses_beaten++;
  add_score(g, 1000 * g->bosses_beaten);
  memset(g->alien_bullets, 0, sizeof(g->alien_bullets));
  drop_powerup(g, b->x, b->y, POWER_LIFE);
  emit(g, EVENT_BOSS_KILLED, b->x, b->y, 1000 * g->bosses_beaten);
}

/* ---- Bullets ---- */

static void update_player_bullets(Game *g, float dt) {
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    Bullet *b = &g->player_bullets[i];
    if (!b->active) {
      continue;
    }
    b->age += dt;
    b->x += b->vx * dt;
    b->y += b->vy * dt;
    if (b->y < -8.0f || b->x < -8.0f || b->x > (float)FIELD_WIDTH + 8.0f) {
      count_miss(g, b);
      continue;
    }

    Box box = game_bullet_box(b);
    if (hit_bunkers(g, box, false, 2)) {
      count_miss(g, b);
      continue;
    }

    for (int j = 0; j < ALIEN_BULLETS_MAX && b->active; j++) {
      Bullet *e = &g->alien_bullets[j];
      if (e->active && box_overlap(box, game_bullet_box(e))) {
        b->active = false;
        e->active = false;
        emit(g, EVENT_BULLETS_CLASH, e->x, e->y, 0);
      }
    }

    for (int r = 0; r < FORMATION_ROWS && b->active; r++) {
      for (int c = 0; c < FORMATION_COLUMNS && b->active; c++) {
        AlienState s = g->aliens[r][c].state;
        if ((s == ALIEN_ALIVE || s == ALIEN_DIVING) &&
            box_overlap(box, game_alien_box(g, r, c))) {
          shoot_alien(g, b, r, c);
        }
      }
    }

    if (b->active && g->ufo.active && g->ufo.dying <= 0.0f &&
        box_overlap(box, game_ufo_box(g))) {
      static const int POINTS[] = {50, 100, 150, 300};
      b->active = false;
      count_hit(g, b);
      g->ufo.dying = 0.001f;
      g->ufos_downed++;
      g->ufo.points = POINTS[rng_int(&g->rng, 4)] * game_multiplier(g);
      add_score(g, g->ufo.points);
      drop_powerup(g, g->ufo.x, (float)UFO_Y, random_power(g));
      emit(g, EVENT_UFO_KILLED, g->ufo.x, (float)UFO_Y, g->ufo.points);
    }

    if (b->active && g->boss.active && g->boss.dying <= 0.0f &&
        g->boss.y >= BOSS_TOP - 20.0f && box_overlap(box, game_boss_box(g))) {
      b->active = false;
      count_hit(g, b);
      hurt_boss(g);
    }
  }
}

static void update_alien_bullets(Game *g, float dt) {
  Box player = game_player_box(g);
  for (int i = 0; i < ALIEN_BULLETS_MAX; i++) {
    Bullet *b = &g->alien_bullets[i];
    if (!b->active) {
      continue;
    }
    b->age += dt;
    b->x += b->vx * dt;
    b->y += b->vy * dt;
    if (b->y > (float)FIELD_HEIGHT + 8.0f || b->x < -8.0f ||
        b->x > (float)FIELD_WIDTH + 8.0f) {
      b->active = false;
      continue;
    }

    Box box = game_bullet_box(b);
    if (hit_bunkers(g, box, true, b->kind == BULLET_HEAVY ? 3 : 2)) {
      b->active = false;
      continue;
    }

    if (game_player_flying(g) && box_overlap(box, player)) {
      b->active = false;
      hit_player(g);
      continue;
    }

    /* A bullet that comes close and passes by is a graze. Ships still
       blinking after a respawn cannot farm them. */
    Box near = {player.x - 7.0f, player.y - 6.0f, player.w + 14.0f,
                player.h + 10.0f};
    bool close = game_player_flying(g) && g->player.invulnerable <= 0.0f &&
                 box_overlap(box, near);
    if (close && b->graze == 0) {
      b->graze = 1;
    } else if (!close && b->graze == 1) {
      b->graze = 2;
      if (game_player_flying(g)) {
        int points = GRAZE_POINTS * game_multiplier(g);
        g->grazes++;
        add_score(g, points);
        emit(g, EVENT_GRAZE, b->x, (float)PLAYER_Y, points);
      }
    }
  }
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
    animate_aliens(g, dt);
    return;
  }
  g->time += dt;

  update_player(g, in, dt);
  update_powerups(g, dt);
  update_player_bullets(g, dt);
  animate_aliens(g, dt);
  if (g->phase == PHASE_GAME_OVER) {
    return;
  }

  bool flying = game_player_flying(g);

  switch (g->phase) {
  case PHASE_BOSS_WARNING:
    if (g->phase_time >= game_phase_length(PHASE_BOSS_WARNING)) {
      g->phase = PHASE_PLAYING;
      g->phase_time = 0.0f;
      g->boss = (Boss){
          .active = true,
          .x = (float)FIELD_WIDTH / 2,
          .y = -30.0f,
          .hp = g->info.boss_hp,
          .hp_max = g->info.boss_hp,
          .burst_timer = 1.0f,
          .fan_timer = 2.5f,
      };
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
      march(g, dt);
      alien_fire(g, dt);
      maybe_dive(g, dt);
    }
    update_divers(g, dt);
    if (g->phase != PHASE_PLAYING) {
      break;
    }
    update_boss(g, dt);
    update_ufo(g, dt);
    update_alien_bullets(g, dt);
    if (wave_finished(g) && g->player.dead_timer <= 0.0f) {
      g->result = grade_wave(g);
      add_score(g, g->result.total);
      g->phase = PHASE_WAVE_CLEAR;
      g->phase_time = 0.0f;
      clear_bullets(g);
      emit(g, EVENT_WAVE_CLEAR, (float)FIELD_WIDTH / 2, 0.0f, g->result.total);
    }
    break;

  case PHASE_WAVE_CLEAR:
    update_ufo(g, dt);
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
