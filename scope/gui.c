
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

static byte_image device_image = {0};

void handle_clay_errors(Clay_ErrorData errorData) {
  print_log(DEV_LOG_ERROR, "%s", errorData.errorText.chars);
}

#define MAX_DEVICES 32
ui_device_button device_list[MAX_DEVICES] = {0};

ui_header_button buttons[HEADER_BUTTON_COUNT] = {
    (ui_header_button){.label = CLAY_STRING("Menu"),
                       .label_on = CLAY_STRING("Hide"),
                       .on = false},
    (ui_header_button){.label = CLAY_STRING("Pause"),
                       .label_on = CLAY_STRING("Play"),
                       .on = false},
    (ui_header_button){.label = CLAY_STRING("Record"),
                       .label_on = CLAY_STRING("Stop"),
                       .on = false},
    (ui_header_button){.label = CLAY_STRING("Snapshot"),
                       .label_on = CLAY_STRING("Save"),
                       .on = false},
};

ui_data data = {
    .selected_device = 0,
    .y_offset = 0,
    .show_captured = true,
    .header_buttons = buttons,
    .header_button_count = sizeof(buttons) / sizeof(buttons[0]),
    .device_button_count = 0,
    .device_buttons = device_list,
};

int initialize_devices(ui_data *data, char *device_path) {
  find_devices(&data->device_list);

  if (data->device_list.info_count == 0) {
    print_log(DEV_LOG_ERROR, "No devices found. Is it plugged in?");
    return -1;
  }

  for (int i = 0; i < data->device_list.info_count; i++) {
    ui_device_button *button = &data->device_buttons[i];
    DeviceInfo *info = &data->device_list.infos[i];

    snprintf(button->name, sizeof(button->name) - 1, "Camera %d", i);
    button->label = (Clay_String){.chars = button->name,
                                  .isStaticallyAllocated = 1,
                                  .length = sizeof(button->name) - 1};
    button->key = (Clay_String){.chars = info->path,
                                .isStaticallyAllocated = true,
                                .length = sizeof(info->path)};
    if (setup_device(&button->device, info->path, NULL)) {
      continue;
    }

    button->device_on = true;
    data->device_button_count++;
  }

  return 0;
}

int run_gui(char *device_path, char *virtual_path) {
  if (initialize_devices(&data, device_path)) {
    return 1;
  }

  Device *device = &data.device_buttons[0].device;

  const int screen_width = 1280;
  const int screen_height = 720;
  const int fontsize = 36;

  Clay_Raylib_Initialize(screen_width, screen_height, "Miniscope",
                         FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI |
                             FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);

  uint64_t clay_required_memory = Clay_MinMemorySize();
  Clay_Arena clay_memory = Clay_CreateArenaWithCapacityAndMemory(
      clay_required_memory, malloc(clay_required_memory));
  Clay_Initialize(clay_memory,
                  (Clay_Dimensions){.width = (float)GetScreenWidth(),
                                    .height = (float)GetScreenHeight()},
                  (Clay_ErrorHandler){handle_clay_errors});

  Font fonts[1];
  fonts[FONT_ID_BODY_16] =
      LoadFontEx("../font/LiberationSans-Regular.ttf", fontsize, 0, 250);
  SetTextureFilter(fonts[FONT_ID_BODY_16].texture, TEXTURE_FILTER_BILINEAR);
  Clay_SetMeasureTextFunction(Raylib_MeasureText, fonts);
  SetTargetFPS(30);

  while (!WindowShouldClose()) {
    data.show_captured = !data.header_buttons[PAUSE_PLAY_BUTTON].on;
    ui_device_button *button = &data.device_buttons[data.selected_device];
    if (data.show_captured) {
      capture_image(device, &button->captured);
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
    // if (IsTextureValid(data.captured.texture)) {
    //   draw_captured(&data);
    // }
    Clay_Raylib_Render(renderCommands, fonts);
    EndDrawing();

    if (program_should_close) {
      break;
    }
  }
  // if raised from ctrl-c this has no effect
  raise(SIGINT);

  UnloadFont(fonts[0]);
  free_info_list(&data.device_list);

  for (int i = 0; i < data.device_list.info_count; i++) {
    ui_device_button *button = &data.device_buttons[i];
    if (button->device_on) {
      if (IsTextureValid(button->captured.texture)) {
        UnloadTexture(button->captured.texture);
      }
      if (IsImageValid(button->captured.image)) {
        UnloadImage(button->captured.image);
      }
      teardown_device(&button->device);
    }
  }

  Clay_Raylib_Close();
  return 0;
}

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

const Clay_Color button_color = {.r = 140, .g = 140, .b = 140, .a = 127};
const Clay_Color button_pressed_color = {.r = 0, .g = 92, .b = 92, .a = 255};
const Clay_Color button_hover_color = {.r = 0, .g = 140, .b = 140, .a = 191};
const Clay_Color button_text_color = {.r = 255, .g = 255, .b = 63, .a = 255};
const float side_button_font_size = 20;
const float header_button_font_size = 15;
const Clay_Color content_background = {.r = 0, .g = 0, .b = 0, .a = 255};
const Clay_Sizing layoutExpand = {.width = CLAY_SIZING_GROW(0),
                                  .height = CLAY_SIZING_GROW(0)};
const Clay_Padding header_button_padding = {
    .left = 16, .right = 16, .top = 8, .bottom = 8};
const Clay_Padding header_bar_padding = {
    .left = 12, .top = 12, .right = 12, .bottom = 4};

Clay_RenderCommandArray ui_update_layout(ui_data *data) {
  data->y_offset = 0;
  Clay_BeginLayout();
  CLAY(CLAY_ID("OuterContainer"),
       {.backgroundColor = content_background,
        .layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM,
                   .sizing = layoutExpand,
                   .padding = CLAY_PADDING_ALL(0),
                   .childGap = 16}}) {

    Clay_PointerData pointer_data = Clay_GetPointerState();
    bool headerBarVisible =
        data->header_buttons[MENU_BUTTON].on ||
        Clay_PointerOver(CLAY_ID("HeaderBar")) ||
        (pointer_data.position.y <= 50 && pointer_data.position.x <= 150);

    if (headerBarVisible) {
      CLAY(CLAY_ID("HeaderBar"),
           {.layout = //
            {.sizing = {.height = CLAY_SIZING_FIT(0),
                        .width = CLAY_SIZING_FIT(0)},
             .padding = header_bar_padding,
             .childGap = 16,
             .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
        // Header buttons go here
        for (int i = 0; i < data->header_button_count; i++) {
          ui_header_button *button = &data->header_buttons[i];
          render_header_button(data, button);
        }
      }
    }

    CLAY(CLAY_ID("LowerContent"),
         {.layout = {.sizing = layoutExpand, .childGap = 16}}) {
      // side
      if (data->header_buttons[MENU_BUTTON].on) {
        CLAY(CLAY_ID("Sidebar"),
             {.layout = {
                  .layoutDirection = CLAY_TOP_TO_BOTTOM,
                  // .padding = CLAY_PADDING_ALL(16),
                  .padding = {.left = 12, .top = 0, .right = 12, .bottom = 4},
                  .childGap = 8,
                  .sizing = {.width = CLAY_SIZING_FIXED(250),
                             .height = CLAY_SIZING_GROW(0)}}}) {

          for (int i = 0; i < data->device_list.info_count; i++) {
            render_camera_button(data, i);
          }
        }
      }

      // end if sidebar
      CLAY(CLAY_ID("VideoContent"),
           {
               .layout = {.sizing = layoutExpand,
                          .padding = CLAY_PADDING_ALL(0),
                          .childAlignment = {.x = CLAY_ALIGN_X_CENTER,
                                             .y = CLAY_ALIGN_Y_CENTER}},
               .cornerRadius = CLAY_CORNER_RADIUS(8),
           }) {

        ui_device_button *button = &data->device_buttons[data->selected_device];

        CLAY_AUTO_ID({
            .layout = {.sizing = layoutExpand},
            .image.imageData = &button->captured.texture,
            .aspectRatio = (float)button->captured.texture.width /
                           (float)button->captured.texture.height,
        });
      }
    }
  }

  Clay_RenderCommandArray renderCommands = Clay_EndLayout(0);
  for (int32_t i = 0; i < renderCommands.length; i++) {
    Clay_RenderCommandArray_Get(&renderCommands, i)->boundingBox.y +=
        data->y_offset;
  }
  return renderCommands;
}

void render_header_button(ui_data *data, ui_header_button *button) {
  Clay_Color background_color = button_color;
  Clay_PointerData pointer_data = Clay_GetPointerState();
  if (Clay_PointerOver(Clay_GetElementId(button->label))) {
    if (pointer_data.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
      button->pressed = true;
      background_color = button_pressed_color;
    } else if (button->pressed) {
      if (pointer_data.state == CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        button->pressed = false;
        button->on = !button->on;
      } else {
        background_color = button_pressed_color;
      }
    } else {
      background_color = button_hover_color;
    }
  }

  Clay_String text = (button->on) ? button->label_on : button->label;
  CLAY(CLAY_SID(button->label),
       {
           .layout = {.sizing = {.width = CLAY_SIZING_FIXED(100)},
                      .padding = header_button_padding,
                      .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
           .backgroundColor = background_color,
           .cornerRadius = CLAY_CORNER_RADIUS(5),
       }) {
    CLAY_TEXT(text,
              CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                .fontSize = header_button_font_size,
                                .textColor = button_text_color,
                                .textAlignment = CLAY_TEXT_ALIGN_CENTER}));
  }
}

void render_camera_button(ui_data *data, int index) {
  Clay_LayoutConfig sidebarButtonLayout = {
      .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER},
      .sizing = {.width = CLAY_SIZING_GROW(0)},
      .padding = CLAY_PADDING_ALL(16)};

  Clay_Color back_ground_color = button_color;
  if (index == data->selected_device) {
    back_ground_color = button_hover_color;
  }

  ui_device_button *button = &data->device_buttons[index];
  CLAY(CLAY_SID(button->key), {.layout = sidebarButtonLayout,
                               .backgroundColor = back_ground_color,
                               .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
    CLAY_TEXT(button->label,
              CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                .fontSize = side_button_font_size,
                                .textColor = button_text_color}));
  }
}
