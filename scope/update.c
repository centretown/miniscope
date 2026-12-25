#include "update.h"
#include "../log/log.h"
#include <raylib.h>
#include <raymath.h>

gui_cmd check_keys() {
  int key = GetKeyPressed();
  if (!key) {
    return GUI_CMD_NONE;
  }
  int cmd = GUI_CMD_NONE;
  switch (key) {
  case KEY_HOME:
    return GUI_CMD_HOME;
  case KEY_END:
    return GUI_CMD_END;
  case KEY_RIGHT:
    return GUI_CMD_RIGHT;
  case KEY_LEFT:
    return GUI_CMD_LEFT;
  case KEY_UP:
    return GUI_CMD_UP;
  case KEY_DOWN:
    return GUI_CMD_DOWN;
  }
  return GUI_CMD_NONE;
}

gui_cmd check_pad() {
  if (!IsGamepadAvailable(0))
    return GUI_CMD_NONE;
  if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))
    return GUI_CMD_RIGHT;
  if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT))
    return GUI_CMD_LEFT;
  if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_UP))
    return GUI_CMD_UP;
  if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))
    return GUI_CMD_DOWN;
  return GUI_CMD_NONE;
}

void update_state(gui_state *state) {
  state->renderSize = //
      (Vector2){.x = (float)(GetRenderWidth()),
                .y = (float)(GetRenderHeight())};

  state->destination = //
      (Rectangle){.x = 0,
                  .y = 0,
                  .width = state->renderSize.x,
                  .height = state->renderSize.y};

  state->mouseScroll = GetMouseWheelMove();
  Vector2 lastMousePosition = state->mousePosition;
  state->mousePosition = GetMousePosition();
  gui_cmd cmd = check_keys();
  if (cmd == GUI_CMD_NONE) {
    cmd = check_pad();
  }
  if (state->mouseDown) {
    if (IsMouseButtonUp(MOUSE_BUTTON_LEFT)) {
      state->mouseDown = false;
      // state.zoomPosition = ScreenToTexture(state, state.mousePosition);
    } else if (Vector2Equals(lastMousePosition, state->mousePosition)) {
      print_log(DEV_LOG_INFO, "MousePosition last=current=%f",
                lastMousePosition.x, lastMousePosition.y);
      // log.Print("MousePosition last,current", lastMousePosition,
      // state.mousePosition) state.zoomPosition += rl.Vector2Scale(
      // 	rl.Vector2Subtract(state.mousePosition, lastMousePosition),
    }
  } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    state->mouseDown = true;
  }
}
