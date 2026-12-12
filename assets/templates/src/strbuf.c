/*
 * strbuf.c - growable, always NUL-terminated byte string (see strbuf.h).
 *
 * Invariant, checked on entry and exit in BUILD_DEBUG:
 *   data != NULL, length < capacity <= STRBUF_MAX_CAPACITY,
 *   data[length] == '\0'.
 */
#include <string.h>

#include "debug.h"
#include "mem.h"
#include "strbuf.h"

struct strbuf {
  char *data;      /* capacity bytes, NUL-terminated at data[length] */
  size_t length;   /* bytes in use, excluding the NUL */
  size_t capacity; /* bytes allocated for data */
};

#define INVARIANT(sb) \
  ((sb)->data != NULL && (sb)->length < (sb)->capacity && \
   (sb)->capacity <= STRBUF_MAX_CAPACITY && (sb)->data[(sb)->length] == '\0')

static result_t grow_and_append(strbuf_t *sb, const char *text, size_t add,
                                size_t needed);

/* Move to a larger block and append in one step. The old block is freed
 * only after text has been copied, so text may point into sb's own data
 * (appending a buffer to itself is safe). */
static result_t grow_and_append(strbuf_t *sb, const char *text, size_t add,
                                size_t needed) {
  FUNCTION_ENTER;
  size_t new_capacity = 0u;
  void *fresh = NULL;
  void *old = NULL;
  char *bytes = NULL;

  CHECK_NULL(sb);
  CHECK_NULL(text);
  CHECK(needed > sb->capacity && needed <= STRBUF_MAX_CAPACITY,
        RESULT_ERR_RANGE);

  /* Double when that is enough and cannot pass the limit; otherwise take
   * exactly what is needed. No loop, so no unbounded iteration. */
  new_capacity = needed;
  if (sb->capacity <= STRBUF_MAX_CAPACITY / 2u &&
      sb->capacity * 2u > needed) {
    new_capacity = sb->capacity * 2u;
  }

  CALL(mem_alloc(new_capacity, &fresh));
  bytes = fresh;
  (void)memcpy(bytes, sb->data, sb->length);
  (void)memcpy(bytes + sb->length, text, add + 1u);

  old = sb->data;
  sb->data = bytes;
  sb->capacity = new_capacity;
  sb->length = sb->length + add;
  fresh = NULL;
  CALL(mem_free(&old));
  SUCCEED();
cleanup:
  if (fresh != NULL) {
    (void)mem_free(&fresh);
  }
  FUNCTION_EXIT;
}

result_t strbuf_create(size_t initial_capacity, strbuf_t **sb_out) {
  FUNCTION_ENTER;
  strbuf_t *sb = NULL;
  void *block = NULL;

  CHECK_NULL(sb_out);
  *sb_out = NULL;
  CHECK(initial_capacity > 0u && initial_capacity <= STRBUF_MAX_CAPACITY,
        RESULT_ERR_RANGE);

  /* Step 1: the object itself. */
  CALL(mem_alloc(sizeof(*sb), &block));
  sb = block;
  block = NULL;
  sb->data = NULL;
  sb->length = 0u;
  sb->capacity = 0u;

  /* Step 2: its storage. */
  CALL(mem_alloc(initial_capacity, &block));
  sb->data = block;
  block = NULL;
  sb->capacity = initial_capacity;
  sb->data[0] = '\0';

  *sb_out = sb;
  sb = NULL; /* ownership moved to the caller */
  SUCCEED();
cleanup:
  if (sb != NULL) { /* undo step 2, then step 1 */
    block = sb->data;
    (void)mem_free(&block);
    block = sb;
    (void)mem_free(&block);
  }
  ASSERT_EXIT(RESULT_FAILED(res) || INVARIANT(*sb_out));
  FUNCTION_EXIT;
}

result_t strbuf_destroy(strbuf_t **sb) {
  FUNCTION_ENTER;
  void *block = NULL;

  CHECK_NULL(sb);
  if (*sb != NULL) {
    ASSERT_ENTRY(INVARIANT(*sb));
    block = (*sb)->data;
    CALL(mem_free(&block));
    (*sb)->data = NULL;
    block = *sb;
    CALL(mem_free(&block));
    *sb = NULL;
  }
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t strbuf_append(strbuf_t *sb, const char *text) {
  FUNCTION_ENTER;
  size_t add = 0u;
  size_t needed = 0u;

  CHECK_NULL(sb);
  CHECK_NULL(text);
  ASSERT_ENTRY(INVARIANT(sb));

  add = strlen(text);
  /* length + add + 1 must not wrap: check before adding (CERT INT30-C). */
  CHECK(add < ((size_t)-1) - sb->length, RESULT_ERR_OVERFLOW);
  needed = sb->length + add + 1u;
  CHECK(needed <= STRBUF_MAX_CAPACITY, RESULT_ERR_LIMIT);

  if (needed > sb->capacity) {
    CALL(grow_and_append(sb, text, add, needed));
  } else {
    /* memmove, not memcpy: text may point into sb->data (CERT EXP43-C
     * spirit; C90 7.11.2 makes overlapping memcpy undefined). */
    (void)memmove(sb->data + sb->length, text, add + 1u);
    sb->length = sb->length + add;
  }
  SUCCEED();
cleanup:
  ASSERT_EXIT(sb == NULL || INVARIANT(sb));
  FUNCTION_EXIT;
}

result_t strbuf_clear(strbuf_t *sb) {
  FUNCTION_ENTER;

  CHECK_NULL(sb);
  ASSERT_ENTRY(INVARIANT(sb));
  sb->length = 0u;
  sb->data[0] = '\0';
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t strbuf_length(const strbuf_t *sb, size_t *length_out) {
  FUNCTION_ENTER;

  CHECK_NULL(sb);
  CHECK_NULL(length_out);
  ASSERT_ENTRY(INVARIANT(sb));
  *length_out = sb->length;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t strbuf_view(const strbuf_t *sb, const char **text_out) {
  FUNCTION_ENTER;

  CHECK_NULL(text_out);
  *text_out = NULL;
  CHECK_NULL(sb);
  ASSERT_ENTRY(INVARIANT(sb));
  *text_out = sb->data;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}
