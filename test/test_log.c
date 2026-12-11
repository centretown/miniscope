#include "../log/log.h"

void func_a() {
  const char *name = "not dave";
  print_log(DEV_LOG_ERROR, "%s.%s:%04d HELLO WORLD %s", __func__, __FILE__,
            __LINE__, name);
}

int main(int argc, char **argv) {
  const char *name = "dave";
  print_log(DEV_LOG_INFO, "%s.%s:%04d HELLO WORLD %s", __func__, __FILE__,
            __LINE__, name);
  func_a();
  return 0;
}
