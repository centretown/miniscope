#pragma once
#include <stdbool.h>
#include <stdio.h>

typedef struct {
  char *name;
  bool value;
} group_flag_spec;

extern bool *flag_help;
extern bool *flag_verbose;
extern char *flag_input;
extern char **flag_loop;
// extern char **flag_host;
// extern char **flag_port;
// extern char **flag_alias;

void initialiaze_flags();
void usage(FILE *stream, const char *app_name);
void process_flags(int argc, char **argv);
void print_flags();
void parse_flag_group(const char *flags, group_flag_spec specs[], const size_t size);
