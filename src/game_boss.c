#include "game_internal.h"

#include <math.h>
#include <string.h>

/* The mothership that drifts over the formation, and the bosses. */

static const float UFO_SPEED = 55.0f;
static const float UFO_DEATH_LENGTH = 0.7f;

static const float BOSS_TOP = 64.0f;
static const float BOSS_ENTER_SPEED = 30.0f;
static const float BOSS_DEATH_LENGTH = 2.0f;

void ufo_update(Game *g, float dt) {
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
      game_emit(g, EVENT_UFO_APPEAR, u->x, (float)UFO_Y, 0);
    }
    return;
  }

  u->x += u->dir * UFO_SPEED * dt;
  if (u->x < -40.0f || u->x > (float)FIELD_WIDTH + 40.0f) {
    u->active = false;
    game_emit(g, EVENT_UFO_GONE, u->x, (float)UFO_Y, 0);
  }
}

bool ufo_hittable(const Game *g) {
  return g->ufo.active && g->ufo.dying <= 0.0f;
}

void ufo_shot(Game *g) {
  static const int POINTS[] = {50, 100, 150, 300};
  Ufo *u = &g->ufo;
  u->dying = 0.001f;
  g->ufos_downed++;
  u->points = POINTS[rng_int(&g->rng, 4)] * game_multiplier(g);
  game_add_score(g, u->points);
  powerups_drop(g, u->x, (float)UFO_Y, powerups_random(g));
  game_emit(g, EVENT_UFO_KILLED, u->x, (float)UFO_Y, u->points);
}

/* ---- Bosses ---- */

/* Where each boss settles once it has flown in. */
static float boss_top(BossKind kind) {
  return kind == BOSS_DREADNOUGHT ? 50.0f : BOSS_TOP;
}

void boss_start(Game *g) {
  BossKind kind = g->info.boss_kind;
  g->boss = (Boss){
      .active = true,
      .kind = kind,
      .x = (float)FIELD_WIDTH / 2,
      .y = -30.0f,
      .hp = g->info.boss_hp,
      .hp_max = g->info.boss_hp,
      .burst_timer = 1.0f,
      .fan_timer = kind == BOSS_DREADNOUGHT ? 3.0f : 2.5f,
      .pair_timer = 2.0f,
      .phase = 1.0f,
  };
  if (kind == BOSS_QUEEN) {
    g->boss.phase = 0.0f;
  }
}

bool boss_hittable(const Game *g) {
  const Boss *b = &g->boss;
  return b->active && b->dying <= 0.0f && b->y >= boss_top(b->kind) - 20.0f;
}

/* 1 at full health, rising as the boss is hurt. */
static float boss_rage(const Boss *b) {
  return 1.0f + 0.8f * (1.0f - (float)b->hp / (float)b->hp_max);
}

/* ---- The Hive Queen ---- */

static const float QUEEN_WEAVE_SPEED = 0.6f;
static const float QUEEN_WEAVE_WIDTH = 120.0f;

static void update_queen(Game *g, float dt) {
  Boss *b = &g->boss;

  /* Weaves side to side, faster when hurt. */
  float rage = boss_rage(b);
  b->phase += dt * QUEEN_WEAVE_SPEED * rage;
  b->x = (float)FIELD_WIDTH / 2 + sinf(b->phase) * QUEEN_WEAVE_WIDTH;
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
      bullets_spawn_alien(g, BULLET_BOSS, b->x, b->y + 14.0f, cosf(a) * 110.0f,
                          sinf(a) * 110.0f);
    }
    game_emit(g, EVENT_ALIEN_SHOOT, b->x, b->y + 14.0f, -1);
  }

  b->fan_timer -= dt;
  if (b->fan_timer <= 0.0f) {
    b->fan_timer = 3.4f / rage;
    for (int i = 0; i < 7; i++) {
      float a = 3.14159265f * (0.22f + 0.56f * (float)i / 6.0f);
      bullets_spawn_alien(g, BULLET_BOSS, b->x, b->y + 14.0f, cosf(a) * 80.0f,
                          sinf(a) * 80.0f);
    }
    game_emit(g, EVENT_ALIEN_SHOOT, b->x, b->y + 14.0f, -1);
  }
}

/* ---- The Dreadnought ---- */

static const float DREAD_SPEED = 34.0f;
/* How far its centre goes from each side. */
static const float DREAD_MARGIN = 56.0f;
static const float DREAD_BOMB_SPEED = 95.0f;
static const float DREAD_CURTAIN_SPEED = 50.0f;

enum {
  /* Shots across a curtain, and how many slots wide its gap is. */
  CURTAIN_SLOTS = 16,
  CURTAIN_GAP = 3,
};

/* Where a sweep from x, moving dir (1 or -1) at speed, has got to after
   seconds, turning at each side, and which way it is then moving. */
static float sweep_ahead(float x, float dir, float speed, float seconds,
                         float *dir_after) {
  float left = DREAD_MARGIN;
  float span = (float)FIELD_WIDTH - 2.0f * DREAD_MARGIN;
  /* Unfolds the turns into a line twice the span long: there and back. */
  float d =
      (dir > 0.0f ? x - left : 2.0f * span - (x - left)) + speed * seconds;
  d = fmodf(d, 2.0f * span);
  if (d < 0.0f) {
    d += 2.0f * span;
  }
  if (dir_after != NULL) {
    *dir_after = d < span ? 1.0f : -1.0f;
  }
  return d <= span ? left + d : left + 2.0f * span - d;
}

/* A row of slow shots right across the screen, with one gap to slip
   through, or to widen by shooting them. */
static void drop_curtain(Game *g) {
  Boss *b = &g->boss;
  int gap = rng_int(&g->rng, CURTAIN_SLOTS - CURTAIN_GAP + 1);
  float slot = (float)FIELD_WIDTH / (float)CURTAIN_SLOTS;
  float y = b->y + 12.0f;
  for (int i = 0; i < CURTAIN_SLOTS; i++) {
    if (i >= gap && i < gap + CURTAIN_GAP) {
      continue;
    }
    bullets_spawn_alien(g, BULLET_BOSS, slot * ((float)i + 0.5f), y, 0.0f,
                        DREAD_CURTAIN_SPEED);
  }
  game_emit(g, EVENT_ALIEN_SHOOT, b->x, y, -1);
}

static void update_dreadnought(Game *g, float dt) {
  Boss *b = &g->boss;

  /* Sweeps from side to side, faster when hurt. */
  float rage = boss_rage(b);
  b->x = sweep_ahead(b->x, b->phase, DREAD_SPEED * rage, dt, &b->phase);
  b->y = 50.0f + sinf(b->t * 0.9f) * 3.0f;

  if (!game_player_flying(g)) {
    return;
  }

  /* Bombs from one of three bays as it goes. */
  b->burst_timer -= dt;
  if (b->burst_timer <= 0.0f) {
    b->burst_timer = 0.7f / rage;
    float bay = (float)(rng_int(&g->rng, 3) - 1) * 28.0f;
    bullets_spawn_alien(g, BULLET_HEAVY, b->x + bay, b->y + 10.0f, 0.0f,
                        DREAD_BOMB_SPEED);
    game_emit(g, EVENT_ALIEN_SHOOT, b->x + bay, b->y + 10.0f, -1);
  }

  b->fan_timer -= dt;
  if (b->fan_timer <= 0.0f) {
    b->fan_timer = 5.0f / rage;
    drop_curtain(g);
  }

  /* Once it is half beaten, its guns at each end aim at the ship. */
  if (b->hp * 2 <= b->hp_max) {
    b->pair_timer -= dt;
    if (b->pair_timer <= 0.0f) {
      b->pair_timer = 2.4f / rage;
      for (int side = -1; side <= 1; side += 2) {
        float gx = b->x + (float)side * 40.0f;
        float gy = b->y + 6.0f;
        float angle = atan2f((float)PLAYER_Y - gy, g->player.x - gx);
        bullets_spawn_alien(g, BULLET_BOSS, gx, gy, cosf(angle) * 105.0f,
                            sinf(angle) * 105.0f);
      }
      game_emit(g, EVENT_ALIEN_SHOOT, b->x, b->y + 6.0f, -1);
    }
  }
}

/* ---- Both ---- */

float game_boss_x_ahead(const Game *g, float seconds) {
  const Boss *b = &g->boss;
  if (!b->arrived) {
    return b->x;
  }
  float rage = boss_rage(b);
  if (b->kind == BOSS_DREADNOUGHT) {
    return sweep_ahead(b->x, b->phase, DREAD_SPEED * rage, seconds, NULL);
  }
  float phase = b->phase + seconds * QUEEN_WEAVE_SPEED * rage;
  return (float)FIELD_WIDTH / 2 + sinf(phase) * QUEEN_WEAVE_WIDTH;
}

void boss_update(Game *g, float dt) {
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
  if (!b->arrived) {
    /* Flies in from above. It bobs once it is there, so this only checks
       its height before then. */
    float top = boss_top(b->kind);
    b->y = fminf(top, b->y + BOSS_ENTER_SPEED * dt);
    b->arrived = b->y >= top;
    return;
  }

  if (b->kind == BOSS_DREADNOUGHT) {
    update_dreadnought(g, dt);
  } else {
    update_queen(g, dt);
  }
}

void boss_hurt(Game *g) {
  Boss *b = &g->boss;
  b->hp--;
  b->flash = 0.08f;
  game_add_score(g, BOSS_HIT_POINTS * game_multiplier(g));
  if (b->hp > 0) {
    game_emit(g, EVENT_BOSS_HIT, b->x, b->y, b->hp);
    return;
  }
  b->dying = 0.001f;
  g->bosses_beaten++;
  game_add_score(g, 1000 * g->bosses_beaten);
  memset(g->alien_bullets, 0, sizeof(g->alien_bullets));
  powerups_drop(g, b->x, b->y, POWER_LIFE);
  game_emit(g, EVENT_BOSS_KILLED, b->x, b->y, 1000 * g->bosses_beaten);
}
