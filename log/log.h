#pragma once
// https://clangd.llvm.org/guides/include-cleaner
#include <stdio.h> // IWYU pragma: keep.
#include <time.h>  // IWYU pragma: keep.
typedef enum : int {
  DEV_LOG_RESERVED_1,
  DEV_LOG_RESERVED_2,
  DEV_LOG_INFO,
  DEV_LOG_WARN,
  DEV_LOG_ERROR,
  DEV_LOG_FATAL,

  DEV_LOG_COUNT,
} dev_log_level;

typedef enum : int {
  DEV_TEXT_COLOR_BLACK,
  DEV_TEXT_COLOR_RED,
  DEV_TEXT_COLOR_GREEN,
  DEV_TEXT_COLOR_ORANGE,
  DEV_TEXT_COLOR_BLUE,
  DEV_TEXT_COLOR_MAGENTA,
  DEV_TEXT_COLOR_CYAN,
  DEV_TEXT_COLOR_LIGHTGRAY,
  DEV_TEXT_COLOR_WHITE,
  DEV_TEXT_COLOR_COUNT,
  DEV_TEXT_DISTRO = DEV_TEXT_COLOR_COUNT,
  DEV_TEXT_ALL_COUNT,
} dev_text_color;

typedef enum : int {
  PARA_HEADING,
  PARA_HEADING_02,
  PARA_HEADING_03,
  PARA_BODY,
  PARA_COMMON,

  PARA_COUNT,
} paragraph_type;

typedef struct {
  dev_text_color id;
  const char *fore;
  const char *back;
} text_color_codes;

int print_color_log(int level, const char *fmt, ...);
#ifdef DEV_DEBUG
#define print_log(args...)                                                     \
  do {                                                                         \
    fprintf(stderr, "%s:%04d: ", __FILE__, __LINE__);                          \
    print_color_log(args);                                                     \
  } while (0)
#else
#define print_log(args...) print_color_log(args)
#endif

int print_paragraph(paragraph_type paragraph_type, const char *fmt, ...);

void set_log_level(dev_log_level level);
void report_error();
void report_warning();
