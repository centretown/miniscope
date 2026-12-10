#include <signal.h>

#include "../flags/flags.h"

#include "../device/process.h"

int run_gui(Device *device);

int main(int argc, char **argv) {
  process_flags(argc, argv);
  print_flags();
  Device device;
  setup_device(&device, *flag_input, *flag_loop);
  run_gui(&device);
  raise(SIGINT);
  teardown_device(&device);
}
