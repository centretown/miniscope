#include <raylib.h>
#include <signal.h>
#define RAYGUI_IMPLEMENTATION
#include "../device/device.h"
#include "../log/log.h"
#include "../vendor/raygui.h"
#include "gui.h"

int run_gui(Device *device) {
  const int screenWidth = 1280;
  const int screenHeight = 720;
  const int fontsize = 22;

  InitWindow(screenWidth, screenHeight, "Miniscope");
  SetWindowState(FLAG_WINDOW_RESIZABLE);
  SetTargetFPS(60);
  set_style_dark(fontsize);
  GuiSetIconScale(2);

  bool showMessageBox = false;
  bool showRecord = true;

  int icon_spacing = 4;

  const Rectangle menu_button_rect = //
      {.x = fontsize,
       .y = fontsize,
       .width = fontsize * 2,
       .height = fontsize * 2};
  const Rectangle record_rect = //
      {.x = fontsize * 2 + fontsize + icon_spacing,
       .y = fontsize,
       .width = fontsize * 2,
       .height = fontsize * 2};
  const Rectangle dropdown_rect = //
      {.x = fontsize,
       .y = menu_button_rect.y + menu_button_rect.height + fontsize,
       .width = fontsize * 10,
       .height = fontsize * 10};
  int listViewScrollIndex, listViewActive;

  gui_captured captured = {0};

  while (!WindowShouldClose()) {
    if (showRecord) {
      capture_image(device, &captured);
    }

    BeginDrawing();

    ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
    if (IsTextureValid(captured.texture)) {
      Rectangle src = //
          {.x = 0,
           .y = 0,
           .width = captured.texture.width,
           .height = captured.texture.height};

      Rectangle destination = //
          {.x = 0,
           .y = 0,
           .width = GetRenderWidth(),
           .height = GetRenderHeight()};
      Vector2 origin = {0};
      Color tint = WHITE;
      DrawTexturePro(captured.texture, src, destination, origin, 0, tint);
    }

    if (GuiButton(menu_button_rect, "#245#")) {
      showMessageBox = !showMessageBox;
    }

    if (showRecord) {
      if (GuiButton(record_rect, "#132#")) {
        showRecord = false;
      }
    } else if (GuiButton(record_rect, "#131#")) {
      showRecord = true;
    }

    if (showMessageBox) {
      GuiListView(dropdown_rect,
                  "Charmander;Bulbasaur;#18#Squirtle;Pikachu;Eevee;Pidgey",
                  &listViewScrollIndex, &listViewActive);
      GuiSetStyle(LISTVIEW, TEXT_PADDING, 4);
      GuiSetStyle(LISTVIEW, TEXT_ALIGNMENT, TEXT_ALIGN_LEFT);
      GuiSetStyle(LISTVIEW, LIST_ITEMS_BORDER_NORMAL, 0);
    }

    EndDrawing();

    if (program_should_close) {
      break;
    }
  }
  // if raised from ctrl-c this has no effect
  raise(SIGINT);

  if (IsTextureValid(captured.texture)) {
    UnloadTexture(captured.texture);
  }
  if (IsImageValid(captured.image)) {
    UnloadImage(captured.image);
  }
  // free_device_image();
  CloseWindow(); // Close window and OpenGL context
  return 0;
}

static DeviceImage device_image = {0};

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

#define DARK_STYLE_PROPS_COUNT 21

// Custom style name: Dark
static const GuiStyleProp darkStyleProps[DARK_STYLE_PROPS_COUNT] = {
    {DEFAULT, BORDER_COLOR_NORMAL, (int)0x878787ff},
    {DEFAULT, BASE_COLOR_NORMAL, (int)0x2c2c2cff},
    {DEFAULT, TEXT_COLOR_NORMAL, (int)0xc3c3c3ff},
    {DEFAULT, BORDER_COLOR_FOCUSED, (int)0xe1e1e1ff},
    {DEFAULT, BASE_COLOR_FOCUSED, (int)0x848484ff},
    {DEFAULT, TEXT_COLOR_FOCUSED, (int)0x181818ff},
    {DEFAULT, BORDER_COLOR_PRESSED, (int)0x000000ff},
    {DEFAULT, BASE_COLOR_PRESSED, (int)0xefefefff},
    {DEFAULT, TEXT_COLOR_PRESSED, (int)0x202020ff},
    {DEFAULT, BORDER_COLOR_DISABLED, (int)0x6a6a6aff},
    {DEFAULT, BASE_COLOR_DISABLED, (int)0x818181ff},
    {DEFAULT, TEXT_COLOR_DISABLED, (int)0x606060ff},
    {DEFAULT, LINE_COLOR, (int)0x9d9d9dff},
    {DEFAULT, BACKGROUND_COLOR, (int)0x3c3c3cff},
    {DEFAULT, TEXT_LINE_SPACING, (int)0x00000008},
    {LABEL, TEXT_COLOR_FOCUSED, (int)0xf7f7f7ff},
    {LABEL, TEXT_COLOR_PRESSED, (int)0x898989ff},
    {SLIDER, TEXT_COLOR_FOCUSED, (int)0xb0b0b0ff},
    {PROGRESSBAR, TEXT_COLOR_FOCUSED, (int)0x848484ff},
    {TEXTBOX, TEXT_COLOR_FOCUSED, (int)0xf5f5f5ff},
    {VALUEBOX, TEXT_COLOR_FOCUSED, (int)0xf6f6f6ff},
};

void set_style_dark(const int fontsize) {
  for (int i = 0; i < DARK_STYLE_PROPS_COUNT; i++) {
    GuiSetStyle(darkStyleProps[i].controlId, darkStyleProps[i].propertyId,
                darkStyleProps[i].propertyValue);
  }
  GuiSetStyle(DEFAULT, TEXT_SIZE, fontsize);
  GuiSetStyle(DEFAULT, TEXT_SPACING, 6);
}
