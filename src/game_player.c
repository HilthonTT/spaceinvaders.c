#include "game_internal.h"

#include <math.h>
#include <string.h>

/* The player's ship, its power-ups, and every bullet in flight. */

static const float PLAYER_SPEED = 130.0f;
static const float PLAYER_MARGIN = 10.0f;
static const float PLAYER_BULLET_SPEED = 320.0f;
static const float FIRE_COOLDOWN = 0.32f;
static const float RAPID_COOLDOWN = 0.11f;
static const float RESPAWN_TIME = 1.8f;
static const float INVULNERABLE_TIME = 2.0f;

static const float POWERUP_SPEED = 38.0f;

static Bullet *free_bullet(Bullet *list, int count) {
  for (int i = 0; i < count; i++) {
    if (!list[i].active) {
      return &list[i];
    }
  }
  return NULL;
}

int bullets_active(const Bullet *list, int count) {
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
  int active = bullets_active(g->player_bullets, PLAYER_BULLETS_MAX);
  /* Rapid spread fire can outrun the bullet pool. Wait for room for the
     whole volley rather than firing part of it, or none with a sound. */
  if (p->cooldown > 0.0f || active >= max_on_screen ||
      active + shots > PLAYER_BULLETS_MAX) {
    return;
  }

  static const float SPREAD_VX[] = {-70.0f, 0.0f, 70.0f};
  bool warm_up = !game_has_target(g);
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
        .warm_up = warm_up,
    };
    if (!warm_up) {
      g->shots++;
      g->wave_shots++;
    }
  }
  p->cooldown = p->rapid > 0.0f ? RAPID_COOLDOWN : FIRE_COOLDOWN;
  game_emit(g, EVENT_PLAYER_SHOOT, p->x, (float)PLAYER_Y, shots);
}

void player_hit(Game *g) {
  Player *p = &g->player;
  if (p->invulnerable > 0.0f) {
    return;
  }
  if (p->shield > 0.0f) {
    p->shield = 0.0f;
    p->invulnerable = 0.6f;
    game_emit(g, EVENT_SHIELD_HIT, p->x, (float)PLAYER_Y + 8.0f, 0);
    return;
  }

  p->lives--;
  g->wave_ships_lost++;
  game_break_combo(g, p->x, (float)PLAYER_Y);
  p->dead_timer = RESPAWN_TIME;
  p->rapid = 0.0f;
  p->spread = 0.0f;
  memset(g->alien_bullets, 0, sizeof(g->alien_bullets));
  game_emit(g, EVENT_PLAYER_HIT, p->x, (float)PLAYER_Y + 8.0f, p->lives);
}

void player_invaded(Game *g) {
  g->invaded = true;
  g->player.lives = 0;
  g->player.dead_timer = RESPAWN_TIME;
  game_emit(g, EVENT_INVADED, g->player.x, (float)PLAYER_Y + 8.0f, 0);
}

void player_update(Game *g, GameInput in, float dt) {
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
      if (p->lives <= 0 || g->invaded) {
        g->phase = PHASE_GAME_OVER;
        g->phase_time = 0.0f;
        game_emit(g, EVENT_GAME_OVER, p->x, (float)PLAYER_Y, g->score);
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

void powerups_drop(Game *g, float x, float y, PowerKind kind) {
  /* Where the ship can reach it, even from a mothership shot as it flew in
     or out at the side. */
  x = fmaxf(PLAYER_MARGIN, fminf((float)FIELD_WIDTH - PLAYER_MARGIN, x));
  for (int i = 0; i < POWERUPS_MAX; i++) {
    if (!g->powerups[i].active) {
      g->powerups[i] = (Powerup){true, kind, x, y, 0.0f};
      return;
    }
  }
}

PowerKind powerups_random(Game *g) {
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
      game_add_score(g, 500);
    }
    break;
  case POWER_COUNT:
    break;
  }
}

void powerups_update(Game *g, float dt) {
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
      game_emit(g, EVENT_POWERUP_TAKEN, pu->x, pu->y, (int)pu->kind);
    }
  }
}

/* ---- Bullets ---- */

void bullets_spawn_alien(Game *g, BulletKind kind, float x, float y, float vx,
                         float vy) {
  Bullet *b = free_bullet(g->alien_bullets, ALIEN_BULLETS_MAX);
  if (b != NULL) {
    *b = (Bullet){
        .active = true, .kind = kind, .x = x, .y = y, .vx = vx, .vy = vy};
  }
}

void bullets_update_player(Game *g, float dt) {
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    Bullet *b = &g->player_bullets[i];
    if (!b->active) {
      continue;
    }
    b->age += dt;
    b->x += b->vx * dt;
    b->y += b->vy * dt;
    if (b->y < -8.0f || b->x < -8.0f || b->x > (float)FIELD_WIDTH + 8.0f) {
      game_count_miss(g, b);
      continue;
    }

    Box box = game_bullet_box(b);
    if (bunkers_hit(g, box, false, 2)) {
      game_count_miss(g, b);
      continue;
    }

    for (int j = 0; j < ALIEN_BULLETS_MAX && b->active; j++) {
      Bullet *e = &g->alien_bullets[j];
      if (e->active && box_overlap(box, game_bullet_box(e))) {
        b->active = false;
        e->active = false;
        game_emit(g, EVENT_BULLETS_CLASH, e->x, e->y, 0);
      }
    }

    for (int r = 0; r < FORMATION_ROWS && b->active; r++) {
      for (int c = 0; c < FORMATION_COLUMNS && b->active; c++) {
        AlienState s = g->aliens[r][c].state;
        if ((s == ALIEN_ALIVE || s == ALIEN_DIVING) &&
            box_overlap(box, game_alien_box(g, r, c))) {
          aliens_shoot(g, b, r, c);
        }
      }
    }

    if (b->active && ufo_hittable(g) && box_overlap(box, game_ufo_box(g))) {
      b->active = false;
      game_count_hit(g, b);
      ufo_shot(g);
    }

    if (b->active && boss_hittable(g) && box_overlap(box, game_boss_box(g))) {
      b->active = false;
      game_count_hit(g, b);
      boss_hurt(g);
    }
  }
}

void bullets_update_alien(Game *g, float dt) {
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
    if (bunkers_hit(g, box, true, b->kind == BULLET_HEAVY ? 3 : 2)) {
      b->active = false;
      continue;
    }

    if (game_player_flying(g) && box_overlap(box, player)) {
      b->active = false;
      player_hit(g);
      continue;
    }

    /* A bullet that comes close and passes by is a graze. Ships still
       blinking after a respawn or a hit on the shield cannot farm them. */
    Box near = {player.x - 7.0f, player.y - 6.0f, player.w + 14.0f,
                player.h + 10.0f};
    bool close = box_overlap(box, near);
    bool at_risk = game_player_flying(g) && g->player.invulnerable <= 0.0f;
    if (close && at_risk && b->graze == 0) {
      b->graze = 1;
    } else if (!close && b->graze == 1) {
      b->graze = 2;
      if (at_risk) {
        int points = GRAZE_POINTS * game_multiplier(g);
        g->grazes++;
        game_add_score(g, points);
        game_emit(g, EVENT_GRAZE, b->x, (float)PLAYER_Y, points);
      }
    }
  }
}
