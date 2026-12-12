/*
 * mem.c - checked memory allocation (see mem.h).
 *
 * BUILD_DEBUG block layout:
 *
 *   [ header (padded to alignment) | user bytes (size) | guard bytes ]
 *
 * The header holds a magic number and the user size. The guard bytes
 * catch writes past the end of the block; they are verified on free and
 * on resize. These checks are best-effort debugging aids for pointers
 * that came from this module. They do not replace running the tests
 * under a memory checker (valgrind, AddressSanitizer).
 */
#include <stdlib.h>
#include <string.h>

#include "debug.h"
#include "mem.h"

#if defined(BUILD_DEBUG)

/* A union of the strictest-aligned C90 types: its size is a multiple of
 * the alignment malloc guarantees for any object. */
typedef union align_unit {
  long l;
  double d;
  long double ld;
  void *p;
  void (*fp)(void);
} align_unit_t;

typedef struct block_header {
  unsigned long magic;
  size_t size;
} block_header_t;

#define MAGIC_LIVE 0x4D454D4CUL
#define MAGIC_FREED 0x4D454D46UL
#define FILL_NEW 0xA5
#define FILL_FREED 0xDD
#define FILL_GUARD 0xFD
#define GUARD_BYTES 8u
#define HEADER_BYTES \
  (((sizeof(block_header_t) + sizeof(align_unit_t) - 1u) / \
    sizeof(align_unit_t)) * sizeof(align_unit_t))

static long live_blocks = 0;
static long fail_countdown = 0;

#endif /* BUILD_DEBUG */

static result_t checked_mul(size_t a, size_t b, size_t *product_out);
static result_t raw_alloc(size_t size, void **block_out);
static result_t raw_free(void *block);
#if defined(BUILD_DEBUG)
static result_t take_injected_failure(int *fail_out);
static result_t read_header(void *block, unsigned char **base_out,
                            block_header_t *header_out);
#endif

/* ------------------------------------------------------------------ */

static result_t checked_mul(size_t a, size_t b, size_t *product_out) {
  FUNCTION_ENTER;

  CHECK_NULL(product_out);
  /* a * b overflows size_t exactly when b != 0 and a > SIZE_MAX / b.
   * C90 has no SIZE_MAX; (size_t)-1 is the maximum value. */
  CHECK(b == 0u || a <= ((size_t)-1) / b, RESULT_ERR_OVERFLOW);
  *product_out = a * b;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

#if defined(BUILD_DEBUG)

static result_t take_injected_failure(int *fail_out) {
  FUNCTION_ENTER;

  CHECK_NULL(fail_out);
  *fail_out = 0;
  if (fail_countdown > 0) {
    fail_countdown--;
    if (fail_countdown == 0) {
      *fail_out = 1;
    }
  }
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

static result_t read_header(void *block, unsigned char **base_out,
                            block_header_t *header_out) {
  FUNCTION_ENTER;
  unsigned char *base = NULL;

  CHECK_NULL(block);
  CHECK_NULL(base_out);
  CHECK_NULL(header_out);
  base = (unsigned char *)block - HEADER_BYTES;
  (void)memcpy(header_out, base, sizeof(*header_out));
  *base_out = base;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

static result_t raw_alloc(size_t size, void **block_out) {
  FUNCTION_ENTER;
  block_header_t header = { 0UL, 0u };
  unsigned char *base = NULL;
  void *raw = NULL;
  int fail = 0;

  CHECK_NULL(block_out);
  CHECK(size > 0u, RESULT_ERR_RANGE);
  CHECK(size <= ((size_t)-1) - HEADER_BYTES - GUARD_BYTES,
        RESULT_ERR_OVERFLOW);
  CALL(take_injected_failure(&fail));
  CHECK(fail == 0, RESULT_ERR_NOMEM);

  raw = malloc(HEADER_BYTES + size + GUARD_BYTES);
  CHECK(raw != NULL, RESULT_ERR_NOMEM);
  base = raw;
  header.magic = MAGIC_LIVE;
  header.size = size;
  (void)memcpy(base, &header, sizeof(header));
  (void)memset(base + HEADER_BYTES, FILL_NEW, size);
  (void)memset(base + HEADER_BYTES + size, FILL_GUARD, GUARD_BYTES);
  live_blocks++;
  *block_out = base + HEADER_BYTES;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

static result_t raw_free(void *block) {
  FUNCTION_ENTER;
  block_header_t header = { 0UL, 0u };
  unsigned char *base = NULL;
  size_t i = 0u;

  CHECK_NULL(block);
  CALL(read_header(block, &base, &header));
  ASSERT(header.magic == MAGIC_LIVE);
  CHECK(header.magic == MAGIC_LIVE, RESULT_ERR_STATE);
  for (i = 0u; i < GUARD_BYTES; i++) {
    ASSERT(base[HEADER_BYTES + header.size + i] == FILL_GUARD);
    CHECK(base[HEADER_BYTES + header.size + i] == FILL_GUARD,
          RESULT_ERR_STATE);
  }
  header.magic = MAGIC_FREED;
  (void)memcpy(base, &header, sizeof(header));
  (void)memset(base + HEADER_BYTES, FILL_FREED, header.size);
  free(base);
  live_blocks--;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

#else /* BUILD_RELEASE */

static result_t raw_alloc(size_t size, void **block_out) {
  FUNCTION_ENTER;
  void *raw = NULL;

  CHECK_NULL(block_out);
  CHECK(size > 0u, RESULT_ERR_RANGE);
  raw = malloc(size);
  CHECK(raw != NULL, RESULT_ERR_NOMEM);
  *block_out = raw;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

static result_t raw_free(void *block) {
  FUNCTION_ENTER;

  CHECK_NULL(block);
  free(block);
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

#endif /* BUILD_DEBUG */

/* ------------------------------------------------------------------ */

result_t mem_alloc(size_t size, void **block_out) {
  FUNCTION_ENTER;

  CHECK_NULL(block_out);
  CHECK(size > 0u, RESULT_ERR_RANGE);
  CALL(raw_alloc(size, block_out));
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t mem_alloc_array(size_t count, size_t size, void **block_out) {
  FUNCTION_ENTER;
  size_t total = 0u;
  void *block = NULL;

  CHECK_NULL(block_out);
  CHECK(count > 0u && size > 0u, RESULT_ERR_RANGE);
  CALL(checked_mul(count, size, &total));
  CALL(raw_alloc(total, &block));
  (void)memset(block, 0, total);
  *block_out = block;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t mem_resize(void **block, size_t new_size) {
  FUNCTION_ENTER;
  void *fresh = NULL;
#if defined(BUILD_DEBUG)
  block_header_t header = { 0UL, 0u };
  unsigned char *base = NULL;
  size_t keep = 0u;
#endif

  CHECK_NULL(block);
  CHECK_NULL(*block);
  CHECK(new_size > 0u, RESULT_ERR_RANGE);
#if defined(BUILD_DEBUG)
  /* Always move the block in debug builds so stale pointers to the old
   * block are caught early. */
  CALL(read_header(*block, &base, &header));
  CHECK(header.magic == MAGIC_LIVE, RESULT_ERR_STATE);
  CALL(raw_alloc(new_size, &fresh));
  keep = header.size;
  if (new_size < keep) {
    keep = new_size;
  }
  (void)memcpy(fresh, *block, keep);
  CALL(raw_free(*block));
  *block = fresh;
  fresh = NULL;
#else
  /* realloc failure leaves the old block valid; never assign the result
   * straight back to *block (that would leak it). */
  fresh = realloc(*block, new_size);
  CHECK(fresh != NULL, RESULT_ERR_NOMEM);
  *block = fresh;
  fresh = NULL;
#endif
  SUCCEED();
cleanup:
#if defined(BUILD_DEBUG)
  if (fresh != NULL) {
    (void)raw_free(fresh);
  }
#endif
  FUNCTION_EXIT;
}

result_t mem_free(void **block) {
  FUNCTION_ENTER;

  CHECK_NULL(block);
  if (*block != NULL) {
    CALL(raw_free(*block));
    *block = NULL;
  }
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t mem_live_blocks(long *count_out) {
  FUNCTION_ENTER;

  CHECK_NULL(count_out);
#if defined(BUILD_DEBUG)
  *count_out = live_blocks;
#else
  *count_out = 0L;
#endif
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t mem_inject_failure(long fail_at) {
  FUNCTION_ENTER;

  CHECK(fail_at >= 0L, RESULT_ERR_RANGE);
#if defined(BUILD_DEBUG)
  fail_countdown = fail_at;
#endif
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}
