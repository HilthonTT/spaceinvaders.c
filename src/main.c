#include "app.h"
#include "assets_data.h"
#include "input.h"
#include "menus.h"
#include "play.h"
#include "render.h"
#include "textfile.h"
#include "ui.h"
#include "version.h"
#include "web.h"

#include <math.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef SPACEINVADERS_CAPTURE
#include "capture.h"
#endif

#if WEB_BUILD
#include <emscripten.h>
#endif

enum {
  WINDOW_WIDTH = 1152,
  WINDOW_HEIGHT = 720,
  MIN_WIDTH = 640,
  MIN_HEIGHT = 400,
};

static const float MESSAGE_DURATION = 2.5f;

/* Saved files are tiny; anything bigger is not ours. */
static const size_t SAVE_FILE_MAX = (size_t)64 * 1024;

/* The program's state holds two whole games, so it lives here rather than
   on the stack. */
static App app;

void app_message(App *a, const char *text) {
  snprintf(a->message, sizeof(a->message), "%s", text);
  a->message_time = MESSAGE_DURATION;
}

unsigned app_seed(App *a) {
  static unsigned counter = 0;
  counter++;
  if (a->fixed_seed) {
    return 1234u + counter * 7919u;
  }
  /* Through a 64-bit integer: after about 71 minutes the microseconds no
     longer fit in 32 bits, and converting such a double straight to
     unsigned is undefined. */
  return (unsigned)time(NULL) ^ (counter * 2654435761u) ^
         (unsigned)(unsigned long long)(GetTime() * 1e6);
}

int app_today(void) {
  time_t now = time(NULL);
  const struct tm *t = localtime(&now);
  if (t == NULL) {
    return 0;
  }
  return (t->tm_year + 1900) * 10000 + (t->tm_mon + 1) * 100 + t->tm_mday;
}

/* ---- Saved files ---- */

static void data_dir(char *out, size_t size) {
#if WEB_BUILD
  /* Mounted over the browser's storage by web_init. */
  snprintf(out, size, "/spaceinvaders");
#elif defined(_WIN32)
  const char *base = getenv("APPDATA");
  snprintf(out, size, "%s\\spaceinvaders", base != NULL ? base : ".");
#else
  const char *xdg = getenv("XDG_DATA_HOME");
  const char *home = getenv("HOME");
  if (xdg != NULL && xdg[0] != '\0') {
    snprintf(out, size, "%s/spaceinvaders", xdg);
  } else {
#if defined(__APPLE__)
    snprintf(out, size, "%s/Library/Application Support/spaceinvaders",
             home != NULL ? home : ".");
#else
    snprintf(out, size, "%s/.local/share/spaceinvaders",
             home != NULL ? home : ".");
#endif
  }
#endif
}

#if defined(_WIN32)
static const char SEP[] = "\\";
#else
static const char SEP[] = "/";
#endif

static void make_paths(App *a) {
  char dir[PATH_MAX_LEN - 32];
  data_dir(dir, sizeof(dir));
  snprintf(a->settings_path, sizeof(a->settings_path), "%s%ssettings.txt", dir,
           SEP);
  snprintf(a->scores_path, sizeof(a->scores_path), "%s%sscores.txt", dir, SEP);
  snprintf(a->stats_path, sizeof(a->stats_path), "%s%sstats.txt", dir, SEP);
}

static void make_data_dir(void) {
  char dir[PATH_MAX_LEN];
  data_dir(dir, sizeof(dir));
  MakeDirectory(dir);
}

void app_save_settings(App *a) {
  char text[1024];
  if (a->settings_path[0] == '\0') {
    return;
  }
  make_data_dir();
  if (!settings_format(&a->settings, text, sizeof(text)) ||
      !textfile_write(a->settings_path, text)) {
    app_message(a, "Could not save settings");
  }
  web_persist();
}

void app_save_scores(App *a) {
  char text[1024];
  if (a->scores_path[0] == '\0') {
    return;
  }
  make_data_dir();
  if (!highscores_format(&a->scores, text, sizeof(text)) ||
      !textfile_write(a->scores_path, text)) {
    app_message(a, "Could not save high scores");
  }
  web_persist();
}

void app_save_stats(App *a) {
  char text[512];
  if (a->stats_path[0] == '\0') {
    return;
  }
  make_data_dir();
  if (!stats_format(&a->stats, text, sizeof(text)) ||
      !textfile_write(a->stats_path, text)) {
    app_message(a, "Could not save stats");
  }
  web_persist();
}

void app_apply_settings(App *a) {
  a->assets.sfx_volume =
      (float)a->settings.sfx_volume / (float)SETTINGS_VOLUME_MAX;
  a->assets.beat_volume =
      (float)a->settings.beat_volume / (float)SETTINGS_VOLUME_MAX;
#if WEB_BUILD
  if (a->settings.fullscreen != web_is_fullscreen()) {
    web_set_fullscreen(a->settings.fullscreen);
  }
#else
  if (a->settings.fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
    ToggleBorderlessWindowed();
  }
#endif
}

static void load_saved(App *a) {
  char *text = textfile_read(a->settings_path, SAVE_FILE_MAX);
  a->settings = text != NULL ? settings_parse(text) : settings_default();
  free(text);

  text = textfile_read(a->scores_path, SAVE_FILE_MAX);
  if (text == NULL || !highscores_parse(&a->scores, text)) {
    a->scores = highscores_default();
  }
  free(text);

  text = textfile_read(a->stats_path, SAVE_FILE_MAX);
  a->stats = text != NULL ? stats_parse(text) : (Stats){0};
  free(text);
}

/* ---- Frame ---- */

/* Fits the canvas in the window, at a whole number scale when that wastes
   little room, since pixel art looks best that way. On a screen held
   upright and played by touch, the canvas goes above the touch controls
   rather than under them. */
static void layout_canvas(App *a) {
  int sw = GetScreenWidth();
  int sh = GetScreenHeight();
  float w = (float)sw;
  float h = (float)sh;
  float scale = fminf(w / VIEW_WIDTH_F, h / VIEW_HEIGHT_F);
  float whole = floorf(scale);
  if (whole >= 1.0f && whole / scale > 0.85f) {
    scale = whole;
  }
  a->scale = scale;
  float room = h;
  if (input_touch_shown() && sh > sw) {
    room = fmaxf(VIEW_HEIGHT_F * scale, h - input_touch_band(sw, sh));
  }
  a->offset = (Vector2){floorf((w - VIEW_WIDTH_F * scale) / 2),
                        floorf((room - VIEW_HEIGHT_F * scale) / 2)};
}

/* Faint dark lines between the canvas rows, like an arcade monitor, and a
   darkened edge. */
static void draw_scanlines(const App *a) {
  float line = fmaxf(1.0f, floorf(a->scale / 3.0f));
  for (int y = 0; y < VIEW_HEIGHT; y++) {
    DrawRectangle(
        (int)a->offset.x, (int)(a->offset.y + (float)(y + 1) * a->scale - line),
        (int)(VIEW_WIDTH_F * a->scale), (int)line, (Color){0, 0, 0, 46});
  }
  int vw = (int)(VIEW_WIDTH_F * a->scale);
  int vh = (int)(VIEW_HEIGHT_F * a->scale);
  int edge = vw / 10;
  Color dark = {0, 0, 0, 90};
  Color clear = {0, 0, 0, 0};
  int x = (int)a->offset.x;
  int y = (int)a->offset.y;
  DrawRectangleGradientH(x, y, edge, vh, dark, clear);
  DrawRectangleGradientH(x + vw - edge, y, edge, vh, clear, dark);
  DrawRectangleGradientV(x, y, vw, edge / 2, dark, clear);
  DrawRectangleGradientV(x, y + vh - edge / 2, vw, edge / 2, clear, dark);
}

static void draw_message(App *a) {
  if (a->message_time <= 0.0f) {
    return;
  }
  float w = ui_text_width(a->message, 20) + 60.0f;
  Rectangle r = {floorf((UI_WIDTH_F - w) / 2), UI_HEIGHT_F - 120.0f, w, 57.0f};
  ui_frame(&a->assets, TEX_PANEL, r);
  ui_text_centered(a->message, UI_WIDTH_F / 2.0f, r.y + 19.0f, 20, UI_INK);
}

/* Whether a wave is being played with nothing over it, which is when the
   touch controls show and work. Menus and overlays are tapped instead. */
static bool touch_playing(const App *a) {
  return a->screen == SCREEN_PLAY && a->play.overlay == OVERLAY_NONE &&
         !a->autoplay;
}

static void frame(App *a, bool capturing) {
  input_enable_touch(touch_playing(a));
  input_update(a->dt);
  layout_canvas(a);
  ui_track_press(a);
  a->time += a->dt;
  a->message_time -= a->dt;
  a->hovering = false;

  if (IsKeyPressed(KEY_F11) ||
      (IsKeyPressed(KEY_ENTER) &&
       (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)))) {
    a->settings.fullscreen = !a->settings.fullscreen;
    app_apply_settings(a);
    app_save_settings(a);
  }

  bool playing = a->screen == SCREEN_PLAY;
  if (playing) {
    play_update(a);
  } else {
    menus_update(a);
  }
  playing = a->screen == SCREEN_PLAY;

  BeginTextureMode(a->canvas);
  ClearBackground(BLACK);
  if (playing) {
    play_draw(a);
  } else {
    menus_draw(a);
  }
  EndTextureMode();

  BeginDrawing();
  ClearBackground((Color){6, 6, 16, 255});
  Vector2 shake = fx_shake_offset(&a->fx, a->time);
  Texture2D canvas = a->canvas.texture;
  DrawTexturePro(canvas,
                 (Rectangle){0, 0, (float)canvas.width, -(float)canvas.height},
                 (Rectangle){a->offset.x + shake.x * a->scale,
                             a->offset.y + shake.y * a->scale,
                             (float)canvas.width * a->scale,
                             (float)canvas.height * a->scale},
                 (Vector2){0, 0}, 0, WHITE);
  if (a->settings.scanlines) {
    draw_scanlines(a);
  }

  ui_begin(a);
  if (playing) {
    play_draw_ui(a);
  } else {
    menus_draw_ui(a);
  }
  draw_message(a);
  bool menu_open = !playing || a->play.overlay != OVERLAY_NONE;
#ifdef SPACEINVADERS_CAPTURE
  ui_cursor(a, menu_open && (!capturing || capture_cursor()));
#elif WEB_BUILD
  ui_cursor(a, menu_open && web_cursor_on_page());
#else
  ui_cursor(a, menu_open && IsCursorOnScreen());
#endif
  ui_end();
  if (touch_playing(a) && input_touch_shown()) {
    ui_touch_controls();
  }

#ifdef SPACEINVADERS_CAPTURE
  if (capturing) {
    capture_frame();
  }
#else
  (void)capturing;
#endif
  EndDrawing();
}

/* ---- The browser ---- */

#if WEB_BUILD
/* Sharper than this costs a phone more than it shows. */
static const double WEB_MAX_PIXEL_RATIO = 2.0;

/* Fits the canvas to the browser window, drawn at the screen's own pixels
   (up to WEB_MAX_PIXEL_RATIO per page pixel) so the pixel art stays crisp
   on a phone, and shown at the window's size in page pixels. raylib's
   touch positions and GLFW's mouse positions both allow for the
   difference. The size goes to raylib through GLFW, which otherwise goes
   on scaling mouse positions by the window size it last knew; raylib's
   own resize handler resets the canvas to page pixels, which the next
   frame puts right. */
static void sync_window_size(void) {
  static int synced_w = 0;
  static int synced_h = 0;
  static int synced_view_w = 0;
  static int synced_view_h = 0;

  int view_w = web_view_width();
  int view_h = web_view_height();
  if (view_w <= 0 || view_h <= 0) {
    return;
  }

  double ratio = web_pixel_ratio();
  if (ratio < 1.0) {
    ratio = 1.0;
  } else if (ratio > WEB_MAX_PIXEL_RATIO) {
    ratio = WEB_MAX_PIXEL_RATIO;
  }
  int w = (int)(view_w * ratio + 0.5);
  int h = (int)(view_h * ratio + 0.5);

  if (w == synced_w && h == synced_h && view_w == synced_view_w &&
      view_h == synced_view_h && w == GetScreenWidth() &&
      h == GetScreenHeight()) {
    return;
  }

  SetWindowSize(w, h);
  /* After SetWindowSize, which clears the canvas's CSS size. */
  web_show_canvas(view_w, view_h);
  input_set_touch_scale((float)w / (float)view_w);
  synced_w = w;
  synced_h = h;
  synced_view_w = view_w;
  synced_view_h = view_h;
}

/* One frame of the browser build, which waits for the saved files to load
   from the browser's storage before it starts. */
static void web_frame(void *arg) {
  static bool started = false;
  static bool was_fullscreen = false;
  App *a = arg;

  sync_window_size();

  if (!started) {
    if (!web_storage_is_ready()) {
      BeginDrawing();
      ClearBackground((Color){6, 6, 16, 255});
      EndDrawing();
      return;
    }
    load_saved(a);
    /* A page may only go fullscreen when the player asks. */
    a->settings.fullscreen = false;
    app_apply_settings(a);
    started = true;
  }

  /* Escape leaves fullscreen without the game seeing it, and the browser
     may refuse to go fullscreen at all. */
  bool fullscreen = web_is_fullscreen();
  if ((was_fullscreen && !fullscreen) || web_fullscreen_refused()) {
    a->settings.fullscreen = false;
  }
  was_fullscreen = fullscreen;

  a->dt = fminf(GetFrameTime(), 0.1f);
  frame(a, false);
}
#endif

/* ---- Start up ---- */

#if !WEB_BUILD
static void set_icon(void) {
  Image sheet = LoadImageFromMemory(".png", ASSET_ALIENS_PNG,
                                    (int)sizeof(ASSET_ALIENS_PNG));
  ImageFormat(&sheet, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
  /* A crab from the idle row, centred in a square. */
  Image icon = ImageFromImage(sheet, (Rectangle){8, 128, 16, 16});
  ImageResizeNN(&icon, 64, 64);
  SetWindowIcon(icon);
  UnloadImage(icon);
  UnloadImage(sheet);
}
#endif

static void usage(void) {
  fprintf(stderr, "usage: spaceinvaders [--wave N] [--version]\n");
#ifdef SPACEINVADERS_CAPTURE
  fprintf(stderr, "       spaceinvaders [--wave N] --capture SCRIPT\n");
#endif
}

typedef struct {
  int wave;
  const char *capture;
  bool version;
} Options;

static bool parse_args(int argc, char **argv, Options *o) {
  *o = (Options){.wave = 0};
  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
#ifdef SPACEINVADERS_CAPTURE
    if (strcmp(arg, "--capture") == 0 && i + 1 < argc) {
      o->capture = argv[++i];
      continue;
    }
#endif
    if (strcmp(arg, "--version") == 0) {
      o->version = true;
      continue;
    }
    if (strcmp(arg, "--wave") == 0 && i + 1 < argc) {
      char *end;
      long n = strtol(argv[++i], &end, 10);
      if (*end != '\0' || n < 1 || n > 99) {
        fprintf(stderr, "spaceinvaders: the wave must be 1 to 99\n");
        return false;
      }
      o->wave = (int)n;
      continue;
    }
    return false;
  }
  return true;
}

#ifdef SPACEINVADERS_CAPTURE
/* Commands for capture scripts that need the game:
     screen menu|scores|help|settings|controls|access  switch screen
     play WAVE                          start a game at a wave
     autoplay on|off                    let the computer play
     score N                            set the score
     combo N                            set the hits in a row
     power rapid|spread|shield|life     give the player a power-up
     overlay pause|none                 open or close the pause menu
     kill                               destroy every alien
     touch                              show the touch controls
     gameover                           end the game now
     newscore NAME SCORE WAVE           add a high score and highlight it
     stats GAMES BEST SCORE ALIENS UFOS BOSSES SHOTS HITS SECONDS COMBO
                                        set the lasting stats */
static bool capture_command(const char *command, const char *args) {
  if (strcmp(command, "screen") == 0) {
    app.screen = strcmp(args, "scores") == 0     ? SCREEN_SCORES
                 : strcmp(args, "help") == 0     ? SCREEN_HELP
                 : strcmp(args, "settings") == 0 ? SCREEN_SETTINGS
                 : strcmp(args, "controls") == 0 ? SCREEN_CONTROLS
                 : strcmp(args, "access") == 0   ? SCREEN_ACCESS
                                                 : SCREEN_MENU;
    app.settings_from = SCREEN_MENU;
    return true;
  }
  if (strcmp(command, "play") == 0) {
    play_start(&app, atoi(args));
    return true;
  }
  if (strcmp(command, "autoplay") == 0) {
    app.autoplay = strcmp(args, "on") == 0;
    return true;
  }
  if (strcmp(command, "combo") == 0) {
    app.game.combo = atoi(args);
    return true;
  }
  if (strcmp(command, "score") == 0) {
    app.game.score = atoi(args);
    app.game.next_life_score =
        (app.game.score / EXTRA_LIFE_EVERY + 1) * EXTRA_LIFE_EVERY;
    return true;
  }
  if (strcmp(command, "power") == 0) {
    static const char *const NAMES[POWER_COUNT] = {"rapid", "spread", "shield",
                                                   "life"};
    for (int i = 0; i < POWER_COUNT; i++) {
      if (strcmp(args, NAMES[i]) == 0) {
        game_give_power(&app.game, (PowerKind)i);
        return true;
      }
    }
    return false;
  }
  if (strcmp(command, "overlay") == 0) {
    app.play.overlay =
        strcmp(args, "pause") == 0 ? OVERLAY_PAUSE : OVERLAY_NONE;
    app.play.cursor = 0;
    return true;
  }
  if (strcmp(command, "kill") == 0) {
    game_kill_all_aliens(&app.game);
    return true;
  }
  if (strcmp(command, "touch") == 0) {
    input_assume_touch();
    return true;
  }
  if (strcmp(command, "gameover") == 0) {
    /* The last ship is lost on the next update. */
    app.game.player.lives = 0;
    app.game.player.dead_timer = 0.001f;
    return true;
  }
  if (strcmp(command, "newscore") == 0) {
    char name[8];
    int score;
    int wave;
    if (sscanf(args, "%7s %d %d", name, &score, &wave) != 3) {
      return false;
    }
    app.new_rank =
        highscores_insert(&app.scores, name, score, wave, DIFFICULTY_NORMAL);
    return true;
  }
  if (strcmp(command, "stats") == 0) {
    Stats *st = &app.stats;
    return sscanf(args, "%d %d %d %d %d %d %d %d %d %d", &st->games,
                  &st->best_wave, &st->total_score, &st->aliens,
                  &st->motherships, &st->bosses, &st->shots, &st->hits,
                  &st->seconds, &st->best_combo) == 10;
  }
  return false;
}
#endif

int main(int argc, char **argv) {
  Options options;
  if (!parse_args(argc, argv, &options)) {
    usage();
    return EXIT_FAILURE;
  }
  if (options.version) {
    printf("spaceinvaders %s\n", SPACEINVADERS_VERSION);
    return EXIT_SUCCESS;
  }

  /* Recordings start fresh, play the same way each time and save
     nothing. */
  if (options.capture == NULL) {
    make_paths(&app);
#if WEB_BUILD
    /* The saved files load from the browser's storage once the game runs;
       see web_frame. */
    app.settings = settings_default();
    app.scores = highscores_default();
#else
    load_saved(&app);
#endif
  } else {
    app.settings = settings_default();
    app.scores = highscores_default();
    app.fixed_seed = true;
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
  SetTraceLogLevel(LOG_WARNING);
  InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Void Invaders");
  SetExitKey(KEY_NULL);
#if !WEB_BUILD
  /* In the browser the canvas fills the page, and raylib would keep it at
     least this size, so on a phone it would run off the screen. The game
     fits any size. */
  SetWindowMinSize(MIN_WIDTH, MIN_HEIGHT);
  /* The game draws its own cursor. In the browser, HideCursor locks the
     pointer and freezes the mouse position, so the page hides it
     instead. */
  HideCursor();
  /* The page has its own icon. */
  set_icon();
  /* In the browser, frames follow the display's own rate. */
  int hz = GetMonitorRefreshRate(GetCurrentMonitor());
  SetTargetFPS(hz > 0 ? hz : 60);
#endif

  input_use_settings(&app.settings);
  ui_use_settings(&app.settings);
  app.canvas = LoadRenderTexture(VIEW_WIDTH, VIEW_HEIGHT);
  SetTextureFilter(app.canvas.texture, TEXTURE_FILTER_POINT);
  assets_load(&app.assets);
  app_apply_settings(&app);
  menus_init(&app);
  app.screen = SCREEN_MENU;
  if (options.wave > 0) {
    play_start(&app, options.wave);
  }

#ifdef SPACEINVADERS_CAPTURE
  if (options.capture != NULL &&
      !capture_start(options.capture, capture_command)) {
    return EXIT_FAILURE;
  }
#endif

#if WEB_BUILD
  /* The browser runs the frames; main returns, and the game keeps
     going. */
  web_init();
  if (web_touch_screen()) {
    input_assume_touch();
  }
  emscripten_set_main_loop_arg(web_frame, &app, 0, true);
  return EXIT_SUCCESS;
#else
  while (!app.quit && !WindowShouldClose()) {
    app.dt = fminf(GetFrameTime(), 0.1f);
#ifdef SPACEINVADERS_CAPTURE
    if (options.capture != NULL && !capture_step(&app.dt)) {
      break;
    }
#endif
    frame(&app, options.capture != NULL);
  }

  /* A game left by closing the window still counts. */
  bool in_game =
      app.screen == SCREEN_PLAY ||
      ((app.screen == SCREEN_SETTINGS || app.screen == SCREEN_CONTROLS ||
        app.screen == SCREEN_ACCESS) &&
       app.settings_from == SCREEN_PLAY);
  if (in_game) {
    play_leave(&app);
  }

  UnloadRenderTexture(app.canvas);
  assets_unload(&app.assets);
  CloseWindow();
  return EXIT_SUCCESS;
#endif
}
