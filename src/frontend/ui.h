#ifndef SPACEINVADERS_UI_H
#define SPACEINVADERS_UI_H

/* Drawing happens in two layers:

   - the pixel canvas (VIEW_WIDTH by VIEW_HEIGHT) holds the world, drawn
     with the pixel art sheets and scaled up to the window;
   - the UI layer (UI_WIDTH by UI_HEIGHT units) lies exactly over it but is
     drawn at window resolution, for the HUD and menus.

   A canvas pixel is UI_SCALE units, and the pixel art UI pack is drawn at
   that same scale, so its pixels line up with the game's. Text uses
   raylib's built-in pixel font at multiples of its 10 pixel size. */

#include "app.h"

#include <raylib.h>
#include <stdbool.h>

#define UI_SCALE_F ((float)UI_SCALE)

#define UI_WHITE ((Color){255, 255, 255, 255})
#define UI_DIM ((Color){168, 182, 210, 255})
#define UI_SHADOW ((Color){10, 12, 30, 220})
#define UI_ACCENT ((Color){255, 214, 92, 255})
#define UI_CYAN ((Color){110, 214, 255, 255})
/* Green and red, or blue and orange in colour-blind mode. */
#define UI_GREEN (ui_palette()->green)
#define UI_RED (ui_palette()->red)
/* Text on the dark panels. */
#define UI_INK ((Color){236, 240, 250, 255})
#define UI_INK_DIM ((Color){140, 162, 190, 255})
/* Text on the light slate buttons. */
#define UI_BUTTON_INK ((Color){34, 38, 58, 255})

/* Fill colours for ui_bar, from the UI pack's palette. */
#define UI_BAR_RED (ui_palette()->bar_red)
#define UI_BAR_BLUE ((Color){86, 168, 236, 255})
#define UI_BAR_GREEN (ui_palette()->bar_green)
#define UI_BAR_YELLOW ((Color){242, 190, 60, 255})

/* The colours that colour-blind mode changes. */
typedef struct {
  Color green;
  Color red;
  Color bar_green;
  Color bar_red;
  /* An armoured alien with its armour cracked. */
  Color cracked;
} UiPalette;

/* The settings that change how things are drawn: colour-blind mode,
   reduced flashing and outlined shots. The pointer is kept, so later
   changes apply at once; NULL draws with the defaults. */
void ui_use_settings(const Settings *settings);

/* The settings in use, or the defaults. */
const Settings *ui_settings(void);

const UiPalette *ui_palette(void);

/* Whether a blink at hz times a second is lit at time: always, with
   reduced flashing. */
bool ui_blink(float time, float hz);

typedef enum {
  PROMPT_MOVE,
  PROMPT_FIRE,
  PROMPT_PAUSE,
  PROMPT_CONFIRM,
  PROMPT_BACK,
  PROMPT_NAVIGATE,
  PROMPT_ADJUST,
} Prompt;

/* Text sizes are rounded to a multiple of 10 so the pixel font stays
   sharp. */
float ui_text_width(const char *text, float size);

/* Text with its top-left at (x, y). Light text gets a pixel drop
   shadow. */
void ui_text(const char *text, float x, float y, float size, Color color);

void ui_text_centered(const char *text, float cx, float y, float size,
                      Color color);

void ui_text_right(const char *text, float right, float y, float size,
                   Color color);

/* Starts and ends drawing in the UI layer. */
void ui_begin(const App *app);
void ui_end(void);

/* The mouse in UI units. */
Vector2 ui_mouse(const App *app);

/* A UI pack tile stretched over rect as a nine-patch, at the canvas's
   pixel scale: TEX_PANEL, TEX_BUTTON or TEX_BUTTON_LIT. */
void ui_frame(const Assets *assets, Tex texture, Rectangle rect);

/* A dark riveted panel. */
void ui_panel(const Assets *assets, Rectangle rect);

/* A panel with a red ribbon across its top holding a title. */
void ui_header_panel(const Assets *assets, Rectangle rect, const char *title);

/* A ribbon centred on cx with its top at y, holding text. It is 78 units
   tall. */
void ui_ribbon(const Assets *assets, const char *text, float cx, float y);

/* A button; selected ones are lit red. Returns true when the mouse is over
   it, and marks the pointer as hovering. */
bool ui_button(App *app, const char *label, Rectangle rect, bool selected);

/* True when the left mouse button was released over rect this frame,
   having been pressed over it too. */
bool ui_clicked(const App *app, Rectangle rect);

/* Notes where a click or tap starts, so ui_clicked only takes one that
   starts and ends on the same thing. Call once a frame, after
   input_update. */
void ui_track_press(const App *app);

/* A pixel arrow pointing left (dir -1), right (1), up (-2) or down (2),
   centred on (cx, cy). */
void ui_arrow(float cx, float cy, int dir, Color color);

/* A pixel gauge filled to fraction (0 to 1) with color. */
void ui_bar(Rectangle rect, float fraction, Color color);

/* A pixel art sprite from a sheet, scale UI units per sprite pixel. */
void ui_sprite(const Assets *assets, Tex sheet, Rectangle source, float x,
               float y, float scale, Color tint);

/* Draws a texture fitted into a size by size square. */
void ui_icon(const Assets *assets, Tex texture, float x, float y, float size);

/* The prompt icons for prompt, as keys or gamepad buttons depending on
   what was used last, each size units square. Returns the width drawn. */
float ui_prompt(const Assets *assets, Prompt prompt, float x, float y,
                float size);

/* A prompt followed by a label. Returns the width drawn. */
float ui_hint(const Assets *assets, Prompt prompt, const char *label, float x,
              float y, float size, Color color);

float ui_hint_width(Prompt prompt, const char *label, float size);

/* A row of hints centred on cx. */
void ui_hints(const Assets *assets, const Prompt *prompts,
              const char *const *labels, int count, float cx, float y,
              float size, Color color);

/* The mouse pointer, when the mouse is in use. */
void ui_cursor(const App *app, bool show);

/* The touch controls, over the whole window, outside the UI layer. */
void ui_touch_controls(void);

#endif
