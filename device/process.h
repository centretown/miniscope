#pragma once

#include "device.h"

int setup_device(Device *device, char *in, char *out);
int teardown_device(Device *device);
int device_run_loopback_write(Device *device, int rewrite);

int device_run_ffmpeg(Device *device, RtspHost *host);
Pipeline *ffmpeg_start_rendering(RtspHost *host, size_t width, size_t height,
                                 size_t fps);
int ffmpeg_write(Pipeline *pipeline, DeviceBuffer *buffer);
int ffmpeg_end_rendering(Pipeline *pipeline, int cancel);
