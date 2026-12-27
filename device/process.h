#pragma once

#include "device.h"
#include <dirent.h>
#include <signal.h>
#include <stdarg.h>

#define RUN_MAX_ARGS 256
#define RUN_MAX_ARGS_BUFFER 2048
typedef struct {
  char **argv;
  size_t max_args;
  char *buffer;
  size_t buffer_size;
} ARGV_SPEC;

typedef struct {
  size_t entry_count;
  struct dirent **entries;
} entry_list;

void free_entry_list(entry_list *list);

typedef struct {
  size_t info_count;
  DeviceInfo *infos;
} info_list;

void free_info_list(info_list *list);

// shallow
int find_devices(info_list *info_list);
int scan_devices_dir(const char *location, struct dirent ***namelist);
int activate_virtual_devices(const char *path);
int set_device_capabilities(const char *device_path);

int setup_device(Device *device, char *in, char *out);
int teardown_device(Device *device);
int device_run_loopback_write(Device *device, int rewrite);

int device_run_ffmpeg(Device *device, RtspHost *host);
Pipeline *ffmpeg_start_rendering(RtspHost *host, size_t width, size_t height,
                                 size_t fps);
size_t ffmpeg_write(Pipeline *pipeline, DeviceBuffer *buffer);
int ffmpeg_end_rendering(Pipeline *pipeline, int cancel);

void device_handle_interrupt(void);
int run_program(char *program, ...);
int make_argv(ARGV_SPEC *spec, char *program, va_list argument_list);
int run_program_argv(char *program, char **argv);
int end_system_process(int pid, unsigned long ms);
int is_v4l_loopback_module_loaded(void);
