#pragma once
#include <sys/ioctl.h>


int load_v4l_loopback_module(void);
int remove_v4l_loopback_module(void);
int is_v4l_loopback_module_loaded(void);

int v4l_loopback_device_add();
int v4l_loopback_device_delete(const char *device_path);
int v4l_loopback_device_list();
int v4l_loopback_device_query(const char *device_path);
int v4l_loopback_device_set_caps(const char *device_path);

 // LOOP_BACK_ADD 1078492673
