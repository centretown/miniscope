
#include "../allocator/allocator.h"
#include "../device/process.h"
#include "../flags/flags.h"
#include "gui.h"
#include <signal.h>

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
  mem_free();
  return (status) ? 1 : 0;
}
