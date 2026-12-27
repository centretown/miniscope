#include "setup.h"
#include "../allocator/allocator.h"
#include "../flags/flags.h"
// #include "../flags/flags_mod.h"
#include "../log/log.h"
#include "../messages/messages.h"
#include "../vendor/flag.h"
#include <string.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

#include "../device/loopback.h"
#include "../device/process.h"

int process(int argc, char **argv);

bool *flag_module_load = NULL;
bool *flag_module_detect = NULL;
bool *flag_module_unload = NULL;
bool *flag_activate = NULL;
bool *flag_details = NULL;
bool *flag_summary = NULL;

int main(int argc, char **argv) {
  int status = process(argc, argv);
  mem_free();
  return status;
}

int process(int argc, char **argv) {
  initialiaze_flags();

  flag_summary = flag_bool("-summary", false,
                           "List summary for all real and virtual cameras.");
  flag_details = flag_bool("-details", false,
                           "List details for all real and virtual cameras.");
  flag_activate = flag_bool("-activate", false,
                            "Activate all virtual cameras (requires sudo).\n"
                            "\tNOTE: When --virtual camera is specified\n"
                            "\tonly that camera will be activated.");
  flag_module_detect = flag_bool(
      "-detect", false, "Unload the virtual camera module (requires sudo).");
  flag_module_load = flag_bool(
      "-load", false, "Load the virtual camera module (requires sudo).");
  flag_module_unload = flag_bool(
      "-unload", false, "Check to see if virtual camera module is loaded.");

  process_flags(argc, argv);

  int status = 0;
  bool anyflags = false;

  anyflags = anyflags || *flag_module_unload;
  if (*flag_module_unload) {
    anyflags = true;
    status = setup_mod_unload();
    if (status) {
      print_log(DEV_LOG_FATAL, "The v4l2loopback module failed to unload.");
      return status;
    }
#ifdef DEV_DEBUG
    print_log(DEV_LOG_INFO,
              "The v4l2loopback module has been successfully unloaded.");
#endif
  }

  if (*flag_module_load) {
    anyflags = true;
    status = setup_mod_load();
    if (status) {
      print_log(DEV_LOG_FATAL, "The v4l2loopback module failed to load.");
      return status;
    }
#ifdef DEV_DEBUG
    print_log(DEV_LOG_INFO,
              "The v4l2loopback module has been successfully loaded.");
#endif
  }

  if (*flag_module_detect) {
    anyflags = true;
    status = setup_mod_detect();
    if (status) {
      print_log(DEV_LOG_FATAL, "Detect module failed.");
      return status;
    }
  }

  if (*flag_activate) {
    anyflags = true;
    status = setup_activate();
    if (status) {
      print_log(DEV_LOG_FATAL, "The virtual cameras failed to activate.");
      return status;
    }
    print_paragraph(PARA_HEADING, "The virtual cameras have been activated.\n");
  }

  anyflags = anyflags || *flag_details;
  if (*flag_details) {
    status = setup_display_details();
    if (status) {
      print_log(DEV_LOG_FATAL, "List cameras failed.");
      return status;
    }
  }

  if (*flag_summary || !anyflags) {
    status = setup_display_summary();
    if (status) {
      print_log(DEV_LOG_FATAL, "List cameras failed.");
      return status;
    }
  }

  return 0;
}

void print_module_detected_message(int loaded) {
  print_paragraph(PARA_HEADING,
                  "The virtual camera module has %sbeen detected.",
                  (loaded) ? "" : "not ");
}

int setup_mod_load() {
  int loaded = is_v4l_loopback_module_loaded();
  if (getuid()) {
    printf("%s\n", ADMIN_REQUIRED);
    if (loaded) {
      print_module_detected_message(loaded);
    }
    return 1;
  }

  if (loaded) {
    print_module_detected_message(loaded);
    return 1;
  }

  int status = load_v4l_loopback_module();
  if (status) {
    printf("Unable to load virtual camera module. Has v4l2loopback been "
           "installed?\n\n");
    printf("To install enter.\n");
    printf("sudo apt install v4l2loopback-dkms v4l2loopback-utils\n");
    return 1;
  }

  print_paragraph(PARA_HEADING, "The virtual camera module has been loaded.\n");
  return 0;
}

int setup_mod_unload() {
  int loaded = is_v4l_loopback_module_loaded();
  if (getuid()) {
    printf("%s\n", ADMIN_REQUIRED);
    if (!loaded) {
      print_module_detected_message(loaded);
    }
    return 1;
  }

  if (!loaded) {
    print_module_detected_message(loaded);
    return 1;
  }

  int status = remove_v4l_loopback_module();
  if (status) {
    printf("Unable to unload virtual camera module.");
    print_paragraph(PARA_HEADING, "Unable to unload virtual camera module.");
    return 1;
  }

  print_paragraph(PARA_HEADING,
                  "The virtual camera module has been unloaded.\n");
  return 0;
}

int setup_mod_detect() {
  int loaded = is_v4l_loopback_module_loaded();
  print_module_detected_message(loaded);
  return 0;
}

int setup_activate() {
  if (getuid()) {
    printf("%s\n", ADMIN_REQUIRED);
    return 1;
  }

  int loaded = is_v4l_loopback_module_loaded();
  print_module_detected_message(loaded);
  if (!loaded) {
    int status = load_v4l_loopback_module();
    if (status) {
      printf("Unable to load virtual camera module. Has v4l2loopback been "
             "installed?\n\n");
      printf("To install copy/paste or enter.\n");
      printf("sudo apt install v4l2loopback-dkms v4l2loopback-utils\n");
      return 1;
    }
    loaded = 1;
    print_paragraph(PARA_HEADING, "The virtual camera module has been loaded.\n");
  }

  char *activation_path = NULL;
  if (strlen(*flag_virtual) > 0) {
    activation_path = *flag_virtual;
  }

  int status = activate_virtual_devices(activation_path);
  if (status) {
    printf("Failed to activate virtual cameras\n");
    return -1;
  }

  setup_display_summary();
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
void print_controls(Device *device, control_list *device_controls) {
  int fd = device->fd;
  print_paragraph(PARA_HEADING_02, "Controls");
  for (int i = 0; i < device_controls->size; i++) {
    struct v4l2_queryctrl *query_ctrl = &device_controls->controls[i];
    struct v4l2_control ctrl = {.id = query_ctrl->id, .value = -1};
    int status = ioctl(fd, VIDIOC_G_CTRL, &ctrl);
    if (status) {
#ifdef DEV_DEBUG
      report_error();
      print_log(DEV_DEBUG, "current value is unknown");
#endif
      continue;
    }

    print_paragraph(PARA_HEADING_03, "%s", query_ctrl->name);
    // printf("id:              %d\n", query_ctrl->id);
    print_paragraph(PARA_BODY, "Value:           %d", ctrl.value);
    print_paragraph(PARA_BODY, "Minimum:         %d", query_ctrl->minimum);
    print_paragraph(PARA_BODY, "Maximum:         %d", query_ctrl->maximum);
    print_paragraph(PARA_BODY, "Step:            %d", query_ctrl->step);
    print_paragraph(PARA_BODY, "Default Value:   %d",
                    query_ctrl->default_value);
  }
}

void show_info(DeviceInfo *info) {
  printf("  path:           %s\n", info->path);
  printf("  name:           %s\n", info->name);
  printf("  driver_name:    %s\n", info->driver_name);
  printf("  driver_version: %d.%d.%d\n", info->driver_version[0],
         info->driver_version[1], info->driver_version[2]);
}
void print_info(DeviceInfo *info) {
  print_paragraph(PARA_HEADING_02, "Summary");
  print_paragraph(PARA_BODY, "Path:           %s", info->path);
  print_paragraph(PARA_BODY, "Name:           %s", info->name);
  print_paragraph(PARA_BODY, "Driver Name:    %s", info->driver_name);
  print_paragraph(PARA_BODY, "Driver Version: %d.%d.%d",
                  info->driver_version[0], info->driver_version[1],
                  info->driver_version[2]);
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
void print_config(DeviceConfig *config) {
  char fourcc_buf[5] = {0};
  from_fourcc(config->pixel_format, fourcc_buf);
  print_paragraph(PARA_BODY, "Pixel Format:    %s", fourcc_buf);
  print_paragraph(PARA_BODY, "Width:           %d", config->width);
  print_paragraph(PARA_BODY, "Height:          %d", config->height);
  print_paragraph(PARA_BODY, "Fps:             %d/%d", config->fps.denominator,
                  config->fps.numerator);
}

int setup_display_details() {
  info_list info_list;

  int device_count = find_devices(&info_list);
  if (device_count < 0) {
    print_log(DEV_LOG_ERROR,
              "config_list_devices.find_devices failed: "
              "status=%d",
              device_count);
    return -1;
  }

  DeviceInfo *infos = info_list.infos;
  for (int i = 0; i < device_count; i++) {
    print_paragraph(PARA_HEADING, "Camera: %d", i);
    print_info(&infos[i]);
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
    print_controls(&device, &device_controls);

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

    print_paragraph(PARA_HEADING_02, "Configurations");
    for (int config = 0; config < config_count; config++) {
      print_paragraph(PARA_HEADING_03, "Configuration: %d", config);
      print_config(&configs[config]);
    }
    device_close(&device);
  }

  return 0;
}

int setup_display_summary() {
  info_list info_list;

  int device_count = find_devices(&info_list);
  if (device_count < 0) {
    print_log(DEV_LOG_ERROR,
              "config_list_devices.find_devices failed: "
              "status=%d",
              device_count);
    return -1;
  }

  DeviceInfo *infos = info_list.infos;
  for (int i = 0; i < device_count; i++) {
    print_paragraph(PARA_HEADING, "Camera %d", i);
    print_info(&infos[i]);
  }
  return 0;
}
