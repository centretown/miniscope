#include "loopback.h"
#include "process.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static char *control_device_name = "v4l2loopback";
static char *control_probe = "modprobe";

int load_v4l_loopback_module() {
  int ret = run_program(
      control_probe, "v4l2loopback", "video_nr=20,22,24,26,28,30",
      "card_label=\"virtual  camera 0,virtual camera 1,virtual camera "
      "2,virtual camera 3,virtual camera 4,virtual camera 5\"",
      NULL);

  return ret;
}

int remove_v4l_loopback_module() {
  int ret = run_program(control_probe, "--remove", "--first-time",
                        control_device_name, NULL);
  return ret;
}
