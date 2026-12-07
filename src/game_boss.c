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

/* ---- Boss ---- */

void boss_start(Game *g) {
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

bool boss_hittable(const Game *g) {
  const Boss *b = &g->boss;
  return b->active && b->dying <= 0.0f && b->y >= BOSS_TOP - 20.0f;
}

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
