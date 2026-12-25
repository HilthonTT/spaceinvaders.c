#include "render.h"

#include "ui.h"

#include <math.h>
#include <stdio.h>

/* PICO-8 colours. */
static const Color P8_GREEN = {0, 228, 54, 255};
static const Color P8_DARK_GREEN = {0, 135, 81, 255};
static const Color P8_BLUE = {41, 173, 255, 255};

/* ---- Sprite sheet layout ---- */

/* aliens.png: each alien kind has four rows of eight 32x16 frames: warp
   in, idle, hurt and death. */
static const float ALIEN_TOP[ALIEN_KIND_COUNT] = {48.0f, 112.0f, 176.0f};

enum { ROW_SPAWN, ROW_IDLE, ROW_HURT, ROW_DEATH };

static Rectangle alien_rect(AlienKind kind, int row, int frame) {
  return (Rectangle){(float)frame * 32.0f, ALIEN_TOP[kind] + (float)row * 16.0f,
                     32.0f, 16.0f};
}

Rectangle render_alien_frame(AlienKind kind, int frame) {
  return alien_rect(kind, ROW_IDLE, frame % 8);
}

/* The death animation: the hurt row fading out, then the death row
   breaking apart. */
static Rectangle alien_death_rect(AlienKind kind, float t) {
  static const struct {
    int row;
    int frame;
  } SEQUENCE[] = {
      {ROW_HURT, 2},  {ROW_HURT, 3},  {ROW_HURT, 4},
      {ROW_HURT, 5},  {ROW_HURT, 6},  {ROW_DEATH, 1},
      {ROW_DEATH, 2}, {ROW_DEATH, 3}, {ROW_DEATH, 4},
  };
  int n = (int)(sizeof(SEQUENCE) / sizeof(SEQUENCE[0]));
  int i = (int)(t / 0.4f * (float)n);
  i = i < 0 ? 0 : i >= n ? n - 1 : i;
  return alien_rect(kind, SEQUENCE[i].row, SEQUENCE[i].frame);
}

Rectangle render_ufo_frame(int frame) {
  return (Rectangle){(float)(frame % 4) * 64.0f, 0.0f, 64.0f, 16.0f};
}

static Rectangle ufo_death_rect(float t) {
  int i = (int)(t / 0.7f * 7.0f);
  i = i < 0 ? 0 : i > 6 ? 6 : i;
  return (Rectangle){(float)(i % 4) * 64.0f, i < 4 ? 16.0f : 32.0f, 64.0f,
                     16.0f};
}

static Rectangle bullet_rect(const Bullet *b) {
  int frame = (int)(b->age * 12.0f) % 4;
  switch (b->kind) {
  case BULLET_PLAYER:
    return (Rectangle){(float)frame * 16.0f, 240.0f, 16.0f, 16.0f};
  case BULLET_PLASMA:
    return (Rectangle){128.0f + (float)frame * 8.0f, 240.0f, 8.0f, 8.0f};
  case BULLET_HEAVY:
    return (Rectangle){160.0f + (float)frame * 8.0f, 240.0f, 8.0f, 8.0f};
  case BULLET_ZIGZAG:
    return (Rectangle){192.0f + (float)frame * 8.0f, 240.0f, 8.0f, 8.0f};
  case BULLET_BOSS:
    break;
  }
  /* On the PICO-8 sheet. */
  return (Rectangle){16.0f, 24.0f, 8.0f, 8.0f};
}

/* invaders.png, the PICO-8 sheet: 8x8 sprites. */
Rectangle render_ship_frame(int frame) {
  return (Rectangle){(float)frame * 8.0f, 0.0f, 8.0f, 8.0f};
}

Rectangle render_power_frame(PowerKind kind) {
  switch (kind) {
  case POWER_RAPID:
    return (Rectangle){24.0f, 56.0f, 8.0f, 8.0f};
  case POWER_SPREAD:
    return (Rectangle){24.0f, 40.0f, 8.0f, 8.0f};
  case POWER_SHIELD:
    return (Rectangle){24.0f, 48.0f, 8.0f, 8.0f};
  case POWER_LIFE:
  case POWER_COUNT:
    break;
  }
  return (Rectangle){32.0f, 56.0f, 8.0f, 8.0f};
}

Rectangle render_boss_frame(void) {
  return (Rectangle){40.0f, 40.0f, 32.0f, 24.0f};
}

static const Rectangle WARNING_RECT = {0.0f, 96.0f, 64.0f, 8.0f};

static void sprite(const Assets *assets, Tex sheet, Rectangle src, float x,
                   float y, float scale, Color tint) {
  DrawTexturePro(
      assets->textures[sheet], src,
      (Rectangle){floorf(x), floorf(y), src.width * scale, src.height * scale},
      (Vector2){0, 0}, 0.0f, tint);
}

/* ---- Background ---- */

static float hash(int n) {
  unsigned x = (unsigned)n * 2654435761u;
  x ^= x >> 15;
  x *= 2246822519u;
  x ^= x >> 13;
  return (float)(x & 0xffffu) / 65536.0f;
}

void render_background(float time) {
  DrawRectangleGradientV(0, 0, VIEW_WIDTH, VIEW_HEIGHT, (Color){8, 8, 26, 255},
                         (Color){24, 12, 44, 255});

  /* A faint nebula. */
  DrawCircleGradient(80, 70, 120.0f, (Color){60, 30, 110, 40},
                     (Color){60, 30, 110, 0});
  DrawCircleGradient(320, 150, 140.0f, (Color){20, 60, 120, 36},
                     (Color){20, 60, 120, 0});

  /* Three layers of stars drifting down at different speeds. */
  static const struct {
    int count;
    float speed;
    unsigned char brightness;
  } LAYERS[] = {{70, 3.0f, 70}, {40, 7.0f, 130}, {18, 14.0f, 220}};

  for (int l = 0; l < 3; l++) {
    for (int i = 0; i < LAYERS[l].count; i++) {
      int n = l * 1000 + i;
      float x = floorf(hash(n) * VIEW_WIDTH_F);
      float y = fmodf(hash(n + 500) * VIEW_HEIGHT_F + time * LAYERS[l].speed,
                      (float)VIEW_HEIGHT);
      float twinkle = 0.65f + 0.35f * sinf(time * (1.0f + hash(n + 7) * 3.0f) +
                                           hash(n + 9) * 6.28f);
      unsigned char b = (unsigned char)((float)LAYERS[l].brightness * twinkle);
      Color c = {b, b, (unsigned char)fminf(255.0f, (float)b * 1.15f), 255};
      DrawPixel((int)x, (int)floorf(y), c);
      if (l == 2 && hash(n + 3) > 0.7f) {
        /* A few bright ones get a small cross. */
        Color glow = {c.r, c.g, c.b, 90};
        DrawPixel((int)x - 1, (int)floorf(y), glow);
        DrawPixel((int)x + 1, (int)floorf(y), glow);
        DrawPixel((int)x, (int)floorf(y) - 1, glow);
        DrawPixel((int)x, (int)floorf(y) + 1, glow);
      }
    }
  }
}

/* ---- World ---- */

static void draw_bunkers(const Game *g) {
  for (int i = 0; i < BUNKER_COUNT; i++) {
    const Bunker *b = &g->bunkers[i];
    for (int y = 0; y < BUNKER_HEIGHT; y++) {
      Color c = y < 3                   ? (Color){120, 255, 140, 255}
                : y < BUNKER_HEIGHT / 2 ? GREEN
                                        : (Color){0, 190, 70, 255};
      int x = 0;
      while (x < BUNKER_WIDTH) {
        if (!b->cells[y][x]) {
          x++;
          continue;
        }
        int start = x;
        while (x < BUNKER_WIDTH && b->cells[y][x]) {
          x++;
        }
        DrawRectangle((int)b->x + start, (int)b->y + y, x - start, 1, c);
      }
    }
  }
}

static void draw_aliens(const Assets *assets, const Game *g, float time) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      const Alien *a = &g->aliens[r][c];
      float x = game_alien_x(g, r, c) - 16.0f;
      float y = game_alien_y(g, r, c) - 8.0f;
      Color tint = WHITE;
      Rectangle src;
      switch (a->state) {
      case ALIEN_SPAWNING: {
        if (a->timer < 0.0f) {
          continue;
        }
        int f = (int)(a->timer / 0.4f * 8.0f);
        src = alien_rect(a->kind, ROW_SPAWN, f > 7 ? 7 : f);
        break;
      }
      case ALIEN_ALIVE:
      case ALIEN_DIVING: {
        /* Idles in a ripple across the formation, a step per march; a
           diver flaps twice as fast. */
        int f = a->state == ALIEN_DIVING
                    ? (int)(time * 12.0f) % 8
                    : (g->formation.steps + (int)(time * 6.0f) + c + r) % 8;
        src = a->flash > 0.0f ? alien_rect(a->kind, ROW_HURT, 1)
                              : alien_rect(a->kind, ROW_IDLE, f);
        /* An armoured alien with its armour cracked glows red. */
        if (a->hp < a->hp_max) {
          tint = ui_palette()->cracked;
        }
        break;
      }
      case ALIEN_DYING:
        /* Explodes where it was shot, even if the formation moves on. */
        x = a->x - 16.0f;
        y = a->y - 8.0f;
        src = alien_death_rect(a->kind, a->timer);
        break;
      case ALIEN_EMPTY:
      default:
        continue;
      }
      sprite(assets, TEX_ALIENS, src, x, y, 1.0f, tint);
    }
  }
}

static void draw_ufo(const Assets *assets, const Game *g, float time) {
  const Ufo *u = &g->ufo;
  if (!u->active) {
    return;
  }
  Rectangle src = u->dying > 0.0f ? ufo_death_rect(u->dying)
                                  : render_ufo_frame((int)(time * 8.0f));
  sprite(assets, TEX_ALIENS, src, u->x - 32.0f, (float)UFO_Y - 8.0f, 1.0f,
         WHITE);
}

static void draw_boss(const Assets *assets, const Game *g, float time) {
  const Boss *b = &g->boss;
  if (!b->active) {
    return;
  }
  /* The Dreadnought is the mothership twice the size, in a red glow. */
  bool dread = b->kind == BOSS_DREADNOUGHT;
  Tex sheet = dread ? TEX_ALIENS : TEX_INVADERS;
  Rectangle src =
      dread ? render_ufo_frame((int)(time * 6.0f)) : render_boss_frame();
  float x = b->x - src.width;
  float y = b->y - src.height;
  Color tint = WHITE;
  if (b->dying > 0.0f) {
    x += sinf(time * 70.0f) * 2.0f;
    float fade = 1.0f - b->dying / 2.0f;
    tint.a = (unsigned char)(255.0f * fmaxf(0.0f, fade));
  }
  /* A shadowy glow underneath. */
  Color glow = dread ? (Color){255, 0, 77, 80} : (Color){0, 228, 54, 40};
  Color fade = glow;
  fade.a = 0;
  DrawCircleGradient((int)b->x, (int)b->y, dread ? 70.0f : 46.0f, glow, fade);
  sprite(assets, sheet, src, x, y, 2.0f, tint);
  if (b->flash > 0.0f && !ui_settings()->reduce_flashing) {
    BeginBlendMode(BLEND_ADDITIVE);
    sprite(assets, sheet, src, x, y, 2.0f, tint);
    EndBlendMode();
  }
}

static void draw_powerups(const Assets *assets, const Game *g) {
  for (int i = 0; i < POWERUPS_MAX; i++) {
    const Powerup *p = &g->powerups[i];
    if (!p->active) {
      continue;
    }
    float bob = sinf(p->age * 6.0f) * 1.5f;
    float pulse = 0.5f + 0.5f * sinf(p->age * 10.0f);
    DrawCircleGradient((int)p->x, (int)(p->y + bob), 10.0f + pulse * 3.0f,
                       (Color){255, 241, 232, 70}, (Color){255, 241, 232, 0});
    sprite(assets, TEX_INVADERS, render_power_frame(p->kind), p->x - 8.0f,
           p->y - 8.0f + bob, 2.0f, WHITE);
  }
}

static void draw_bullets(const Assets *assets, const Game *g) {
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    const Bullet *b = &g->player_bullets[i];
    if (b->active) {
      sprite(assets, TEX_ALIENS, bullet_rect(b), b->x - 8.0f, b->y - 7.0f, 1.0f,
             WHITE);
    }
  }
  bool outline = ui_settings()->outline_shots;
  for (int i = 0; i < ALIEN_BULLETS_MAX; i++) {
    const Bullet *b = &g->alien_bullets[i];
    if (!b->active) {
      continue;
    }
    if (outline) {
      /* A bright frame round the hit box, in a colour nothing else uses,
         with a dark edge so it shows on light things too. */
      Box box = game_bullet_box(b);
      Rectangle r = {floorf(box.x) - 2.0f, floorf(box.y) - 2.0f,
                     ceilf(box.w) + 4.0f, ceilf(box.h) + 4.0f};
      DrawRectangleLinesEx(
          (Rectangle){r.x - 1.0f, r.y - 1.0f, r.width + 2.0f, r.height + 2.0f},
          1.0f, (Color){20, 0, 30, 200});
      DrawRectangleLinesEx(r, 1.0f, (Color){255, 70, 220, 255});
    }
    Tex sheet = b->kind == BULLET_BOSS ? TEX_INVADERS : TEX_ALIENS;
    sprite(assets, sheet, bullet_rect(b), b->x - 4.0f, b->y - 4.0f, 1.0f,
           WHITE);
  }
}

static void draw_player(const Assets *assets, const Game *g, float time) {
  const Player *p = &g->player;
  if (!game_player_flying(g)) {
    return;
  }
  /* Blinks while it cannot be hit; with reduced flashing it is see-through
     instead. */
  Color tint = WHITE;
  if (p->invulnerable > 0.0f) {
    if (ui_settings()->reduce_flashing) {
      tint.a = 110;
    } else if (fmodf(time * 12.0f, 2.0f) < 1.0f) {
      return;
    }
  }

  int frame = p->move < -0.3f ? 0 : p->move > 0.3f ? 2 : 1;
  float x = p->x - 8.0f;
  float y = (float)PLAYER_Y;

  /* Engine flame first, so the ship covers its top. */
  int flame = (int)(time * 15.0f) % 3;
  Rectangle fsrc = {(float)flame * 8.0f, 8.0f, 8.0f, 6.0f};
  sprite(assets, TEX_INVADERS, fsrc, x, y + 12.0f, 2.0f, tint);
  sprite(assets, TEX_INVADERS, render_ship_frame(frame), x, y, 2.0f, tint);

  if (p->shield > 0.0f) {
    /* Blinks as it runs out, or fades with reduced flashing. */
    bool ending = p->shield < 2.0f;
    bool calm = ui_settings()->reduce_flashing;
    if (!ending || calm || fmodf(time * 8.0f, 2.0f) >= 1.0f) {
      float pulse = 0.5f + 0.5f * sinf(time * 6.0f);
      Color ring = P8_BLUE;
      ring.a = (unsigned char)(150.0f + 100.0f * pulse);
      if (ending && calm) {
        ring.a = (unsigned char)((float)ring.a * (0.3f + 0.35f * p->shield));
      }
      Vector2 c = {p->x, y + 8.0f};
      DrawCircleGradient((int)c.x, (int)c.y, 14.0f, (Color){41, 173, 255, 0},
                         (Color){41, 173, 255, 50});
      DrawCircleLinesV(c, 14.0f, ring);
      DrawCircleLinesV(c, 13.0f, (Color){194, 195, 255, 70});
    }
  }
}

static void draw_ground(const Assets *assets, const Game *g, bool lives) {
  DrawRectangle(0, 230, VIEW_WIDTH, 1, P8_GREEN);
  DrawRectangle(0, 231, VIEW_WIDTH, 9, (Color){6, 10, 22, 255});
  DrawRectangle(0, 231, VIEW_WIDTH, 1, P8_DARK_GREEN);

  if (!lives) {
    return;
  }
  /* The ships in reserve, not counting the one flying. */
  int reserve = g->player.lives - (game_player_flying(g) ? 1 : 0);
  for (int i = 0; i < reserve && i < LIVES_MAX; i++) {
    sprite(assets, TEX_INVADERS, render_ship_frame(1), 4.0f + (float)i * 10.0f,
           232.0f, 1.0f, WHITE);
  }
}

static void draw_warning(const Assets *assets, const Game *g) {
  if (g->phase != PHASE_BOSS_WARNING) {
    return;
  }
  float t = g->phase_time;
  if (!ui_settings()->reduce_flashing && fmodf(t * 3.0f, 1.0f) > 0.7f) {
    return;
  }
  /* Hazard stripes sliding across the screen. */
  float y = 92.0f;
  DrawRectangle(0, (int)y - 4, VIEW_WIDTH, 24, (Color){255, 0, 77, 60});
  sprite(assets, TEX_INVADERS, WARNING_RECT, VIEW_WIDTH_F / 2.0f - 64.0f, y,
         2.0f, WHITE);
}

void render_world(const Assets *assets, const Game *g, const Fx *fx, float time,
                  bool show_lives) {
  draw_bunkers(g);
  draw_ufo(assets, g, time);
  draw_boss(assets, g, time);
  draw_aliens(assets, g, time);
  draw_powerups(assets, g);
  draw_bullets(assets, g);
  draw_player(assets, g, time);
  if (fx != NULL) {
    fx_draw(fx, assets, g);
  }
  draw_ground(assets, g, show_lives);
  draw_warning(assets, g);
}

/* ---- HUD ---- */

static void draw_power_timers(const App *app, const Game *g) {
  const Assets *assets = &app->assets;
  struct {
    PowerKind kind;
    float left;
    Color bar;
  } timers[] = {
      {POWER_RAPID, g->player.rapid, UI_BAR_YELLOW},
      {POWER_SPREAD, g->player.spread, UI_BAR_GREEN},
      {POWER_SHIELD, g->player.shield, UI_BAR_BLUE},
  };
  /* In the strip under the ground line, canvas pixels 232 to 239. */
  float x = UI_WIDTH_F - 12.0f;
  for (int i = 2; i >= 0; i--) {
    if (timers[i].left <= 0.0f) {
      continue;
    }
    float bar_w = 96.0f;
    x -= bar_w;
    float fraction = timers[i].left / game_power_duration(timers[i].kind);
    ui_bar((Rectangle){x, UI_HEIGHT_F - 21.0f, bar_w, 15.0f}, fraction,
           timers[i].bar);
    x -= 27.0f;
    ui_sprite(assets, TEX_INVADERS, render_power_frame(timers[i].kind), x,
              UI_HEIGHT_F - 24.0f, 3.0f, WHITE);
    x -= 15.0f;
  }
}

/* The multiplier under the score, with a bar filling towards the next. */
static void draw_combo(const Game *g) {
  int m = game_multiplier(g);
  if (g->combo <= 0 || g->phase == PHASE_GAME_OVER) {
    return;
  }
  char text[32];
  snprintf(text, sizeof(text), "x%d", m);
  Color c = m >= MULTIPLIER_MAX ? UI_RED : m > 1 ? UI_ACCENT : UI_DIM;
  ui_text(text, 24, 66, 30, c);
  snprintf(text, sizeof(text), "COMBO %d", g->combo);
  ui_text(text, 84, 66, 20, UI_DIM);
  float fraction = m >= MULTIPLIER_MAX
                       ? 1.0f
                       : (float)(g->combo % COMBO_STEP) / (float)COMBO_STEP;
  ui_bar((Rectangle){84.0f, 90.0f, 120.0f, 9.0f}, fraction,
         m >= MULTIPLIER_MAX ? UI_BAR_RED : UI_BAR_YELLOW);
}

static void draw_boss_bar(const Game *g) {
  const Boss *b = &g->boss;
  if (!b->active || b->dying > 0.0f) {
    return;
  }
  float w = 528.0f;
  float x = (UI_WIDTH_F - w) / 2;
  float y = 63.0f;
  ui_text_centered(TextToUpper(waves_boss_name(b->kind)), UI_WIDTH_F / 2.0f, y,
                   20, UI_RED);
  float fraction = (float)b->hp / (float)b->hp_max;
  ui_bar((Rectangle){x, y + 27.0f, w, 21.0f}, fraction,
         fraction < 0.33f ? UI_BAR_RED : UI_BAR_YELLOW);
}

/* A big centred title with a subtitle, and news under it, fading in and
   out over length. */
static void banner(const char *title, const char *subtitle, const char *news,
                   float t, float length, Color color) {
  float in = fminf(1.0f, t / 0.25f);
  float out = fminf(1.0f, (length - t) / 0.35f);
  float a = fmaxf(0.0f, fminf(in, out));
  float rise = (1.0f - in) * 20.0f;
  Color c = color;
  c.a = (unsigned char)(255.0f * a);
  Color sub = UI_WHITE;
  sub.a = c.a;

  /* Below the formation and above the bunkers, on a dark band. */
  float y = 396.0f + rise;
  unsigned char band = (unsigned char)(190.0f * a);
  DrawRectangleGradientH(0, (int)y - 16, UI_WIDTH / 2, 112,
                         (Color){8, 8, 26, 0}, (Color){8, 8, 26, band});
  DrawRectangleGradientH(UI_WIDTH / 2, (int)y - 16, UI_WIDTH / 2, 112,
                         (Color){8, 8, 26, band}, (Color){8, 8, 26, 0});
  ui_text_centered(title, UI_WIDTH_F / 2.0f, y, 60, c);
  if (subtitle != NULL) {
    ui_text_centered(subtitle, UI_WIDTH_F / 2.0f, y + 66.0f, 20, sub);
  }
  if (news != NULL) {
    Color n = UI_ACCENT;
    n.a = c.a;
    ui_text_centered(news, UI_WIDTH_F / 2.0f, y + 96.0f, 20, n);
  }
}

static const char *layout_name(int layout) {
  static const char *const NAMES[] = {
      "Block formation",   "Chevron formation", "Fortress formation",
      "Checker formation", "Diamond formation", "Pincer formation",
  };
  int n = (int)(sizeof(NAMES) / sizeof(NAMES[0]));
  return layout >= 0 && layout < n ? NAMES[layout] : "";
}

void render_hud(const App *app, const Game *g) {
  const Assets *assets = &app->assets;
  char text[64];

  DrawRectangleGradientV(0, 0, UI_WIDTH, 64, (Color){4, 4, 16, 200},
                         (Color){4, 4, 16, 0});

  ui_text("SCORE", 24, 9, 20, UI_DIM);
  snprintf(text, sizeof(text), "%06d", g->score);
  ui_text(text, 24, 30, 30, UI_WHITE);

  draw_combo(g);

  bool daily = app->screen == SCREEN_PLAY && app->play.daily;
  int best = app->scores.count > 0 ? app->scores.entries[0].score : 0;
  if (daily) {
    best = app->stats.daily_date == app->play.daily_date ? app->stats.daily_best
                                                         : 0;
  }
  if (g->score > best) {
    best = g->score;
  }
  ui_text_centered(daily ? "TODAY'S BEST" : "HIGH SCORE", UI_WIDTH_F / 2.0f, 9,
                   20, daily ? UI_CYAN : UI_DIM);
  snprintf(text, sizeof(text), "%06d", best);
  ui_text_centered(text, UI_WIDTH_F / 2.0f, 30, 30, UI_ACCENT);

  ui_text_right("WAVE", UI_WIDTH_F - 24.0f, 9, 20, UI_DIM);
  snprintf(text, sizeof(text), "%d", g->wave);
  ui_text_right(text, UI_WIDTH_F - 24.0f, 30, 30, UI_WHITE);
  if (g->difficulty != DIFFICULTY_NORMAL) {
    bool easy = g->difficulty == DIFFICULTY_EASY;
    ui_text_right(easy ? "EASY" : "HARD", UI_WIDTH_F - 24.0f, 66, 20,
                  easy ? UI_GREEN : UI_RED);
  }

  draw_boss_bar(g);
  draw_power_timers(app, g);

  if (app->play.countdown > 0.0f) {
    /* The countdown after a pause goes where the banners do. */
    return;
  }

  float t = g->phase_time;
  switch (g->phase) {
  case PHASE_WAVE_INTRO:
    snprintf(text, sizeof(text), "WAVE %d", g->wave);
    banner(text, layout_name(g->info.layout),
           waves_news(g->wave, g->difficulty), t,
           game_phase_length(PHASE_WAVE_INTRO), UI_CYAN);
    if (g->wave == 1) {
      static const Prompt PROMPTS[] = {PROMPT_MOVE, PROMPT_FIRE, PROMPT_PAUSE};
      static const char *const LABELS[] = {"Move", "Fire", "Pause"};
      ui_hints(assets, PROMPTS, LABELS, 3, UI_WIDTH_F / 2.0f, 582.0f, 34.0f,
               UI_WHITE);
    }
    break;
  case PHASE_WAVE_CLEAR: {
    /* Each part of the bonus that was earned, then the total. */
    const WaveResult *r = &g->result;
    char parts[160];
    int n = snprintf(parts, sizeof(parts), "Clear +%d", r->clear);
    const struct {
      const char *name;
      int value;
    } EXTRAS[] = {
        {"No damage", r->no_damage},
        {"Speed", r->speed},
        {"Accuracy", r->accuracy},
    };
    for (int i = 0; i < 3; i++) {
      if (EXTRAS[i].value > 0 && n > 0 && (size_t)n < sizeof(parts)) {
        n += snprintf(parts + n, sizeof(parts) - (size_t)n, "   %s +%d",
                      EXTRAS[i].name, EXTRAS[i].value);
      }
    }
    if (n > 0 && (size_t)n < sizeof(parts)) {
      snprintf(parts + n, sizeof(parts) - (size_t)n, "   = +%d", r->total);
    }
    const char *title = !g->info.boss ? "WAVE CLEARED"
                        : g->info.boss_kind == BOSS_DREADNOUGHT
                            ? "DREADNOUGHT DOWN"
                            : "QUEEN DEFEATED";
    banner(title, parts, NULL, t, game_phase_length(PHASE_WAVE_CLEAR),
           UI_GREEN);
    break;
  }
  case PHASE_BOSS_WARNING:
    banner("",
           g->info.boss_kind == BOSS_DREADNOUGHT ? "The Dreadnought approaches"
                                                 : "The Hive Queen approaches",
           NULL, t, game_phase_length(PHASE_BOSS_WARNING), UI_RED);
    break;
  case PHASE_PLAYING:
  case PHASE_GAME_OVER:
    break;
  }
}
