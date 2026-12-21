#pragma once
#include "flags.h"

enum : int {
  MOD_ADD,
  MOD_DELETE,
  MOD_DETECT,
};
extern group_flag_spec mod_spec[];
extern const size_t mod_spec_size;
extern char **flag_mod;

enum : int {
  DEV_CTL_LIST,
  DEV_CTL_CAPS,
};

extern group_flag_spec ctl_spec[];
extern const size_t ctl_spec_size;
extern char **flag_ctl;

void initialiaze_mod_flags();
