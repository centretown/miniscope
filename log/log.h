#pragma once
// https://clangd.llvm.org/guides/include-cleaner
#include <stdio.h> // IWYU pragma: keep.
typedef enum : int {
  DEV_LOG_RESERVED_1,
  DEV_LOG_RESERVED_2,
  DEV_LOG_INFO,
  DEV_LOG_WARN,
  DEV_LOG_ERROR,
  DEV_LOG_FATAL,
} dev_log_level;

typedef enum : int {
  DEV_TEXT_BLACK,
  DEV_TEXT_RED,
  DEV_TEXT_GREEN,
  DEV_TEXT_ORANGE,
  DEV_TEXT_BLUE,
  DEV_TEXT_MAGENTA,
  DEV_TEXT_CYAN,
  DEV_TEXT_LIGHTGRAY,
  DEV_TEXT_DISTRO,
} dev_text_color;

typedef struct {
  dev_text_color id;
  const char *fore;
  const char *back;
} text_color_codes;

int print_color_log(int level, const char *fmt, ...);

#define print_log(args...)                                                     \
  do {                                                                         \
    fprintf(stderr, "%s:%04d: ", __FILE__, __LINE__);                          \
    print_color_log(args);                                                     \
  } while (0);

void set_log_level(dev_log_level level);
void report_error();
void report_warning();
