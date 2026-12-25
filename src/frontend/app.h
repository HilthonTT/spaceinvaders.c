#ifndef SPACEINVADERS_APP_H
#define SPACEINVADERS_APP_H

#include "assets.h"
#include "fx.h"
#include "game.h"
#include "highscores.h"
#include "settings.h"
#include "stats.h"

#include <raylib.h>
#include <stdbool.h>

enum {
  /* The pixel canvas the world is drawn on, scaled up to the window. */
  VIEW_WIDTH = FIELD_WIDTH,
  VIEW_HEIGHT = FIELD_HEIGHT,
  /* UI units per canvas pixel: the UI layer is 1152 by 720 units, laid
     exactly over the canvas but drawn at window resolution. */
  UI_SCALE = 3,
  UI_WIDTH = VIEW_WIDTH * UI_SCALE,
  UI_HEIGHT = VIEW_HEIGHT * UI_SCALE,
  PATH_MAX_LEN = 1024,
  MESSAGE_MAX = 96,
};

/* The sizes as floats, for arithmetic with floats: newer compilers reject
   mixing an enum constant and a float. */
#define VIEW_WIDTH_F ((float)VIEW_WIDTH)
#define VIEW_HEIGHT_F ((float)VIEW_HEIGHT)
#define UI_WIDTH_F ((float)UI_WIDTH)
#define UI_HEIGHT_F ((float)UI_HEIGHT)

typedef enum {
  SCREEN_MENU,
  SCREEN_PLAY,
  SCREEN_SCORES,
  SCREEN_HELP,
  SCREEN_SETTINGS,
  /* The key bindings, opened from the settings. */
  SCREEN_CONTROLS,
  /* Comfort and touch options, opened from the settings. */
  SCREEN_ACCESS,
} Screen;

typedef enum {
  OVERLAY_NONE,
  OVERLAY_PAUSE,
  /* Entering initials for a new high score. */
  OVERLAY_NAME,
  OVERLAY_GAME_OVER,
} Overlay;

typedef struct {
  Overlay overlay;
  int cursor;
  /* Initials being entered, and which letter is selected. */
  char name[HIGHSCORE_NAME_LEN + 1];
  int name_pos;
  /* The rank the score will take, or -1. */
  int rank;
  /* Seconds the current overlay has been open. */
  float overlay_time;
  /* Whether the run ended with the formation landing. */
  bool invaded;
  /* The wave the run started at, which Restart and Play again keep, so a
     run started with --wave N stays practice for wave N. */
  int start_wave;
  /* Whether this game is in the lasting stats yet. */
  bool recorded;
  /* A daily run: everyone gets the same seed on the same day, at normal
     difficulty. daily_date is the day, as YYYYMMDD. */
  bool daily;
  int daily_date;
  /* Whether the daily run beat the day's best. */
  bool daily_record;
  /* Seconds the game stays frozen for, to give big hits weight. */
  float hitstop;
  /* Seconds left of the countdown after a pause, with the game still
     frozen. */
  float countdown;
} PlayState;

typedef struct {
  Assets assets;
  Settings settings;
  HighScores scores;
  Stats stats;
  /* The rank just entered, highlighted on the scores screen, or -1. */
  int new_rank;

  Game game;
  /* The game played by itself behind the menus. */
  Game demo;
  float demo_over_time;
  Fx fx;

  Screen screen;
  /* Where Back on the settings screen goes. */
  Screen settings_from;
  PlayState play;
  /* The highlighted item on each menu screen. */
  int menu_cursor;
  int settings_cursor;
  int access_cursor;
  /* The high scores screen: 0 the top ten, 1 the lasting stats. */
  int scores_page;
  /* The controls screen: the row, the key slot on it, and whether it is
     waiting for a key to bind there. */
  int controls_cursor;
  int controls_slot;
  bool rebinding;

  RenderTexture2D canvas;
  /* Window pixels per canvas pixel, and where the canvas starts. */
  float scale;
  Vector2 offset;

  float time;
  float dt;
  bool quit;
  /* Set while the mouse is over a button this frame, for the pointer. */
  bool hovering;
  /* Recordings use fixed seeds so they come out the same each time. */
  bool fixed_seed;
  /* For recordings: the computer plays the real game too. */
  bool autoplay;

  char settings_path[PATH_MAX_LEN];
  char scores_path[PATH_MAX_LEN];
  char stats_path[PATH_MAX_LEN];

  char message[MESSAGE_MAX];
  float message_time;
} App;

/* Shows a short message at the bottom of the screen. */
void app_message(App *app, const char *text);

void app_save_settings(App *app);
void app_save_scores(App *app);
void app_save_stats(App *app);

/* Applies volume and fullscreen from app->settings. */
void app_apply_settings(App *app);

/* A seed for a new game. */
unsigned app_seed(App *app);

/* Today's local date as YYYYMMDD, for the daily run. */
int app_today(void);

#endif
