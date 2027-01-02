#pragma once
#include "../vendor/clay.h"
// #include "clay_renderer_raylib.h"

#include "../device/process.h"
#include "update.h"
#include <raylib.h>
#include <stddef.h>
#include <sys/types.h>

typedef struct {
  intptr_t offset;
  intptr_t memory;
} ClayVideoDemo_Arena;

typedef struct {
  char name[64];
  Clay_String key;
  Clay_String label;
  bool pressed;
  bool selected;
  bool visible;
  bool once;
  Device device;
  bool device_on;
  gui_captured captured;
  byte_image device_image;
} ui_device_button;

typedef struct {
  Clay_String label;
  Clay_String label_on;
  bool pressed;
  bool on;
} ui_header_button;

typedef struct ui_data {
  float y_offset;
  bool show_captured;

  size_t device_button_count;
  ui_device_button *device_buttons;
  int32_t selected_device;

  info_list device_list;
  size_t header_button_count;
  ui_header_button *header_buttons;
} ui_data;

typedef enum {
  MENU_BUTTON,
  PAUSE_PLAY_BUTTON,
  RECORD_STOP_BUTTON,
  SNAP_SHOT_BUTTON,
  HEADER_BUTTON_COUNT,
} HEADER_BUTTONS;

// int capture_image(Device *device, gui_captured *captured);
int capture_image(Device *device, ui_device_button *button);
int run_gui(char *device_path, char *virtual_path);
// void free_device_image(void);
void free_device_image(ui_device_button *button);
Clay_RenderCommandArray ui_update_layout(ui_data *data);
void render_header_button(ui_data *data, ui_header_button *button);
void draw_captured(ui_data *data);
void render_camera_button(ui_data *data, int index);
// void render_camera_button(ui_data *data, ui_device_button *button, int index);
int initialize_devices(ui_data *data, char *device_path);
