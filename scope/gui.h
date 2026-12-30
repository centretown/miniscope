#pragma once
#include "../vendor/clay.h"
#include "clay_renderer_raylib.h"

#include "../device/process.h"
#include "update.h"
#include <raylib.h>
#include <stddef.h>
#include <sys/types.h>

typedef struct {
  intptr_t offset;
  intptr_t memory;
} ClayVideoDemo_Arena;

typedef enum {
  COMMON_BUTTON,
  TOGGLE_BUTTON,
} button_type;

typedef struct {
  Clay_String text;
  Clay_String on_text;
  bool pressed;
  bool clicked;
  bool turned_on;
} ui_button;

typedef struct ui_data {
  int32_t selected_camera;
  float yOffset;
  ClayVideoDemo_Arena frameArena;

  bool show_captured;
  info_list device_list;
  gui_captured captured;
  Rectangle capture_source;
  Rectangle capture_destination;

  size_t button_count;
  ui_button *buttons;
} ui_data;

typedef enum {
  PAUSE_PLAY_BUTTON,
  RECORD_STOP_BUTTON,
  SNAP_SHOT_BUTTON,
  HEADER_BUTTON_COUNT,
} HEADER_BUTTONS;

int capture_image(Device *device, gui_captured *captured);
int run_gui(Device *device);
void free_device_image(void);

Clay_RenderCommandArray ui_update_layout(ui_data *data);
void render_header_button(ui_data *data, ui_button *button);
void render_dropdown_menu_item(Clay_String text);
void list_cameras(ui_data *data);
void draw_captured(ui_data *data);
