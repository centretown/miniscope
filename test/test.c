#include "../device/process.h"
#include "../flags/flags.h"
#include "../log/log.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

void warn_a() {
  const char *name = "not dave";
  print_log(DEV_LOG_WARN, "%s.%s:%04d HELLO WORLD %s", __func__, __FILE__,
            __LINE__, name);
}

int test_log(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "test_log...");
  print_flags();
  const char *name = "dave";
  print_log(DEV_LOG_INFO, "%s.%s:%04d HELLO WORLD %s", __func__, __FILE__,
            __LINE__, name);
  warn_a();
  return 0;
}

int test_flags(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "test_flags...");
  print_flags();
  usage(stdout, argv[0]);
  return 0;
}

int test_device_setup(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "test_device_setup...");
  Device device;
  int status = setup_device(&device, flag_input, *flag_loop);
  if (status) {
    print_flags();
    print_log(DEV_LOG_FATAL, "test_device_setup failed: status=%d", status);
    return status;
  }

  status = device_check_loop_back(device.loop);
  if (status == -1) {
    print_log(DEV_LOG_ERROR, "Failed to run loopback writer loop=%s",
              device.loop);
    return 1;
  }

  status = teardown_device(&device);
  if (status == -1) {
    print_log(DEV_LOG_ERROR, "Failed to run teardown_device device=%s loop=%s",
              device.path, device.loop);
    return 1;
  }
  return 0;
}

int main(int argc, char **argv) {
  process_flags(argc, argv);
  int status = test_flags(argc, argv);
  if (status) {
    print_log(DEV_LOG_FATAL, "test_flags failed");
    return status;
  }

  status = test_log(argc, argv);
  if (status) {
    print_log(DEV_LOG_FATAL, "test_log failed");
    return status;
  }

  status = test_device_setup(argc, argv);
  if (status) {
    print_log(DEV_LOG_FATAL, "test_device_setup failed");
    return status;
  }

  print_log(DEV_LOG_INFO, "all tests passed");
  return status;
}
