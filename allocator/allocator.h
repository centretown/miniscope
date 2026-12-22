#pragma once

#include "../vendor/arena.h"

void *memory_alloc(size_t size);
void memory_free(void);
void memory_trim(void);
void memory_rewind(void);
void memory_reset(void);
Arena_Mark memory_snapshot(void);

void *memory_alloc_temp(size_t size);
void memory_free_temp(void);
void memory_trim_temp(void);
void memory_rewind_temp(void);
void memory_reset_temp(void);
Arena_Mark memory_snapshot_temp(void);
