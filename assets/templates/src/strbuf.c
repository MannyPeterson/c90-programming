/*
 * strbuf.c - growable, always NUL-terminated byte string (see strbuf.h).
 *
 * Object invariant (IS_VALID), checked with REQUIRE on entry, INVARIANT
 * after changes, and ENSURE on exit in BUILD_DEBUG:
 *   data != NULL, length < capacity <= STRBUF_MAX_CAPACITY,
 *   data[length] == '\0'.
 */
#include <string.h>

#include "debug.h"
#include "mem.h"
#include "strbuf.h"

struct strbuf {
  char  *data;     /* capacity bytes, NUL-terminated at data[length] */
  size_t length;   /* bytes in use, excluding the NUL */
  size_t capacity; /* bytes allocated for data */
};

/* The object invariant. Evaluates sb several times: pass a plain
 * variable, never an expression with side effects. */
#define IS_VALID(sb) \
        (!IS_NULL ((sb)->data) && ((sb)->length < (sb)->capacity) && \
        ((sb)->capacity <= STRBUF_MAX_CAPACITY) && \
        ((sb)->data[(sb)->length] == '\0'))

static result_t grow_and_append(strbuf_t *sb, const char *text, size_t add,
  size_t needed);

/* Move to a larger block and append in one step. The old block is freed
 * only after text has been copied, so text may point into sb's own data
 * (appending a buffer to itself is safe). */

static result_t grow_and_append(strbuf_t *sb, const char *text, size_t add,
  size_t needed) {
  FUNCTION_ENTER;


  size_t new_capacity = 0u;
  void  *fresh        = NULL;
  void  *old          = NULL;
  char  *bytes        = NULL;


  REQUIRE (!IS_NULL (sb));
  REQUIRE (!IS_NULL (text));
  REQUIRE ((needed > sb->capacity) && (needed <= STRBUF_MAX_CAPACITY));

  if (IS_NULL (sb) || IS_NULL (text)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if ((needed <= sb->capacity) || (needed > STRBUF_MAX_CAPACITY)) {
    LEAVE (RESULT_ERR_RANGE);
  }

  /* Double when that is enough and cannot pass the limit; otherwise take
   * exactly what is needed. No loop, so no unbounded iteration. */
  new_capacity = needed;

  if ((sb->capacity <= STRBUF_MAX_CAPACITY / 2u) &&
    (sb->capacity * 2u > needed)) {
    new_capacity = sb->capacity * 2u;
  }

  res = mem_alloc (new_capacity, &fresh);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  bytes = fresh;
  (void) memcpy (bytes, sb->data, sb->length);
  (void) memcpy (&bytes[sb->length], text, add + 1u);

  old          = sb->data;
  sb->data     = bytes;
  sb->capacity = new_capacity;
  sb->length   = sb->length + add;
  fresh        = NULL;
  INVARIANT (IS_VALID (sb));

  res = mem_free (&old);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  LEAVE (RESULT_OK);
leave:

  if (!IS_NULL (fresh)) {
    (void) mem_free (&fresh);
  }

  FUNCTION_LEAVE;
}

result_t strbuf_create(size_t initial_capacity, strbuf_t **sb_out) {
  FUNCTION_ENTER;


  strbuf_t *sb    = NULL;
  void     *block = NULL;


  REQUIRE (!IS_NULL (sb_out));
  REQUIRE ((initial_capacity > 0u) &&
    (initial_capacity <= STRBUF_MAX_CAPACITY));

  if (IS_NULL (sb_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *sb_out = NULL;

  if ((initial_capacity == 0u) || (initial_capacity > STRBUF_MAX_CAPACITY)) {
    LEAVE (RESULT_ERR_RANGE);
  }

  /* Step 1: the object itself. */
  res = mem_alloc (sizeof(*sb), &block);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  sb           = block;
  block        = NULL;
  sb->data     = NULL;
  sb->length   = 0u;
  sb->capacity = 0u;

  /* Step 2: its storage. */
  res = mem_alloc (initial_capacity, &block);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  sb->data     = block;
  block        = NULL;
  sb->capacity = initial_capacity;
  sb->data[0]  = '\0';
  INVARIANT (IS_VALID (sb));

  *sb_out = sb;
  sb      = NULL;      /* ownership moved to the caller */
  LEAVE (RESULT_OK);
leave:

  if (!IS_NULL (sb)) { /* undo step 2, then step 1 */
    block = sb->data;
    (void) mem_free (&block);
    block = sb;
    (void) mem_free (&block);
  }

  ENSURE (!IS_OK (res) || IS_VALID (*sb_out));
  FUNCTION_LEAVE;
}

result_t strbuf_destroy(strbuf_t **sb) {
  FUNCTION_ENTER;


  void *block = NULL;


  REQUIRE (!IS_NULL (sb));

  if (IS_NULL (sb)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (!IS_NULL (*sb)) {
    REQUIRE (IS_VALID (*sb));
    block = (*sb)->data;
    res   = mem_free (&block);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    (*sb)->data = NULL;
    block       = *sb;
    res         = mem_free (&block);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }

    *sb = NULL;
  }

  LEAVE (RESULT_OK);
leave:
  ENSURE (!IS_OK (res) || IS_NULL (*sb));
  FUNCTION_LEAVE;
}

result_t strbuf_append(strbuf_t *sb, const char *text) {
  FUNCTION_ENTER;


  size_t add    = 0u;
  size_t needed = 0u;


  REQUIRE (!IS_NULL (sb));
  REQUIRE (!IS_NULL (text));

  if (IS_NULL (sb) || IS_NULL (text)) {
    LEAVE (RESULT_ERR_NULL);
  }

  REQUIRE (IS_VALID (sb));
  add = strlen (text);

  /* length + add + 1 must not wrap: check before adding (CERT INT30-C). */
  if (add >= ((size_t) -1) - sb->length) {
    LEAVE (RESULT_ERR_OVERFLOW);
  }

  needed = sb->length + add + 1u;

  if (needed > STRBUF_MAX_CAPACITY) {
    LEAVE (RESULT_ERR_LIMIT);
  }

  if (needed > sb->capacity) {
    res = grow_and_append (sb, text, add, needed);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }
  } else {
    /* memmove, not memcpy: text may point into sb->data (C90 7.11.2 makes
     * overlapping memcpy undefined). */
    (void) memmove (&sb->data[sb->length], text, add + 1u);
    sb->length = sb->length + add;
  }

  LEAVE (RESULT_OK);
leave:
  ENSURE (IS_NULL (sb) || IS_VALID (sb));
  FUNCTION_LEAVE;
}

result_t strbuf_clear(strbuf_t *sb) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (sb));

  if (IS_NULL (sb)) {
    LEAVE (RESULT_ERR_NULL);
  }

  REQUIRE (IS_VALID (sb));
  sb->length  = 0u;
  sb->data[0] = '\0';
  LEAVE (RESULT_OK);
leave:
  ENSURE (IS_NULL (sb) || IS_VALID (sb));
  FUNCTION_LEAVE;
}

result_t strbuf_length(const strbuf_t *sb, size_t *length_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (sb));
  REQUIRE (!IS_NULL (length_out));

  if (IS_NULL (length_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *length_out = 0u;

  if (IS_NULL (sb)) {
    LEAVE (RESULT_ERR_NULL);
  }

  REQUIRE (IS_VALID (sb));
  *length_out = sb->length;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t strbuf_view(const strbuf_t *sb, const char **text_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (sb));
  REQUIRE (!IS_NULL (text_out));

  if (IS_NULL (text_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *text_out = NULL;

  if (IS_NULL (sb)) {
    LEAVE (RESULT_ERR_NULL);
  }

  REQUIRE (IS_VALID (sb));
  *text_out = sb->data;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
