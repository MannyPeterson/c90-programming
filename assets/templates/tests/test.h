/*
 * test.h - minimal, dependency-free unit test harness in strict C90.
 *
 * Test cases are `static void test_something(void)` functions run with
 * TEST_RUN. They are the one deliberate exception to "every function
 * returns result_t": a test case reports through EXPECT, not a return
 * value. Everything else here follows the normal style.
 *
 * The harness exists to break code, not to admire it. See
 * references/testing.md for what every module's tests must attempt.
 */
#ifndef TEST_H
#define TEST_H

#include "result.h"

typedef void (*test_case_t)(void);

/* Record a check. Use the EXPECT macros rather than calling directly. */
result_t test_check(int passed, const char *expr, const char *file,
                    long line);

/* Run one test case and report its name and failures. */
result_t test_run(test_case_t test_case, const char *name);

/* Print the summary; *exit_status_out becomes EXIT_SUCCESS or
 * EXIT_FAILURE for main to return. */
result_t test_finish(int *exit_status_out);

/* Deterministic xorshift32 generator for fuzzing (rand() is too weak and
 * its sequence differs between C libraries). *state must not be 0. */
result_t test_random(uint32_t *state, uint32_t *value_out);

/* Uniform value in 0 .. bound - 1 (bound > 0), without modulo bias. */
result_t test_random_below(uint32_t *state, uint32_t bound,
                           uint32_t *value_out);

#define EXPECT(cond) \
  ((void)test_check((cond) ? 1 : 0, #cond, __FILE__, (long)__LINE__))

/* Evaluate call_expr once and expect its result code to be expected. */
#define EXPECT_CODE(call_expr, expected) \
  do { \
    result_t test_r_ = (call_expr); \
    (void)test_check(test_r_.code == (expected) ? 1 : 0, \
                     #call_expr " returns " #expected, __FILE__, \
                     (long)__LINE__); \
  } while (0)

#define EXPECT_OK(call_expr) EXPECT_CODE(call_expr, RESULT_OK)

#define TEST_RUN(test_case) ((void)test_run((test_case), #test_case))

#endif /* TEST_H */
