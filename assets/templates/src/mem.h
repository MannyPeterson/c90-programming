/*
 * mem.h - checked memory allocation.
 *
 * All heap memory goes through this module, never through malloc/free
 * directly. In return you get:
 *   - overflow-checked size arithmetic (no silent wrap in count * size);
 *   - zero-size requests rejected (malloc(0) is implementation-defined);
 *   - in BUILD_DEBUG: a header with a magic number and size on every
 *     block, guard bytes after every block (overruns are caught on free
 *     and resize), fresh memory filled with 0xA5 and freed memory with
 *     0xDD, resize that always moves the block (stale pointers show up
 *     fast), a live block counter for leak checks, and fault injection
 *     so tests can make the Nth allocation fail and prove every unwind
 *     path works.
 *   - mem_free sets the caller's pointer to NULL, so the same handle
 *     cannot be freed twice. Copies of the pointer are still the
 *     caller's problem: run the tests under valgrind or AddressSanitizer
 *     to catch use-after-free through a copy.
 *
 * Output pointers are void ** on purpose. Never pass the address of a
 * typed pointer cast to void ** -- that is undefined behavior (CERT
 * EXP39-C). Allocate into a void * and assign it to the typed pointer:
 *
 *   void *block = NULL;
 *   ...
 *   res = mem_alloc (sizeof(*sb), &block);
 *
 *   if (!IS_OK (res)) {
 *     LEAVE_RESULT (res);
 *   }
 *
 *   sb    = block;
 *   block = NULL;
 */
#ifndef MEM_H
#define MEM_H

#include "result.h"

/* Allocate size bytes (size > 0). Contents are indeterminate. */
result_t mem_alloc(size_t size, void **block_out);

/* Allocate count * size bytes, failing with RESULT_ERR_OVERFLOW if the
 * product does not fit in size_t. Contents are zeroed. */
result_t mem_alloc_array(size_t count, size_t size, void **block_out);

/* Resize *block to new_size bytes (new_size > 0). On failure *block is
 * untouched and still owned by the caller. */
result_t mem_resize(void **block, size_t new_size);

/* Free *block and set it to NULL. A NULL *block is accepted. */
result_t mem_free(void **block);

/* Number of blocks currently allocated (BUILD_DEBUG; 0 in release). */
result_t mem_live_blocks(long *count_out);

/* Make the allocation fail_at calls from now fail (1 = the next one).
 * 0 disables fault injection. BUILD_DEBUG only; no effect in release. */
result_t mem_inject_failure(long fail_at);

#endif /* MEM_H */
