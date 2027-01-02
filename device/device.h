#pragma once

#include <linux/videodev2.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define MAX_FRAME_SIZES 32
#define MAX_FRACT 24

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
} control_list;

typedef struct {
  size_t size;
  struct v4l2_queryctrl *controls;
} DeviceControls;

typedef struct {
  uint32_t width;
  uint32_t height;
  uint32_t pixel_format;
  struct v4l2_fract fps;
} DeviceConfig;

typedef struct {
  unsigned char *bytes;
  int width, height, channels;
  unsigned char *old_bytes;
} byte_image;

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
  // size_t control_count;
  // DeviceControls *controls;
  // size_t config_count;
  // DeviceConfig *configs;
} Device;

typedef struct {
  Device *device;
  uint64_t capture_count;
  int position;
  uint32_t sequence;
} DeviceBuffer;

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

extern const struct v4l2_frmsize_discrete common_sizes[];
extern const size_t common_size_count;
extern const struct v4l2_fract common_intervals[];
extern const size_t common_interval_count;

extern const char *loop_back_driver_name;
extern const char *uvc_driver_name;

int device_open(Device *device);
void device_close(Device *device);
int device_turn_on(Device *device);
void device_turn_off(Device *device);

int device_get_controls(Device *device, control_list *device_controls);
int fd_get_controls(int fd, control_list *device_controls);
int device_list_configs(Device *device, DeviceConfig config[],
                        size_t config_count, size_t *pconfig_count);
int fd_list_configs(int fd, DeviceConfig config[], size_t config_max,
                    size_t *pconfig_count);

void free_buffers(Device *device);
int allocate_buffers(Device *device);

void *device_buffer_source(DeviceBuffer *buffer);
size_t device_buffer_length(DeviceBuffer *buffer);
int device_buffer_read(DeviceBuffer *buffer, unsigned char *destination,
                       size_t destination_length);
size_t device_buffer_write(DeviceBuffer *buffer, int fd);

int device_capture(Device *device, DeviceBuffer *buffer);
int device_capture_image(Device *device, byte_image *device_image);
int device_image_invalid(byte_image *device_image);
int device_capture_jpeg(Device *device, unsigned char **data, size_t *length);

int device_run(Device *device);
// size_t loopback_write(int fd, DeviceBuffer *buffer);
int device_info(Device *device, DeviceInfo *info);
int path_info(const char *pathname, DeviceInfo *info);
int fd_info(int fd, DeviceInfo *info);

int device_log_controls(Device *device, control_list *device_controls);
int fd_log_controls(int fd, control_list *device_controls);
void log_device_info(DeviceInfo *info);
void log_device_config(DeviceConfig *config);

uint32_t to_fourcc(char fourcc_buf[5]);
void from_fourcc(uint32_t fourcc, char fourcc_buf[5]);

void device_handle_interrupt(void);
