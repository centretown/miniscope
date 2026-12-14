#include "loopback.h"
#include "../log/log.h"
#include "process.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char *device_location = "/dev";
static char *control_device = "/dev/v4l2loopback";
static char *control_device_name = "v4l2loopback";
static char *control_probe = "modprobe";
// static char *control_program = "v4l2loopback-ctl";

int load_v4l_loopback_module() {
  int ret = run_system_command(control_probe, 1, control_device_name);
  return ret;
}

int remove_v4l_loopback_module() {
  int ret =
      run_system_command(control_probe, 2, "--remove", control_device_name);
  return ret;
}

int is_v4l_loopback_module_loaded() {
  struct stat statbuf;
  int status = stat(control_device, &statbuf);
#ifdef DEV_DEBUG
  if (status) {
    print_log(DEV_LOG_ERROR,
              "is_v4l_loopback_module_loaded: failed to detect %s",
              control_device_name);
    report_error();
  } else {
    print_log(DEV_LOG_ERROR,
              "is_v4l_loopback_module_loaded: succeeded in detecting %s",
              control_device_name);
  }
#endif
  return status;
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
