/*
 * debug.c - assertion reporting.
 */
#include <stdio.h>
#include <stdlib.h>

#include "debug.h"

static result_t default_handler(const char *expr, const char *file,
                                long line);

static debug_assert_handler_t current_handler = default_handler;

static result_t default_handler(const char *expr, const char *file,
                                long line) {
  FUNCTION_ENTER;

  /* fprintf can fail; there is nothing better to do with that failure
   * while reporting a broken invariant, so the result is discarded
   * explicitly (MISRA C Rule 17.7). */
  (void)fprintf(stderr, "ASSERT FAILED: %s (%s:%ld)\n", expr, file, line);
  (void)fflush(stderr);
  abort(); /* c90lint: allow L020 -- debug-only invariant failure */
  FUNCTION_EXIT; /* not reached; keeps the single-exit shape */
}

result_t debug_assert_fail(const char *expr, const char *file, long line) {
  FUNCTION_ENTER;
  const char *shown_expr = expr;
  const char *shown_file = file;

  if (shown_expr == NULL) {
    shown_expr = "(null expression)";
  }
  if (shown_file == NULL) {
    shown_file = "(null file)";
  }
  res = current_handler(shown_expr, shown_file, line);
  FUNCTION_EXIT;
}

result_t debug_set_assert_handler(debug_assert_handler_t handler,
                                  debug_assert_handler_t *previous_out) {
  FUNCTION_ENTER;

  if (previous_out != NULL) {
    *previous_out = current_handler;
  }
  if (handler == NULL) {
    current_handler = default_handler;
  } else {
    current_handler = handler;
  }
  SUCCEED();
  FUNCTION_EXIT;
}
