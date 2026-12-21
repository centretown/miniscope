#include "flags.h"

#define FLAG_IMPLEMENTATION
#include "../vendor/flag.h"

void usage(FILE *stream, const char *app_name) {
  fprintf(stream, "Usage: %s [OPTIONS] [--] [ARGS] input_path\n", app_name);
  fprintf(stream,
          "\tinput_path: the camera device path (default: /dev/video0)\n");
  fprintf(stream, "OPTIONS:\n");
  flag_print_options(stream);
}


static const char *helpMessage = "Display help and exit.";
static const char *verboseMessage = "Show detailed messages.";
bool *flag_help = false;
bool *flag_help_short = false;
bool *flag_verbose = false;
bool *flag_verbose_short = false;
char *flag_input = NULL;
char **flag_loop = NULL;

static int is_initialized = 0;

void initialiaze_flags() {
  flag_help_short = flag_bool("h", false, helpMessage);
  flag_help = flag_bool("-help", false, helpMessage);
  flag_verbose = flag_bool("v", false, verboseMessage);
  flag_verbose_short = flag_bool("-verbose", false, verboseMessage);
  flag_loop = flag_str("-loop", "/dev/video4", "Loopback camera device path");
  is_initialized = 1;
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
    flag_input = argv[0];
  } else {
    flag_input = "/dev/video0";
  }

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
