#include "config.h"
#include "../flags/flags.h"
#include "../flags/flags_mod.h"
#include "../log/log.h"
#include "../vendor/flag.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

#include "../device/loopback.h"
#include "../device/process.h"

int main(int argc, char **argv) {
  initialiaze_flags();
  initialiaze_mod_flags();
  process_flags(argc, argv);
  parse_flag_group(*flag_mod, mod_spec, mod_spec_size);
  parse_flag_group(*flag_ctl, ctl_spec, ctl_spec_size);

  int status = 0;
  int stop_now = 0;

  for (int i = 0; !stop_now && i < mod_spec_size; i++) {
    if (!mod_spec[i].value) {
      continue;
    }
    switch (i) {
    case MOD_ADD:
      status = config_mod_add();
      if (status) {
        print_log(DEV_LOG_FATAL, "config_mod_add failed");
        return status;
      }
      break;
    case MOD_DELETE:
      status = config_mod_delete();
      if (status) {
        print_log(DEV_LOG_FATAL, "config_mod_delete failed");
        return status;
      }
      break;
    case MOD_DETECT:
      status = config_mod_detect();
      if (status) {
        print_log(DEV_LOG_FATAL, "config_mod_detect failed");
        return status;
      }
      break;
    }
  }

  for (int i = 0; !stop_now && i < ctl_spec_size; i++) {
    if (!ctl_spec[i].value) {
      continue;
    }
    switch (i) {
    case DEV_CTL_CAPS:
      status = config_ctl_caps();
      break;
    case DEV_CTL_LIST:
      status = config_list_devices();
      break;
    }
  }
}

int config_mod_add() { return 0; }
int config_mod_delete() { return 0; }

int config_mod_detect() {
  int loaded = is_v4l_loopback_module_loaded();
  print_log(DEV_LOG_INFO, "test_mod_detect.is_v4l_loopback_module_loaded=%s",
            (loaded) ? "true" : "false");
  return 0;
}

int config_ctl_caps() { return 0; }

int config_list_devices() {
#define MAX_DEV_INFO 32
  DeviceInfo infos[MAX_DEV_INFO] = {0};
  int count = find_devices(infos, sizeof(infos) / sizeof(infos[0]));
  if (count < 0) {
    print_log(DEV_LOG_ERROR,
              "config_list_devices.find_devices_shallow failed: "
              "status=%d",
              count);
    return -1;
  }

  for (int i = 0; i < count; i++) {
    log_device_info(&infos[i]);
    Device device = {.path = infos[i].path};
    int status = device_open(&device);
    if (status) {
      print_log(DEV_LOG_ERROR,
                "config_list_devices.device_open %s failed %d"
                "status=%d",
                device.path, count);
      continue;
    }
    DeviceControls device_controls = {0};
    device_log_controls(&device, &device_controls);
    print_log(DEV_LOG_INFO, "");
  }

  return 0;
}
