#ifndef SPACEINVADERS_MENUS_INTERNAL_H
#define SPACEINVADERS_MENUS_INTERNAL_H

/* What the menu screens share: menus.c has the main menu, the game behind
   it and the dispatch, and each other screen has a file of its own. */

#include "app.h"
#include "web.h"

#include <raylib.h>
#include <stdbool.h>

/* The main menu's items. */
enum {
  MENU_PLAY,
  MENU_DAILY,
  MENU_SCORES,
  MENU_HELP,
  MENU_SETTINGS,
  MENU_QUIT,
  MENU_COUNT,
  /* A page cannot close itself, so in the browser there is no Quit. */
  MENU_SHOWN = WEB_BUILD ? MENU_QUIT : MENU_COUNT,
};

/* Goes back to the main menu with item cursor selected. */
void menus_back_to_menu(App *app, int cursor);

/* Moves a cursor through count items with up and down. Returns whether it
   moved. */
bool menus_move_cursor(App *app, int *cursor, int count);

/* A Back button at the bottom of a panel. */
Rectangle menus_back_button(Rectangle panel);

/* The colour that dims the world behind a panel. */
#define MENUS_DIM ((Color){4, 4, 16, 120})

/* menus_scores.c: the top ten, and the lasting stats on a second page. */
void scores_update(App *app);
void scores_draw(App *app);

/* menus_help.c */
void help_update(App *app);
void help_draw(App *app);

/* menus_settings.c: the settings and the accessibility screen. */
void settings_update(App *app);
void settings_draw(App *app);
void access_update(App *app);
void access_draw(App *app);

/* Opens the settings screen with the Controls row selected, coming back
   from the controls screen. */
void settings_return_to_controls(App *app);

/* menus_controls.c: the key bindings. */
void controls_open(App *app);
void controls_update(App *app);
void controls_draw(App *app);

#endif
