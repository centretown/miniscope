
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

  ui_button buttons[HEADER_BUTTON_COUNT] = {
      (ui_button){.text = CLAY_STRING("Menu"),
                  .on_text = CLAY_STRING("Hide Menu"),
                  .on = false},
      (ui_button){.text = CLAY_STRING("Pause"),
                  .on_text = CLAY_STRING("Play"),
                  .on = false},
      (ui_button){.text = CLAY_STRING("Record"),
                  .on_text = CLAY_STRING("Stop"),
                  .on = false},
      (ui_button){.text = CLAY_STRING("Snapshot"),
                  .on_text = CLAY_STRING("Save"),
                  .on = false},
  };

  ui_data data = {
      .frameArena = {.memory = (intptr_t)malloc(1024)},
      .selected_camera = 0,
      .yOffset = 0,
      .show_captured = true,
      .buttons = buttons,
      .button_count = sizeof(buttons) / sizeof(buttons[0]),
  };

  find_devices(&data.device_list);

  while (!WindowShouldClose()) {
    data.show_captured = !data.buttons[PAUSE_PLAY_BUTTON].on;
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

void draw_captured(ui_data *data) {
  float screen_width = GetScreenWidth();
  float screen_height = GetScreenHeight();
  float aspect_ratio = (float)data->captured.texture.width /
                       (float)data->captured.texture.height;
  float destination_width = screen_width;
  float destination_height = screen_width / aspect_ratio;
  float destination_x = 0;
  float destination_y = 0;
  if (destination_height > screen_height) {
    destination_width *= (screen_height / destination_height);
    destination_height = screen_height;
    destination_x = (screen_width - destination_width) / 2;
  } else {
    destination_y = (screen_height - destination_height) / 2;
  }
  Rectangle capture_source = //
      (Rectangle){.x = 0,
                  .y = 0,
                  .width = data->captured.texture.width,
                  .height = data->captured.texture.height};

  Rectangle capture_destination = //
      (Rectangle){.x = destination_x,
                  .y = destination_y,
                  .width = destination_width,
                  .height = destination_height};
  Vector2 origin = {0};
  Color tint = WHITE;
  DrawTexturePro(data->captured.texture, capture_source, capture_destination,
                 origin, 0, tint);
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
const Clay_Color pressed_color = {.r = 0, .g = 92, .b = 92, .a = 255};
const Clay_Color hover_color = {.r = 0, .g = 140, .b = 140, .a = 191};
const Clay_Color text_color = {.r = 255, .g = 255, .b = 63, .a = 255};
const float side_button_font_size = 20;
const float header_button_font_size = 15;

const Clay_Color content_background = {.r = 0, .g = 0, .b = 0, .a = 255};
const Clay_Sizing layoutExpand = {.width = CLAY_SIZING_GROW(0),
                                  .height = CLAY_SIZING_GROW(0)};

const Clay_Padding header_padding = {
    .left = 16, .right = 16, .top = 8, .bottom = 8};

Clay_RenderCommandArray ui_update_layout(ui_data *data) {
  data->frameArena.offset = 0;
  Clay_BeginLayout();
  CLAY(CLAY_ID("OuterContainer"),
       {.backgroundColor = content_background,
        .layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM,
                   .sizing = layoutExpand,
                   .padding = CLAY_PADDING_ALL(0),
                   .childGap = 16}}) {
    // Child elements go inside braces
    Clay_PointerData pointer_data = Clay_GetPointerState();
    bool headerBarVisible =
        data->buttons[MENU_BUTTON].on || pointer_data.position.y <= 48;
    if (headerBarVisible) {
      CLAY(CLAY_ID("HeaderBar"),
           {.layout = //
            {.sizing = {.height = CLAY_SIZING_FIT(0),
                        .width = CLAY_SIZING_FIT(0)},
             .padding = {.left = 12, .top = 12, .right = 12, .bottom = 4},
             .childGap = 16,
             .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
        // Header buttons go here

        for (int i = 0; i < data->button_count; i++) {
          ui_button *button = &data->buttons[i];
          render_header_button(data, button);
        }
      }
    }

    CLAY(CLAY_ID("LowerContent"),
         {.layout = {.sizing = layoutExpand, .childGap = 16}}) {
      // side
      if (data->buttons[MENU_BUTTON].on) {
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
        CLAY_AUTO_ID({
            .layout = {.sizing = layoutExpand},
            .image.imageData = &data->captured.texture,
            .aspectRatio = (float)data->captured.texture.width /
                           (float)data->captured.texture.height,
        });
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
  Clay_Color background_color = button_color;
  Clay_PointerData pointer_data = Clay_GetPointerState();
  if (Clay_PointerOver(Clay_GetElementId(button->text))) {
    if (pointer_data.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
      button->pressed = true;
      background_color = pressed_color;
    } else if (button->pressed) {
      if (pointer_data.state == CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        button->pressed = false;
        button->on = !button->on;
      } else {
        background_color = pressed_color;
      }
    } else {
      background_color = hover_color;
    }
  }

  Clay_String text = (button->on) ? button->on_text : button->text;
  CLAY(CLAY_SID(button->text),
       {
           .layout = {.sizing = {.width = CLAY_SIZING_FIXED(100)},
                      .padding = header_padding,
                      .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
           .backgroundColor = background_color,
           .cornerRadius = CLAY_CORNER_RADIUS(5),
       }) {
    CLAY_TEXT(text,
              CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                .fontSize = header_button_font_size,
                                .textColor = text_color,
                                .textAlignment = CLAY_TEXT_ALIGN_CENTER}));
  }
}

void render_camera_button(ui_data *data, int index) {
  Clay_LayoutConfig sidebarButtonLayout = {
      .sizing = {.width = CLAY_SIZING_GROW(0)},
      .padding = CLAY_PADDING_ALL(16)};

  char *path = data->device_list.infos[index].path;
  Clay_String str = {.chars = path,
                     .isStaticallyAllocated = true,
                     .length = sizeof(data->device_list.infos[index].path)};

  if (index == data->selected_camera) {
    CLAY(CLAY_SID(str), {.layout = sidebarButtonLayout,
                         .backgroundColor = hover_color,
                         .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
      CLAY_TEXT(str, CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                       .fontSize = side_button_font_size,
                                       .textColor = text_color}));
    }
  } else {
    CLAY(CLAY_SID(str), {.layout = sidebarButtonLayout,
                         .backgroundColor = button_color,
                         .cornerRadius = CLAY_CORNER_RADIUS(8)}) {
      CLAY_TEXT(str, CLAY_TEXT_CONFIG({.fontId = FONT_ID_BODY_16,
                                       .fontSize = side_button_font_size,
                                       .textColor = text_color}));
    }
  }
}
