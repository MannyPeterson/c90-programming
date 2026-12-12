/*
 * test_strbuf.c - tests that try to break strbuf and mem.
 *
 * Covers: argument validation, boundaries, aliasing, limits, every
 * allocation failure path (fault injection), leak accounting, heap
 * overrun detection, and a randomized differential fuzz against a
 * simple reference model.
 */
#include <stdlib.h>
#include <string.h>

#include "debug.h"
#include "mem.h"
#include "strbuf.h"
#include "test.h"

#define FUZZ_ROUNDS    20000L
#define MODEL_CAPACITY 4096u


static result_t live_blocks(long *count_out);

static result_t live_blocks(long *count_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (count_out));

  if (IS_NULL (count_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  res = mem_live_blocks (count_out);
  LEAVE_RESULT (res);
leave:
  FUNCTION_LEAVE;
}

/* ---------------------------------------------------------------- */

static void test_create_destroy(void) {
  strbuf_t   *sb     = NULL;
  size_t      length = 99u;
  const char *text   = NULL;


  EXPECT_OK (strbuf_create (1u, &sb));
  EXPECT (!IS_NULL (sb));
  EXPECT_OK (strbuf_length (sb, &length));
  EXPECT (length == 0u);
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT (!IS_NULL (text) && (text[0] == '\0'));
  EXPECT_OK (strbuf_destroy (&sb));
  EXPECT (IS_NULL (sb));

  /* Destroying through the same (now NULL) handle again is a no-op. */
  EXPECT_OK (strbuf_destroy (&sb));
}

static void test_bad_arguments(void) {
  strbuf_t   *sb     = NULL;
  size_t      length = 0u;
  const char *text   = "x";


  EXPECT_VIOLATION (strbuf_create (16u, NULL), RESULT_ERR_NULL);
  EXPECT_VIOLATION (strbuf_create (0u, &sb), RESULT_ERR_RANGE);
  EXPECT (IS_NULL (sb));
  EXPECT_VIOLATION (strbuf_create (STRBUF_MAX_CAPACITY + 1u, &sb),
    RESULT_ERR_RANGE);
  EXPECT_VIOLATION (strbuf_create ((size_t) -1, &sb), RESULT_ERR_RANGE);
  EXPECT (IS_NULL (sb));
  EXPECT_VIOLATION (strbuf_destroy (NULL), RESULT_ERR_NULL);
  EXPECT_VIOLATION (strbuf_append (NULL, "x"), RESULT_ERR_NULL);
  EXPECT_VIOLATION (strbuf_length (NULL, &length), RESULT_ERR_NULL);
  EXPECT_VIOLATION (strbuf_view (NULL, &text), RESULT_ERR_NULL);
  EXPECT (IS_NULL (text)); /* output cleared even on failure */
  EXPECT_VIOLATION (strbuf_clear (NULL), RESULT_ERR_NULL);

  EXPECT_OK (strbuf_create (4u, &sb));
  EXPECT_VIOLATION (strbuf_append (sb, NULL), RESULT_ERR_NULL);
  EXPECT_VIOLATION (strbuf_length (sb, NULL), RESULT_ERR_NULL);
  EXPECT_VIOLATION (strbuf_view (sb, NULL), RESULT_ERR_NULL);
  EXPECT_OK (strbuf_destroy (&sb));
}

static void test_growth_boundaries(void) {
  strbuf_t   *sb     = NULL;
  const char *text   = NULL;
  size_t      length = 0u;


  /* Capacity 1 holds only the NUL: the first byte forces growth. */
  EXPECT_OK (strbuf_create (1u, &sb));
  EXPECT_OK (strbuf_append (sb, ""));
  EXPECT_OK (strbuf_append (sb, "a"));
  EXPECT_OK (strbuf_append (sb, "bc"));
  EXPECT_OK (strbuf_append (sb, "defgh"));
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT (!IS_NULL (text) && (strcmp (text, "abcdefgh") == 0));
  EXPECT_OK (strbuf_length (sb, &length));
  EXPECT (length == 8u);
  EXPECT_OK (strbuf_clear (sb));
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT (!IS_NULL (text) && (text[0] == '\0'));
  EXPECT_OK (strbuf_destroy (&sb));
}

static void test_self_append(void) {
  strbuf_t   *sb   = NULL;
  const char *text = NULL;


  /* Without growth: text points into the buffer itself. */
  EXPECT_OK (strbuf_create (64u, &sb));
  EXPECT_OK (strbuf_append (sb, "abc"));
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT_OK (strbuf_append (sb, text));
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT (!IS_NULL (text) && (strcmp (text, "abcabc") == 0));
  EXPECT_OK (strbuf_destroy (&sb));

  /* With growth: the old block must outlive the copy. */
  EXPECT_OK (strbuf_create (4u, &sb));
  EXPECT_OK (strbuf_append (sb, "xyz"));
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT_OK (strbuf_append (sb, text));
  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT (!IS_NULL (text) && (strcmp (text, "xyzxyz") == 0));
  EXPECT_OK (strbuf_destroy (&sb));
}

static void test_limit_leaves_buffer_unchanged(void) {
  strbuf_t   *sb     = NULL;
  void       *block  = NULL;
  char       *big    = NULL;
  const char *text   = NULL;
  size_t      length = 0u;


  EXPECT_OK (strbuf_create (16u, &sb));
  EXPECT_OK (strbuf_append (sb, "keep"));
  EXPECT_OK (mem_alloc (STRBUF_MAX_CAPACITY + 1u, &block));
  big = block;

  if (!IS_NULL (big)) {
    (void) memset (big, 'z', STRBUF_MAX_CAPACITY);
    big[STRBUF_MAX_CAPACITY] = '\0';
    EXPECT_CODE (strbuf_append (sb, big), RESULT_ERR_LIMIT);
    big[STRBUF_MAX_CAPACITY - 5u] = '\0'; /* exactly fills the limit */
    EXPECT_OK (strbuf_append (sb, big));
    EXPECT_OK (strbuf_length (sb, &length));
    EXPECT (length == STRBUF_MAX_CAPACITY - 1u);
    EXPECT_CODE (strbuf_append (sb, "!"), RESULT_ERR_LIMIT);
  }

  EXPECT_OK (strbuf_view (sb, &text));
  EXPECT (!IS_NULL (text) && (strncmp (text, "keep", 4u) == 0));
  EXPECT_OK (mem_free (&block));
  EXPECT_OK (strbuf_destroy (&sb));
}

#if defined(BUILD_DEBUG)

  /* Fault injection and guard bytes exist only in BUILD_DEBUG builds. */

  /* Make every allocation, one at a time, fail inside create and append,
  * and prove the code unwinds without leaking or corrupting anything. */

  static void test_every_allocation_failure(void) {
    strbuf_t   *sb       = NULL;
    long        before   = 0L;
    long        after    = 0L;
    long        fail_at  = 0L;
    long        failures = 0L;
    result_t    r        = {
      RESULT_ERR, __FILE__, __LINE__
    };
    const char *text = NULL;


    EXPECT_OK (live_blocks (&before));

    for (fail_at = 1L; fail_at <= 8L; fail_at++) {
      EXPECT_OK (mem_inject_failure (fail_at));
      r = strbuf_create (2u, &sb);

      if (IS_OK (r)) {
        r = strbuf_append (sb, "grow-past-two-bytes");

        if (!IS_OK (r)) {
          EXPECT (r.code == RESULT_ERR_NOMEM);

          /* failed append must leave the old content intact */
          EXPECT_OK (strbuf_view (sb, &text));
          EXPECT (!IS_NULL (text) && (text[0] == '\0'));
          failures++;
        }

        EXPECT_OK (strbuf_destroy (&sb));
      } else {
        EXPECT (r.code == RESULT_ERR_NOMEM);
        EXPECT (IS_NULL (sb));
        failures++;
      }

      EXPECT_OK (mem_inject_failure (0L));
      EXPECT_OK (live_blocks (&after));
      EXPECT (after == before);
    }

    EXPECT (failures == 3L); /* object, storage, growth */
  }

  static void test_overrun_is_detected(void) {
    void          *block = NULL;
    unsigned char *bytes = NULL;


    EXPECT_OK (mem_alloc (8u, &block));
    bytes = block;

    if (!IS_NULL (bytes)) {
      bytes[8] = 0u; /* one past the end: lands in the debug guard bytes */
      /* the damaged guard trips ASSERT in mem.c and fails the free */
      EXPECT_VIOLATION (mem_free (&block), RESULT_ERR_STATE);
      bytes[8] = 0xFDu; /* repair the guard so the block can be freed */
      EXPECT_OK (mem_free (&block));
    }
  }

#endif /* BUILD_DEBUG */

/* Differential fuzz: random appends and clears, checked against a plain
 * array model after every step. */

static void test_fuzz_against_model(void) {
  /* static: zero-initialized, and too large for the stack */
  static char   model[MODEL_CAPACITY];
  static char   piece[64];
  strbuf_t     *sb        = NULL;
  uint32_t      seed      = 0x2545F491u;
  uint32_t      op        = 0u;
  uint32_t      piece_len = 0u;
  uint32_t      ch        = 0u;
  size_t        model_len = 0u;
  size_t        length    = 0u;
  const char   *text      = NULL;
  long          round     = 0L;
  uint32_t      i         = 0u;
  long          before    = 0L;
  long          after     = 0L;
  unsigned char byte      = 0u;


  EXPECT_OK (live_blocks (&before));
  EXPECT_OK (strbuf_create (1u, &sb));

  for (round = 0L; round < FUZZ_ROUNDS; round++) {
    EXPECT_OK (test_random_below (&seed, 10u, &op));

    if ((op == 0u) || ((model_len + 64u) >= MODEL_CAPACITY)) {
      EXPECT_OK (strbuf_clear (sb));
      model_len = 0u;
    } else {
      EXPECT_OK (test_random_below (&seed, 63u, &piece_len));

      for (i = 0u; i < piece_len; i++) {
        EXPECT_OK (test_random_below (&seed, 255u, &ch));

        /* Bytes 1..255, never NUL. Copied as bytes: converting a value
         * above 127 to a signed char is implementation-defined. */
        byte = (unsigned char) (ch + 1u);
        (void) memcpy (&piece[i], &byte, 1u);
      }

      piece[piece_len] = '\0';
      EXPECT_OK (strbuf_append (sb, piece));
      (void) memcpy (&model[model_len], piece, (size_t) piece_len);
      model_len += piece_len;
    }

    EXPECT_OK (strbuf_length (sb, &length));
    EXPECT (length == model_len);
    EXPECT_OK (strbuf_view (sb, &text));
    EXPECT (!IS_NULL (text) && (memcmp (text, model, model_len) == 0));
  }

  EXPECT_OK (strbuf_destroy (&sb));
  EXPECT_OK (live_blocks (&after));
  EXPECT (after == before);
}

int main(void) {
  int status = EXIT_FAILURE;


  TEST_RUN (test_create_destroy);
  TEST_RUN (test_bad_arguments);
  TEST_RUN (test_growth_boundaries);
  TEST_RUN (test_self_append);
  TEST_RUN (test_limit_leaves_buffer_unchanged);
#if defined(BUILD_DEBUG)
    TEST_RUN (test_every_allocation_failure);
    TEST_RUN (test_overrun_is_detected);
#endif /* if defined(BUILD_DEBUG) */
  TEST_RUN (test_fuzz_against_model);
  (void) test_finish (&status);

  return (status);
}
