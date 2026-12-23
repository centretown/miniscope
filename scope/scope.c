#include <signal.h>

#include "../flags/flags.h"

#include "../device/process.h"

#include "gui.h"

int main(int argc, char **argv) {
  process_flags(argc, argv);
  print_flags();
  Device device;
  if (setup_device(&device, flag_input, *flag_virtual)) {
    return 1;
  }
  int status = run_gui(&device);
  raise(SIGINT);
  teardown_device(&device);
  return (status) ? 1 : 0;
}
