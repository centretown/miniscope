#include "loopback.h"
#include "../log/log.h"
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
static char *control_device_name = "v4l2loopback";
static char *control_probe = "modprobe";
static char *control_program = "v4l2loopback-ctl";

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

// v4l2loopback-ctl add
//  --buffers <num>4
//  --max-height 1440/2160
//  --max-width 2560/3840
//  --min-height 1440/2160
//  --min-width 2560/3840
//  --max-openers 1
int v4l_loopback_device_add() {
  // const char *const list[] = {
  int status = run_program(control_program, "add", "--buffers 4",
                           "--max-height 2160", "--max-width 3840",
                           "--min-height 720", "--min-width 1280", NULL);
  if (status) {
    print_log(DEV_LOG_WARN, "Try using sudo");
  }
  return status;
}

int v4l_loopback_device_delete(const char *device_path) {
  int status = run_program(control_program, "delete", device_path, NULL);
  if (status) {
    print_log(DEV_LOG_WARN, "Try using sudo");
  }
  return status;
}

int v4l_loopback_device_list() {
  int status = run_program(control_program, "list", NULL);
  if (status) {
    print_log(DEV_LOG_WARN, "Try using sudo");
  }
  return status;
}

int v4l_loopback_device_query(const char *device_path) {
  int status = run_program(control_program, "query", device_path, NULL);
  if (status) {
    print_log(DEV_LOG_WARN, "Try using sudo");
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
    print_log(DEV_LOG_WARN, "Try using sudo");
  }
  return ret;
}

int remove_v4l_loopback_module() {
  int ret = run_program(control_probe, "--remove", "--first-time",
                        control_device_name, NULL);
  if (ret) {
    print_log(DEV_LOG_WARN, "Try using sudo");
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
