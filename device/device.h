#pragma once

#include <linux/videodev2.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

typedef struct {
  char path[256];
  char name[32];
  char bus_info[32];
  char driver_name[16];
  int driver_version[3];
  int is_camera;
} DeviceInfo;

#define DEVICE_MAX_CONTROLS 64
typedef struct {
  struct v4l2_queryctrl controls[DEVICE_MAX_CONTROLS];
  size_t capacity;
  size_t size;
} DeviceControls;

typedef struct {
  const char *path;
  int width, height;
  const char *loop;
  int fd;
  int loopfd;
  struct v4l2_format fmt;
  struct v4l2_capability capability;
  void *buffers[4];
  size_t buffer_length[4];
  size_t buffer_count;
  size_t capture_count;
  uint32_t buffer_index;
} Device;

typedef struct {
  Device *device;
  uint64_t capture_count;
  int position;
  uint32_t sequence;
} DeviceBuffer;

typedef struct {
  unsigned char *bytes;
  int width, height, channels;
  unsigned char *old_bytes;
} DeviceImage;

#define PIPE_LINE_READ 0
#define PIPE_LINE_WRITE 1

typedef struct {
  int pipe;
  pid_t pid;
} Pipeline;

typedef struct {
  const char *address;
  const char *port;
  const char *alias;
} RtspHost;

extern volatile sig_atomic_t sig_atomic;
#define program_should_close (sig_atomic != 0)

int device_open(Device *device);
void device_close(Device *device);
int device_turn_on(Device *device);
void device_turn_off(Device *device);

void init_controls(DeviceControls *controls);
int get_controls(int fd, DeviceControls *controls);

void free_buffers(Device *device);
int allocate_buffers(Device *device);

void *device_buffer_source(DeviceBuffer *buffer);
size_t device_buffer_length(DeviceBuffer *buffer);
int device_buffer_read(DeviceBuffer *buffer, unsigned char *destination,
                       size_t destination_length);
size_t device_buffer_write(DeviceBuffer *buffer, int fd);

int device_capture(Device *device, DeviceBuffer *buffer);
int device_capture_image(Device *device, DeviceImage *device_image);
int device_image_invalid(DeviceImage *device_image);
int device_capture_jpeg(Device *device, unsigned char **data, size_t *length);

int device_run(Device *device);
// size_t loopback_write(int fd, DeviceBuffer *buffer);
int device_info(int fd, DeviceInfo *info);
