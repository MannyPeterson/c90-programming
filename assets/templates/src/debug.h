/*
 * debug.h - contract checks for BUILD_DEBUG builds.
 *
 *   REQUIRE (cond)     precondition: what the caller must guarantee
 *   ENSURE (cond)      postcondition: what this function guarantees
 *   INVARIANT (cond)   a fact about an object or a loop that must always
 *                      hold (use it for facts the code could break, not to
 *                      restate a loop condition)
 *   ASSERT (cond)      any other internal assumption
 *   UNREACHABLE()      a path that must never execute
 *
 * Contracts catch programmer errors loudly during development and are
 * compiled out of BUILD_RELEASE builds by conditional compilation. They
 * are never the only defense: every condition that can happen at run time
 * (NULL arguments, bad input, allocation failure) is also handled by an
 * explicit if statement that LEAVEs with an error code, so release builds
 * stay safe. UNREACHABLE() is likewise followed by a real LEAVE.
 *
 * A failed contract reports its kind, the expression, the file and the
 * line through the contract handler. The default handler prints to stderr
 * and aborts. The test harness installs its own handler so tests can
 * prove a contract fires without the test program dying.
 */
#ifndef DEBUG_H
#define DEBUG_H

#include "build.h"
#include "result.h"

/* Stop the build if another header (often a vendor SDK) already defines
 * one of the contract names. */
#if defined(REQUIRE) || defined(ENSURE) || defined(INVARIANT) || \
  defined(ASSERT) || defined(UNREACHABLE) || defined(CONTRACT)
  #error "debug.h: a macro with one of its names is already defined"
#endif /* if a debug.h name is already defined */

typedef result_t (*debug_contract_handler_t)(const char *kind,
  const char *expr, const char *file, long line);

#if defined(BUILD_DEBUG)
  #define CONTRACT(kind, cond, text) \
          do { \
            if (!(cond)) { \
              (void) debug_contract_fail ((kind), (text), __FILE__, \
                (long) __LINE__); \
            } \
          } while (0)
#else /* if defined(BUILD_DEBUG) */
  #define CONTRACT(kind, cond, text) ((void) 0)
#endif /* if defined(BUILD_DEBUG) */

#define REQUIRE(cond)                CONTRACT ("REQUIRE", (cond), #cond)
#define ENSURE(cond)                 CONTRACT ("ENSURE", (cond), #cond)
#define INVARIANT(cond)              CONTRACT ("INVARIANT", (cond), #cond)
#define ASSERT(cond)                 CONTRACT ("ASSERT", (cond), #cond)
#define UNREACHABLE()                CONTRACT ("UNREACHABLE", 0, "reached")

/* Report a failed contract through the current handler. */
result_t debug_contract_fail(const char *kind, const char *expr,
  const char *file, long line);

/* Replace the contract handler; NULL restores the default (print to
 * stderr, then abort). The previous handler is stored in *previous_out
 * when previous_out is not NULL. */
result_t debug_set_contract_handler(debug_contract_handler_t handler,
  debug_contract_handler_t *previous_out);

#endif /* DEBUG_H */
