#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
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

enum : int {
  TEST_FLAGS,
  TEST_LOG,
  TEST_EXE,
  TEST_SETUP,
  TEST_ALL,
};
group_flag_spec test_spec[] = {
    {.name = "flags", .value = false}, {.name = "log", .value = false},
    {.name = "exe", .value = false},   {.name = "setup", .value = false},
    {.name = "all", .value = false},
};
static const size_t test_spec_size = sizeof(test_spec) / sizeof(test_spec[0]);

enum : int {
  MOD_ADD,
  MOD_DELETE,
  MOD_DETECT,
};
group_flag_spec mod_spec[] = {
    {.name = "add", .value = false},
    {.name = "remove", .value = false},
    {.name = "detect", .value = false},
};
static const size_t mod_spec_size = sizeof(mod_spec) / sizeof(mod_spec[0]);

enum : int {
  LOOP_CTL_ADD,
  LOOP_CTL_DELETE,
  LOOP_CTL_LIST,
};
group_flag_spec ctl_spec[] = {
    {.name = "add", .value = false},
    {.name = "remove", .value = false},
    {.name = "list", .value = false},
};
static const size_t ctl_spec_size = sizeof(ctl_spec) / sizeof(ctl_spec[0]);

char **flag_test = NULL;
char **flag_test_mod = NULL;
char **flag_test_ctl = NULL;

int test_log(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_log...");

  print_log(DEV_LOG_INFO, "DEV_LOG_INFO");
  print_log(DEV_LOG_WARN, "DEV_LOG_WARN %d", 77);
  print_log(DEV_LOG_ERROR, "DEV_LOG_ERROR %s", "bad stuff could happen");
  print_log(DEV_LOG_FATAL, "DEV_LOG_FATAL %s:%d", "bad stuff has happened", 77);

  if (*flag_verbose) {
    print_log(DEV_LOG_INFO, "DEV_LOG_INFO %s",
              "only show this when verbose selected");
  }
#ifdef DEV_DEBUG
  print_log(DEV_DEBUG, "DEV_DEBUG %s:%d",
            "only show this when DEV_DEBUG defined", -1);
#endif
  return 0;
}

int test_flags(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_flags...");
  print_flags();
  usage(stdout, argv[0]);

  for (int i = 0; i < test_spec_size; i++) {
    print_log(DEV_LOG_INFO, "test flag:value  %s:%s", test_spec[i].name,
              test_spec[i].value ? "true" : "false");
  }
  for (int i = 0; i < mod_spec_size; i++) {
    print_log(DEV_LOG_INFO, "mod flag:value  %s:%s", mod_spec[i].name,
              mod_spec[i].value ? "true" : "false");
  }
  for (int i = 0; i < ctl_spec_size; i++) {
    print_log(DEV_LOG_INFO, "ctl flag:value %s:%s", ctl_spec[i].name,
              ctl_spec[i].value ? "true" : "false");
  }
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
  print_log(DEV_LOG_INFO, "\n\ntest_exe...");
  print_log(DEV_LOG_INFO, "%s %s %s %s %s %s", //
            "ls", "-F", "-s", "-1", "-h", "..");
  int status = run_program("ls", "-F", "-s", "-1", "-h", "..", NULL);
  if (status) {
    print_log(DEV_LOG_FATAL, "test_exe.run_system_command failed: status=%d",
              status);
    return status;
  }
  return 0;
}

int test_mod_detect(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_mod_detect...");
  int loaded = is_v4l_loopback_module_loaded();
  print_log(DEV_LOG_INFO,
            "test_device_check_loop_back.is_v4l_loopback_module_loaded=%s",
            (loaded) ? "true" : "false");

  return 0;
}

int test_mod_add(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_mod_add...");
  print_log(DEV_LOG_INFO, "test_mod_add.load_v4l_loopback_module");
  int status = load_v4l_loopback_module();
  if (status) {
    print_log(DEV_LOG_FATAL,
              "test_mod_add.load_v4l_loopback_module failed: "
              "status=%d",
              status);
    return -1;
  }
  return 0;
}

int test_mod_delete(int argc, char **argv) {
  print_log(DEV_LOG_INFO, "\n\ntest_mod_delete...");
  int status = remove_v4l_loopback_module();
  if (status) {
    print_log(DEV_LOG_FATAL,
              "test_mod_delete.load_v4l_loopback_module failed: "
              "status=%d",
              status);
    return -1;
  }
  return 0;
}

int main(int argc, char **argv) {

  flag_test = flag_str("-test", "",
                       "test: log, flags, setup, check_loop, exe\n"
                       "\teg: --test flags,setup,check_loop,exe)");
  flag_test_mod = flag_str("-mod", "",
                           "mod: add, remove\n"
                           "\teg: --mod add,remove)");
  flag_test_ctl = flag_str("-ctl", "",
                           "ctl: list, add, remove\n"
                           "\teg: --ctl add,remove,list)");

  process_flags(argc, argv);

  parse_flag_group(*flag_test, test_spec, test_spec_size);
  parse_flag_group(*flag_test_mod, mod_spec, mod_spec_size);
  parse_flag_group(*flag_test_ctl, ctl_spec, ctl_spec_size);

  int status = 0;
  int stop_now = 0;

  for (int i = 0; !stop_now && i < test_spec_size; i++) {
    if (!test_spec[i].value && !test_spec[TEST_ALL].value) {
      continue;
    }
    switch (i) {
    case TEST_FLAGS:
      status = test_flags(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_flags failed");
        return status;
      }
      // we want display all flag values without invoking them
      // so stop now
      stop_now = 1;
      break;
    case TEST_LOG:
      status = test_log(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_log failed");
        return status;
      }
      break;
    case TEST_SETUP:
      status = test_device_setup(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_device_setup failed");
        return status;
      }
      break;
    case TEST_EXE:
      status = test_exe(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_exe failed");
        return status;
      }
      break;
    default:
      break;
    }
  }

  for (int i = 0; !stop_now && i < mod_spec_size; i++) {
    if (!mod_spec[i].value) {
      continue;
    }
    switch (i) {
    case MOD_ADD:
      status = test_mod_add(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_mod_add failed");
        return status;
      }
      break;
    case MOD_DELETE:
      status = test_mod_delete(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_mod_delete failed");
        return status;
      }
      break;
    case MOD_DETECT:
      status = test_mod_detect(argc, argv);
      if (status) {
        print_log(DEV_LOG_FATAL, "test_mod_detect failed");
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
    case LOOP_CTL_ADD:
      break;
    case LOOP_CTL_DELETE:
      break;
    case LOOP_CTL_LIST:
      break;
    }
  }

  print_log(DEV_LOG_INFO, "\n\ntesting complete");
  for (int i = 0; i < test_spec_size; i++) {
    if (test_spec[i].value || test_spec[TEST_ALL].value) {
      print_log(DEV_LOG_INFO, "tested and passed %s", test_spec[i].name);
    }
  }
  print_log(DEV_LOG_INFO, "all tests passed");
  return status;
}
