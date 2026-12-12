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

  typedef void (*align_fn_t)(void);

  /* A union of the strictest-aligned C90 types: its size is a multiple of
   * the alignment malloc guarantees for any object. */
  typedef union align_unit {
    long        l;
    double      d;
    long double ld;
    void       *p;
    align_fn_t  fp;
  } align_unit_t;

  typedef struct block_header {
    unsigned long magic;
    size_t        size;
  } block_header_t;


  #define MAGIC_LIVE  0x4D454D4CUL
  #define MAGIC_FREED 0x4D454D46UL
  #define FILL_NEW    0xA5
  #define FILL_FREED  0xDD
  #define FILL_GUARD  0xFD
  #define GUARD_BYTES 8u
  #define HEADER_BYTES \
          (((sizeof(block_header_t) + sizeof(align_unit_t) - 1u) / \
          sizeof(align_unit_t)) * sizeof(align_unit_t))

  static long live_blocks    = 0;
  static long fail_countdown = 0;

#endif /* BUILD_DEBUG */

static result_t   checked_mul(size_t a, size_t b, size_t *product_out);
static result_t   raw_alloc(size_t size, void **block_out);
static result_t   raw_free(void *block);

#if defined(BUILD_DEBUG)
  static result_t take_injected_failure(int *fail_out);
  static result_t read_header(void *block, unsigned char **base_out,
    block_header_t *header_out);

#endif /* BUILD_DEBUG */

/* ------------------------------------------------------------------ */

static result_t checked_mul(size_t a, size_t b, size_t *product_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (product_out));

  if (IS_NULL (product_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  /* a * b overflows size_t exactly when b != 0 and a > SIZE_MAX / b.
   * C90 has no SIZE_MAX; (size_t)-1 is the maximum value. */
  if ((b != 0u) && (a > ((size_t) -1) / b)) {
    LEAVE (RESULT_ERR_OVERFLOW);
  }

  *product_out = a * b;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

#if defined(BUILD_DEBUG)

  static result_t take_injected_failure(int *fail_out) {
    FUNCTION_ENTER;

    REQUIRE (!IS_NULL (fail_out));

    if (IS_NULL (fail_out)) {
      LEAVE (RESULT_ERR_NULL);
    }

    *fail_out = 0;

    if (fail_countdown > 0) {
      fail_countdown--;

      if (fail_countdown == 0) {
        *fail_out = 1;
      }
    }

    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

  static result_t read_header(void *block, unsigned char **base_out,
    block_header_t *header_out) {
    FUNCTION_ENTER;


    unsigned char *base = NULL;


    REQUIRE (!IS_NULL (block));
    REQUIRE (!IS_NULL (base_out));
    REQUIRE (!IS_NULL (header_out));

    if (IS_NULL (block) || IS_NULL (base_out) || IS_NULL (header_out)) {
      LEAVE (RESULT_ERR_NULL);
    }

    base = (unsigned char *) block - HEADER_BYTES;
    (void) memcpy (header_out, base, sizeof(*header_out));
    *base_out = base;
    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

  static result_t raw_alloc(size_t size, void **block_out) {
    FUNCTION_ENTER;


    block_header_t header = {
      0UL, 0u
    };
    unsigned char *base = NULL;
    void          *raw  = NULL;
    int            fail = 0;


    REQUIRE (!IS_NULL (block_out));
    REQUIRE (size > 0u);

    if (IS_NULL (block_out)) {
      LEAVE (RESULT_ERR_NULL);
    }

    if (size == 0u) {
      LEAVE (RESULT_ERR_RANGE);
    }

    if (size > ((size_t) -1) - HEADER_BYTES - GUARD_BYTES) {
      LEAVE (RESULT_ERR_OVERFLOW);
    }

    res = take_injected_failure (&fail);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    if (fail != 0) {
      LEAVE (RESULT_ERR_NOMEM);
    }

    raw = malloc (HEADER_BYTES + size + GUARD_BYTES);

    if (IS_NULL (raw)) {
      LEAVE (RESULT_ERR_NOMEM);
    }

    base         = raw;
    header.magic = MAGIC_LIVE;
    header.size  = size;
    (void) memcpy (base, &header, sizeof(header));
    (void) memset (base + HEADER_BYTES, FILL_NEW, size);
    (void) memset (base + HEADER_BYTES + size, FILL_GUARD, GUARD_BYTES);
    live_blocks++;
    *block_out = base + HEADER_BYTES;
    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

  static result_t raw_free(void *block) {
    FUNCTION_ENTER;


    block_header_t header = {
      0UL, 0u
    };
    unsigned char *base = NULL;
    size_t         i    = 0u;


    REQUIRE (!IS_NULL (block));

    if (IS_NULL (block)) {
      LEAVE (RESULT_ERR_NULL);
    }

    res = read_header (block, &base, &header);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    /* A bad magic number or a damaged guard byte is a bug in the caller
     * (foreign pointer, overrun): loud in debug, an error code always. */
    ASSERT (header.magic == MAGIC_LIVE);

    if (header.magic != MAGIC_LIVE) {
      LEAVE (RESULT_ERR_STATE);
    }

    for (i = 0u; i < GUARD_BYTES; i++) {
      ASSERT (base[HEADER_BYTES + header.size + i] == FILL_GUARD);

      if (base[HEADER_BYTES + header.size + i] != FILL_GUARD) {
        LEAVE (RESULT_ERR_STATE);
      }
    }

    header.magic = MAGIC_FREED;
    (void) memcpy (base, &header, sizeof(header));
    (void) memset (base + HEADER_BYTES, FILL_FREED, header.size);
    free (base);
    live_blocks--;
    INVARIANT (live_blocks >= 0);
    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

#else /* BUILD_RELEASE */

  static result_t raw_alloc(size_t size, void **block_out) {
    FUNCTION_ENTER;


    void *raw = NULL;


    if (IS_NULL (block_out)) {
      LEAVE (RESULT_ERR_NULL);
    }

    if (size == 0u) {
      LEAVE (RESULT_ERR_RANGE);
    }

    raw = malloc (size);

    if (IS_NULL (raw)) {
      LEAVE (RESULT_ERR_NOMEM);
    }

    *block_out = raw;
    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

  static result_t raw_free(void *block) {
    FUNCTION_ENTER;

    if (IS_NULL (block)) {
      LEAVE (RESULT_ERR_NULL);
    }

    free (block);
    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

#endif /* BUILD_DEBUG */

/* ------------------------------------------------------------------ */

result_t mem_alloc(size_t size, void **block_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (block_out));
  REQUIRE (size > 0u);

  if (IS_NULL (block_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *block_out = NULL;

  if (size == 0u) {
    LEAVE (RESULT_ERR_RANGE);
  }

  res = raw_alloc (size, block_out);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  LEAVE (RESULT_OK);
leave:
  ENSURE (!IS_OK (res) || !IS_NULL (*block_out));
  FUNCTION_LEAVE;
}

result_t mem_alloc_array(size_t count, size_t size, void **block_out) {
  FUNCTION_ENTER;


  size_t total = 0u;
  void  *block = NULL;


  REQUIRE (!IS_NULL (block_out));
  REQUIRE ((count > 0u) && (size > 0u));

  if (IS_NULL (block_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *block_out = NULL;

  if ((count == 0u) || (size == 0u)) {
    LEAVE (RESULT_ERR_RANGE);
  }

  res = checked_mul (count, size, &total);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  res = raw_alloc (total, &block);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  (void) memset (block, 0, total);
  *block_out = block;
  LEAVE (RESULT_OK);
leave:
  ENSURE (!IS_OK (res) || !IS_NULL (*block_out));
  FUNCTION_LEAVE;
}

result_t mem_resize(void **block, size_t new_size) {
  FUNCTION_ENTER;


  void *fresh = NULL;


#if defined(BUILD_DEBUG)
    block_header_t header = {
      0UL, 0u
    };
    unsigned char *base = NULL;
    size_t         keep = 0u;
#endif /* BUILD_DEBUG */

  REQUIRE (!IS_NULL (block));
  REQUIRE (IS_NULL (block) || !IS_NULL (*block));
  REQUIRE (new_size > 0u);

  if (IS_NULL (block)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (IS_NULL (*block)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (new_size == 0u) {
    LEAVE (RESULT_ERR_RANGE);
  }

#if defined(BUILD_DEBUG)

    /* Always move the block in debug builds so stale pointers to the old
     * block are caught early. */
    res = read_header (*block, &base, &header);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    ASSERT (header.magic == MAGIC_LIVE);

    if (header.magic != MAGIC_LIVE) {
      LEAVE (RESULT_ERR_STATE);
    }

    res = raw_alloc (new_size, &fresh);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    keep = header.size;

    if (new_size < keep) {
      keep = new_size;
    }

    (void) memcpy (fresh, *block, keep);
    res = raw_free (*block);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    *block = fresh;
    fresh  = NULL;
#else /* BUILD_RELEASE */

    /* realloc failure leaves the old block valid; never assign the result
     * straight back to *block (that would leak it). */
    fresh = realloc (*block, new_size);

    if (IS_NULL (fresh)) {
      LEAVE (RESULT_ERR_NOMEM);
    }

    *block = fresh;
    fresh  = NULL;
#endif /* BUILD_DEBUG */
  LEAVE (RESULT_OK);
leave:
#if defined(BUILD_DEBUG)

    if (!IS_NULL (fresh)) {
      (void) raw_free (fresh);
    }

#endif /* BUILD_DEBUG */
  FUNCTION_LEAVE;
}

result_t mem_free(void **block) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (block));

  if (IS_NULL (block)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (!IS_NULL (*block)) {
    res = raw_free (*block);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    *block = NULL;
  }

  LEAVE (RESULT_OK);
leave:
  ENSURE (!IS_OK (res) || IS_NULL (*block));
  FUNCTION_LEAVE;
}

result_t mem_live_blocks(long *count_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (count_out));

  if (IS_NULL (count_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

#if defined(BUILD_DEBUG)
    *count_out = live_blocks;
#else /* BUILD_RELEASE */
    *count_out = 0L;
#endif /* BUILD_DEBUG */
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t mem_inject_failure(long fail_at) {
  FUNCTION_ENTER;

  REQUIRE (fail_at >= 0L);

  if (fail_at < 0L) {
    LEAVE (RESULT_ERR_RANGE);
  }

#if defined(BUILD_DEBUG)
    fail_countdown = fail_at;
#endif /* BUILD_DEBUG */
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
