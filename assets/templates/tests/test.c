/*
 * test.c - unit test harness (see test.h).
 */
#include <stdio.h>
#include <stdlib.h>

#include "test.h"

static long checks_run = 0L;
static long checks_failed = 0L;
static long cases_run = 0L;
static long cases_failed = 0L;
static long failures_in_case = 0L;

result_t test_check(int passed, const char *expr, const char *file,
                    long line) {
  FUNCTION_ENTER;

  checks_run++;
  if (passed == 0) {
    checks_failed++;
    failures_in_case++;
    (void)printf("    FAIL %s:%ld: %s\n", (file != NULL) ? file : "?",
                 line, (expr != NULL) ? expr : "?");
  }
  SUCCEED();
  FUNCTION_EXIT;
}

result_t test_run(test_case_t test_case, const char *name) {
  FUNCTION_ENTER;

  CHECK_NULL(test_case);
  CHECK_NULL(name);
  failures_in_case = 0L;
  cases_run++;
  test_case(); /* updates failures_in_case through test_check */
  /* cppcheck-suppress knownConditionTrueFalse */
  if (failures_in_case != 0L) {
    cases_failed++;
    (void)printf("FAIL %s (%ld failed checks)\n", name, failures_in_case);
  } else {
    (void)printf("ok   %s\n", name);
  }
  (void)fflush(stdout);
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t test_finish(int *exit_status_out) {
  FUNCTION_ENTER;

  CHECK_NULL(exit_status_out);
  (void)printf("\n%ld cases, %ld failed; %ld checks, %ld failed\n",
               cases_run, cases_failed, checks_run, checks_failed);
  if (cases_failed == 0L && cases_run > 0L) {
    *exit_status_out = EXIT_SUCCESS;
  } else {
    *exit_status_out = EXIT_FAILURE;
  }
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t test_random(uint32_t *state, uint32_t *value_out) {
  FUNCTION_ENTER;
  uint32_t x = 0u;

  CHECK_NULL(state);
  CHECK_NULL(value_out);
  CHECK(*state != 0u, RESULT_ERR_STATE);
  x = *state;
  x ^= (uint32_t)(x << 13);
  x ^= (uint32_t)(x >> 17);
  x ^= (uint32_t)(x << 5);
  *state = x;
  *value_out = x;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}

result_t test_random_below(uint32_t *state, uint32_t bound,
                           uint32_t *value_out) {
  FUNCTION_ENTER;
  uint32_t limit = 0u;
  uint32_t value = 0u;
  int tries = 0;

  CHECK_NULL(state);
  CHECK_NULL(value_out);
  CHECK(bound > 0u, RESULT_ERR_RANGE);
  /* Reject values in the incomplete top bucket so every result is
   * equally likely. The retry count is bounded (Power of 10, rule 2);
   * each try is rejected with probability below 1/2. */
  limit = (uint32_t)(0xFFFFFFFFu - (0xFFFFFFFFu % bound));
  CALL(test_random(state, &value));
  for (tries = 0; tries < 64 && value >= limit; tries++) {
    CALL(test_random(state, &value));
  }
  *value_out = value % bound;
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}
