#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <time.h>

#include "../device/loopback.h"
#include "../device/process.h"
#include "../flags/flags.h"
#include "../log/log.h"
#include "../vendor/flag.h"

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
  print_log(DEV_LOG_INFO, "\n\ntest_log...");
  print_flags();
  const char *name = "dave";
  print_log(DEV_LOG_INFO, "%s.%s:%04d HELLO WORLD %s", __func__, __FILE__,
            __LINE__, name);
  warn_a();
  return 0;
}

int test_flags(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_flags...");
  print_flags();
  usage(stdout, argv[0]);
  return 0;
}

int test_device_setup(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_device_setup...");
  Device device;
  int status = setup_device(&device, flag_input, *flag_loop);
  if (status) {
    print_flags();
    print_log(DEV_LOG_FATAL, "setup_device failed: status=%d", status);
    return status;
  }

  status = teardown_device(&device);
  if (status) {
    print_log(DEV_LOG_ERROR, "teardown_device failed: device=%s loop=%s",
              device.path, device.loop);
    return status;
  }
  return 0;
}

int test_exe(int argc, char **argv) {
  print_flags();
  int status = run_program("ls", "-F", "-s", "-1", "-h", "..", NULL);
  if (status) {
    print_log(DEV_LOG_FATAL, "test_exe.run_system_command failed: status=%d",
              status);
    return status;
  }
  return 0;
}

int test_device_check_loop_back(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "test_device_check_loop_back...");
  int status = -1;

  int loaded = is_v4l_loopback_module_loaded();
  print_log(DEV_LOG_INFO,
            "test_device_check_loop_back.is_v4l_loopback_module_loaded=%s",
            (loaded) ? "true" : "false");

  if (!loaded) {
    print_log(DEV_LOG_INFO,
              "test_device_check_loop_back.load_v4l_loopback_module");
    status = load_v4l_loopback_module();
    if (status) {
      print_log(
          DEV_LOG_FATAL,
          "test_device_check_loop_back.load_v4l_loopback_module failed: status=%d",
          status);
      return 1;
    }
  } else {
    print_log(DEV_LOG_INFO,
              "test_device_check_loop_back.remove_v4l_loopback_module");
    status = remove_v4l_loopback_module();
    if (status) {
      print_log(DEV_LOG_FATAL,
                "test_device_check_loop_back.load_v4l_loopback_module failed: "
                "status=%d",
                status);
      return -1;
    }
    print_log(
        DEV_LOG_INFO,
        "test_device_check_loop_back.remove_v4l_loopback_module succeeded");
  }

  loaded = is_v4l_loopback_module_loaded();
  print_log(DEV_LOG_INFO,
            "test_device_check_loop_back.is_v4l_loopback_module_loaded=%s",
            (loaded) ? "true" : "false");
  return 0;

  Device device;
  status = setup_device(&device, flag_input, *flag_loop);
  if (status) {
    print_flags();
    print_log(DEV_LOG_FATAL, "test_device_setup failed: status=%d", status);
    return status;
  }

  status = device_check_loop_back(device.loop);
  if (status == -1) {
    print_flags();
    print_log(DEV_LOG_ERROR, "device_check_loop_back loop=%s", device.loop);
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

enum : int {
  TEST_FLAGS,
  TEST_LOG,
  TEST_SETUP,
  TEST_CHECK_LOOP,
  TEST_CHECK_EXE,
  TEST_ALL
};
static const char *tests[] = {"flags",      "log", "setup",
                              "check_loop", "exe", "all"};
static bool testb[] = {false, false, false, false, false, false};
static const size_t tests_size = sizeof(tests) / sizeof(tests[0]);
static const size_t testb_size = sizeof(testb) / sizeof(testb[0]);
static const char *sep = ",";

static void set_testb(const char *token) {
  printf("testing '%s'\n", token);
  for (int i = 0; i < tests_size; i++) {
    if (!strcmp(tests[i], token)) {
      printf("found %s\n", token);
      testb[i] = true;
    }
  }
}
char **flag_test = NULL;

int main(int argc, char **argv) {
  assert(tests_size == testb_size);

  flag_test = flag_str("-test", "all",
                       "tests: log, flags, setup, check_loop, exe, all\n"
                       "\teg: --tests flags,setup,check_loop,exe)");

  process_flags(argc, argv);

#define TESTS_FLAGS_BUFFER 256
  char tests_flags_buffer[TESTS_FLAGS_BUFFER] = {0};
  strncpy(tests_flags_buffer, *flag_test, TESTS_FLAGS_BUFFER - 1);

  int token_count = 0;
  char *save = NULL;
  char *token = strtok_r(tests_flags_buffer, sep, &save);
  while (token != NULL) {
    set_testb(token);
    token = strtok_r(NULL, sep, &save);
    token_count++;
  }

  if (token_count == 0 || testb[TEST_ALL]) {
    for (int i = 0; i < testb_size; i++) {
      testb[i] = true;
    }
  }

  int status = 0;
  if (testb[TEST_FLAGS]) {
    status = test_flags(argc, argv);
    if (status) {
      print_log(DEV_LOG_FATAL, "test_flags failed");
      return status;
    }
  }

  if (testb[TEST_LOG]) {
    status = test_log(argc, argv);
    if (status) {
      print_log(DEV_LOG_FATAL, "test_log failed");
      return status;
    }
  }

  if (testb[TEST_SETUP]) {
    status = test_device_setup(argc, argv);
    if (status) {
      print_log(DEV_LOG_FATAL, "test_device_setup failed");
      return status;
    }
  }

  if (testb[TEST_CHECK_LOOP]) {
    status = test_device_check_loop_back(argc, argv);
    if (status) {
      print_log(DEV_LOG_FATAL, "test_device_setup 2 failed");
      return status;
    }
  }

  if (testb[TEST_CHECK_EXE]) {
    status = test_exe(argc, argv);
    if (status) {
      print_log(DEV_LOG_FATAL, "test_exe failed");
      return status;
    }
  }

  for (int i = 0; i < testb_size; i++) {
    if (testb[i]) {
      print_log(DEV_LOG_INFO, "tested and passed %s", tests[i]);
    }
  }
  print_log(DEV_LOG_INFO, "all tests passed");
  return status;
}
