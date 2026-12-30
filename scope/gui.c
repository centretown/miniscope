
#include "../device/device.h"
#include "../device/process.h"
#include "../log/log.h"
#include <malloc.h>
#include <stdio.h>

// #define RAYGUI_IMPLEMENTATION
// #include "../vendor/raygui.h"
#include "../vendor/clay.h"
#include "clay_renderer_raylib.h"

#define CLAY_IMPLEMENTATION
#include "gui.h"

#include <raylib.h>
#include <signal.h>
const int FONT_ID_BODY_16 = 0;

void handle_clay_errors(Clay_ErrorData errorData) {
  print_log(DEV_LOG_ERROR, "%s", errorData.errorText.chars);
}

int run_gui(Device *device) {
  const int screenWidth = 1280;
  const int screenHeight = 720;
  const int fontsize = 36;
  Clay_Raylib_Initialize(screenWidth, screenHeight, "Miniscope",
                         FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI |
                             FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);

  uint64_t clayRequiredMemory = Clay_MinMemorySize();
  Clay_Arena clayMemory = Clay_CreateArenaWithCapacityAndMemory(
      clayRequiredMemory, malloc(clayRequiredMemory));
  Clay_Initialize(
      clayMemory,
      (Clay_Dimensions){.width = GetScreenWidth(), .height = GetScreenHeight()},
      (Clay_ErrorHandler){handle_clay_errors});

  Font fonts[1];
  fonts[FONT_ID_BODY_16] =
      LoadFontEx("../font/LiberationSans-Regular.ttf", fontsize, 0, 250);
  SetTextureFilter(fonts[FONT_ID_BODY_16].texture, TEXTURE_FILTER_BILINEAR);
  Clay_SetMeasureTextFunction(Raylib_MeasureText, fonts);
  SetTargetFPS(30);

  int listViewScrollIndex, listViewActive = 0;

  // gui_captured captured = {0};

  ui_button buttons[HEADER_BUTTON_COUNT] = {
      (ui_button){.text = CLAY_STRING("Pause"),
                  .on_text = CLAY_STRING("Play"),
                  .clicked = false},
      (ui_button){.text = CLAY_STRING("Record"),
                  .on_text = CLAY_STRING("Stop"),
                  .clicked = false},
      (ui_button){.text = CLAY_STRING("Snapshot"),
                  .on_text = CLAY_STRING("Save"),
                  .clicked = false},
  };

  ui_data data = {
      .frameArena = {.memory = (intptr_t)malloc(1024)},
      .selected_camera = 0,
      .yOffset = 0,
      .show_captured = true,
      .capture_source = {0},
      .capture_destination = {0},
      .buttons = buttons,
      .button_count = sizeof(buttons) / sizeof(buttons[0]),
  };

  float next_click_check = 0;

  int device_count = find_devices(&data.device_list);

  while (!WindowShouldClose()) {
    data.show_captured = !data.buttons[PAUSE_PLAY_BUTTON].turned_on;
    if (data.show_captured) {
      capture_image(device, &data.captured);
    }

    Clay_Dimensions dimensions = //
        (Clay_Dimensions){.width = GetScreenWidth(),
                          .height = GetScreenHeight()};
    Clay_SetLayoutDimensions(dimensions);
    Vector2 mouse_position = GetMousePosition();
    Vector2 scroll_delta = GetMouseWheelMoveV();
    Clay_SetPointerState((Clay_Vector2){mouse_position.x, mouse_position.y},
                         IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    Clay_UpdateScrollContainers(
        true, (Clay_Vector2){scroll_delta.x, scroll_delta.y}, GetFrameTime());

    Clay_RenderCommandArray renderCommands = ui_update_layout(&data);

    BeginDrawing();
    ClearBackground(BLACK);
    if (IsTextureValid(data.captured.texture)) {
      draw_captured(&data);
    }
    Clay_Raylib_Render(renderCommands, fonts);
    EndDrawing();

    if (program_should_close) {
      break;
    }
  }
  // if raised from ctrl-c this has no effect
  raise(SIGINT);

  if (IsTextureValid(data.captured.texture)) {
    UnloadTexture(data.captured.texture);
  }
  if (IsImageValid(data.captured.image)) {
    UnloadImage(data.captured.image);
  }
  UnloadFont(fonts[0]);
  // UnloadFont(fontIcon);
  // CloseWindow(); // Close window and OpenGL context
  free_info_list(&data.device_list);
  Clay_Raylib_Close();
  return 0;
}

static byte_image device_image = {0};

void free_device_image() {
  if (device_image.bytes && device_image.bytes != device_image.old_bytes) {
    free(device_image.bytes);
    device_image.bytes = NULL;
  }
  if (device_image.old_bytes) {
    free(device_image.old_bytes);
    device_image.old_bytes = NULL;
  }
}

int capture_image(Device *device, gui_captured *captured) {
  device_image.old_bytes = device_image.bytes;
  int status = device_capture_image(device, &device_image);
  if (status) {
    return -1;
  }

  if (device_image_invalid(&device_image)) {
    return -1;
  }

  static int once = 0;
  if (!once) {
    print_log(DEV_LOG_INFO, "Captured image from %s", device->path);
    once = 1;
  }

  captured->image = (Image){
      .mipmaps = 1,
      .data = device_image.bytes,
      .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8,
      .width = device_image.width,
      .height = device_image.height,
  };

  // RLAPI void UpdateTexture(Texture2D texture, const void *pixels);
  // RLAPI void UpdateTextureRec(Texture2D texture, Rectangle rec, const void
  // *pixels);
  if (IsTextureValid(captured->texture)) {
    if (device_image.old_bytes) {
      free(device_image.old_bytes);
      device_image.old_bytes = NULL;
    }
    UpdateTexture(captured->texture, device_image.bytes);
  } else {
    captured->texture = LoadTextureFromImage(captured->image);
  }
  return 0;
}

void list_cameras(ui_data *data) {
  for (int i = 0; i < data->device_list.info_count; i++) {
    char *path = data->device_list.infos[i].path;
    Clay_String str = {.chars = path,
                       .isStaticallyAllocated = true,
                       .length = sizeof(data->device_list.infos[i].path)};
    render_dropdown_menu_item(str);
  }
}

Clay_RenderCommandArray ui_update_layout(ui_data *data) {
  data->frameArena.offset = 0;
  Clay_BeginLayout();
  Clay_Sizing layoutExpand = {.width = CLAY_SIZING_GROW(0),
                              .height = CLAY_SIZING_GROW(0)};
  // Clay_Color contentBackgroundColor = {90, 90, 90, 90};
  CLAY(CLAY_ID("OuterContainer"),
       {.backgroundColor = {0},
        .layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM,
                   .sizing = layoutExpand,
                   .padding = CLAY_PADDING_ALL(0),
                   .childGap = 16}}) {
    // Child elements go inside braces
    // if (headerBarVisible){}
    CLAY(CLAY_ID("HeaderBar"),
         {.layout = //
          {.sizing = {.height = CLAY_SIZING_FIXED(60),
                      .width = CLAY_SIZING_GROW(0)},
           .padding = {16, 16, 0, 0},
           .childGap = 16,
           .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = {0},
          .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
      // Header buttons go here
      bool headerBarVisible =
          Clay_PointerOver(Clay_GetElementId(CLAY_STRING("HeaderBar")));
      if (headerBarVisible) {
        CLAY(CLAY_ID("FileButton"),
             {.layout = {.sizing = {.width = CLAY_SIZING_FIXED(100)},
                         .padding = {16, 16, 8, 8}},
              .backgroundColor = {140, 140, 140, 255},
              .cornerRadius = CLAY_CORNER_RADIUS(5)}) {

          // render_header_button(CLAY_STRING("File"));

          CLAY_TEXT(CLAY_STRING("File"),
                    CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                      .fontSize = 16,
                                      .textColor = {255, 255, 255, 255}}));
          bool fileMenuVisible =
              Clay_PointerOver(Clay_GetElementId(CLAY_STRING("FileButton"))) ||
              Clay_PointerOver(Clay_GetElementId(CLAY_STRING("FileMenu")));
          if (fileMenuVisible) { // Below has been changed slightly to fix the
                                 // small bug where the menu would dismiss when
                                 // mousing over the top gap
            CLAY(CLAY_ID("FileMenu"),
                 {.floating =
                      {
                          .attachTo = CLAY_ATTACH_TO_PARENT,
                          .attachPoints = {.parent =
                                               CLAY_ATTACH_POINT_LEFT_BOTTOM},
                      },
                  .layout = {.padding = {0, 0, 8, 8}}}) {
              CLAY_AUTO_ID({.layout =
                                {
                                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                                    .sizing = {.width = CLAY_SIZING_FIXED(200)},
                                },
                            .backgroundColor = {40, 40, 40, 127},
                            .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
                // Render dropdown items here
                list_cameras(data);
                // render_dropdown_menu_item(CLAY_STRING("New"));
                // render_dropdown_menu_item(CLAY_STRING("Open"));
                // render_dropdown_menu_item(CLAY_STRING("Close"));
              }
            }
          }
        }
        for (int i = 0; i < data->button_count; i++) {
          render_header_button(data, &data->buttons[i]);
        }
      }
    }
  }

  Clay_RenderCommandArray renderCommands = Clay_EndLayout(0);
  for (int32_t i = 0; i < renderCommands.length; i++) {
    Clay_RenderCommandArray_Get(&renderCommands, i)->boundingBox.y +=
        data->yOffset;
  }
  return renderCommands;
}

void render_header_button(ui_data *data, ui_button *button) {

  Clay_Color background_color = {140, 140, 140, 127};
  Clay_PointerData pointer_data = Clay_GetPointerState();
  button->clicked = false;
  if (Clay_PointerOver(Clay_GetElementId(button->text))) {
    if (pointer_data.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
      button->pressed = true;
      background_color = (Clay_Color){105, 105, 0, 255};
    } else if (button->pressed &&
               pointer_data.state == CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
      button->pressed = false;
      button->clicked = true;
      background_color = (Clay_Color){105, 105, 0, 255};
    } else {
      background_color = (Clay_Color){0, 140, 140, 191};
    }
  }

  if (button->clicked) {
    button->turned_on = !button->turned_on;
  }

  Clay_String text = button->text;
  if (button->turned_on) {
    text = button->on_text;
  } else {
    text = button->text;
  }
  CLAY(CLAY_SID(button->text),
       {
           .layout = {.sizing = {.width = CLAY_SIZING_FIXED(100)},
                      .padding = {16, 16, 8, 8},
                      .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
           .backgroundColor = background_color,
           .cornerRadius = CLAY_CORNER_RADIUS(5),
       }) {
    CLAY_TEXT(text,
              CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                .fontSize = 16,
                                .textColor = {255, 255, 255, 255},
                                .textAlignment = CLAY_TEXT_ALIGN_CENTER}));
  }
}

void render_dropdown_menu_item(Clay_String text) {
  CLAY_AUTO_ID({.layout = {.padding = CLAY_PADDING_ALL(16)}}) {
    CLAY_TEXT(text, CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                      .fontSize = 16,
                                      .textColor = {255, 255, 255, 255}}));
  }
}

void draw_captured(ui_data *data) {
  float render_width = GetScreenWidth();
  float render_height = GetScreenHeight();

  float texture_width = data->captured.texture.width;
  float texture_height = data->captured.texture.height;

  float aspect_ratio = texture_width / texture_height;
  float destination_width = render_width;
  float destination_height = render_width / aspect_ratio;
  float destination_x = 0;
  float destination_y = 0;

  if (destination_height > render_height) {
    destination_width *= (render_height / destination_height);
    destination_height = render_height;
    destination_x = (render_width - destination_width) / 2;
  } else {
    destination_y = (render_height - destination_height) / 2;
  }
  data->capture_source = //
      (Rectangle){.x = 0,
                  .y = 0,
                  .width = data->captured.texture.width,
                  .height = data->captured.texture.height},

  data->capture_destination = //
      (Rectangle){.x = destination_x,
                  .y = destination_y,
                  .width = destination_width,
                  .height = destination_height};
  Vector2 origin = {0};
  Color tint = WHITE;
  DrawTexturePro(data->captured.texture, data->capture_source,
                 data->capture_destination, origin, 0, tint);
}
