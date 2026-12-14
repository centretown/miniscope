#pragma once
#include <sys/ioctl.h>


int load_v4l_loopback_module(void);
int remove_v4l_loopback_module(void);
int is_v4l_loopback_module_loaded(void);

 // LOOP_BACK_ADD 1078492673
