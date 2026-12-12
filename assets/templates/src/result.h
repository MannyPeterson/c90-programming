/*
 * result.h - the single return type used by every function, and the
 * macros that give every function one exit.
 *
 * Every function returns a result_t by value. The struct records the
 * outcome code plus the file and line where that outcome was decided, so
 * a failure deep in a call chain can be traced back to its origin.
 *
 * Every decision is an explicit if statement. The macros only record the
 * outcome and send control to the function's `leave:` label; the one real
 * return statement is FUNCTION_LEAVE, after the leave: label.
 *
 * Function shape (see references/style.md):
 *
 *   result_t module_make_thing(const input_t *in, thing_t **thing_out) {
 *     FUNCTION_ENTER;
 *
 *
 *     thing_t *thing = NULL;
 *
 *
 *     REQUIRE (!IS_NULL (in));
 *     REQUIRE (!IS_NULL (thing_out));
 *
 *     if (IS_NULL (in) || IS_NULL (thing_out)) {
 *       LEAVE (RESULT_ERR_NULL);
 *     }
 *
 *     *thing_out = NULL;
 *     ...work; on failure LEAVE (code) or LEAVE_RESULT (res)...
 *     *thing_out = thing;
 *     thing      = NULL;
 *     LEAVE (RESULT_OK);
 *   leave:
 *
 *     if (!IS_NULL (thing)) {
 *       ...undo whatever is still owned...
 *     }
 *
 *     FUNCTION_LEAVE;
 *   }
 */
#ifndef RESULT_H
#define RESULT_H

#include "port.h"

/* These names are short on purpose. If another header already defines
 * one of them, stop the build rather than silently use the wrong one. */
#if defined(FUNCTION_ENTER) || defined(FUNCTION_LEAVE) || defined(LEAVE) || \
  defined(LEAVE_RESULT) || defined(IS_OK) || defined(IS_NULL)
  #error "result.h: a macro with one of its names is already defined"
#endif /* if a result.h name is already defined */

typedef enum result_code {
  RESULT_OK           = 0,
  RESULT_ERR          = 1, /* generic failure; FUNCTION_ENTER default */
  RESULT_ERR_NULL     = 2, /* a required pointer was NULL */
  RESULT_ERR_RANGE    = 3, /* an argument was outside its valid range */
  RESULT_ERR_NOMEM    = 4, /* memory allocation failed */
  RESULT_ERR_OVERFLOW = 5, /* arithmetic would overflow or wrap */
  RESULT_ERR_IO       = 6, /* a stream or file operation failed */
  RESULT_ERR_STATE    = 7, /* object is in the wrong state for the call */
  RESULT_ERR_FORMAT   = 8, /* input data was malformed */
  RESULT_ERR_NOTFOUND = 9, /* a looked-up item does not exist */
  RESULT_ERR_LIMIT    = 10 /* a fixed capacity or limit was reached */
} result_code_t;

typedef struct result {
  result_code_t code; /* RESULT_OK or one of the RESULT_ERR_* codes */
  const char   *file; /* __FILE__ where the code was set */
  long          line; /* __LINE__ where the code was set */
} result_t;

/* Declares the function's result, initialized as an error (fail-safe). */
#define FUNCTION_ENTER result_t res = {RESULT_ERR, __FILE__, __LINE__}

/* The function's single exit. Must be the last statement. */
#define FUNCTION_LEAVE return (res)

/* Record code_value as the outcome, at this file and line, and go to the
 * leave: label. Not a return statement: the leave block still runs, and
 * FUNCTION_LEAVE returns. LEAVE (RESULT_OK) ends the success path. */
#define LEAVE(code_value) \
        do { \
          res.code = (code_value); \
          res.file = __FILE__; \
          res.line = (long) __LINE__; \
          goto leave; \
        } while (0)

/* Keep another function's result (and the file and line where it was
 * decided) as the outcome, and go to the `leave:` label. */
#define LEAVE_RESULT(result_value) \
        do { \
          res = (result_value); \
          goto leave; \
        } while (0)

/* Predicates for conditions. */
#define IS_OK(r)   ((r).code == RESULT_OK)
#define IS_NULL(p) ((p) == NULL)

#endif /* RESULT_H */
