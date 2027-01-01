
#include "../allocator/allocator.h"
// #include "../device/process.h"
#include "../flags/flags.h"
#include "gui.h"
#include <signal.h>

int main(int argc, char **argv) {
  process_flags(argc, argv);
  // print_flags();
  // Device device;
  int status = run_gui(flag_input, *flag_virtual);
  raise(SIGINT);
  mem_free();
  return (status) ? 1 : 0;
}
