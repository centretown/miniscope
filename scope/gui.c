#include <raylib.h>
#define RAYGUI_IMPLEMENTATION
#include "../device/device.h"
#include "../device/log.h"
#include "../vendor/raygui.h"
#include "gui.h"

typedef struct {

} gui_state;

int run_gui(Device *device) {
  const int screenWidth = 1280;
  const int screenHeight = 720;
  const int fontsize = 22;

  InitWindow(screenWidth, screenHeight, "Dave's Microscope");
  SetWindowState(FLAG_WINDOW_RESIZABLE);
  SetTargetFPS(60);
  bool showMessageBox = false;
  bool showRecord = true;
  GuiLoadStyleDark();
  GuiSetStyle(DEFAULT, TEXT_SIZE, fontsize);
  GuiSetStyle(DEFAULT, TEXT_SPACING, 6);
  // { 0, 16, (int)0x00000010 },    // DEFAULT_TEXT_SIZE
  // { 0, 17, (int)0x00000000 },    // DEFAULT_TEXT_SPACING

  GuiSetIconScale(2);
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

  Captured captured = {0};

  while (!WindowShouldClose()) {
    if (showRecord) {
      capture_image(device, &captured);
    }

    BeginDrawing();

    ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
    if (IsTextureValid(captured.texture)) {
      Rectangle src = {.x = 0,
                       .y = 0,
                       .width = captured.texture.width,
                       .height = captured.texture.height};

      Rectangle destination = {.x = 0,
                               .y = 0,
                               .width = GetRenderWidth(),
                               .height = GetRenderHeight()};
      Vector2 origin = {0};
      Color tint = WHITE;
      DrawTexturePro(captured.texture, src, destination, origin, 0, tint);
    }

    if (GuiButton(menu_button_rect, "#245#"))
      showMessageBox = !showMessageBox;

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
  }

  if (IsTextureValid(captured.texture)) {
    UnloadTexture(captured.texture);
  }
  if (IsImageValid(captured.image)) {
    UnloadImage(captured.image);
  }

  CloseWindow(); // Close window and OpenGL context
  return 0;
}

int capture_image(Device *device, Captured *captured) {
  DeviceImage device_image = {0};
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
    UpdateTexture(captured->texture, device_image.bytes);
  } else {
    captured->texture = LoadTextureFromImage(captured->image);
  }
  return 0;
}

#define DARK_STYLE_PROPS_COUNT 21

// Custom style name: Dark
static const GuiStyleProp darkStyleProps[DARK_STYLE_PROPS_COUNT] = {
    {0, 0, (int)0x878787ff},  // DEFAULT_BORDER_COLOR_NORMAL
    {0, 1, (int)0x2c2c2cff},  // DEFAULT_BASE_COLOR_NORMAL
    {0, 2, (int)0xc3c3c3ff},  // DEFAULT_TEXT_COLOR_NORMAL
    {0, 3, (int)0xe1e1e1ff},  // DEFAULT_BORDER_COLOR_FOCUSED
    {0, 4, (int)0x848484ff},  // DEFAULT_BASE_COLOR_FOCUSED
    {0, 5, (int)0x181818ff},  // DEFAULT_TEXT_COLOR_FOCUSED
    {0, 6, (int)0x000000ff},  // DEFAULT_BORDER_COLOR_PRESSED
    {0, 7, (int)0xefefefff},  // DEFAULT_BASE_COLOR_PRESSED
    {0, 8, (int)0x202020ff},  // DEFAULT_TEXT_COLOR_PRESSED
    {0, 9, (int)0x6a6a6aff},  // DEFAULT_BORDER_COLOR_DISABLED
    {0, 10, (int)0x818181ff}, // DEFAULT_BASE_COLOR_DISABLED
    {0, 11, (int)0x606060ff}, // DEFAULT_TEXT_COLOR_DISABLED
    {0, 18, (int)0x9d9d9dff}, // DEFAULT_LINE_COLOR
    {0, 19, (int)0x3c3c3cff}, // DEFAULT_BACKGROUND_COLOR
    {0, 20, (int)0x00000008}, // DEFAULT_TEXT_LINE_SPACING
    {1, 5, (int)0xf7f7f7ff},  // LABEL_TEXT_COLOR_FOCUSED
    {1, 8, (int)0x898989ff},  // LABEL_TEXT_COLOR_PRESSED
    {4, 5, (int)0xb0b0b0ff},  // SLIDER_TEXT_COLOR_FOCUSED
    {5, 5, (int)0x848484ff},  // PROGRESSBAR_TEXT_COLOR_FOCUSED
    {9, 5, (int)0xf5f5f5ff},  // TEXTBOX_TEXT_COLOR_FOCUSED
    {10, 5, (int)0xf6f6f6ff}, // VALUEBOX_TEXT_COLOR_FOCUSED
};

void GuiLoadStyleDark(void) {
  for (int i = 0; i < DARK_STYLE_PROPS_COUNT; i++) {
    GuiSetStyle(darkStyleProps[i].controlId, darkStyleProps[i].propertyId,
                darkStyleProps[i].propertyValue);
  }
}
