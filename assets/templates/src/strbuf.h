/*
 * strbuf.h - growable, always NUL-terminated byte string.
 *
 * Worked example of a complete module in this code base's style:
 * opaque type (MISRA C Dir 4.8), result_t returns, inputs before
 * outputs, objects produced by a function returned through a double
 * pointer, and a destroy function that NULLs the caller's handle.
 */
#ifndef STRBUF_H
#define STRBUF_H

#include "result.h"

/* Largest capacity a strbuf will grow to, in bytes including the NUL. */
#define STRBUF_MAX_CAPACITY ((size_t) 1048576u)

typedef struct strbuf strbuf_t;

/* Create an empty buffer able to hold initial_capacity bytes (including
 * the terminating NUL) before it must grow. initial_capacity must be in
 * 1 .. STRBUF_MAX_CAPACITY. */
result_t strbuf_create(size_t initial_capacity, strbuf_t **sb_out);

/* Destroy *sb and set it to NULL. A NULL *sb is accepted. */
result_t strbuf_destroy(strbuf_t **sb);

/* Append the NUL-terminated string text. On failure the buffer is left
 * exactly as it was. */
result_t strbuf_append(strbuf_t *sb, const char *text);

/* Remove all content; capacity is kept. */
result_t strbuf_clear(strbuf_t *sb);

/* Current length in bytes, excluding the terminating NUL. */
result_t strbuf_length(const strbuf_t *sb, size_t *length_out);

/* Read-only view of the content. The pointer stays valid until the next
 * call that modifies or destroys sb. */
result_t strbuf_view(const strbuf_t *sb, const char **text_out);

#endif /* STRBUF_H */
