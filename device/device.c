#include "device.h"
#include "../log/log.h"
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>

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

volatile sig_atomic_t sig_atomic = 0;
void signal_handler(int signal) { sig_atomic = signal; }

const char *wrong_device = "not a V4L capture device";
static const uint32_t buffer_invalid = -1;

const char *loop_back_driver_name = "v4l2 loopback";
const char *uvc_driver_name = "uvcvideo";

const struct v4l2_frmsize_discrete common_sizes[] = {
    {160, 120},   {176, 144},   {320, 180},   {320, 240},
    {352, 288},   {640, 360},   {640, 480},   {800, 600},
    {960, 540},   {1024, 768},  {1280, 720},  {1280, 960},
    {1600, 1200}, {1920, 1080}, {3840, 2160}, {7680, 4320},
};
const size_t common_size_counter =
    sizeof(common_sizes) / sizeof(common_sizes[0]);
const struct v4l2_fract common_intervals[] = {
    {1, 5}, {1, 10}, {1, 15}, {1, 25}, {1, 30}, {1, 60},
};
const size_t common_interval_count =
    sizeof(common_intervals) / sizeof(common_intervals[0]);

int device_get_controls(Device *device, control_list *device_controls) {
  int status = fd_get_controls(device->fd, device_controls);
  if (status) {
    return status;
  }

  return 0;
}

int fd_get_controls(int fd, control_list *device_controls) {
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

void log_device_config(DeviceConfig *config) {
  char fourcc_buf[5] = {0};
  from_fourcc(config->pixel_format, fourcc_buf);
  print_log(DEV_LOG_INFO, "pixel format:    %s", fourcc_buf);
  print_log(DEV_LOG_INFO, "width:           %d", config->width);
  print_log(DEV_LOG_INFO, "height:          %d", config->height);
  print_log(DEV_LOG_INFO, "fps:             %d/%d", config->fps.denominator,
            config->fps.numerator);
}

void log_device_info(DeviceInfo *info) {
  print_log(DEV_LOG_INFO, "%s", info->path);
  print_log(DEV_LOG_INFO, "device a camera: %d", info->is_camera);
  print_log(DEV_LOG_INFO, "name:            %s", info->name);
  print_log(DEV_LOG_INFO, "driver_name:     %s", info->driver_name);
  print_log(DEV_LOG_INFO, "driver_version:  %d.%d.%d", info->driver_version[0],
            info->driver_version[1], info->driver_version[2]);
}

int device_log_controls(Device *device, control_list *device_controls) {
  return fd_log_controls(device->fd, device_controls);
}

int fd_log_controls(int fd, control_list *device_controls) {
  for (int i = 0; i < device_controls->size; i++) {
    struct v4l2_queryctrl *query_ctrl = &device_controls->controls[i];
    struct v4l2_control ctrl = {.id = query_ctrl->id, .value = -1};
    int status = ioctl(fd, VIDIOC_G_CTRL, &ctrl);
    if (status) {
#ifdef DEV_DEBUG
      report_error();
      print_log(DEV_LOG_INFO, "current value is unknown");
#endif
    }
    print_log(DEV_LOG_INFO,
              "%s id=%d value=%d, minimum=%d, maximum=%d, step=%d, default=%d",
              query_ctrl->name, query_ctrl->id, ctrl.value, query_ctrl->minimum,
              query_ctrl->maximum, query_ctrl->step, query_ctrl->default_value);
  }
  return 0;
}

int device_info(Device *device, DeviceInfo *info) {
  return fd_info(device->fd, info);
}

int path_info(const char *pathname, DeviceInfo *info) {
  int fd = open(pathname, O_RDONLY);
  if (fd == -1) {
    print_log(DEV_LOG_ERROR, "path_info.open open %s", pathname);
    report_error();
    return -1;
  }
  strncpy(info->path, pathname, sizeof(info->path) - 1);
  int status = fd_info(fd, info);
  if (status) {
#ifdef DEV_DEBUG
    print_log(DEV_LOG_WARN, "device %s is not a camera", info->path);
#endif
    close(fd);
    return -1;
  }
  close(fd);
  return 0;
}

int fd_info(int fd, DeviceInfo *info) {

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

int fd_enum_frame_ivals(int32_t fd, int32_t pixel_format, int32_t width,
                        int32_t height, struct v4l2_fract *ivals,
                        size_t ival_max, size_t *pival_count) {
  char fourcc_buf[5] = {0};
  from_fourcc(pixel_format, fourcc_buf);
#ifdef DEV_DEBUG
  print_log(DEV_LOG_INFO,
            "fd_enum_frame_ivals. pixelFormat=%s width=%d height=%d",
            fourcc_buf, width, height);
#endif

  int ival_count = *pival_count = 0;
  struct v4l2_frmivalenum frmivalenum = {0};

  for (size_t ival_index = 0; ival_index < ival_max; ival_index++) {
    frmivalenum = (struct v4l2_frmivalenum){
        .index = ival_index,
        .pixel_format = pixel_format,
        .width = width,
        .height = height,
    };
    int status = ioctl(fd, VIDIOC_ENUM_FRAMEINTERVALS, &frmivalenum);
    if (status) {
      if (errno != EINVAL) {
        print_log(DEV_LOG_ERROR,
                  "fd_enum_frame_ivals.VIDIOC_ENUM_FRAMEINTERVALS failed "
                  "format=%s width=%d height=%d index=%d",
                  fourcc_buf, width, height, ival_index);
        report_error();
        return -1;
      }
#ifdef DEV_DEBUG
      print_log(DEV_DEBUG,
                "fd_enum_frame_ivals.VIDIOC_ENUM_FRAMEINTERVALS EINVAL "
                "format=%s width=%d height=%d index=%d",
                fourcc_buf, width, height, ival_index);
#endif
      // assume EINVAL means and of ivals
      *pival_count = ival_count;
      return 0;
    }

    if (frmivalenum.type == V4L2_FRMIVAL_TYPE_DISCRETE) {
      ivals[ival_count] = frmivalenum.discrete;
      ival_count++;
      continue;
    }

    if (frmivalenum.type != V4L2_FRMIVAL_TYPE_DISCRETE &&
        frmivalenum.type != V4L2_FRMIVAL_TYPE_CONTINUOUS &&
        frmivalenum.type != V4L2_FRMIVAL_TYPE_STEPWISE) {
      print_log(DEV_LOG_ERROR,
                "fd_enum_frame_ivals.frmivalenum.type=%d id unknown",
                frmivalenum.type);
      report_error();
      return -1;
    }
    break;
  }

  struct v4l2_frmival_stepwise stepwise = frmivalenum.stepwise;
  uint32_t min_denom = stepwise.min.denominator;
  uint32_t min_numer = stepwise.min.numerator;

  uint32_t max_denom = stepwise.max.denominator;
  uint32_t max_numer = stepwise.max.numerator;
#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "min_denom=%d min_numer=%d", min_numer, min_denom);
  print_log(DEV_DEBUG, "max_denom=%d max_numer=%d", max_denom, max_numer);
#endif

  struct v4l2_fract interval = {0};
  for (int i = 0; i < common_interval_count; i++) {
    interval = common_intervals[i];
    if (interval.numerator * min_denom < min_numer * interval.numerator ||
        interval.numerator * max_denom > max_numer * interval.denominator) {
      continue;
    }
    ivals[ival_count] = interval;
    ival_count++;
  }

  ivals[ival_count] = interval;
  ival_count++;

  *pival_count = ival_count;
  return 0;
}

int fd_enum_frame_sizes(int fd, uint32_t pixel_format,
                        struct v4l2_frmsize_discrete frame_sizes[],
                        size_t frame_size_max, size_t *psize_counter) {

  if (pixel_format == 0) {
    print_log(DEV_LOG_ERROR, "fd_enum_frame_sizes invalid pixel format %d",
              pixel_format);
    return -1;
  }
  char fourcc_buf[5] = {0};
  from_fourcc(pixel_format, fourcc_buf);
#ifdef DEV_DEBUG
  print_log(DEV_LOG_INFO, "fd_enum_frame_sizes. pixelFormat=%s", fourcc_buf);
#endif
  int size_counter = *psize_counter = 0;
  struct v4l2_frmsizeenum frmsizeenum = {0};

  for (int index = 0; index < frame_size_max; index++) {

    frmsizeenum = (struct v4l2_frmsizeenum){
        .index = index,
        .pixel_format = pixel_format,
    };

    int status = ioctl(fd, VIDIOC_ENUM_FRAMESIZES, &frmsizeenum);
    if (status) {
      if (errno != EINVAL) {
        print_log(DEV_LOG_ERROR, "fd_enum_frame_sizes.VIDIOC_ENUM_FMT failed");
        report_error();
        return -1;
      }
#ifdef DEV_DEBUG
      print_log(DEV_DEBUG,
                "fd_enum_frame_sizes.VIDIOC_ENUM_FMT return EINVAL index=%d "
                "pixel_format=%d type=%d counted=%d",
                frmsizeenum.index, frmsizeenum.pixel_format, frmsizeenum.type,
                size_counter);
#endif
      // assume EINVAL means end of sizes
      *psize_counter = size_counter;
      return 0;
    }

    if (frmsizeenum.type != V4L2_FRMIVAL_TYPE_DISCRETE &&
        frmsizeenum.type != V4L2_FRMIVAL_TYPE_CONTINUOUS &&
        frmsizeenum.type != V4L2_FRMIVAL_TYPE_STEPWISE) {
      print_log(DEV_LOG_ERROR,
                "fd_enum_frame_ivals.frmivalenum.type=%d id unknown",
                frmsizeenum.type);
      report_error();
      return -1;
    }

    if (frmsizeenum.type == V4L2_FRMSIZE_TYPE_DISCRETE) {
      frame_sizes[size_counter] = frmsizeenum.discrete;
      size_counter++;
      continue;
    }

    if (frmsizeenum.type == V4L2_FRMSIZE_TYPE_CONTINUOUS ||
        frmsizeenum.type == V4L2_FRMSIZE_TYPE_STEPWISE) {
#ifdef DEV_DEBUG
      print_log(DEV_DEBUG,
                "fd_enum_frame_sizes.VIDIOC_ENUM_FMT %s frmsizeenum.type=%d",
                (frmsizeenum.type == V4L2_FRMSIZE_TYPE_CONTINUOUS)
                    ? "CONTINUOUS"
                    : "STEPWISE",
                frmsizeenum.type);
#endif
      break;
    }
    print_log(DEV_LOG_ERROR,
              "fd_enum_frame_sizes.VIDIOC_ENUM_FMT unknown frmsizeenum.type=%d",
              frmsizeenum.type);
    return -1;
  }

  struct v4l2_frmsize_stepwise stepwise = frmsizeenum.stepwise;
  for (int i = 0; i < common_size_counter; i++) {
    struct v4l2_frmsize_discrete common = common_sizes[i];
    if (common.width < stepwise.min_width ||
        common.width > stepwise.max_width ||
        (common.width - stepwise.min_width) % stepwise.step_width != 0) {
      continue;
    }
    if (common.height < stepwise.min_height ||
        common.height > stepwise.max_height ||
        (common.height - stepwise.min_height) % stepwise.step_height != 0) {
      continue;
    }
    frame_sizes[size_counter] = common;
    size_counter++;
  }

  frame_sizes[size_counter] = (struct v4l2_frmsize_discrete){
      .width = stepwise.max_width,
      .height = stepwise.max_height,
  };
  size_counter++;
  *psize_counter = size_counter;
  return 0;
}

uint32_t to_fourcc(char fourcc_buf[5]) {
  return (fourcc_buf[0]) + (fourcc_buf[1] << 8) + (fourcc_buf[2] << 16) +
         (fourcc_buf[3] << 24);
}

void from_fourcc(uint32_t fourcc, char fourcc_buf[5]) {
  fourcc_buf[0] = fourcc & 0xff;
  fourcc_buf[1] = (fourcc >> 8) & 0xff;
  fourcc_buf[2] = (fourcc >> 16) & 0xff;
  fourcc_buf[3] = (fourcc >> 24) & 0xff;
  fourcc_buf[4] = 0;
}

int fd_get_config(int fd, DeviceConfig *config) { return 0; }

int device_list_configs(Device *device, DeviceConfig config[],
                        size_t config_max, size_t *pconfig_count) {
  return fd_list_configs(device->fd, config, config_max, pconfig_count);
}

int fd_list_configs(int fd, DeviceConfig configs[], size_t config_max,
                    size_t *pconfig_count) {

  size_t config_count = *pconfig_count = 0;

  for (int config_index = 0; config_index < config_max; config_index++) {
    // enumerate formats
    struct v4l2_fmtdesc format_desc = {
        .index = config_index,
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
    };
    int status = ioctl(fd, VIDIOC_ENUM_FMT, &format_desc);
    if (status) {
      if (errno != EINVAL) {
        print_log(DEV_LOG_ERROR, "fd_list_configs.VIDIOC_ENUM_FMT failed");
        report_error();
        return -1;
      }
      break;
    }

    // enumerate sizes for this format
    struct v4l2_frmsize_discrete frame_sizes[MAX_FRAME_SIZES] = {0};
    const int max_frame_sizes = MAX_FRAME_SIZES;
    size_t frame_counter = 0;
    status = fd_enum_frame_sizes(fd, format_desc.pixelformat, frame_sizes,
                                 max_frame_sizes, &frame_counter);
    if (frame_counter == 0) {
#ifdef DEV_DEBUG
      print_log(DEV_LOG_WARN,
                "fd_list_configs,fd_enum_frame_sizes frame_counter=%d",
                frame_counter);
#endif
      break;
    }
    // enumerate frame rates for each size for the given pixel format
    for (int frame_index = 0; frame_index < frame_counter; frame_index++) {
      struct v4l2_fract ivals[MAX_FRACT] = {0};
      size_t ival_count = 0;
      status = fd_enum_frame_ivals(
          fd, format_desc.pixelformat, frame_sizes[frame_index].width,
          frame_sizes[frame_index].height, ivals, MAX_FRACT, &ival_count);
      if (status) {
        print_log(DEV_LOG_ERROR,
                  "fd_enum_frame_sizes.fd_enum_frame_ivals failed config=%d "
                  "ival_count=%d",
                  config_index, ival_count);
        report_error();
        return -1;
      }
#ifdef DEV_DEBUG
      print_log(DEV_DEBUG,
                "fd_enum_frame_sizes.fd_enum_frame_ivals config=%d "
                "ival_count=%d",
                config_index, ival_count);
#endif

      for (int ival = 0; ival < ival_count; ival++) {
        configs[config_count].pixel_format = format_desc.pixelformat;
        configs[config_count].width = frame_sizes[frame_index].width;
        configs[config_count].height = frame_sizes[frame_index].height;
        configs[config_count].fps.denominator = ivals[ival].denominator;
        configs[config_count].fps.numerator = ivals[ival].numerator;
        config_count++;
      }
    }
  }

  *pconfig_count = config_count;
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
    char fourcc_buf[5];
    from_fourcc(device->fmt.type, fourcc_buf);
    print_log(DEV_LOG_ERROR, "device_turn_on:VIDIOC_STREAMON %s:%s",
              device->path, fourcc_buf);
    report_error();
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

int device_capture_image(Device *device, byte_image *device_image) {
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

int device_image_invalid(byte_image *device_image) {
  return (device_image->bytes == NULL || device_image->channels != 3);
  // return (device_image->bytes == NULL);
}

void device_handle_interrupt() {
  signal(SIGINT, signal_handler);
  print_log(DEV_LOG_INFO, "Waiting for signal: %s", strsignal(SIGINT));
}
