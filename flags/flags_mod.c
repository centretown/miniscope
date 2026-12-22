#include "flags_mod.h"
#include "../vendor/flag.h"
#include "flags.h"

group_flag_spec mod_spec[] = {
    {.name = "add", .value = false},
    {.name = "remove", .value = false},
    {.name = "detect", .value = false},
};
const size_t mod_spec_size = sizeof(mod_spec) / sizeof(mod_spec[0]);

char **flag_mod = NULL;
char **flag_cam = NULL;

group_flag_spec cam_spec[] = {
    {.name = "list", .value = false},
    {.name = "activate", .value = false},
};
const size_t cam_spec_size = sizeof(cam_spec) / sizeof(cam_spec[0]);

void initialiaze_mod_flags() {
  flag_mod =
      flag_str("-mod", "detect",
               "mod:  add, remove, detect\n"
               "\t    add      - Load the virtual camera module (requires sudo).\n"
               "\t    delete   - Unload the virtual camera module (requires sudo).\n"
               "\t    detect   - Check to see if virtual camera module is loaded.\n"
               "\teg: --mod add,detect");
  flag_cam = flag_str("-cam", "list",
                      "cam:  list, activate\n"
                      "\t    list     - List all real and virtual cameras.\n"
                      "\t    activate - Activate all virtual cameras (requires sudo).\n"
                      "\t               NOTE: When --virtual camera is specified\n"
                      "\t               only that camera will be activated.\n"
                      "\teg: --cam activate,list");
}
