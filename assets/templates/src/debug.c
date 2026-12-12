/*
 * debug.c - contract failure reporting.
 */
#include <stdio.h>
#include <stdlib.h>

#include "debug.h"

static result_t default_handler(const char *kind, const char *expr,
  const char *file, long line);


static debug_contract_handler_t current_handler = default_handler;

static result_t default_handler(const char *kind, const char *expr,
  const char *file, long line) {
  FUNCTION_ENTER;

  /* fprintf can fail; there is nothing better to do with that failure
   * while reporting a broken contract, so the result is discarded
   * explicitly (MISRA C Rule 17.7). */
  (void) fprintf (stderr, "%s FAILED: %s (%s:%ld)\n", kind, expr, file,
    line);
  (void) fflush (stderr);

  /* debug-only contract failure: stop here */
  abort(); /* c90lint: allow L020 */

  /* Not reached; keeps the single-exit shape. */
  /* cppcheck-suppress unreachableCode */
  LEAVE (RESULT_ERR_STATE);
leave:
  FUNCTION_LEAVE;
}

result_t debug_contract_fail(const char *kind, const char *expr,
  const char *file, long line) {
  FUNCTION_ENTER;


  const char *shown_kind = kind;
  const char *shown_expr = expr;
  const char *shown_file = file;


  if (IS_NULL (shown_kind)) {
    shown_kind = "CONTRACT";
  }

  if (IS_NULL (shown_expr)) {
    shown_expr = "(null expression)";
  }

  if (IS_NULL (shown_file)) {
    shown_file = "(null file)";
  }

  res = current_handler (shown_kind, shown_expr, shown_file, line);
  LEAVE_RESULT (res);
leave:
  FUNCTION_LEAVE;
}

result_t debug_set_contract_handler(debug_contract_handler_t handler,
  debug_contract_handler_t *previous_out) {
  FUNCTION_ENTER;

  if (!IS_NULL (previous_out)) {
    *previous_out = current_handler;
  }

  if (IS_NULL (handler)) {
    current_handler = default_handler;
  } else {
    current_handler = handler;
  }

  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
