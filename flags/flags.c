#include "flags.h"
#include "../allocator/allocator.h"

#include <stdio.h>
#include <string.h>

#define FLAG_IMPLEMENTATION
#include "../vendor/flag.h"

static const char *USAGE_MESSAGE =
    "\tcamera: Specify the camera to read from. (default path: /dev/video0)\n"
    "\t        The camera and virtual camera can be specified by path or "
    "number.\n"
    "\t        The number 2 is equivalent to the path /dev/video2.\n";

void usage(FILE *stream, const char *app_name) {
  fprintf(stream, "Usage: %s [OPTIONS] [--] [ARGS] camera\n", app_name);
  fprintf(stream, "%s", USAGE_MESSAGE);
  fprintf(stream, "OPTIONS:\n");
  flag_print_options(stream);
}

static const char *helpMessage = "Display help and exit.";
static const char *verboseMessage = "Show detailed messages.";
static const char *virtualMessage = "Specify virtual camera to write to.";
bool *flag_help = false;
bool *flag_help_short = false;
bool *flag_verbose = false;
bool *flag_verbose_short = false;
char *flag_input = NULL;
char **flag_loop = NULL;

static int is_initialized = 0;

void initialiaze_flags() {
  flag_help = flag_bool("-help", false, helpMessage);
  flag_help_short = flag_bool("h", false, helpMessage);
  flag_verbose = flag_bool("-verbose", false, verboseMessage);
  flag_verbose_short = flag_bool("v", false, verboseMessage);
  flag_loop = flag_str("-virtual", "/dev/video4", virtualMessage);
  is_initialized = 1;
}

char *expand_path(char *path) {
  assert(path);
  if (path[0] == '/') {
    return path;
  }

  char *endptr;
  long num = strtol(path, &endptr, 10);
  if (endptr == path || *endptr != '\0') {
    return path;
  }

  char expanded_cameras[32] = {0};
  snprintf(expanded_cameras, sizeof(expanded_cameras), "/dev/video%ld", num);
  size_t length = strlen(expanded_cameras);
  char *name = memory_alloc(length);
  strncpy(name, expanded_cameras, length);
  return name;
}

void process_flags(int argc, char **argv) {
  if (!is_initialized) {
    initialiaze_flags();
  }
  const char *app_name = argv[0];

  if (!flag_parse(argc, argv)) {
    usage(stderr, app_name);
    flag_print_error(stderr);
    exit(1);
  }

  argc = flag_rest_argc();
  argv = flag_rest_argv();

  char *flag_c_name(void *c, void *val);

  if (argc > 0) {
    flag_input = expand_path(argv[0]);
  } else {
    flag_input = "/dev/video0";
  }

  *flag_loop = expand_path(*flag_loop);

  *flag_help = *flag_help || *flag_help_short;
  if (*flag_help) {
    usage(stdout, app_name);
    exit(0);
  }

  *flag_verbose = *flag_verbose || *flag_verbose_short;
}

void print_flags() {
  int width = 10;
  printf("%-*s => %s\n", width + 1, "input path", flag_input);
  printf("-%-*s => %s\n", width, flag_name(flag_loop), *flag_loop);
  printf("-%-*s => %b\n", width, flag_name(flag_verbose), *flag_verbose);
  // printf("-%-*s => %s\n", width, flag_name(flag_host), *flag_host);
  // printf("-%-*s => %s\n", width, flag_name(flag_port), *flag_port);
  // printf("-%-*s => %s\n", width, flag_name(flag_alias), *flag_alias);
}

static void set_flags_group(const char *token, group_flag_spec specs[],
                            const size_t size) {
  for (int i = 0; i < size; i++) {
    if (!strcmp(specs[i].name, token)) {
      specs[i].value = true;
    }
  }
}

void parse_flag_group(const char *flags, group_flag_spec specs[],
                      const size_t size) {
#define GROUP_FLAGS_BUFFER 256
  char tests_flags_buffer[GROUP_FLAGS_BUFFER] = {0};
  strncpy(tests_flags_buffer, flags, GROUP_FLAGS_BUFFER - 1);

  char *sep = ",";
  char *save = NULL;
  char *token = strtok_r(tests_flags_buffer, sep, &save);
  while (token != NULL) {
    set_flags_group(token, specs, size);
    token = strtok_r(NULL, sep, &save);
  }
}
