#include "config.h"
#include "../allocator/allocator.h"
#include "../flags/flags.h"
#include "../flags/flags_mod.h"
#include "../log/log.h"
#include "../messages/messages.h"
#include "../vendor/flag.h"
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

#include "../device/loopback.h"
#include "../device/process.h"

int process(int argc, char **argv);

int main(int argc, char **argv) {
  int status = process(argc, argv);
  memory_free();
  return status;
}

int process(int argc, char **argv) {
  initialiaze_flags();
  initialiaze_mod_flags();
  parse_flag_group(*flag_mod, mod_spec, mod_spec_size);
  parse_flag_group(*flag_cam, cam_spec, cam_spec_size);
  process_flags(argc, argv);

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

  for (int i = 0; !stop_now && i < cam_spec_size; i++) {
    if (!cam_spec[i].value) {
      continue;
    }
    switch (i) {
    case CAMERA_SETUP:
      status = config_ctl_caps();
      break;
    case CAMERA_LIST:
      status = config_list_devices();
      break;
    }
  }

  return 0;
}

int config_mod_add() { return 0; }
int config_mod_delete() { return 0; }

int config_mod_detect() {
  int loaded = is_v4l_loopback_module_loaded();
  print_log(DEV_LOG_INFO, "test_mod_detect.is_v4l_loopback_module_loaded=%s",
            (loaded) ? "true" : "false");
  return 0;
}

int config_ctl_caps() {
  int loaded = is_v4l_loopback_module_loaded();
  if (!loaded && getuid()) {
    print_log(DEV_LOG_WARN, "%s", ADMIN_REQUIRED);
    return 0;
  }

  if (!loaded) {
    int status = load_v4l_loopback_module();
    if (status) {
      print_log(DEV_LOG_FATAL, "%s", MODULE_FAILED, status);
      return -1;
    }
  }

  int status = v4l_loopback_device_set_caps(*flag_loop);
  if (status) {
    print_log(DEV_LOG_FATAL,
              "test_ctl_caps.v4l_loopback_device_set_caps failed: "
              "status=%d",
              status);
    return -1;
  }

  return 0;
}

void show_controls(Device *device, control_list *device_controls) {
  int fd = device->fd;
  for (int i = 0; i < device_controls->size; i++) {
    struct v4l2_queryctrl *query_ctrl = &device_controls->controls[i];
    struct v4l2_control ctrl = {.id = query_ctrl->id, .value = -1};
    int status = ioctl(fd, VIDIOC_G_CTRL, &ctrl);
    if (status) {
#ifdef DEV_DEBUG
      report_error();
      print_log(DEV_DEBUG, "current value is unknown");
#endif
    }
    printf("  %s\n", query_ctrl->name);
    // printf("id:              %d\n", query_ctrl->id);
    printf("\tvalue:           %d\n", ctrl.value);
    printf("\tminimum:         %d\n", query_ctrl->minimum);
    printf("\tmaximum:         %d\n", query_ctrl->maximum);
    printf("\tstep:            %d\n", query_ctrl->step);
    printf("\tdefault_value:   %d\n", query_ctrl->default_value);
  }
}

void show_info(DeviceInfo *info) {
  printf("  path:           %s\n", info->path);
  printf("  name:           %s\n", info->name);
  printf("  driver_name:    %s\n", info->driver_name);
  printf("  driver_version: %d.%d.%d\n", info->driver_version[0],
         info->driver_version[1], info->driver_version[2]);
}

void show_config(DeviceConfig *config) {
  char fourcc_buf[5] = {0};
  from_fourcc(config->pixel_format, fourcc_buf);
  printf("\tpixel format:    %s\n", fourcc_buf);
  printf("\twidth:           %d\n", config->width);
  printf("\theight:          %d\n", config->height);
  printf("\tfps:             %d/%d\n", config->fps.denominator,
         config->fps.numerator);
}

int config_list_devices() {
#define MAX_DEV_INFO 32
  DeviceInfo infos[MAX_DEV_INFO] = {0};
  int device_count = find_devices(infos, sizeof(infos) / sizeof(infos[0]));
  if (device_count < 0) {
    print_log(DEV_LOG_ERROR,
              "config_list_devices.find_devices_shallow failed: "
              "status=%d",
              device_count);
    return -1;
  }

  for (int i = 0; i < device_count; i++) {
    printf("camera: %d\n", i);
    show_info(&infos[i]);
    Device device = {.path = infos[i].path};
    int status = device_open(&device);
    if (status) {
      print_log(DEV_LOG_ERROR,
                "config_list_devices.device_open %s failed %d"
                "status=%d",
                device.path, device_count);
      continue;
    }
    control_list device_controls = {0};
    status = device_get_controls(&device, &device_controls);
    if (status) {
      print_log(DEV_LOG_ERROR, "test_find_devices.device_get_controls %d",
                status);
      report_error();
      device_close(&device);
      continue;
    }
    printf("controls:\n");
    show_controls(&device, &device_controls);

    DeviceConfig configs[32] = {0};
    size_t config_count = 0;
    status =
        device_list_configs(&device, configs, sizeof(configs), &config_count);
    if (status) {
      print_log(DEV_LOG_ERROR, "test_find_devices.device_list_configs failed");
      report_error();
      device_close(&device);
      continue;
    }

    printf("configurations:\n");
    for (int config = 0; config < config_count; config++) {
      printf("  configuration: %d\n", config);
      show_config(&configs[config]);
    }
    device_close(&device);
    printf("\n");
  }

  return 0;
}
