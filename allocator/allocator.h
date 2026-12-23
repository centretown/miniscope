#pragma once

#include "../vendor/arena.h"

void *make_mem(size_t size);
void mem_free(void);
void mem_trim(void);
void mem_rewind(Arena_Mark mark);
void mem_reset(void);
Arena_Mark mem_snapshot(void);

void *make_temp(size_t size);
void temp_free(void);
void temp_trim(void);
void temp_rewind(Arena_Mark mark);
void temp_reset(void);
Arena_Mark temp_snapshot(void);
