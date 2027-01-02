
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
const Clay_Color button_color = {.r = 72, .g = 72, .b = 72, .a = 255};
const Clay_Color button_pressed_color = {.r = 0, .g = 70, .b = 70, .a = 255};
const Clay_Color button_hover_color = {.r = 0, .g = 140, .b = 140, .a = 255};
const Clay_Color button_text_color = {.r = 255, .g = 255, .b = 255, .a = 255};
const float sidebar_button_font_size = 18;
const float header_button_font_size = 16;
const Clay_Color content_background = {.r = 0, .g = 0, .b = 0, .a = 255};
const Clay_Sizing layoutExpand = {.width = CLAY_SIZING_GROW(0),
                                  .height = CLAY_SIZING_GROW(0)};
const Clay_Padding header_button_padding = {
    .left = 16, .right = 16, .top = 8, .bottom = 8};
const Clay_Padding header_bar_padding = {
    .left = 12, .top = 12, .right = 12, .bottom = 4};
const int sidebar_width = 400;
const char right_arrow[] = {0x25, 0xB9, 0x00, 0x00};
const char down_arrow[] = {0x25, 0xBF, 0x00, 0x00};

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

int cmp_ui_device_button(const void *p1, const void *p2) {
  ui_device_button *b1 = (ui_device_button *)p1;
  ui_device_button *b2 = (ui_device_button *)p2;
  return (b1->device_on < b2->device_on)   ? 1
         : (b1->device_on > b2->device_on) ? -1
                                           : 0;
}

// returns index of selected device or -1 for error
int initialize_devices(ui_data *data, char *device_path) {
  find_devices(&data->device_list);
  data->device_button_count = data->device_list.info_count;
  if (data->device_list.info_count == 0) {
    print_log(DEV_LOG_ERROR, "No devices found. Is it plugged in?");
    return -1;
  }

  print_log(DEV_LOG_INFO, "%d devices found.", data->device_list.info_count);
  int selected = -1;

  // sort list here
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
    print_log(DEV_LOG_INFO, "setting up info->path=%s is on", info->path);
    int status = setup_device(&button->device, info->path, NULL);
    if (status) {
      print_log(DEV_LOG_INFO, "setting up info->path=%s failed", info->path);
      continue;
    }

    print_log(DEV_LOG_INFO, "info->path=%s is on", info->path);
    if (selected < 0) {
      selected = i;
    }
    button->device_on = true;
  }

  qsort(data->device_buttons, data->device_button_count,
        sizeof(ui_device_button), cmp_ui_device_button);

  return selected;
}

int run_gui(char *device_path, char *virtual_path) {
  data.selected_device = initialize_devices(&data, device_path);
  if (data.selected_device == -1) {
    return 1;
  }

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

  device_handle_interrupt();

  while (!WindowShouldClose() && !program_should_close) {

    data.show_captured = !data.header_buttons[PAUSE_PLAY_BUTTON].on;

    for (int i = 0; data.show_captured && i < data.device_button_count; i++) {
      ui_device_button *button = &data.device_buttons[i];
      Device *device = &button->device;
      if (button->device_on) {
        capture_image(device, button);
      }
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
        true, (Clay_Vector2){scroll_delta.x, scroll_delta.y * 4},
        GetFrameTime());

    Clay_RenderCommandArray renderCommands = ui_update_layout(&data);

    BeginDrawing();
    ClearBackground(BLACK);
    Clay_Raylib_Render(renderCommands, fonts);
    EndDrawing();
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

// remnant - kept as a reminder these bytes are freed via the texture.image
void free_device_image(ui_device_button *button) {
  if (button->device_image.bytes &&
      button->device_image.bytes != button->device_image.old_bytes) {
    free(button->device_image.bytes);
    button->device_image.bytes = NULL;
  }
  if (button->device_image.old_bytes) {
    free(button->device_image.old_bytes);
    button->device_image.old_bytes = NULL;
  }
}

int capture_image(Device *device, ui_device_button *button) {
  button->device_image.old_bytes = button->device_image.bytes;
  int status = device_capture_image(device, &button->device_image);
  if (status) {
#ifdef DEF_DEBUG
    print_log(DEV_LOG_WARN,
              "device_capture_image.device_capture_image failed %s",
              device->path);
    report_error();
#endif
    return -1;
  }

  if (device_image_invalid(&button->device_image)) {
#ifdef DEF_DEBUG
    print_log(DEV_LOG_WARN, "image invalid from %s", device->path);
    print_log(DEV_LOG_WARN, "%p width=%d height=%d channels=%d",
              button->device_image.bytes, button->device_image.width,
              button->device_image.height, button->device_image.channels);
    report_error();
#endif
    return -1;
  }

  if (!button->once) {
    print_log(DEV_LOG_INFO, "Captured image from %s", device->path);
    button->once = true;
  }

  button->captured.image = (Image){
      .mipmaps = 1,
      .data = button->device_image.bytes,
      .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8,
      .width = button->device_image.width,
      .height = button->device_image.height,
  };

  // RLAPI void UpdateTexture(Texture2D texture, const void *pixels);
  // RLAPI void UpdateTextureRec(Texture2D texture, Rectangle rec, const void
  // *pixels);
  if (IsTextureValid(button->captured.texture)) {
    if (button->device_image.old_bytes) {
      free(button->device_image.old_bytes);
      button->device_image.old_bytes = NULL;
    }
    UpdateTexture(button->captured.texture, button->device_image.bytes);
  } else {
    button->captured.texture = LoadTextureFromImage(button->captured.image);
  }
  return 0;
}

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
      // side bar when menu on

      if (data->header_buttons[MENU_BUTTON].on) {
        CLAY(CLAY_ID("Sidebar"),
             {.layout =
                  {
                      .layoutDirection = CLAY_TOP_TO_BOTTOM,
                      // .padding = CLAY_PADDING_ALL(16),
                      .padding = {.left = 0, .top = 0, .right = 0, .bottom = 4},
                      .childGap = 8,
                      .sizing = {.width = CLAY_SIZING_FIXED(sidebar_width),
                                 .height = CLAY_SIZING_GROW(0)},
                  },
              .clip = {.vertical = true,
                       .childOffset = Clay_GetScrollOffset()}}) {

          for (int i = 0; i < data->device_list.info_count; i++) {

            ui_device_button *button = &data->device_buttons[i];
            render_camera_button(data, i);

            if (!button->device_on ||
                !IsTextureValid(button->captured.texture)) {
              continue;
            }

            float aspect_ratio = (float)button->captured.texture.width /
                                 (float)button->captured.texture.height;

            CLAY_AUTO_ID({
                .layout =
                    {
                        .padding = CLAY_PADDING_ALL(0),
                        .childAlignment = {.x = CLAY_ALIGN_X_CENTER,
                                           .y = CLAY_ALIGN_Y_CENTER},
                        .sizing = {.width = CLAY_SIZING_FIXED(sidebar_width),
                                   .height = CLAY_SIZING_FIXED(sidebar_width /
                                                               aspect_ratio)},
                    },
                .cornerRadius = CLAY_CORNER_RADIUS(8),
            }) {

              CLAY_AUTO_ID({
                  .layout =
                      {
                          .sizing = layoutExpand,
                      },
                  .image.imageData = &button->captured.texture,
                  .aspectRatio = aspect_ratio,
              });
            }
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
  ui_device_button *button = &data->device_buttons[index];
  Clay_LayoutConfig sidebarButtonLayout = {
      .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER},
      .sizing = {.width = CLAY_SIZING_GROW(0)},
      .padding = CLAY_PADDING_ALL(16)};

  Clay_PointerData pointer_data = Clay_GetPointerState();

  Clay_Color background_color = button_color;
  if (Clay_PointerOver(Clay_GetElementId(button->key))) {
    background_color = button_hover_color;
    if (pointer_data.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
      button->pressed = true;
      background_color = button_pressed_color;
    } else if (button->pressed) {
      if (pointer_data.state == CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        button->pressed = false;
        data->selected_device = index;
      } else {
        background_color = button_pressed_color;
      }
    }
  } else if (index == data->selected_device) {
    background_color = button_pressed_color;
  }

  CLAY(CLAY_SID(button->key), {.layout = sidebarButtonLayout,
                               .backgroundColor = background_color,
                               .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
    CLAY_TEXT(button->label,
              CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                .fontSize = sidebar_button_font_size,
                                .textColor = button_text_color}));
  }
}
