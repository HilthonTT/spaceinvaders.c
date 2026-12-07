#include "ui.h"

#include "input.h"

#include <math.h>
#include <rlgl.h>

static const Settings *settings_in_use = NULL;

void ui_use_settings(const Settings *settings) {
  settings_in_use = settings;
}

const Settings *ui_settings(void) {
  static Settings defaults;
  static bool made = false;
  if (settings_in_use != NULL) {
    return settings_in_use;
  }
  if (!made) {
    defaults = settings_default();
    made = true;
  }
  return &defaults;
}

const UiPalette *ui_palette(void) {
  static const UiPalette NORMAL = {
      .green = {120, 232, 110, 255},
      .red = {255, 112, 100, 255},
      .bar_green = {110, 190, 76, 255},
      .bar_red = {226, 102, 91, 255},
      .cracked = {255, 150, 130, 255},
  };
  /* From the Okabe-Ito palette, which stays apart for the common kinds of
     colour blindness: sky blue for green, orange for red. */
  static const UiPalette COLOUR_BLIND = {
      .green = {110, 190, 245, 255},
      .red = {245, 150, 40, 255},
      .bar_green = {86, 180, 233, 255},
      .bar_red = {230, 140, 20, 255},
      .cracked = {255, 200, 80, 255},
  };
  return ui_settings()->colour_blind ? &COLOUR_BLIND : &NORMAL;
}

bool ui_blink(float time, float hz) {
  return ui_settings()->reduce_flashing || fmodf(time * hz, 1.0f) < 0.5f;
}

/* The pixel font's own size; text is drawn at whole multiples of it. */
static const float FONT_PIXELS = 10.0f;

static float snap_size(float size) {
  return fmaxf(FONT_PIXELS, roundf(size / FONT_PIXELS) * FONT_PIXELS);
}

/* Rounds a position down to whole UI pixels of the UI pack. */
static float snap(float v) {
  return floorf(v / UI_SCALE_F) * UI_SCALE_F;
}

float ui_text_width(const char *text, float size) {
  size = snap_size(size);
  return MeasureTextEx(GetFontDefault(), text, size, size / FONT_PIXELS).x;
}

void ui_text(const char *text, float x, float y, float size, Color color) {
  size = snap_size(size);
  Font f = GetFontDefault();
  float spacing = size / FONT_PIXELS;
  Vector2 at = {floorf(x), floorf(y)};
  int light = color.r + color.g + color.b;
  if (light > 380) {
    /* One font pixel down and right. */
    Color shadow = UI_SHADOW;
    shadow.a = (unsigned char)(shadow.a * color.a / 255);
    DrawTextEx(f, text, (Vector2){at.x + spacing, at.y + spacing}, size,
               spacing, shadow);
  }
  DrawTextEx(f, text, at, size, spacing, color);
}

void ui_text_centered(const char *text, float cx, float y, float size,
                      Color color) {
  float w = ui_text_width(text, size);
  ui_text(text, cx - w / 2, y, size, color);
}

void ui_text_right(const char *text, float right, float y, float size,
                   Color color) {
  float w = ui_text_width(text, size);
  ui_text(text, right - w, y, size, color);
}

void ui_begin(const App *app) {
  Camera2D camera = {
      .offset = app->offset,
      .target = {0, 0},
      .rotation = 0.0f,
      .zoom = app->scale / UI_SCALE_F,
  };
  BeginMode2D(camera);
}

void ui_end(void) {
  EndMode2D();
}

Vector2 ui_mouse(const App *app) {
  Vector2 m = GetMousePosition();
  float zoom = app->scale / UI_SCALE_F;
  return (Vector2){(m.x - app->offset.x) / zoom, (m.y - app->offset.y) / zoom};
}

/* Nine-patch borders of each stretchable tile, in its own pixels. */
static NPatchInfo patch(const Texture2D *t, Tex tex) {
  NPatchInfo info = {
      .source = {0, 0, (float)t->width, (float)t->height},
      .layout = NPATCH_NINE_PATCH,
  };
  if (tex == TEX_PANEL) {
    info.left = info.top = info.right = info.bottom = 6;
  } else {
    /* The buttons have two empty rows above and below. */
    info.left = info.right = 4;
    info.top = info.bottom = 6;
  }
  return info;
}

void ui_frame(const Assets *assets, Tex tex, Rectangle rect) {
  const Texture2D *t = &assets->textures[tex];
  /* Drawn at one pixel per tile pixel, scaled up, so the borders grow with
     the pixels instead of staying thin. */
  rlPushMatrix();
  rlTranslatef(snap(rect.x), snap(rect.y), 0.0f);
  rlScalef(UI_SCALE_F, UI_SCALE_F, 1.0f);
  DrawTextureNPatch(*t, patch(t, tex),
                    (Rectangle){0, 0, roundf(rect.width / UI_SCALE_F),
                                roundf(rect.height / UI_SCALE_F)},
                    (Vector2){0, 0}, 0.0f, WHITE);
  rlPopMatrix();
}

void ui_panel(const Assets *assets, Rectangle rect) {
  /* A hard pixel shadow lifts the panel off the starfield. */
  DrawRectangle((int)snap(rect.x) + 6, (int)snap(rect.y) + 9, (int)rect.width,
                (int)rect.height, (Color){0, 0, 8, 150});
  ui_frame(assets, TEX_PANEL, rect);
}

/* Draws a ribbon tile w by h tile pixels at (x, y), stretching its plain
   middle rows (7 to 9) so the ribbon can be taller than the tile. */
static void ribbon_piece(const Assets *assets, Tex tex, float x, float y,
                         float w, float h) {
  const Texture2D *t = &assets->textures[tex];
  NPatchInfo info = {
      .source = {0, 0, 16, 16},
      .top = 7,
      .bottom = 6,
      .layout = NPATCH_NINE_PATCH,
  };
  rlPushMatrix();
  rlTranslatef(x, y, 0.0f);
  rlScalef(UI_SCALE_F, UI_SCALE_F, 1.0f);
  DrawTextureNPatch(*t, info, (Rectangle){0, 0, w, h}, (Vector2){0, 0}, 0.0f,
                    WHITE);
  rlPopMatrix();
}

void ui_ribbon(const Assets *assets, const char *text, float cx, float y) {
  /* Tall enough for 30 unit text between the cream stripes. */
  const float rows = 26.0f;
  const float p = UI_SCALE_F;
  float text_w = ui_text_width(text, 30);
  float middle = fmaxf(16.0f, ceilf((text_w + 18.0f) / p));
  float total = (32.0f + middle) * p;
  float x = snap(cx - total / 2);
  y = snap(y);

  ribbon_piece(assets, TEX_RIBBON_LEFT, x, y, 16.0f, rows);
  ribbon_piece(assets, TEX_RIBBON_MIDDLE, x + 16.0f * p, y, middle, rows);
  ribbon_piece(assets, TEX_RIBBON_RIGHT, x + (16.0f + middle) * p, y, 16.0f,
               rows);
  /* The face between the stripes runs from row 7 to rows - 6. */
  float face = (rows - 13.0f) * p;
  ui_text_centered(text, x + total / 2 + p, y + 7.0f * p + (face - 30.0f) / 2,
                   30, UI_WHITE);
}

void ui_header_panel(const Assets *assets, Rectangle rect, const char *title) {
  ui_panel(assets, rect);
  ui_ribbon(assets, title, rect.x + rect.width / 2, rect.y - 36.0f);
}

void ui_arrow(float cx, float cy, int dir, Color color) {
  /* Four columns (or rows) of pixels, tapering to a point. */
  const float p = UI_SCALE_F;
  cx = snap(cx);
  cy = snap(cy);
  for (int i = 0; i < 4; i++) {
    float half = (float)(3 - i) * p;
    float along = (float)i * p;
    switch (dir) {
    case -1:
      DrawRectangleRec(
          (Rectangle){cx + p * 1.5f - along - p, cy - half, p, 2 * half + p},
          color);
      break;
    case 1:
      DrawRectangleRec(
          (Rectangle){cx - p * 1.5f + along, cy - half, p, 2 * half + p},
          color);
      break;
    case -2:
      DrawRectangleRec(
          (Rectangle){cx - half, cy + p * 1.5f - along - p, 2 * half + p, p},
          color);
      break;
    default:
      DrawRectangleRec(
          (Rectangle){cx - half, cy - p * 1.5f + along, 2 * half + p, p},
          color);
      break;
    }
  }
}

bool ui_button(App *app, const char *label, Rectangle rect, bool selected) {
  Vector2 m = ui_mouse(app);
  bool hover =
      input_device() == DEVICE_MOUSE && CheckCollisionPointRec(m, rect);
  if (hover) {
    app->hovering = true;
  }

  bool lit = selected || hover;
  bool pressed = hover && input_click_down();
  Rectangle r = rect;
  if (pressed) {
    r.y += UI_SCALE_F;
  }
  ui_frame(&app->assets, lit ? TEX_BUTTON_LIT : TEX_BUTTON, r);

  float size = rect.height >= 54.0f ? 30.0f : 20.0f;
  float ty = r.y + (r.height - snap_size(size)) / 2 + 1.0f;
  ui_text_centered(label, r.x + r.width / 2, ty, size,
                   lit ? UI_WHITE : UI_BUTTON_INK);

  if (lit) {
    /* A pointer at each end, nudging in and out. */
    /* The app's clock, not the wall clock, so recordings come out the
       same every time. */
    float nudge = snap(4.0f * sinf(app->time * 7.0f) + 4.0f);
    float cy = r.y + r.height / 2;
    ui_arrow(r.x - 18.0f + nudge, cy, 1, UI_ACCENT);
    ui_arrow(r.x + r.width + 18.0f - nudge, cy, -1, UI_ACCENT);
  }
  return hover;
}

/* Where the last click or tap started, in UI units. */
static Vector2 press_at = {-1.0f, -1.0f};

void ui_track_press(const App *app) {
  if (input_click_pressed()) {
    press_at = ui_mouse(app);
  }
}

bool ui_clicked(const App *app, Rectangle rect) {
  return input_device() == DEVICE_MOUSE && input_click_released() &&
         CheckCollisionPointRec(ui_mouse(app), rect) &&
         CheckCollisionPointRec(press_at, rect);
}

void ui_bar(Rectangle rect, float fraction, Color color) {
  /* A slate rim, as on the UI pack's gauges, around a dark track. */
  const float p = UI_SCALE_F;
  Rectangle r = {snap(rect.x), snap(rect.y), roundf(rect.width / p) * p,
                 roundf(rect.height / p) * p};
  DrawRectangleRec(r, (Color){81, 95, 107, 255});
  DrawRectangleRec(
      (Rectangle){r.x + p, r.y + p, r.width - 2 * p, r.height - 2 * p},
      (Color){26, 28, 46, 255});
  fraction = fmaxf(0.0f, fminf(1.0f, fraction));
  if (fraction <= 0.0f) {
    return;
  }
  float x = r.x + p;
  float y = r.y + p;
  float w = fmaxf(p, snap((r.width - 2 * p) * fraction));
  float h = r.height - 2 * p;
  DrawRectangleRec((Rectangle){x, y, w, h}, color);
  /* A highlight along the top, a shade along the bottom. */
  Color light = {(unsigned char)(color.r > 205 ? 255 : color.r + 50),
                 (unsigned char)(color.g > 205 ? 255 : color.g + 50),
                 (unsigned char)(color.b > 205 ? 255 : color.b + 50), 255};
  Color dark = {(unsigned char)(color.r * 3 / 4),
                (unsigned char)(color.g * 3 / 4),
                (unsigned char)(color.b * 3 / 4), 255};
  DrawRectangleRec((Rectangle){x, y, w, p}, light);
  DrawRectangleRec((Rectangle){x, y + h - p, w, p}, dark);
}

void ui_sprite(const Assets *assets, Tex sheet, Rectangle source, float x,
               float y, float scale, Color tint) {
  DrawTexturePro(assets->textures[sheet], source,
                 (Rectangle){floorf(x), floorf(y), source.width * scale,
                             source.height * scale},
                 (Vector2){0, 0}, 0.0f, tint);
}

void ui_icon(const Assets *assets, Tex texture, float x, float y, float size) {
  Texture2D t = assets->textures[texture];
  DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height},
                 (Rectangle){floorf(x), floorf(y), size, size}, (Vector2){0, 0},
                 0.0f, WHITE);
}

/* One key in a prompt: an input prompt icon, or for keys without one, a
   keycap drawn with the key's name. */
typedef struct {
  Tex tex;
  /* Non-zero for a drawn keycap. */
  int key;
} Glyph;

static bool key_icon(int key, Tex *out) {
  switch (key) {
  case KEY_SPACE:
    *out = TEX_KEY_SPACE;
    return true;
  case KEY_ESCAPE:
    *out = TEX_KEY_ESCAPE;
    return true;
  case KEY_ENTER:
    *out = TEX_KEY_ENTER;
    return true;
  case KEY_P:
    *out = TEX_KEY_P;
    return true;
  case KEY_Z:
    *out = TEX_KEY_Z;
    return true;
  case KEY_A:
    *out = TEX_KEY_A;
    return true;
  case KEY_D:
    *out = TEX_KEY_D;
    return true;
  case KEY_UP:
    *out = TEX_KEY_ARROW_UP;
    return true;
  case KEY_DOWN:
    *out = TEX_KEY_ARROW_DOWN;
    return true;
  case KEY_LEFT:
    *out = TEX_KEY_ARROW_LEFT;
    return true;
  case KEY_RIGHT:
    *out = TEX_KEY_ARROW_RIGHT;
    return true;
  default:
    return false;
  }
}

static Glyph icon(Tex tex) {
  return (Glyph){tex, 0};
}

static Glyph key_glyph(int key) {
  Tex tex;
  return key_icon(key, &tex) ? icon(tex) : (Glyph){TEX_KEY_SPACE, key};
}

/* Up to two glyphs per prompt. Move and fire follow the key bindings. */
static int prompt_glyphs(Prompt prompt, Glyph out[2]) {
  bool pad = input_device() == DEVICE_GAMEPAD;
  switch (prompt) {
  case PROMPT_MOVE: {
    if (pad) {
      out[0] = icon(TEX_PAD_DPAD_HORIZONTAL);
      return 1;
    }
    int left = input_binding_first(BIND_LEFT);
    int right = input_binding_first(BIND_RIGHT);
    if (left == KEY_LEFT && right == KEY_RIGHT) {
      out[0] = icon(TEX_KEY_ARROWS_HORIZONTAL);
      return 1;
    }
    int n = 0;
    if (left != 0) {
      out[n++] = key_glyph(left);
    }
    if (right != 0) {
      out[n++] = key_glyph(right);
    }
    return n;
  }
  case PROMPT_FIRE: {
    if (pad) {
      out[0] = icon(TEX_PAD_A);
      return 1;
    }
    int fire = input_binding_first(BIND_FIRE);
    if (fire == 0) {
      return 0;
    }
    out[0] = key_glyph(fire);
    return 1;
  }
  case PROMPT_PAUSE:
    out[0] = icon(pad ? TEX_PAD_MENU : TEX_KEY_ESCAPE);
    return 1;
  case PROMPT_CONFIRM:
    out[0] = icon(pad ? TEX_PAD_A : TEX_KEY_ENTER);
    return 1;
  case PROMPT_BACK:
    out[0] = icon(pad ? TEX_PAD_B : TEX_KEY_ESCAPE);
    return 1;
  case PROMPT_NAVIGATE:
    if (pad) {
      out[0] = icon(TEX_PAD_DPAD_VERTICAL);
      return 1;
    }
    out[0] = icon(TEX_KEY_ARROW_UP);
    out[1] = icon(TEX_KEY_ARROW_DOWN);
    return 2;
  case PROMPT_ADJUST:
    if (pad) {
      out[0] = icon(TEX_PAD_DPAD_HORIZONTAL);
      return 1;
    }
    out[0] = icon(TEX_KEY_ARROW_LEFT);
    out[1] = icon(TEX_KEY_ARROW_RIGHT);
    return 2;
  }
  return 0;
}

/* The icons have a margin of a tenth of their size on each side, which
   neighbouring icons overlap; keycaps keep the same margin. */
static float glyph_width(Glyph g, float size) {
  if (g.key == 0) {
    return size;
  }
  return fmaxf(size, ui_text_width(input_key_name(g.key), 20) + size * 0.5f);
}

static float glyphs_width(const Glyph *glyphs, int n, float size) {
  float w = 0.0f;
  for (int i = 0; i < n; i++) {
    w += glyph_width(glyphs[i], size) - size * 0.2f;
  }
  return n > 0 ? w + size * 0.2f : 0.0f;
}

static void draw_glyph(const Assets *assets, Glyph g, float x, float y,
                       float size) {
  if (g.key == 0) {
    ui_icon(assets, g.tex, x, y, size);
    return;
  }
  float margin = size * 0.1f;
  float w = glyph_width(g, size) - 2.0f * margin;
  Rectangle cap = {floorf(x + margin), floorf(y + margin), w,
                   size - 2.0f * margin};
  DrawRectangleRounded(cap, 0.3f, 4, UI_WHITE);
  ui_text_centered(input_key_name(g.key), cap.x + cap.width / 2,
                   cap.y + (cap.height - 20.0f) / 2 + 1.0f, 20, UI_BUTTON_INK);
}

float ui_prompt(const Assets *assets, Prompt prompt, float x, float y,
                float size) {
  Glyph glyphs[2];
  int n = prompt_glyphs(prompt, glyphs);
  float at = x;
  for (int i = 0; i < n; i++) {
    draw_glyph(assets, glyphs[i], at, y, size);
    at += glyph_width(glyphs[i], size) - size * 0.2f;
  }
  return glyphs_width(glyphs, n, size);
}

float ui_hint_width(Prompt prompt, const char *label, float size) {
  Glyph glyphs[2];
  int n = prompt_glyphs(prompt, glyphs);
  return glyphs_width(glyphs, n, size) + 6.0f + ui_text_width(label, 20);
}

float ui_hint(const Assets *assets, Prompt prompt, const char *label, float x,
              float y, float size, Color color) {
  float w = ui_prompt(assets, prompt, x, y, size);
  ui_text(label, x + w + 6.0f, y + (size - 20.0f) / 2 + 1.0f, 20, color);
  return ui_hint_width(prompt, label, size);
}

void ui_hints(const Assets *assets, const Prompt *prompts,
              const char *const *labels, int count, float cx, float y,
              float size, Color color) {
  /* Keys and buttons mean nothing to someone playing by touch. */
  if (input_touch_shown()) {
    return;
  }
  const float gap = 30.0f;
  float total = 0.0f;
  for (int i = 0; i < count; i++) {
    total += ui_hint_width(prompts[i], labels[i], size);
  }
  total += gap * (float)(count - 1);
  float x = floorf(cx - total / 2);
  for (int i = 0; i < count; i++) {
    x += ui_hint(assets, prompts[i], labels[i], x, y, size, color) + gap;
  }
}

static const Color TOUCH_FILL = {10, 12, 30, 110};
static const Color TOUCH_HELD = {255, 255, 255, 90};
static const Color TOUCH_EDGE = {168, 182, 210, 170};
static const Color TOUCH_MARK = {236, 240, 250, 215};
static const Color TOUCH_FIRE_EDGE = {255, 214, 92, 200};

/* A triangle pointing from c in direction (dx, dy), size across. */
static void touch_arrow(Vector2 c, float dx, float dy, float size,
                        Color color) {
  Vector2 tip = {c.x + dx * size * 0.55f, c.y + dy * size * 0.55f};
  Vector2 a = {c.x - dx * size * 0.35f - dy * size * 0.5f,
               c.y - dy * size * 0.35f + dx * size * 0.5f};
  Vector2 b = {c.x - dx * size * 0.35f + dy * size * 0.5f,
               c.y - dy * size * 0.35f - dx * size * 0.5f};
  /* raylib wants the corners counter-clockwise; either order draws. */
  DrawTriangle(tip, a, b, color);
  DrawTriangle(tip, b, a, color);
}

static void touch_button(Vector2 c, float r, bool held, Color edge) {
  float rim = fmaxf(2.0f, floorf(r * 0.06f));
  DrawCircleV(c, r, held ? TOUCH_HELD : TOUCH_FILL);
  DrawRing(c, r - rim, r, 0.0f, 360.0f, 48, edge);
}

void ui_touch_controls(void) {
  int w = GetScreenWidth();
  int h = GetScreenHeight();
  Vector2 c;
  float r;

  input_touch_place(TOUCH_LEFT, w, h, &c, &r);
  touch_button(c, r, input_touch_held(TOUCH_LEFT), TOUCH_EDGE);
  touch_arrow(c, -1.0f, 0.0f, r * 0.8f, TOUCH_MARK);

  input_touch_place(TOUCH_RIGHT, w, h, &c, &r);
  touch_button(c, r, input_touch_held(TOUCH_RIGHT), TOUCH_EDGE);
  touch_arrow(c, 1.0f, 0.0f, r * 0.8f, TOUCH_MARK);

  /* Fire: a shot leaving the cannon. */
  input_touch_place(TOUCH_FIRE, w, h, &c, &r);
  touch_button(c, r, input_touch_held(TOUCH_FIRE), TOUCH_FIRE_EDGE);
  float bar = r * 0.16f;
  DrawRectangleRec(
      (Rectangle){c.x - bar / 2.0f, c.y - r * 0.12f, bar, r * 0.5f}, UI_ACCENT);
  touch_arrow((Vector2){c.x, c.y - r * 0.3f}, 0.0f, -1.0f, r * 0.55f,
              UI_ACCENT);

  input_touch_place(TOUCH_PAUSE, w, h, &c, &r);
  touch_button(c, r, input_touch_held(TOUCH_PAUSE), TOUCH_EDGE);
  float bar_w = r * 0.22f;
  float bar_h = r * 0.9f;
  DrawRectangleRec(
      (Rectangle){c.x - bar_w * 1.6f, c.y - bar_h / 2.0f, bar_w, bar_h},
      TOUCH_MARK);
  DrawRectangleRec(
      (Rectangle){c.x + bar_w * 0.6f, c.y - bar_h / 2.0f, bar_w, bar_h},
      TOUCH_MARK);
}

void ui_cursor(const App *app, bool show) {
  if (!show || input_device() != DEVICE_MOUSE || input_touch_shown()) {
    return;
  }
  Vector2 m = ui_mouse(app);
  Tex t = app->hovering ? TEX_CURSOR_HAND : TEX_CURSOR;
  /* The hand's fingertip and the arrow's tip are the hot spots. */
  float ox = app->hovering ? -15.0f : -9.0f;
  float oy = app->hovering ? -3.0f : -6.0f;
  ui_icon(&app->assets, t, m.x + ox, m.y + oy, 48.0f);
}
