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
    {.id = DEV_TEXT_COLOR_BLACK, .fore = "\033[30m", .back = "\033[40m"},
    {.id = DEV_TEXT_COLOR_RED, .fore = "\033[31m", .back = "\033[41m"},
    {.id = DEV_TEXT_COLOR_GREEN, .fore = "\033[32m", .back = "\033[42m"},
    {.id = DEV_TEXT_COLOR_ORANGE, .fore = "\033[33m", .back = "\033[43m"},
    {.id = DEV_TEXT_COLOR_BLUE, .fore = "\033[34m", .back = "\033[44m"},
    {.id = DEV_TEXT_COLOR_MAGENTA, .fore = "\033[35m", .back = "\033[45m"},
    {.id = DEV_TEXT_COLOR_CYAN, .fore = "\033[1;36m", .back = "\033[46m"},
    {.id = DEV_TEXT_COLOR_LIGHTGRAY, .fore = "\033[37m", .back = "\033[47m"},
    {.id = DEV_TEXT_COLOR_WHITE, .fore = "\033[37m", .back = "\033[47m"},
    {.id = DEV_TEXT_DISTRO, .fore = "", .back = ""},
    // {.id = DEV_TEXT_DISTRO, .fore = "\033[39m", .back = "\033[49m"},
};

static int level_colors[DEV_LOG_COUNT] = {
    DEV_TEXT_COLOR_LIGHTGRAY, // DEV_LOG_RESERVED_1
    DEV_TEXT_COLOR_MAGENTA,   // DEV_LOG_RESERVED_2
    DEV_TEXT_COLOR_GREEN,     // DEV_LOG_INFO
    DEV_TEXT_COLOR_ORANGE,    // DEV_LOG_WARN
    DEV_TEXT_COLOR_RED,       // DEV_LOG_ERROR
    DEV_TEXT_COLOR_RED,       // DEV_LOG_FATAL
};

static int paragraph_colors[PARA_COUNT] = {
    DEV_TEXT_COLOR_CYAN,    // PARA_HEADING
    DEV_TEXT_COLOR_ORANGE,  // PARA_HEADING_02
    DEV_TEXT_COLOR_MAGENTA, // PARA_HEADING_03
    DEV_TEXT_COLOR_GREEN,   // PARA_BODY
    DEV_TEXT_COLOR_WHITE,   // PARA_COMMON
};

#ifdef DEV_DEBUG

int print_color_log(int level, const char *format, ...) {

  static clock_t clock_start = {0};
  if (clock_start == 0) {
    clock_start = clock();
  }

  text_color_codes code = color_codes[DEV_TEXT_DISTRO];
  if (level > 0 && level < DEV_LOG_COUNT) {
    code = color_codes[level_colors[level]];
  }

  fprintf(stderr, "%s%.10ld: ", code.fore, (int64_t)(clock() - clock_start));

  va_list argument_list;
  va_start(argument_list, format);
  int count = vfprintf(stderr, format, argument_list);
  va_end(argument_list);
  fprintf(stderr, "%s\n", color_codes[DEV_TEXT_DISTRO].fore);
  fprintf(stderr, "\033[0m");
  return count + 1;
}

#else

int print_color_log(int level, const char *format, ...) {
  text_color_codes code = color_codes[DEV_TEXT_DISTRO];
  if (level > 0 && level < DEV_LOG_COUNT) {
    code = color_codes[level_colors[level]];
  }
  fprintf(stderr, "%s", code.fore);
  va_list argument_list;
  va_start(argument_list, format);
  int count = vfprintf(stderr, format, argument_list);
  va_end(argument_list);
  fprintf(stderr, "%s\n", color_codes[DEV_TEXT_DISTRO].fore);
  fprintf(stdout, "\033[0m");
  return count + 1;
}
#endif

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

int print_paragraph(paragraph_type para_type, const char *format, ...) {
  int print_count = 0;
  text_color_codes color_code = color_codes[PARA_COMMON];
  if (para_type >= 0 && para_type < PARA_COUNT) {
    color_code = color_codes[paragraph_colors[para_type]];
  }

  if (para_type == PARA_HEADING) {
    print_count += fprintf(stdout, "\n%s", color_code.fore);
  } else if (para_type == PARA_HEADING_02) {
    print_count += fprintf(stdout, "\n %s", color_code.fore);
  } else if (para_type == PARA_HEADING_03) {
    print_count += fprintf(stdout, "  %s", color_code.fore);
  } else {
    print_count += fprintf(stdout, "    %s", color_code.fore);
  }

  va_list argument_list;
  va_start(argument_list, format);
  print_count += vfprintf(stdout, format, argument_list);
  va_end(argument_list);

  fprintf(stdout, "\033[0m\n");
  return print_count;
}
