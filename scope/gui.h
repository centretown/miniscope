#pragma once
#include "../device/device.h"
#include <raylib.h>

typedef struct {
  Image image;
  Texture texture;
} Captured;
void GuiLoadStyleDark(void);
int capture_image(Device *device, Captured *captured);
