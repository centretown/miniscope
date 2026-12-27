#pragma once

enum : int {
  MODULE_DETECT,
  MODULE_LOAD,
  MODULE_UNLOAD,
  SETUP_STATUS,
  SETUP_ACTIVATE,
  ACTION_COUNT,
};

int setup_mod_load();
int setup_mod_unload();
int setup_mod_detect();
int setup_activate();
int setup_display_details();
int setup_display_summary();
