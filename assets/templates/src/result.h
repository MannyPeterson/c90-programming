/*
 * result.h - the single return type used by every function.
 *
 * Every function returns a result_t by value. The struct records the
 * outcome code plus the file and line where that outcome was decided, so
 * a failure deep in a call chain can be traced back to its origin.
 *
 * Function shape (see references/style.md):
 *
 *   result_t module_do_thing(const input_t *in, output_t **out) {
 *     FUNCTION_ENTER;
 *     output_t *made = NULL;
 *
 *     CHECK_NULL(in);
 *     CHECK_NULL(out);
 *     ...work, using CHECK / CALL / FAIL to leave on error...
 *     *out = made;
 *     made = NULL;
 *     SUCCEED();
 *   cleanup:
 *     ...undo anything still owned (made != NULL)...
 *     FUNCTION_EXIT;
 *   }
 */
#ifndef RESULT_H
#define RESULT_H

#include "port.h"

typedef enum result_code {
  RESULT_OK = 0,
  RESULT_ERR = 1,          /* generic failure; FUNCTION_ENTER default */
  RESULT_ERR_NULL = 2,     /* a required pointer was NULL */
  RESULT_ERR_RANGE = 3,    /* an argument was outside its valid range */
  RESULT_ERR_NOMEM = 4,    /* memory allocation failed */
  RESULT_ERR_OVERFLOW = 5, /* arithmetic would overflow or wrap */
  RESULT_ERR_IO = 6,       /* a stream or file operation failed */
  RESULT_ERR_STATE = 7,    /* object is in the wrong state for the call */
  RESULT_ERR_FORMAT = 8,   /* input data was malformed */
  RESULT_ERR_NOTFOUND = 9, /* a looked-up item does not exist */
  RESULT_ERR_LIMIT = 10    /* a fixed capacity or limit was reached */
} result_code_t;

typedef struct result {
  result_code_t code; /* RESULT_OK or one of the RESULT_ERR_* codes */
  const char *file;   /* __FILE__ where the code was set */
  long line;          /* __LINE__ where the code was set */
} result_t;

/* Declares the function's result, initialized as an error (fail-safe). */
#define FUNCTION_ENTER result_t res = { RESULT_ERR, __FILE__, __LINE__ }

/* The function's single exit. Must be the last statement. */
#define FUNCTION_EXIT return res

/* Record an outcome at this file and line. */
#define RESULT_SET(code_value) \
  do { \
    res.code = (code_value); \
    res.file = __FILE__; \
    res.line = (long)__LINE__; \
  } while (0)

/* Mark success. Place immediately before the cleanup label. */
#define SUCCEED() RESULT_SET(RESULT_OK)

/* Record a failure and jump to the cleanup label. */
#define FAIL(code_value) \
  do { \
    RESULT_SET(code_value); \
    goto cleanup; \
  } while (0)

/* Fail with code_value unless cond holds. */
#define CHECK(cond, code_value) \
  do { \
    if (!(cond)) { \
      FAIL(code_value); \
    } \
  } while (0)

/* Fail with RESULT_ERR_NULL if ptr is NULL. */
#define CHECK_NULL(ptr) CHECK((ptr) != NULL, RESULT_ERR_NULL)

/* Call a result-returning function; on failure keep its result (and its
 * origin file/line) and jump to cleanup. */
#define CALL(call_expr) \
  do { \
    res = (call_expr); \
    if (res.code != RESULT_OK) { \
      goto cleanup; \
    } \
  } while (0)

#define RESULT_IS_OK(r) ((r).code == RESULT_OK)
#define RESULT_FAILED(r) ((r).code != RESULT_OK)

#endif /* RESULT_H */
