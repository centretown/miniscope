#pragma once
#include <raylib.h>
typedef enum : int {
  GUI_CMD_NONE,
  GUI_CMD_HOME,
  GUI_CMD_END,
  GUI_CMD_RIGHT,
  GUI_CMD_LEFT,
  GUI_CMD_UP,
  GUI_CMD_DOWN,
} gui_cmd;

gui_cmd check_keys();
gui_cmd check_pad();

typedef struct {
  Image image;
  Texture texture;
} gui_captured;

typedef struct {
  gui_captured captured;
  Vector2 renderSize;
  bool mouseDown;
  Vector2 mousePosition;
  Vector2 zoomPosition;
  float mouseScroll;
  Rectangle view;
  Rectangle destination;
  float scale;
  float step;
  gui_cmd smd;
} gui_state;

void update_state(gui_state*state);
