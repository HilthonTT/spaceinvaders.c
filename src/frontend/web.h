#ifndef SPACEINVADERS_WEB_H
#define SPACEINVADERS_WEB_H

/* Browser support for the web build. In other builds web_init does
   nothing, the storage is ready at once and the rest do nothing or report
   no browser. The browser side lives in web/library.js. */

#include <stdbool.h>

#if defined(__EMSCRIPTEN__)
#define WEB_BUILD 1
#else
#define WEB_BUILD 0
#endif

/* Mounts the browser's storage over the data folder and starts loading it;
   web_storage_is_ready says when it has. */
void web_init(void);

/* True once saved files can be read from the data folder. */
bool web_storage_is_ready(void);

/* Writes the data folder through to the browser's storage, so that what
   was saved there survives a reload. */
void web_persist(void);

/* Whether the page is shown fullscreen. The player can leave fullscreen
   with Escape without the game knowing, so this asks the browser. */
bool web_is_fullscreen(void);

/* Shows the page fullscreen, or leaves fullscreen. */
void web_set_fullscreen(bool on);

/* Whether the browser refused a request to go fullscreen since the last
   call. */
bool web_fullscreen_refused(void);

/* Whether the mouse pointer is over the page. raylib only learns this when
   the pointer enters the page, which it never does if it was already there
   when the page loaded. */
bool web_cursor_on_page(void);

/* The fingers on the screen: how many, and where each is in window
   pixels. None outside the browser. */
int web_touch_count(void);
float web_touch_x(int i);
float web_touch_y(int i);

/* Whether the browser's main pointer is a finger, as on a phone or
   tablet. */
bool web_touch_screen(void);

/* How many taps since the last call were so quick that the finger went
   down and up between two frames. */
int web_take_quick_taps(void);

#if WEB_BUILD
/* The size of the browser window's inside, in CSS pixels, and how many
   screen pixels make one CSS pixel. */
int web_view_width(void);
int web_view_height(void);
double web_pixel_ratio(void);

/* Shows the canvas at this size in CSS pixels, whatever size it is drawn
   at. */
void web_show_canvas(int width, int height);

/* Called by the browser side once the saved files have loaded, or failed
   to. */
void web_storage_ready(void);
#endif

#endif
