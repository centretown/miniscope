#include "device.h"
#include "../log/log.h"

#ifdef DEV_DEBUG
// need this for *flag_verbose
#include "../flags/flags.h"
#endif

#include <assert.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "../vendor/stb_image.h"
#include "../vendor/stb_image_write.h"

const char *wrong_device = "not a V4L capture device";
static const uint32_t buffer_invalid = -1;

int get_controls(int fd, DeviceControls *device_controls) {
  struct v4l2_queryctrl queryctrl = {0};
  device_controls->capacity = DEVICE_MAX_CONTROLS;
  device_controls->size = 0;

  int status = ioctl(fd, VIDIOC_QUERYCTRL, &queryctrl);
  for (; device_controls->size < device_controls->capacity && !status;
       device_controls->size++) {
    device_controls->controls[device_controls->size] = queryctrl;
    queryctrl.id |= V4L2_CTRL_FLAG_NEXT_CTRL;
    status = ioctl(fd, VIDIOC_QUERYCTRL, &queryctrl);
  }

  for (int id = V4L2_CID_USER_BASE; id < V4L2_CID_LASTP1; id++) {
    queryctrl.id = id;
    status = ioctl(fd, VIDIOC_QUERYCTRL, &queryctrl);
    if (!status) {
      if (device_controls->size < device_controls->capacity) {
        device_controls->controls[device_controls->size] = queryctrl;
        device_controls->size++;
      }
    }
  }

  for (int id = V4L2_CID_PRIVATE_BASE;
       device_controls->size < device_controls->capacity; id++) {
    queryctrl.id = id;
    status = ioctl(fd, VIDIOC_QUERYCTRL, &queryctrl);
    if (status) {
      break;
    }
    device_controls->controls[device_controls->size] = queryctrl;
    device_controls->size++;
  }

  return 0;
}

int device_info(int fd, DeviceInfo *info) {

  struct v4l2_capability capability = {0};

  int status = ioctl(fd, VIDIOC_QUERYCAP, &capability);
  if (status == -1) {
    print_log(DEV_LOG_ERROR, "device_info.VIDIOC_QUERYCAP %s", wrong_device);
    report_error();
    return -1;
  }

  memmove(info->name, capability.card, sizeof(capability.card));
  memmove(info->bus_info, capability.bus_info, sizeof(capability.bus_info));
  memmove(info->driver_name, capability.driver, sizeof(capability.driver));
  info->driver_version[0] = capability.version >> 16;
  info->driver_version[1] = capability.version >> 8 & 0xff;
  info->driver_version[2] = capability.version & 0xff;
  info->is_camera = 1;

  return 0;
}

int device_open(Device *device) {
  int fd = open(device->path, O_RDWR);
  if (fd == -1) {
    print_log(DEV_LOG_ERROR, "device_open: open %s", device->path);
    report_error();
    return -1;
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_open: fstat");
#endif

  struct stat stat = {0};
  int ret = fstat(fd, &stat);
  if (ret == -1) {
    close(fd);
    return -1;
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_open: S_IFCHR");
#endif

  if ((stat.st_mode & S_IFCHR) == 0 || (stat.st_rdev >> 8) != 81) {
    close(fd);
    print_log(DEV_LOG_ERROR, "S_IFCHR %s", wrong_device);
    return -1;
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_open: VIDIOC_QUERYCAP");
#endif

  ret = ioctl(fd, VIDIOC_QUERYCAP, &device->capability);
  if (ret == -1) {
    close(fd);
    print_log(DEV_LOG_ERROR, "VIDIOC_QUERYCAP %s", wrong_device);
    return -1;
  }

  int32_t caps = device->capability.capabilities;
  if (caps & V4L2_CAP_DEVICE_CAPS) {
    caps = device->capability.device_caps;
  }

  if ((caps & V4L2_CAP_VIDEO_CAPTURE) == 0) {
    print_log(DEV_LOG_ERROR, "V4L2_CAP_VIDEO_CAPTURE %s", wrong_device);
    close(fd);
    return -1;
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_open '%s': SUCCESS", device->path);
#endif
  device->fd = fd;
  device->buffer_index = buffer_invalid;
  return 0;
}

void device_close(Device *device) {
  int status = close(device->fd);
  if (status) {
    print_log(DEV_LOG_ERROR, "error closing %s", device->path);
    report_error();
  }
}

int device_turn_on(Device *device) {

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_turn_on: ioctl VIDIOC_G_FMT");
#endif
  device->fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  int ret = ioctl(device->fd, VIDIOC_G_FMT, &device->fmt);
  if (ret == -1) {
    report_error();
    return -1;
  }

  // try VIDIOC_S_FMT
  if (device->width > 0 && device->height > 0) {
    struct v4l2_format vid_format = device->fmt;
    vid_format.fmt.pix.width = device->width;
    vid_format.fmt.pix.height = device->height;
    ret = ioctl(device->fd, VIDIOC_S_FMT, &vid_format);
    if (ret == -1) {
      report_error();
      // we ignore this
      // return -1;
    }
  }
// skip cropping for now
#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "allocate_buffers");
#endif
  ret = allocate_buffers(device);
  if (ret == -1) {
    report_error();
    return ret;
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_turn_on: VIDIOC_STREAMON");
#endif
  ret = ioctl(device->fd, VIDIOC_STREAMON, &device->fmt);
  if (ret == -1) {
    free_buffers(device);
    return ret;
  }
  return ret;
}

void device_turn_off(Device *device) {
#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "device_turn_off:VIDIOC_STREAMOFF");
#endif
  int ret = ioctl(device->fd, VIDIOC_STREAMOFF, &device->fmt);
  if (ret == -1) {
    print_log(DEV_LOG_ERROR, "device_turn_off:VIDIOC_STREAMOFF %s",
              device->path);
    report_error();
  }
  free_buffers(device);
}

int allocate_buffers(Device *device) {
  struct v4l2_requestbuffers request = {
      .count = sizeof(device->buffers) / sizeof(device->buffers[0]),
      .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
      .memory = V4L2_MEMORY_MMAP,
  };
#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "allocate_buffers:VIDIOC_REQBUFS");
#endif
  int status = ioctl(device->fd, VIDIOC_REQBUFS, &request);
  if (status == -1) {
    print_log(DEV_LOG_ERROR, "Requesting buffers %s", device->path);
    report_error();
    return -1;
  }

  if (request.count == 0) {
    print_log(DEV_LOG_ERROR, "Out of device memory %s", device->path);
    return -1;
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "allocate_buffers count=%d", request.count);
#endif

  device->buffer_count = 0;
  for (size_t i = 0; i < request.count; i++) {
    struct v4l2_buffer buf = {
        .index = i,
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
        .memory = V4L2_MEMORY_MMAP,
    };
#ifdef DEV_DEBUG
    print_log(DEV_DEBUG, "allocate_buffers:VIDIOC_QUERYBUF");
#endif
    status = ioctl(device->fd, VIDIOC_QUERYBUF, &buf);
    if (status == -1) {
      free_buffers(device);
      return status;
    }

#ifdef DEV_DEBUG
    print_log(DEV_DEBUG, "allocate_buffers:mmap");
#endif
    void *addr =
        mmap(NULL, buf.length, PROT_READ, MAP_SHARED, device->fd, buf.m.offset);
    if (addr == (void *)-1) {
      free_buffers(device);
      return -1;
    }

    device->buffer_count++;
    device->buffers[i] = addr;
    device->buffer_length[i] = buf.length;

#ifdef DEV_DEBUG
    print_log(DEV_DEBUG, "allocate_buffers:VIDIOC_QBUF");
#endif
    status = ioctl(device->fd, VIDIOC_QBUF, &buf);
    if (status == -1) {
      free_buffers(device);
      return status;
    }
  }

#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "allocate_buffers:SUCCESS");
#endif
  return 0;
}

void free_buffers(Device *device) {
  int status = 0;
  for (size_t i = 0; i < device->buffer_count; i++) {
#ifdef DEV_DEBUG
    print_log(DEV_DEBUG, "free_buffers %d:munmap", i);
#endif
    status = munmap(device->buffers[i], device->buffer_length[i]);
    if (status)
      report_error();
  }

  struct v4l2_requestbuffers request = {
      .count = 0,
      .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
      .memory = V4L2_MEMORY_MMAP,
  };
  status = ioctl(device->fd, VIDIOC_REQBUFS, &request);
  if (status)
    report_error();
}

int device_capture(Device *device, DeviceBuffer *buffer) {
  int status = 0;
  if (device->buffer_index != buffer_invalid) {
    struct v4l2_buffer buf = {
        .index = device->buffer_index,
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
        .memory = V4L2_MEMORY_MMAP,
    };
#ifdef DEV_DEBUG
    if (*flag_verbose) {
      print_log(DEV_DEBUG, "device_capture:VIDIOC_QBUF");
    }
#endif
    status = ioctl(device->fd, VIDIOC_QBUF, &buf);
    if (status) {
      return status;
    }
    device->buffer_index = buffer_invalid;
  }
  // Dequeue a new buffer.
  struct v4l2_buffer buf = {
      .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
      .memory = V4L2_MEMORY_MMAP,
  };
#ifdef DEV_DEBUG
  if (*flag_verbose) {
    print_log(DEV_DEBUG, "device_capture:VIDIOC_DQBUF");
  }
#endif
  status = ioctl(device->fd, VIDIOC_DQBUF, &buf);
  if (status) {
    return status;
  }

  device->buffer_index = buf.index;
  device->buffer_length[buf.index] = buf.bytesused;
  buffer->device = device;
  buffer->capture_count = device->capture_count;
  buffer->position = 0;
  buffer->sequence = buf.sequence;

#ifdef DEV_DEBUG
  if (*flag_verbose) {
    print_log(DEV_DEBUG, "index=%u count=%ld pos=%d seq=%d",
              device->buffer_index, buffer->capture_count, buffer->position,
              buffer->sequence);
  }
#endif
  return status;
}

// #include "stb_image.h"
// #include "stb_image_write.h"

// static int rewrite_test = 1;

size_t device_buffer_length(DeviceBuffer *buffer) {
  Device *device = buffer->device;
  if (device->capture_count != buffer->capture_count ||
      device->buffer_index == buffer_invalid) {
    return 0;
  }
  return device->buffer_length[device->buffer_index];
}

void *device_buffer_source(DeviceBuffer *buffer) {
  Device *device = buffer->device;
  if (device->capture_count != buffer->capture_count ||
      device->buffer_index == buffer_invalid) {
    return NULL;
  }
  return device->buffers[device->buffer_index];
}

int device_buffer_read(DeviceBuffer *buffer, unsigned char *destination,
                       size_t destination_length) {
  assert(destination && "device_buffer_read: destination NULL");
  assert(destination_length && "device_buffer_read: destination_length 0");
  void *source = device_buffer_source(buffer);
  if (source == NULL) {
    return -1;
  }
  Device *device = buffer->device;
  size_t buflen = device->buffer_length[device->buffer_index];
  size_t position = buffer->position;
  if (position >= buflen) {
    print_log(DEV_LOG_WARN, "device_buffer_read: position (%d) >= buflen (%d) ",
              buffer->position, buflen);
    return 0;
  }

  buflen -= position;
  if (destination_length < buflen) {
    buflen = destination_length;
  }

  memcpy(destination + position, source, buflen);
  buffer->position += buflen;
  return buflen;
}

size_t device_buffer_write(DeviceBuffer *buffer, int fd) {
  void *source = device_buffer_source(buffer);
  if (source == NULL) {
    print_log(DEV_LOG_ERROR, "device_buffer_write: write");
    return 0;
  }
  Device *device = buffer->device;
  size_t length = device->buffer_length[device->buffer_index];
  size_t count = write(fd, source, length);
  if (count == -1) {
    print_log(DEV_LOG_ERROR, "device_buffer_write: write %d:%p:%d", fd, source,
              length);
    report_error();
    return 0;
  }
  return count;
}

// stbi_info2_from_memory(stbi_uc const *buffer, int len);
int device_capture_jpeg(Device *device, unsigned char **data, size_t *length) {
  DeviceBuffer buffer;
  int status = device_capture(device, &buffer);
  if (status) {
    print_log(DEV_LOG_ERROR, "Capturing device %s", device->path);
    report_error();
    print_log(DEV_LOG_ERROR, "failed to get source");
    return -1;
  }

  *length = device_buffer_length(&buffer);
  if (*length == 0) {
    print_log(DEV_LOG_ERROR, "failed to get source");
    return -1;
  }

  *data = device_buffer_source(&buffer);
  if ((*data) == NULL) {
    print_log(DEV_LOG_ERROR, "failed to get source");
    return -1;
  }

  return 0;
}

int device_capture_image(Device *device, DeviceImage *device_image) {
  DeviceBuffer buffer;
  int status = -1;
  status = device_capture(device, &buffer);
  if (status) {
    print_log(DEV_LOG_ERROR, "Capturing device %s", device->path);
    report_error();
    print_log(DEV_LOG_ERROR, "failed to get source");
  }

  void *source = device_buffer_source(&buffer);
  if (source == NULL) {
    print_log(DEV_LOG_ERROR, "failed to get source");
    return -1;
  }

  size_t len = device_buffer_length(&buffer);
  if (len == 0) {
    print_log(DEV_LOG_ERROR, "failed to get source");
    return -1;
  }

#ifdef DEV_DEBUG
  if (*flag_verbose) {
    stbi_info_res res = stbi_info2_from_memory(source, len);
    print_log(DEV_DEBUG, "%d:%d:%d:%d", res.type, res.x, res.y, res.comp);
  }
#endif

  device_image->bytes =
      stbi_load_from_memory(source, len, &device_image->width,
                            &device_image->height, &device_image->channels, 3);

#ifdef DEV_DEBUG
  if (*flag_verbose) {
    print_log(DEV_DEBUG,
              "length=%lu width=%d height=%d channels=%d source=%p bytes=%p",
              len, device_image->width, device_image->height,
              device_image->channels, source, device_image->bytes);
  }
#endif
  //   if (img == NULL) {
  //     print_log(DEV_LOG_ERROR, "failed to get image %p returned", img);
  //     return -1;
  //   }
  //
  //   dev_image->bytes = img;
  return 0;
}

int device_image_invalid(DeviceImage *device_image) {
  return (device_image->bytes == NULL || device_image->channels != 3);
}
