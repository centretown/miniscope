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
  CAMERA_LIST,
  CAMERA_SETUP,
};

extern group_flag_spec cam_spec[];
extern const size_t cam_spec_size;
extern char **flag_cam;

void initialiaze_mod_flags();
