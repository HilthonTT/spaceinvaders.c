#include "menus_internal.h"

#include "input.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* The key bindings: four slots for each of moving left and right, firing
   and pausing. */

/* Rows of the screen: one per binding, then two buttons. */
enum {
  CONTROLS_RESET = BIND_COUNT,
  CONTROLS_BACK,
  CONTROLS_COUNT,
};

static const Rectangle CONTROLS_PANEL = {UI_WIDTH_F / 2.0f - 390.0f, 60.0f,
                                         780.0f, 600.0f};

static Rectangle binding_row(int i) {
  Rectangle p = CONTROLS_PANEL;
  return (Rectangle){p.x + 30.0f, p.y + 70.0f + (float)i * 70.0f,
                     p.width - 60.0f, 58.0f};
}

static Rectangle key_slot(int row, int slot) {
  Rectangle r = binding_row(row);
  const float w = 117.0f;
  const float gap = 12.0f;
  float x =
      r.x + r.width - 9.0f - (float)(SETTINGS_KEYS - slot) * (w + gap) + gap;
  return (Rectangle){x, r.y + 6.0f, w, 46.0f};
}

static Rectangle reset_button(void) {
  return (Rectangle){UI_WIDTH_F / 2.0f - 180.0f, CONTROLS_PANEL.y + 432.0f,
                     360.0f, 56.0f};
}

static void controls_changed(App *a) {
  app_save_settings(a);
  assets_play(&a->assets, SFX_UI_SELECT);
}

void controls_open(App *a) {
  a->controls_cursor = 0;
  a->controls_slot = 0;
  a->rebinding = false;
  a->screen = SCREEN_CONTROLS;
}

static void leave_controls(App *a) {
  a->rebinding = false;
  settings_return_to_controls(a);
}

/* Binds the next key pressed to the selected slot. Escape, the gamepad's
   Back button or a click elsewhere cancels. */
static void read_rebind(App *a) {
  int key = input_key_pressed();
  if (key == 0) {
    if (input_pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
      assets_play(&a->assets, SFX_UI_BACK);
      a->rebinding = false;
    } else if (input_click_pressed()) {
      a->rebinding = false;
    }
    return;
  }
  if (key == KEY_ESCAPE) {
    assets_play(&a->assets, SFX_UI_BACK);
    a->rebinding = false;
    return;
  }
  if (input_key_reserved(key)) {
    char text[MESSAGE_MAX];
    snprintf(text, sizeof(text), "%s is kept for the menus",
             input_key_name(key));
    app_message(a, text);
    assets_play(&a->assets, SFX_UI_BACK);
    return;
  }

  Binding binding = (Binding)a->controls_cursor;
  int before = settings_binding_for(&a->settings, key);
  settings_bind(&a->settings, binding, a->controls_slot, key);
  if (before >= 0 && before != (int)binding) {
    char text[MESSAGE_MAX];
    snprintf(text, sizeof(text), "%s moved from %s", input_key_name(key),
             input_binding_label((Binding)before));
    app_message(a, text);
  }
  a->rebinding = false;
  controls_changed(a);
}

void controls_update(App *a) {
  if (a->rebinding) {
    read_rebind(a);
    return;
  }

  int *cursor = &a->controls_cursor;
  menus_move_cursor(a, cursor, CONTROLS_COUNT);

  if (input_pressed(ACTION_BACK) ||
      ui_clicked(a, menus_back_button(CONTROLS_PANEL)) ||
      (*cursor == CONTROLS_BACK && input_pressed(ACTION_CONFIRM))) {
    leave_controls(a);
    return;
  }

  if (ui_clicked(a, reset_button()) ||
      (*cursor == CONTROLS_RESET && input_pressed(ACTION_CONFIRM))) {
    Settings defaults = settings_default();
    memcpy(a->settings.keys, defaults.keys, sizeof(KeyBindings));
    controls_changed(a);
    app_message(a, "Keys reset to the defaults");
    return;
  }

  for (int row = 0; row < BIND_COUNT; row++) {
    for (int slot = 0; slot < SETTINGS_KEYS; slot++) {
      if (ui_clicked(a, key_slot(row, slot))) {
        *cursor = row;
        a->controls_slot = slot;
        a->rebinding = true;
        assets_play(&a->assets, SFX_UI_SELECT);
        return;
      }
    }
  }

  if (*cursor >= BIND_COUNT) {
    return;
  }
  if (input_pressed(ACTION_LEFT) && a->controls_slot > 0) {
    a->controls_slot--;
    assets_play(&a->assets, SFX_UI_MOVE);
  } else if (input_pressed(ACTION_RIGHT) &&
             a->controls_slot < SETTINGS_KEYS - 1) {
    a->controls_slot++;
    assets_play(&a->assets, SFX_UI_MOVE);
  } else if (input_pressed(ACTION_CONFIRM)) {
    a->rebinding = true;
    assets_play(&a->assets, SFX_UI_SELECT);
  } else if (IsKeyPressed(KEY_DELETE)) {
    settings_bind(&a->settings, (Binding)*cursor, a->controls_slot, 0);
    controls_changed(a);
  }
}

void controls_draw(App *a) {
  const Assets *s = &a->assets;
  Rectangle p = CONTROLS_PANEL;
  if (a->settings_from == SCREEN_PLAY) {
    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, (Color){4, 4, 16, 160});
  }
  ui_header_panel(s, p, "CONTROLS");

  Vector2 mouse = ui_mouse(a);
  bool pointing = input_device() == DEVICE_MOUSE;
  for (int row = 0; row < BIND_COUNT; row++) {
    Rectangle r = binding_row(row);
    bool selected = a->controls_cursor == row;
    if (selected) {
      DrawRectangleRec(r, (Color){226, 102, 91, 60});
      DrawRectangleLinesEx(r, 3.0f, (Color){226, 102, 91, 255});
    }
    ui_text(input_binding_label((Binding)row), r.x + 21.0f, r.y + 15.0f, 30,
            selected ? UI_INK : UI_INK_DIM);

    for (int slot = 0; slot < SETTINGS_KEYS; slot++) {
      Rectangle k = key_slot(row, slot);
      bool here = selected && a->controls_slot == slot;
      bool hover = pointing && CheckCollisionPointRec(mouse, k);
      if (hover) {
        a->hovering = true;
      }
      bool waiting = here && a->rebinding;
      DrawRectangleRec(k, (Color){81, 95, 107, 255});
      DrawRectangleRec((Rectangle){k.x + 3, k.y + 3, k.width - 6, k.height - 6},
                       waiting ? (Color){90, 40, 44, 255}
                               : (Color){14, 16, 30, 255});
      if (here || hover) {
        DrawRectangleLinesEx(k, 3.0f, waiting ? UI_ACCENT : UI_INK);
      }
      int key = a->settings.keys[row][slot];
      const char *name = waiting    ? (ui_blink(a->time, 1.5f) ? "Press" : "")
                         : key != 0 ? input_key_name(key)
                                    : "-";
      ui_text_centered(name, k.x + k.width / 2, k.y + 13.0f, 20,
                       waiting    ? UI_ACCENT
                       : key != 0 ? UI_INK
                                  : UI_INK_DIM);
    }
  }

  ui_text_centered("Escape always pauses. Enter, F11, Backspace and",
                   p.x + p.width / 2, p.y + 356.0f, 20, UI_INK_DIM);
  ui_text_centered("Delete stay with the menus. Delete clears a key.",
                   p.x + p.width / 2, p.y + 384.0f, 20, UI_INK_DIM);

  if (ui_button(a, "Reset to defaults", reset_button(),
                a->controls_cursor == CONTROLS_RESET)) {
    a->controls_cursor = CONTROLS_RESET;
  }
  if (ui_button(a, "Back", menus_back_button(p),
                a->controls_cursor == CONTROLS_BACK)) {
    a->controls_cursor = CONTROLS_BACK;
  }

  if (a->rebinding) {
    static const Prompt PROMPTS[] = {PROMPT_BACK};
    static const char *const HINTS[] = {"Press a key to bind, or cancel"};
    ui_hints(s, PROMPTS, HINTS, 1, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
  } else {
    static const Prompt PROMPTS[] = {PROMPT_NAVIGATE, PROMPT_ADJUST,
                                     PROMPT_CONFIRM, PROMPT_BACK};
    static const char *const HINTS[] = {"Choose", "Slot", "Bind", "Back"};
    ui_hints(s, PROMPTS, HINTS, 4, UI_WIDTH_F / 2.0f, 672.0f, 36.0f, UI_WHITE);
  }
}
