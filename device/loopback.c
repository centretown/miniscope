#include "loopback.h"
#include "../log/log.h"
#include "device.h"
#include "process.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static char *device_location = "/dev";
static char *control_device = "/sys/module/v4l2loopback";
static char *control_device_a = "/dev/v4l2loopback";
static char *control_device_name = "v4l2loopback";
static char *control_probe = "modprobe";
static char *control_program = "v4l2loopback-ctl";
static char *control_program_a =
    "/home/dave/src/v4l2loopback/utils/v4l2loopback-ctl";
//
// Usage: v4l2loopback-ctl [OPTIONS]
//   or:  v4l2loopback-ctl add [OPTIONS] [<outputdevice> [<capturedevice>]]
//   or:  v4l2loopback-ctl delete <device>
//   or:  v4l2loopback-ctl list [OPTIONS]
//   or:  v4l2loopback-ctl query [OPTIONS] <device>
//   or:  v4l2loopback-ctl set-fps <device> <fps>
//   or:  v4l2loopback-ctl get-fps <device>
//   or:  v4l2loopback-ctl set-caps <device> <caps>
//   or:  v4l2loopback-ctl get-caps <device>
//   or:  v4l2loopback-ctl set-timeout-image [OPTIONS] <device> <image>

void check_sudo() {
  if (getuid()) {
    print_log(DEV_LOG_WARN, "Try using sudo");
  }
}

// v4l2loopback-ctl add
//  --buffers <num>4
//  --max-height 1440/2160
//  --max-width 2560/3840
//  --min-height 1440/2160
//  --min-width 2560/3840
//  --max-openers 1
int v4l_loopback_device_add() {
  // const char *const list[] = {
  int status = run_program(control_program_a, "add", "--buffers 4",
                           "--max-height 2160", "--max-width 3840",
                           "--min-height 720", "--min-width 1280", NULL);
  return status;
}
// sudo v4l2loopback-ctl set-caps 'MJPG:3840x2160@30/1' /dev/video4
//
int control_set_value(int fd, int cid, int value) {
  struct v4l2_control ctrl = {.id = cid, .value = value};
  int status = ioctl(fd, VIDIOC_S_CTRL, &ctrl);
  if (status) {
    print_log(DEV_LOG_ERROR, "control_set_value.VIDIOC_S_CTRL failed=%d:%d",
              cid, status);
  }
  return status;
}

#define FPS_BUFFER_SIZE 128
int result = 1;
char sys_device_name[FPS_BUFFER_SIZE] = {0};
char fps_buffer[FPS_BUFFER_SIZE] = {0};

int loopback_control_set_fps(const char *devicename, const char *fps) {

  char *device_suffix = strrchr(devicename, '/');
  if (device_suffix == NULL) {
    print_log(DEV_LOG_ERROR, "loopback_control_set_fps.%s invalid device name",
              devicename);
    return -1;
  }

  snprintf(sys_device_name, sizeof(sys_device_name) - 1,
           "/sys/devices/virtual/video4linux%s/%s", device_suffix, "format");

#ifdef DEV_DEBUG
  print_log(DEV_LOG_INFO, "loopback_control_set_fps.%s", sys_device_name);
#endif

  int fd = open(sys_device_name, O_WRONLY);
  if (fd < 0) {
    print_log(DEV_LOG_ERROR, "loopback_control_set_fps. failed to open %s",
              sys_device_name);
    report_error();
    check_sudo();
    return -1;
  }

  size_t length = snprintf(fps_buffer, sizeof(fps_buffer) - 1, "@%s", fps);
  int status = write(fd, fps_buffer, length);
  if (status < 0) {
    print_log(DEV_LOG_ERROR, "loopback_control_set_fps. failed to set fps %s",
              sys_device_name);
    report_error();
    goto done;
  }

  result = 0;
done:
  close(fd);
  return 0;
}

int v4l_loopback_device_set_caps(const char *device_path) {
  int fd = open(device_path, O_RDWR);
  if (fd == -1) {
    print_log(DEV_LOG_ERROR, "device_open: open %s", device_path);
    report_error();
    return -1;
  }

  struct v4l2_capability vid_caps;

  int status = ioctl(fd, VIDIOC_QUERYCAP, &vid_caps);
  if (status == -1) {
    print_log(DEV_LOG_ERROR,
              "Query device capabilities failed (VIDIOC_QUERYCAP)");
    report_error();
    goto done;
  }

  struct v4l2_format vid_format = {0};
  vid_format.type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
  status = ioctl(fd, VIDIOC_G_FMT, &vid_format);
  if (status == -1) {
    report_error();
    return -1;
  }

  vid_format.fmt.pix.width = 3840;
  vid_format.fmt.pix.height = 2160;
  char fourcc_buf[5] = "MJPG";
  unsigned int fourcc = (fourcc_buf[0]) + (fourcc_buf[1] << 8) +
                        (fourcc_buf[2] << 16) + (fourcc_buf[3] << 24);
  vid_format.fmt.pix.pixelformat = fourcc;
  status = ioctl(fd, VIDIOC_S_FMT, &vid_format);
  if (status == -1) {
    report_error();
    return -1;
  }

  DeviceControls controls = {0};
  controls.capacity = DEVICE_MAX_CONTROLS;
  status = get_controls(fd, &controls);
  if (status == -1) {
    return -1;
  }
  for (int i = 0; i < controls.size; i++) {
    print_log(DEV_LOG_INFO, "%d id:%d name=%s", i, controls.controls[i].id,
              controls.controls[i].name);
    if (!strncmp((char *)controls.controls[i].name, "keep_format",
                 sizeof(controls.controls[i].name))) {
      status = control_set_value(fd, controls.controls[i].id, 1);
      if (status) {
        print_log(DEV_LOG_ERROR,
                  "v4l_loopback_device_set_caps.control_set_value failed");
      }
#ifdef DEV_DEBUG
      print_log(DEV_LOG_INFO, "keep_format succeeded");
#endif
    }

    if (!strncmp((char *)controls.controls[i].name, "sustain_framerate",
                 sizeof(controls.controls[i].name))) {
      loopback_control_set_fps(device_path, "30");

      status = control_set_value(fd, controls.controls[i].id, 1);
      if (status) {
        print_log(DEV_LOG_ERROR,
                  "v4l_loopback_device_set_caps.control_set_value failed");
      }
#ifdef DEV_DEBUG
      print_log(DEV_LOG_INFO, "sustain_framerate succeeded");
#endif
    }
  }
  // status = run_program(control_program_a, "set-caps", device_path,
  //                      "MJPG:3840x2160@30", NULL);
  // if (status) {
  //   check_sudo();
  // }
done:
  close(fd);
  return status;
}

int v4l_loopback_device_delete(const char *device_path) {
  int status = run_program(control_program_a, "delete", device_path, NULL);
  if (status && getuid()) {
    print_log(DEV_LOG_WARN, "Try using sudo");
  }
  return status;
}

int v4l_loopback_device_list() {
  int status = run_program(control_program_a, "list", NULL);
  if (status) {
    check_sudo();
  }
  return status;
}

int v4l_loopback_device_query(const char *device_path) {
  int status = run_program(control_program_a, "query", device_path, NULL);
  if (status) {
    check_sudo();
  }
  return status;
}

// TODO: process.c.open_module with system command this function forced sudo
// password request without sudo on the command line
int open_module() {
  int fd = open(control_device, O_RDONLY);
  if (fd == -1) {
    print_log(DEV_LOG_FATAL, "open_module: failed to open module %s",
              control_device);
    return -1;
  }
  close(fd);
  return 0;
}

int load_v4l_loopback_module() {
  int ret =
      run_program(control_probe, "--first-time", control_device_name, NULL);
  if (ret) {
    check_sudo();
  }
  return ret;
}

int remove_v4l_loopback_module() {
  int ret = run_program(control_probe, "--remove", "--first-time",
                        control_device_name, NULL);
  if (ret) {
    check_sudo();
  }
  return ret;
}

int is_v4l_loopback_module_loaded() {
  struct stat statbuf = {0};
  int status = stat(control_device, &statbuf);
#ifdef DEV_DEBUG
  if (status) {
    print_log(DEV_LOG_WARN,
              "is_v4l_loopback_module_loaded: failed to detect %s",
              control_device);
    report_warning();
  } else {
    print_log(DEV_LOG_INFO,
              "is_v4l_loopback_module_loaded: succeeded in detecting %s",
              control_device);
  }
#endif
  return !status;
}

// non-zero if accepted
int is_v4l_loopback_device(const struct dirent *entry) {
  // V4L2_CAP_VIDEO_CAPTURE
  return 0;
}

int scan_v4l_loopback_devices(struct dirent ***namelist) {
  // scandir(const char *__restrict dir, struct dirent ***__restrict namelist,
  //         int (*selector)(const struct dirent *),
  //         int (*cmp)(const struct dirent **, const struct dirent **)) ;

  DIR *dir = opendir(device_location);
  if (dir == NULL) {
    print_log(DEV_LOG_ERROR, "is_v4l_loopback_module_loaded: failed to open %s",
              device_location);
    report_error();
    return 1;
  }

  struct dirent *entry = readdir(dir);

  for (; entry != NULL; entry = readdir(dir)) {

#ifdef DEV_DEBUG
    print_log(DEV_LOG_INFO, "%s", entry->d_name);
#endif

    if (!strcmp(entry->d_name, control_device_name)) {
#ifdef DEV_DEBUG
      print_log(DEV_LOG_INFO, "found %s", entry->d_name);
#endif
      return 1;
    }
  }

#ifdef DEV_DEBUG
  print_log(DEV_LOG_INFO, "did not find %s", control_device_name);
#endif
  return 0;
}

int loopback_open(Device *device) { return 0; }
