/*
 * test.h - minimal, dependency-free unit test harness in strict C90.
 *
 * Test cases are `static void test_something(void)` functions run with
 * TEST_RUN. They are the one deliberate exception to "every function
 * returns result_t": a test case reports through EXPECT, not a return
 * value. Everything else here follows the normal style.
 *
 * Contracts: in BUILD_DEBUG, TEST_RUN installs a handler that records
 * contract failures (REQUIRE, ENSURE, INVARIANT, ASSERT, UNREACHABLE)
 * instead of aborting. A test that breaks a contract on purpose (passing
 * NULL, an out-of-range size, a corrupted block) wraps the call in
 * EXPECT_VIOLATION, which checks both the returned code and that a
 * contract fired. Any contract failure not claimed by EXPECT_VIOLATION
 * fails the test case. In BUILD_RELEASE contracts are compiled out and
 * EXPECT_VIOLATION checks only the returned code.
 *
 * The harness exists to break code, not to admire it. See
 * references/testing.md for what every module's tests must attempt.
 */
#ifndef TEST_H
#define TEST_H

#include "result.h"

/* Stop the build if another header already defines one of these names. */
#if defined(EXPECT) || defined(EXPECT_CODE) || defined(EXPECT_OK) || \
  defined(EXPECT_VIOLATION) || defined(TEST_RUN)
  #error "test.h: a macro with one of its names is already defined"
#endif /* if a test.h name is already defined */

typedef void (*test_case_t)(void);

/* Record a check. Use the EXPECT macros rather than calling directly. */
result_t test_check(int passed, const char *expr, const char *file,
  long line);

/* Number of contract failures seen so far (always 0 in BUILD_RELEASE). */
result_t test_contracts_seen(long *count_out);

/* Record an EXPECT_VIOLATION check. passed is the result of the code
 * comparison; in BUILD_DEBUG a contract must also have fired since
 * test_contracts_seen returned before. */
result_t test_check_violation(long before, int passed, const char *expr,
  const char *file, long line);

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
        ((void) test_check ((cond) ? 1 : 0, #cond, __FILE__, (long) __LINE__))

/* Evaluate call_expr once and expect its result code to be expected. */
#define EXPECT_CODE(call_expr, expected) \
        do { \
          result_t test_r_ = {RESULT_ERR, __FILE__, __LINE__}; \
          test_r_ = (call_expr); \
          (void) test_check ((test_r_.code == (expected)) ? 1 : 0, \
            #call_expr " returns " #expected, __FILE__, (long) __LINE__); \
        } while (0)

#define EXPECT_OK(call_expr) EXPECT_CODE (call_expr, RESULT_OK)

/* Evaluate call_expr once; expect its code to be expected and (in
 * BUILD_DEBUG) at least one contract to fire during the call. */
#define EXPECT_VIOLATION(call_expr, expected) \
        do { \
          long     test_before_ = 0L; \
          result_t test_r_      = {RESULT_ERR, __FILE__, __LINE__}; \
          (void) test_contracts_seen (&test_before_); \
          test_r_ = (call_expr); \
          (void) test_check_violation (test_before_, \
            (test_r_.code == (expected)) ? 1 : 0, \
            #call_expr " violates a contract and returns " #expected, \
            __FILE__, (long) __LINE__); \
        } while (0)

#define TEST_RUN(test_case) ((void) test_run ((test_case), #test_case))

#endif /* TEST_H */
