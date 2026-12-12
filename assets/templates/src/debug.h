/*
 * debug.h - entry and exit assertions for BUILD_DEBUG builds.
 *
 * Assertions catch programmer errors (broken invariants, violated
 * contracts) loudly during development. They are compiled out of
 * BUILD_RELEASE builds, so they must never be the only defense: every
 * condition that can happen at run time (NULL arguments, bad input,
 * allocation failure) is also handled with CHECK/FAIL from result.h.
 *
 * A failed assertion reports the expression, file and line through the
 * assertion handler. The default handler prints to stderr and aborts.
 * Tests install their own handler (debug_set_assert_handler) so they can
 * prove an assertion fires without the test program dying.
 */
#ifndef DEBUG_H
#define DEBUG_H

#include "build.h"
#include "result.h"

typedef result_t (*debug_assert_handler_t)(const char *expr,
                                           const char *file, long line);

#if defined(BUILD_DEBUG)

#define ASSERT(cond) \
  do { \
    if (!(cond)) { \
      (void)debug_assert_fail(#cond, __FILE__, (long)__LINE__); \
    } \
  } while (0)

#else /* BUILD_RELEASE */

#define ASSERT(cond) ((void)0)

#endif /* BUILD_DEBUG */

/* Contract on entry: preconditions the caller promised. */
#define ASSERT_ENTRY(cond) ASSERT(cond)

/* Contract on exit: postconditions this function promises. Place them
 * after the cleanup label, immediately before FUNCTION_EXIT. */
#define ASSERT_EXIT(cond) ASSERT(cond)

/* Report a failed assertion through the current handler. */
result_t debug_assert_fail(const char *expr, const char *file, long line);

/* Replace the assertion handler; NULL restores the default
 * (print to stderr, then abort). The previous handler is stored in
 * *previous_out when previous_out is not NULL. */
result_t debug_set_assert_handler(debug_assert_handler_t handler,
                                  debug_assert_handler_t *previous_out);

#endif /* DEBUG_H */
