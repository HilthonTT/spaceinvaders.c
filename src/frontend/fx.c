#include "fx.h"

#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const float POPUP_LENGTH = 1.0f;

/* PICO-8 colours, which both sprite sheets use. */
static const Color P8_WHITE_HOT = {255, 241, 232, 255};
static const Color P8_YELLOW = {255, 236, 39, 255};
static const Color P8_ORANGE = {255, 163, 0, 255};
static const Color P8_RED = {255, 0, 77, 255};
static const Color P8_GREEN = {0, 228, 54, 255};
static const Color P8_TEAL = {78, 170, 120, 255};
static const Color P8_BLUE = {41, 173, 255, 255};

void fx_clear(Fx *fx) {
  Rng rng = fx->rng.state != 0 ? fx->rng : rng_seed(12345);
  memset(fx, 0, sizeof(*fx));
  fx->rng = rng;
}

static void burst(Fx *fx, float x, float y, int count, float speed, float life,
                  Color a, Color b) {
  for (int i = 0; i < count && fx->particle_count < PARTICLES_MAX; i++) {
    float angle = rng_range(&fx->rng, 0.0f, 6.2831853f);
    float v = speed * rng_range(&fx->rng, 0.25f, 1.0f);
    float l = life * rng_range(&fx->rng, 0.5f, 1.0f);
    fx->particles[fx->particle_count++] = (Particle){
        .x = x,
        .y = y,
        .vx = cosf(angle) * v,
        .vy = sinf(angle) * v,
        .life = l,
        .max_life = l,
        .size = rng_int(&fx->rng, 3) == 0 ? 2.0f : 1.0f,
        .color = rng_int(&fx->rng, 2) == 0 ? a : b,
    };
  }
}

static void popup(Fx *fx, float x, float y, const char *text, Color color) {
  int oldest = 0;
  for (int i = 0; i < POPUPS_MAX; i++) {
    if (fx->popups[i].time >= POPUP_LENGTH || fx->popups[i].text[0] == '\0') {
      oldest = i;
      break;
    }
    if (fx->popups[i].time > fx->popups[oldest].time) {
      oldest = i;
    }
  }
  Popup *p = &fx->popups[oldest];
  *p = (Popup){.x = x, .y = y, .time = 0.0f, .color = color};
  snprintf(p->text, sizeof(p->text), "%s", text);
}

static void emote(Fx *fx, Tex texture, Follow follow, int row, int col,
                  float length) {
  for (int i = 0; i < EMOTES_MAX; i++) {
    if (!fx->emotes[i].active) {
      fx->emotes[i] = (Emote){
          .active = true,
          .texture = texture,
          .follow = follow,
          .row = row,
          .col = col,
          .length = length,
      };
      return;
    }
  }
}

/* A random living alien laughs at the player. */
static void taunt(Fx *fx, const Game *g, Tex texture) {
  int alive[FORMATION_ROWS * FORMATION_COLUMNS];
  int n = 0;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state == ALIEN_ALIVE) {
        alive[n++] = r * FORMATION_COLUMNS + c;
      }
    }
  }
  if (n == 0) {
    return;
  }
  int pick = alive[rng_int(&fx->rng, n)];
  emote(fx, texture, FOLLOW_ALIEN, pick / FORMATION_COLUMNS,
        pick % FORMATION_COLUMNS, 1.6f);
}

static Color alien_color(int kind) {
  return kind == ALIEN_DART   ? P8_GREEN
         : kind == ALIEN_CRAB ? P8_TEAL
                              : P8_YELLOW;
}

void fx_events(Fx *fx, const Game *g, bool shake) {
  char text[16];
  fx->shake_on = shake;
  for (int i = 0; i < g->event_count; i++) {
    const GameEvent *e = &g->events[i];
    switch (e->type) {
    case EVENT_ALIEN_KILLED:
      burst(fx, e->x, e->y, 14, 55.0f, 0.45f, alien_color(e->value),
            P8_WHITE_HOT);
      break;
    case EVENT_ALIEN_HURT:
      burst(fx, e->x, e->y, 6, 40.0f, 0.3f, P8_YELLOW, P8_WHITE_HOT);
      break;
    case EVENT_POINTS:
      snprintf(text, sizeof(text), "%d", e->value);
      popup(fx, e->x, e->y, text, UI_ACCENT);
      break;
    case EVENT_POINT_BLANK:
      snprintf(text, sizeof(text), "CLOSE %d", e->value);
      popup(fx, e->x, e->y, text, UI_RED);
      break;
    case EVENT_GRAZE:
      burst(fx, e->x, e->y + 4.0f, 4, 30.0f, 0.25f, P8_WHITE_HOT, P8_BLUE);
      snprintf(text, sizeof(text), "GRAZE %d", e->value);
      popup(fx, e->x, e->y - 4.0f, text, UI_CYAN);
      break;
    case EVENT_COMBO_UP:
      snprintf(text, sizeof(text), "COMBO x%d", e->value);
      popup(fx, e->x, e->y - 14.0f, text, UI_ACCENT);
      break;
    case EVENT_COMBO_LOST:
      popup(fx, e->x, e->y, "COMBO LOST", UI_RED);
      break;
    case EVENT_LAST_ALIEN:
      emote(fx, TEX_EMOTE_EXCLAMATIONS, FOLLOW_ALIEN,
            e->value / FORMATION_COLUMNS, e->value % FORMATION_COLUMNS, 1.6f);
      break;
    case EVENT_PLAYER_HIT:
      burst(fx, e->x, e->y, 40, 90.0f, 0.9f, P8_ORANGE, P8_YELLOW);
      burst(fx, e->x, e->y, 20, 40.0f, 1.2f, P8_RED, P8_WHITE_HOT);
      fx->flash = 0.5f;
      fx->shake = shake ? 6.0f : 0.0f;
      if (e->value > 0) {
        taunt(fx, g, TEX_EMOTE_LAUGH);
      }
      break;
    case EVENT_INVADED:
      burst(fx, e->x, e->y, 60, 110.0f, 1.2f, P8_RED, P8_ORANGE);
      fx->flash = 0.7f;
      fx->shake = shake ? 8.0f : 0.0f;
      taunt(fx, g, TEX_EMOTE_LAUGH);
      taunt(fx, g, TEX_EMOTE_STARS);
      break;
    case EVENT_SHIELD_HIT:
      burst(fx, e->x, e->y, 24, 70.0f, 0.5f, P8_BLUE, P8_WHITE_HOT);
      fx->shake = shake ? 2.0f : 0.0f;
      break;
    case EVENT_BUNKER_HIT:
      burst(fx, e->x, e->y, 4, 30.0f, 0.3f, P8_GREEN, P8_TEAL);
      break;
    case EVENT_BULLETS_CLASH:
      burst(fx, e->x, e->y, 8, 45.0f, 0.3f, P8_WHITE_HOT, P8_YELLOW);
      break;
    case EVENT_UFO_APPEAR:
      emote(fx, TEX_EMOTE_EXCLAMATION, FOLLOW_UFO, 0, 0, 1.4f);
      break;
    case EVENT_UFO_KILLED:
      burst(fx, e->x, e->y, 36, 80.0f, 0.8f, P8_RED, P8_ORANGE);
      snprintf(text, sizeof(text), "%d", e->value);
      popup(fx, e->x, e->y, text, UI_ACCENT);
      fx->shake = shake ? 3.0f : 0.0f;
      break;
    case EVENT_POWERUP_TAKEN:
      burst(fx, e->x, e->y, 16, 50.0f, 0.5f, P8_WHITE_HOT, P8_BLUE);
      popup(fx, e->x, e->y - 6.0f, game_power_name((PowerKind)e->value),
            UI_CYAN);
      if (e->value == POWER_LIFE) {
        emote(fx, TEX_EMOTE_HEART, FOLLOW_PLAYER, 0, 0, 1.2f);
      }
      break;
    case EVENT_EXTRA_LIFE:
      popup(fx, e->x, e->y - 6.0f, "1UP", UI_GREEN);
      break;
    case EVENT_BOSS_HIT:
      burst(fx, e->x + rng_range(&fx->rng, -14.0f, 14.0f),
            e->y + rng_range(&fx->rng, 0.0f, 14.0f), 5, 50.0f, 0.3f, P8_GREEN,
            P8_WHITE_HOT);
      fx->shake = shake ? fmaxf(fx->shake, 1.0f) : 0.0f;
      if (!fx->boss_angry && g->boss.hp * 3 < g->boss.hp_max) {
        fx->boss_angry = true;
        emote(fx, TEX_EMOTE_ANGER, FOLLOW_BOSS, 0, 0, 2.0f);
      }
      break;
    case EVENT_BOSS_KILLED:
      snprintf(text, sizeof(text), "%d", e->value);
      popup(fx, e->x, e->y, text, UI_ACCENT);
      emote(fx, TEX_EMOTE_FACE_SAD, FOLLOW_BOSS, 0, 0, 1.5f);
      break;
    case EVENT_BOSS_WARNING:
      fx->boss_angry = false;
      break;
    case EVENT_WAVE_CLEAR:
      snprintf(text, sizeof(text), "+%d", e->value);
      popup(fx, g->player.x, (float)PLAYER_Y - 6.0f, text, UI_ACCENT);
      break;
    case EVENT_PLAYER_SHOOT:
    case EVENT_ALIEN_SHOOT:
    case EVENT_ALIEN_DIVE:
    case EVENT_UFO_GONE:
    case EVENT_MARCH_STEP:
    case EVENT_WAVE_START:
    case EVENT_GAME_OVER:
      break;
    }
  }
}

void fx_update(Fx *fx, const Game *g, float dt) {
  int kept = 0;
  for (int i = 0; i < fx->particle_count; i++) {
    Particle p = fx->particles[i];
    p.life -= dt;
    if (p.life <= 0.0f) {
      continue;
    }
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.vx *= 1.0f - 2.5f * dt;
    p.vy *= 1.0f - 2.5f * dt;
    fx->particles[kept++] = p;
  }
  fx->particle_count = kept;

  for (int i = 0; i < POPUPS_MAX; i++) {
    fx->popups[i].time += dt;
  }
  for (int i = 0; i < EMOTES_MAX; i++) {
    Emote *e = &fx->emotes[i];
    e->time += dt;
    bool gone = (e->follow == FOLLOW_UFO && !g->ufo.active) ||
                (e->follow == FOLLOW_BOSS && !g->boss.active) ||
                (e->follow == FOLLOW_ALIEN &&
                 g->aliens[e->row][e->col].state != ALIEN_ALIVE &&
                 g->aliens[e->row][e->col].state != ALIEN_DIVING);
    if (e->time >= e->length || gone) {
      e->active = false;
    }
  }

  fx->shake = fmaxf(0.0f, fx->shake - dt * 14.0f);
  fx->flash = fmaxf(0.0f, fx->flash - dt * 2.5f);

  /* The boss goes up in a chain of explosions. */
  if (g->boss.active && g->boss.dying > 0.0f) {
    fx->boom_timer -= dt;
    if (fx->boom_timer <= 0.0f) {
      fx->boom_timer = 0.09f;
      Box box = game_boss_box(g);
      float x = rng_range(&fx->rng, box.x, box.x + box.w);
      float y = rng_range(&fx->rng, box.y, box.y + box.h);
      burst(fx, x, y, 18, 70.0f, 0.6f, P8_ORANGE, P8_YELLOW);
      burst(fx, x, y, 6, 30.0f, 0.8f, P8_GREEN, P8_WHITE_HOT);
      if (fx->shake_on) {
        fx->shake = fmaxf(fx->shake, 3.0f);
      }
    }
    if (g->boss.dying > 1.9f && fx->flash < 0.2f) {
      burst(fx, g->boss.x, g->boss.y, 120, 150.0f, 1.4f, P8_WHITE_HOT,
            P8_GREEN);
      fx->flash = 1.0f;
      fx->shake = fx->shake_on ? 8.0f : 0.0f;
    }
  }
}

static Vector2 emote_anchor(const Emote *e, const Game *g) {
  switch (e->follow) {
  case FOLLOW_ALIEN:
    return (Vector2){game_alien_x(g, e->row, e->col),
                     game_alien_y(g, e->row, e->col) - 8.0f};
  case FOLLOW_UFO:
    return (Vector2){g->ufo.x, (float)UFO_Y - 6.0f};
  case FOLLOW_BOSS:
    return (Vector2){g->boss.x + 20.0f, g->boss.y - 24.0f};
  case FOLLOW_PLAYER:
    return (Vector2){g->player.x, (float)PLAYER_Y - 2.0f};
  case FOLLOW_NONE:
    break;
  }
  return (Vector2){e->x, e->y};
}

void fx_draw(const Fx *fx, const Assets *assets, const Game *g) {
  for (int i = 0; i < fx->particle_count; i++) {
    const Particle *p = &fx->particles[i];
    Color c = p->color;
    c.a = (unsigned char)(255.0f * fminf(1.0f, 2.0f * p->life / p->max_life));
    DrawRectangle((int)floorf(p->x), (int)floorf(p->y), (int)p->size,
                  (int)p->size, c);
  }

  for (int i = 0; i < EMOTES_MAX; i++) {
    const Emote *e = &fx->emotes[i];
    if (!e->active) {
      continue;
    }
    Vector2 at = emote_anchor(e, g);
    /* Pops in, bobs, and shrinks away. */
    float pop = fminf(1.0f, e->time / 0.12f);
    float out = fminf(1.0f, (e->length - e->time) / 0.15f);
    float s = fmaxf(0.0f, fminf(pop, out));
    float bob = sinf(e->time * 8.0f) * 1.0f;
    float size = 16.0f * s;
    Rectangle dst = {floorf(at.x - size / 2), floorf(at.y - size + bob), size,
                     size};
    Texture2D t = assets->textures[e->texture];
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height}, dst,
                   (Vector2){0, 0}, 0.0f, WHITE);
  }
}

void fx_draw_ui(const Fx *fx) {
  for (int i = 0; i < POPUPS_MAX; i++) {
    const Popup *p = &fx->popups[i];
    if (p->time >= POPUP_LENGTH || p->text[0] == '\0') {
      continue;
    }
    float t = p->time / POPUP_LENGTH;
    Color c = p->color;
    c.a = (unsigned char)(255.0f * fminf(1.0f, (1.0f - t) * 3.0f));
    float y = (p->y - 10.0f * t) * UI_SCALE_F;
    ui_text_centered(p->text, p->x * UI_SCALE_F, y - 12.0f, 22.0f, c);
  }

  if (fx->flash > 0.0f && !ui_settings()->reduce_flashing) {
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT,
                  (Color){255, 255, 255, (unsigned char)(fx->flash * 110.0f)});
  }
}

Vector2 fx_shake_offset(const Fx *fx, float time) {
  if (fx->shake <= 0.0f) {
    return (Vector2){0, 0};
  }
  return (Vector2){
      roundf(sinf(time * 91.0f) * fx->shake),
      roundf(cosf(time * 73.0f) * fx->shake * 0.6f),
  };
}
