#include <string.h>
#define ARENA_IMPLEMENTATION
#include "allocator.h"

static Arena common_arena = {0};
static Arena temporary_arena = {0};

void *make_mem(size_t size) {
  assert(size > 0);
  void *ptr = arena_alloc(&common_arena, size);
  memset(ptr, 0, size);
  return ptr;
}
void mem_free(void) { arena_free(&common_arena); }
void mem_trim(void) { arena_trim(&common_arena); }
void mem_rewind(Arena_Mark mark) { arena_rewind(&common_arena, mark); }
void mem_reset(void) { arena_reset(&common_arena); }
Arena_Mark mem_snapshot(void) { return arena_snapshot(&common_arena); }

void *make_temp(size_t size) {
  assert(size > 0);
  void *ptr = arena_alloc(&temporary_arena, size);
  memset(ptr, 0, size);
  return ptr;
}
void temp_free(void) { arena_free(&temporary_arena); }
void temp_trim(void) { arena_trim(&temporary_arena); }
void temp_rewind(Arena_Mark mark) { arena_rewind(&temporary_arena, mark); }
void temp_reset(void) { arena_reset(&temporary_arena); }
Arena_Mark temp_snapshot(void) { return arena_snapshot(&temporary_arena); }
