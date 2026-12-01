/* Renders the GitHub social preview (1280x640): the title and the alien
   score table on the left, and a real moment of play on the right, drawn
   by the game's own renderer and HUD at twice its pixel size, then
   resampled down so it fits GitHub's cropped card.

     make social-preview

   Needs a display, like `make media`. */

#include "app.h"
#include "assets.h"
#include "fx.h"
#include "game.h"
#include "render.h"
#include "ui.h"

#include <math.h>
#include <raylib.h>
#include <stdio.h>

/* GitHub shows the preview in wider boxes than 2:1 (about 2.6:1 on
   repository cards), cropping the top and bottom, so everything that
   matters stays at least this far from either edge. */
enum { SAFE_TOP = 80 };

enum {
  WIDTH = 1280,
  HEIGHT = 640,
  /* The playfield is drawn at twice its size, where the HUD is crisp... */
  FIELD_SCALE = 2,
  /* ...and shown at 7/8 of that, so it and its 15px frame fit between the
     safe margins: 420 + 30 = 450 of the 480 visible pixels. */
  FIELD_W = VIEW_WIDTH * FIELD_SCALE * 7 / 8,
  FIELD_H = VIEW_HEIGHT * FIELD_SCALE * 7 / 8,
  FIELD_X = WIDTH - FIELD_W - 64,
  FIELD_Y = (HEIGHT - FIELD_H) / 2,
  /* The title column, left of the playfield. */
  TEXT_CX = FIELD_X / 2 + 8,
};

static const float DT = 1.0f / 60.0f;

static App app;

/* A plain autopilot: under the nearest column with a living alien, firing
   when lined up. */
static GameInput aim(const Game *g) {
  float target = g->player.x;
  float best = 1e9f;
  for (int c = 0; c < FORMATION_COLUMNS; c++) {
    for (int r = 0; r < FORMATION_ROWS; r++) {
      if (g->aliens[r][c].state == ALIEN_ALIVE) {
        float x = game_cell_x(g, c);
        if (fabsf(x - g->player.x) < best) {
          best = fabsf(x - g->player.x);
          target = x;
        }
        break;
      }
    }
  }
  float dx = target - g->player.x;
  float move = fabsf(dx) < 2.0f ? 0.0f : dx > 0.0f ? 1.0f : -1.0f;
  return (GameInput){move, fabsf(dx) < 6.0f};
}

/* Plays into the first wave: a dent in the formation, scarred bunkers, a
   shot on its way up and the mothership passing over. */
static void set_scene(Game *g, Fx *fx) {
  game_init(g, 2024u, 1, DIFFICULTY_NORMAL);
  fx_clear(fx);
  for (int i = 0; i < 60 * 9; i++) {
    game_update(g, aim(g), DT);
    fx_events(fx, g, false);
    fx_update(fx, g, DT);
    /* Stay alive for the picture. */
    g->player.lives = START_LIVES;
    g->player.dead_timer = 0.0f;
  }
  g->player.invulnerable = 0.0f;

  g->ufo = (Ufo){.active = true, .x = 250.0f, .dir = 1.0f, .timer = 20.0f};
  game_give_power(g, POWER_SHIELD);
  game_give_power(g, POWER_SPREAD);

  /* A last few frames so the newest shots and sparks are mid-flight. */
  for (int i = 0; i < 8; i++) {
    game_update(g, aim(g), DT);
    fx_events(fx, g, false);
    fx_update(fx, g, DT);
  }
}

static float hash(int n) {
  unsigned x = (unsigned)n * 2654435761u;
  x ^= x >> 15;
  x *= 2246822519u;
  x ^= x >> 13;
  return (float)(x & 0xffffu) / 65536.0f;
}

/* Deep space behind everything, with stars in the game's two-pixel size. */
static void draw_space(void) {
  DrawRectangleGradientV(0, 0, WIDTH, HEIGHT, (Color){8, 8, 26, 255},
                         (Color){24, 12, 44, 255});
  DrawCircleGradient(200, 170, 320.0f, (Color){60, 30, 110, 60},
                     (Color){60, 30, 110, 0});
  DrawCircleGradient(1000, 520, 380.0f, (Color){20, 60, 120, 50},
                     (Color){20, 60, 120, 0});
  for (int i = 0; i < 220; i++) {
    int x = (int)(hash(i) * (float)WIDTH) & ~1;
    int y = (int)(hash(i + 1000) * (float)HEIGHT) & ~1;
    unsigned char b = (unsigned char)(60.0f + 170.0f * hash(i + 2000));
    DrawRectangle(x, y, 2, 2,
                  (Color){b, b, (unsigned char)fminf(255, b * 1.15f), 255});
  }
}

/* The title as on the main menu. */
static void draw_title(void) {
  float cx = (float)TEXT_CX;
  ui_text_centered("V O I D", cx, (float)SAFE_TOP + 24.0f, 40, UI_CYAN);

  const char *word = "INVADERS";
  const float size = 60.0f;
  const float px = size / 10.0f;
  float w = ui_text_width(word, size);
  float x = floorf(cx - w / 2);
  float y = (float)SAFE_TOP + 78.0f;
  Font font = GetFontDefault();
  DrawTextEx(font, word, (Vector2){x + px, y + px}, size, px,
             (Color){0, 70, 46, 255});
  DrawTextEx(font, word, (Vector2){x, y}, size, px, (Color){0, 228, 54, 255});

  ui_text_centered("An arcade shooter in C11", cx, (float)SAFE_TOP + 176.0f, 20,
                   UI_DIM);
  ui_text_centered("and raylib", cx, (float)SAFE_TOP + 204.0f, 20, UI_DIM);
}

/* The alien kinds and their points, like an arcade attract screen. */
static void draw_score_table(const Assets *assets) {
  static const struct {
    AlienKind kind;
    const char *points;
  } ROWS[] = {
      {ALIEN_DART, "30 PTS"},
      {ALIEN_CRAB, "20 PTS"},
      {ALIEN_BRUTE, "10 PTS"},
  };
  float top = (float)SAFE_TOP + 262.0f;
  float left = (float)TEXT_CX - 112.0f;
  for (int i = 0; i < 3; i++) {
    float y = top + (float)i * 64.0f;
    Rectangle src = render_alien_frame(ROWS[i].kind, 2 + i);
    /* The frames have empty space on both sides. */
    src.x += 8.0f;
    src.width = 16.0f;
    ui_sprite(assets, TEX_ALIENS, src, left, y, 3.0f, WHITE);
    ui_text("=", left + 72.0f, y + 10.0f, 30, UI_DIM);
    ui_text(ROWS[i].points, left + 106.0f, y + 10.0f, 30,
            i == 0 ? UI_ACCENT : UI_INK);
  }
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: social_preview OUT.png\n");
    return 1;
  }

  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(WIDTH, HEIGHT, "social preview");

  assets_load(&app.assets);
  app.scores = (HighScores){0};
  set_scene(&app.game, &app.fx);
  float time = 3.2f;

  /* The playfield at the game's own pixel size. */
  RenderTexture2D canvas = LoadRenderTexture(VIEW_WIDTH, VIEW_HEIGHT);
  BeginTextureMode(canvas);
  ClearBackground(BLACK);
  render_background(time);
  render_world(&app.assets, &app.game, &app.fx, time, true);
  EndTextureMode();

  /* The playfield and its HUD at twice the game's pixel size, as in the
     game, then resampled down to the size shown. */
  RenderTexture2D big =
      LoadRenderTexture(VIEW_WIDTH * FIELD_SCALE, VIEW_HEIGHT * FIELD_SCALE);
  BeginTextureMode(big);
  DrawTexturePro(
      canvas.texture, (Rectangle){0, 0, VIEW_WIDTH, -(float)VIEW_HEIGHT},
      (Rectangle){0, 0, VIEW_WIDTH * FIELD_SCALE, VIEW_HEIGHT * FIELD_SCALE},
      (Vector2){0, 0}, 0, WHITE);
  app.scale = FIELD_SCALE;
  app.offset = (Vector2){0, 0};
  ui_begin(&app);
  render_hud(&app, &app.game);
  ui_end();
  EndTextureMode();

  Image shot = LoadImageFromTexture(big.texture);
  ImageFlipVertical(&shot);
  ImageResize(&shot, FIELD_W, FIELD_H);
  Texture2D field_tex = LoadTextureFromImage(shot);
  UnloadImage(shot);

  RenderTexture2D out = LoadRenderTexture(WIDTH, HEIGHT);
  BeginTextureMode(out);
  draw_space();

  /* A UI pack panel around the playfield. */
  Rectangle field = {FIELD_X, FIELD_Y, FIELD_W, FIELD_H};
  ui_panel(&app.assets, (Rectangle){field.x - 15.0f, field.y - 15.0f,
                                    field.width + 30.0f, field.height + 30.0f});
  DrawTexture(field_tex, FIELD_X, FIELD_Y, WHITE);

  draw_title();
  draw_score_table(&app.assets);
  EndTextureMode();

  Image image = LoadImageFromTexture(out.texture);
  ImageFlipVertical(&image);
  bool ok = ExportImage(image, argv[1]);
  if (ok) {
    printf("social_preview: wrote %s\n", argv[1]);
  }

  UnloadImage(image);
  UnloadRenderTexture(out);
  UnloadTexture(field_tex);
  UnloadRenderTexture(big);
  UnloadRenderTexture(canvas);
  assets_unload(&app.assets);
  CloseWindow();
  return ok ? 0 : 1;
}
