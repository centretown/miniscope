#include "log.h"
#include <stdio.h>

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

dev_log_level loglevel = DEV_LOG_INFO;
void set_log_level(dev_log_level level) { loglevel = level; }

text_color_codes color_codes[] = {
    {.id = DEV_TEXT_BLACK, .fore = "\033[30m", .back = "\033[40m"},
    {.id = DEV_TEXT_RED, .fore = "\033[31m", .back = "\033[41m"},
    {.id = DEV_TEXT_GREEN, .fore = "\033[32m", .back = "\033[42m"},
    {.id = DEV_TEXT_ORANGE, .fore = "\033[33m", .back = "\033[43m"},
    {.id = DEV_TEXT_BLUE, .fore = "\033[34m", .back = "\033[44m"},
    {.id = DEV_TEXT_MAGENTA, .fore = "\033[35m", .back = "\033[45m"},
    {.id = DEV_TEXT_CYAN, .fore = "\033[36m", .back = "\033[46m"},
    {.id = DEV_TEXT_LIGHTGRAY, .fore = "\033[37m", .back = "\033[47m"},
    {.id = DEV_TEXT_DISTRO, .fore = "\033[39m", .back = "\033[49m"},
};

int print_color_log(int level, const char *format, ...) {

  static clock_t clock_start = {0};
  if (clock_start == 0) {
    clock_start = clock();
  }

  text_color_codes code = color_codes[DEV_TEXT_DISTRO];
  switch (level) {
  case DEV_LOG_INFO:
    code = color_codes[DEV_TEXT_GREEN];
    break;
  case DEV_LOG_WARN:
    code = color_codes[DEV_TEXT_ORANGE];
    break;
  case DEV_LOG_ERROR:
    code = color_codes[DEV_TEXT_RED];
    break;
  case DEV_LOG_FATAL:
    code = color_codes[DEV_TEXT_RED];
    break;
  default:
    code = color_codes[DEV_TEXT_LIGHTGRAY];
    break;
  }

  fprintf(stderr, "%s%.10ld: ", code.fore, (int64_t)(clock() - clock_start));
  va_list argument_list;
  va_start(argument_list, format);
  int count = vfprintf(stderr, format, argument_list);
  va_end(argument_list);
  fprintf(stderr, "%s\n", color_codes[DEV_TEXT_DISTRO].fore);
  return count + 1;
}

void report_error() {
  if (errno != 0) {
    print_log(DEV_LOG_ERROR, "%s", strerror(errno));
  }
}

void report_warning() {
  if (errno != 0) {
    print_log(DEV_LOG_WARN, "%s", strerror(errno));
  }
}
