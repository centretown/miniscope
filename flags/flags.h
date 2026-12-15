#pragma once
#include <stdio.h>
#include <stdbool.h>

extern bool *flag_help;
extern bool *flag_verbose;
extern char *flag_input;
extern char **flag_loop;
extern char **flag_host;
extern char **flag_port;
extern char **flag_alias;

void usage(FILE *stream, const char *app_name);
void process_flags(int argc, char **argv);
void print_flags();
