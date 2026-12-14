#pragma once

#include "device.h"

int setup_device(Device *device, char *in, char *out);
int teardown_device(Device *device);
int device_run_loopback_write(Device *device, int rewrite);

int device_run_ffmpeg(Device *device, RtspHost *host);
Pipeline *ffmpeg_start_rendering(RtspHost *host, size_t width, size_t height,
                                 size_t fps);
size_t ffmpeg_write(Pipeline *pipeline, DeviceBuffer *buffer);
int ffmpeg_end_rendering(Pipeline *pipeline, int cancel);

void device_handle_interrupt(void);
int device_check_loop_back(const char *path);
int run_system_command(char *program, int argc, ...);
