#include "game_internal.h"

#include <math.h>

/* The alien formation: warping in, marching, firing, diving and dying. */

static const float MARCH_STEP_X = 3.0f;
static const float MARCH_DROP_Y = 8.0f;
static const float FIELD_MARGIN = 6.0f;
static const float FASTEST_STEP = 1.0f / 60.0f;

static const float SPAWN_STAGGER = 0.025f;
static const float SPAWN_LENGTH = 0.4f;
static const float DEATH_LENGTH = 0.4f;

/* The chance that a shot alien drops a power-up. */
static const float DROP_CHANCE = 0.05f;

/* Diving aliens. */
static const float DIVE_LOOP_TIME = 0.6f;
static const float DIVE_LOOP_RADIUS = 10.0f;
/* How close to the sides a diving alien's centre goes. */
static const float DIVE_MARGIN = 8.0f;
static const float DIVE_SPEED = 105.0f;
static const float DIVE_ACCEL = 220.0f;
static const float DIVE_STEER = 70.0f;
static const float DIVE_RETURN_SPEED = 95.0f;
/* Where a diving alien fires its first shot, and how much lower each
   later one. */
static const float DIVE_FIRE_Y = 110.0f;
static const float DIVE_FIRE_GAP = 40.0f;

static AlienKind kind_from_char(char c) {
  return c == 'A' ? ALIEN_DART : c == 'B' ? ALIEN_CRAB : ALIEN_BRUTE;
}

void aliens_spawn_wave(Game *g) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    const char *row = waves_layout_row(g->info.layout, r);
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (row[c] == '.') {
        continue;
      }
      /* Warp in from the bottom row up, sweeping across. */
      int order = (FORMATION_ROWS - 1 - r) * FORMATION_COLUMNS + c;
      AlienKind kind = kind_from_char(row[c]);
      /* The brutes on the front row wear armour, and later the darts on
         the top row too. */
      int hp = kind == ALIEN_BRUTE && r == FORMATION_ROWS - 1 ? g->info.brute_hp
               : kind == ALIEN_DART && r == 0                 ? g->info.dart_hp
                                                              : 1;
      g->aliens[r][c] = (Alien){
          .kind = kind,
          .state = ALIEN_SPAWNING,
          .timer = -SPAWN_STAGGER * (float)order,
          .hp = hp,
          .hp_max = hp,
      };
      g->formation.total++;
    }
  }
  g->formation.alive = g->formation.total;
}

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
  game_emit(g, EVENT_ALIEN_KILLED, x, y, (int)a->kind);

  if (shot) {
    int base = game_alien_points(a->kind);
    int points = diving ? base * 2 : base;
    bool close = y >= (float)POINT_BLANK_Y;
    if (close) {
      points *= 2;
    }
    points *= game_multiplier(g);
    game_add_score(g, points);
    if (close) {
      game_emit(g, EVENT_POINT_BLANK, x, y, points);
    } else if (points > base) {
      game_emit(g, EVENT_POINTS, x, y, points);
    }
    if (rng_float(&g->rng) < DROP_CHANCE) {
      powerups_drop(g, x, y, powerups_random(g));
    }
  }

  int last = last_alien(g);
  if (last >= 0) {
    int lr = last / FORMATION_COLUMNS;
    int lc = last % FORMATION_COLUMNS;
    game_emit(g, EVENT_LAST_ALIEN, game_alien_x(g, lr, lc),
              game_alien_y(g, lr, lc), last);
  }
}

/* A player's shot reached the alien at r, c. */
void aliens_shoot(Game *g, Bullet *b, int r, int c) {
  Alien *a = &g->aliens[r][c];
  b->active = false;
  game_count_hit(g, b);
  a->hp--;
  if (a->hp > 0) {
    a->flash = 0.15f;
    game_emit(g, EVENT_ALIEN_HURT, game_alien_x(g, r, c), game_alien_y(g, r, c),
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

void aliens_animate(Game *g, float dt) {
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

/* Leftmost and rightmost edges of the formation, keeping room for the
   aliens out diving: without it the formation could march on until their
   places were off the screen. Returns false if none are in formation. */
static bool formation_extent(const Game *g, float *left, float *right) {
  bool any = false;
  bool in_formation = false;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      AlienState s = g->aliens[r][c].state;
      if (s != ALIEN_ALIVE && s != ALIEN_DIVING) {
        continue;
      }
      float w = game_alien_box(g, r, c).w;
      float x = game_cell_x(g, c) - w / 2;
      *left = any ? fminf(*left, x) : x;
      *right = any ? fmaxf(*right, x + w) : x + w;
      any = true;
      in_formation = in_formation || s == ALIEN_ALIVE;
    }
  }
  return in_formation;
}

void aliens_march(Game *g, float dt) {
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
  /* Only the edge it is marching towards turns it. */
  bool at_edge = f->dir > 0 ? right + dx > (float)FIELD_WIDTH - FIELD_MARGIN
                            : left + dx < FIELD_MARGIN;
  if (at_edge) {
    f->y += MARCH_DROP_Y;
    f->dir = -f->dir;
  } else {
    f->x += dx;
  }
  f->steps++;
  game_emit(g, EVENT_MARCH_STEP, 0.0f, 0.0f, f->steps % 4);
  bunkers_erode(g);

  if (game_formation_landed(g)) {
    player_invaded(g);
  }
}

void aliens_fire(Game *g, float dt) {
  Formation *f = &g->formation;
  f->fire_timer -= dt;
  if (f->fire_timer > 0.0f) {
    return;
  }
  f->fire_timer = g->info.fire_interval * rng_range(&g->rng, 0.5f, 1.5f);
  if (bullets_active(g->alien_bullets, ALIEN_BULLETS_MAX) >=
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
      bullets_spawn_alien(g, BULLET_ZIGZAG, x, y, 0.0f, 75.0f);
      break;
    case ALIEN_CRAB:
      if (rng_float(&g->rng) < g->info.crab_spread) {
        for (int i = -1; i <= 1; i++) {
          bullets_spawn_alien(g, BULLET_PLASMA, x, y, (float)i * 32.0f, 100.0f);
        }
      } else {
        bullets_spawn_alien(g, BULLET_PLASMA, x, y, 0.0f, 105.0f);
      }
      break;
    case ALIEN_BRUTE:
    case ALIEN_KIND_COUNT:
      bullets_spawn_alien(g, BULLET_HEAVY, x, y, 0.0f, 90.0f);
      break;
    }
    game_emit(g, EVENT_ALIEN_SHOOT, x, y, (int)a->kind);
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
  a->shots = 0;
  game_emit(g, EVENT_ALIEN_DIVE, x, y, r * FORMATION_COLUMNS + c);
}

/* Now and then a dart or a crab breaks formation, and in later waves a
   brute; the last alien left dives whatever it is, and twice as often. */
void aliens_maybe_dive(Game *g, float dt) {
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
      if (a->state == ALIEN_ALIVE &&
          (last || a->kind != ALIEN_BRUTE || g->info.brutes_dive)) {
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
  a->shots++;
  if (!game_player_flying(g) ||
      bullets_active(g->alien_bullets, ALIEN_BULLETS_MAX) >=
          g->info.bullets_max + 1) {
    return;
  }
  float y = a->y + 8.0f;
  switch (a->kind) {
  case ALIEN_DART:
    bullets_spawn_alien(g, BULLET_ZIGZAG, a->x, y, 0.0f, 150.0f);
    break;
  case ALIEN_CRAB:
    for (int i = -1; i <= 1; i += 2) {
      bullets_spawn_alien(g, BULLET_PLASMA, a->x, y, (float)i * 30.0f, 140.0f);
    }
    break;
  case ALIEN_BRUTE:
  case ALIEN_KIND_COUNT:
    bullets_spawn_alien(g, BULLET_HEAVY, a->x, y, 0.0f, 150.0f);
    break;
  }
  game_emit(g, EVENT_ALIEN_SHOOT, a->x, y, (int)a->kind);
}

static void update_diver(Game *g, int r, int c, float dt) {
  Alien *a = &g->aliens[r][c];
  a->dive_time += dt;
  switch (a->stage) {
  case DIVE_LOOP: {
    /* Half a circle up and away from the middle of the screen, or towards
       it where that would leave the screen. */
    float side = a->start_x < (float)FIELD_WIDTH / 2 ? -1.0f : 1.0f;
    float end = a->start_x + side * 2.0f * DIVE_LOOP_RADIUS;
    if (end < DIVE_MARGIN || end > (float)FIELD_WIDTH - DIVE_MARGIN) {
      side = -side;
    }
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
    a->x = fmaxf(DIVE_MARGIN, fminf((float)FIELD_WIDTH - DIVE_MARGIN, a->x));
    if (a->shots < g->info.dive_shots &&
        a->y >= DIVE_FIRE_Y + DIVE_FIRE_GAP * (float)a->shots) {
      dive_fire(g, a);
    }

    Player *p = &g->player;
    if (game_player_flying(g) && p->invulnerable <= 0.0f &&
        box_overlap(game_alien_box(g, r, c), game_player_box(g))) {
      /* A crash: the ship takes the hit, or its shield does. */
      kill_alien(g, r, c, false);
      player_hit(g);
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
    /* Straight down over its place, marching along with it: a thinned out
       formation is faster than a diver, which could never catch it up. */
    a->x = game_cell_x(g, c);
    a->y += DIVE_RETURN_SPEED * dt;
    if (a->y >= game_cell_y(g, r)) {
      a->state = ALIEN_ALIVE;
    }
    break;
  }
  }
}

void aliens_update_divers(Game *g, float dt) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state == ALIEN_DIVING) {
        update_diver(g, r, c, dt);
      }
    }
  }
}
