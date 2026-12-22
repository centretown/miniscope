#define ARENA_IMPLEMENTATION
#include "allocator.h"

static Arena common_arena = {0};
static Arena temporary_arena = {0};
// static Arena *context_arena = &common_arena;

void *memory_alloc(size_t size) { return arena_alloc(&common_arena, size); }
void memory_free(void) { arena_free(&common_arena); }
void memory_trim(void) { arena_trim(&common_arena); }
void memory_rewind(void) { arena_trim(&common_arena); }
void memory_reset(void) { arena_trim(&common_arena); }
Arena_Mark memory_snapshot(void) { return arena_snapshot(&common_arena); }

void *memory_alloc_temp(size_t size) {
  return arena_alloc(&temporary_arena, size);
}
void memory_free_temp(void) { arena_free(&temporary_arena); }
void memory_trim_temp(void) { arena_trim(&common_arena); }
void memory_rewind_temp(void) { arena_trim(&common_arena); }
void memory_reset_temp(void) { arena_trim(&common_arena); }
Arena_Mark memory_snapshot_temp(void) { return arena_snapshot(&common_arena); }
