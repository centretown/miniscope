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
char **flag_ctl = NULL;

group_flag_spec ctl_spec[] = {
    {.name = "list", .value = false},
    {.name = "caps", .value = false},
};
const size_t ctl_spec_size = sizeof(ctl_spec) / sizeof(ctl_spec[0]);

void initialiaze_mod_flags() {
  flag_mod = flag_str("-mod", "",
                      "mod: (may require sudo): add, remove, detect\n"
                      "\t    add      - load the v4lloopback module\n"
                      "\t    delete   - unload the v4lloopback module\n"
                      "\t    detect   - see if v4lloopback module is loaded\n"
                      "\teg: --mod add,detect");
  flag_ctl = flag_str("-ctl", "",
                           "ctl: (may require sudo): list, caps\n"
                           "\t    list     - list all v4l devices\n"
                           "\t    caps     - set-caps v4lloopback device\n"
                           "\teg: --ctl caps,list");
}
