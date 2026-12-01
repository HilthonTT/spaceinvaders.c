#ifndef SPACEINVADERS_MENUS_H
#define SPACEINVADERS_MENUS_H

#include "app.h"

/* The main menu, high scores, how to play and settings screens, over a
   game that plays itself. */

void menus_init(App *app);

void menus_update(App *app);

/* The backdrop, on the canvas. */
void menus_draw(const App *app);

/* The screens, on the UI layer. */
void menus_draw_ui(App *app);

#endif
