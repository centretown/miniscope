#include "../log/log.h"
#include "../device/process.h"
#include "../flags/flags.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

int main(int argc, char **argv) {

  process_flags(argc, argv);
  print_flags();
  Device device = {0};

  int status = setup_device(&device, flag_input, *flag_virtual);
  if (status) {
    print_log(DEV_LOG_ERROR, "Failed to initialize input device=%s", device.path);
    return 1;
  }

  // status = device_check_loop_back(device.loop);
  // if (status == -1) {
  //   print_log(DEV_LOG_ERROR, "Failed loopback check loop=%s",
  //             device.loop);
  //   teardown_device(&device);
  //   return 1;
  // }

  device_handle_interrupt();
  status = device_run_loopback_write(&device, 0);
  if (status == -1) {
    print_log(DEV_LOG_ERROR, "Failed to run loopback writer loop=%s",
              device.loop);
    teardown_device(&device);
    return 1;
  }

  teardown_device(&device);
  return 0;
}
