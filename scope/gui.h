#pragma once
#include "../device/device.h"
#include <raylib.h>
#include "update.h"

void set_style_dark(const int fontsize);
int capture_image(Device *device, gui_captured *captured);
int run_gui(Device *device);
void free_device_image(void);
