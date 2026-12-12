/*
 * test.c - unit test harness (see test.h).
 */
#include <stdio.h>
#include <stdlib.h>

#include "debug.h"
#include "test.h"

static long        checks_run        = 0L;
static long        checks_failed     = 0L;
static long        cases_run         = 0L;
static long        cases_failed      = 0L;
static long        failures_in_case  = 0L;
static long        contracts_seen    = 0L;
static long        contracts_claimed = 0L;
static const char *last_kind         = "";
static const char *last_expr         = "";
static const char *last_file         = "";
static long        last_line         = 0L;

#if defined(BUILD_DEBUG)
  static result_t record_contract(const char *kind, const char *expr,
    const char *file, long line);

  /* Contract handler for tests: record instead of aborting. */
  static result_t record_contract(const char *kind, const char *expr,
    const char *file, long line) {
    FUNCTION_ENTER;

    /* Keep the details of the first contract failure not yet claimed by
     * EXPECT_VIOLATION: that is the one to report if nothing claims it. */
    if (contracts_seen == contracts_claimed) {
      last_kind = kind;
      last_expr = expr;
      last_file = file;
      last_line = line;
    }

    contracts_seen++;
    LEAVE (RESULT_OK);
leave:
    FUNCTION_LEAVE;
  }

#endif /* BUILD_DEBUG */

result_t test_check(int passed, const char *expr, const char *file,
  long line) {
  FUNCTION_ENTER;

  checks_run++;

  if (passed == 0) {
    checks_failed++;
    failures_in_case++;
    (void) printf ("    FAIL %s:%ld: %s\n", IS_NULL (file) ? "?" : file,
      line, IS_NULL (expr) ? "?" : expr);
  }

  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t test_contracts_seen(long *count_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (count_out));

  if (IS_NULL (count_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *count_out = contracts_seen;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t test_check_violation(long before, int passed, const char *expr,
  const char *file, long line) {
  FUNCTION_ENTER;


  int fired = 1;

#if defined(BUILD_DEBUG)
    fired              = (contracts_seen > before) ? 1 : 0;
    contracts_claimed += contracts_seen - before;
#else /* BUILD_RELEASE */
    (void) before;
#endif /* BUILD_DEBUG */
  res = test_check ((passed != 0) && (fired != 0), expr, file, line);
  LEAVE_RESULT (res);
leave:
  FUNCTION_LEAVE;
}

result_t test_run(test_case_t test_case, const char *name) {
  FUNCTION_ENTER;


  long unclaimed = 0L;


#if defined(BUILD_DEBUG)
    debug_contract_handler_t previous = NULL;
#endif /* BUILD_DEBUG */

  REQUIRE (!IS_NULL (test_case));
  REQUIRE (!IS_NULL (name));

  if (IS_NULL (test_case) || IS_NULL (name)) {
    LEAVE (RESULT_ERR_NULL);
  }

  failures_in_case  = 0L;
  contracts_seen    = 0L;
  contracts_claimed = 0L;
  cases_run++;
#if defined(BUILD_DEBUG)
    (void) debug_set_contract_handler (record_contract, &previous);
#endif /* BUILD_DEBUG */
  test_case(); /* updates the counters through test_check */
#if defined(BUILD_DEBUG)
    (void) debug_set_contract_handler (previous, NULL);
#endif /* BUILD_DEBUG */

  unclaimed = contracts_seen - contracts_claimed;

  if (unclaimed != 0L) {
    failures_in_case++;
    checks_failed++;
    (void) printf ("    FAIL %ld unexpected contract failure(s); first: "
      "%s %s (%s:%ld)\n", unclaimed, last_kind, last_expr, last_file,
      last_line);
  }

  /* cppcheck-suppress knownConditionTrueFalse */
  if (failures_in_case != 0L) {
    cases_failed++;
    (void) printf ("FAIL %s (%ld failed checks)\n", name, failures_in_case);
  } else {
    (void) printf ("ok   %s\n", name);
  }

  (void) fflush (stdout);
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t test_finish(int *exit_status_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (exit_status_out));

  if (IS_NULL (exit_status_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  (void) printf ("\n%ld cases, %ld failed; %ld checks, %ld failed\n",
    cases_run, cases_failed, checks_run, checks_failed);

  if ((cases_failed == 0L) && (cases_run > 0L)) {
    *exit_status_out = EXIT_SUCCESS;
  } else {
    *exit_status_out = EXIT_FAILURE;
  }

  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t test_random(uint32_t *state, uint32_t *value_out) {
  FUNCTION_ENTER;


  uint32_t x = 0u;


  REQUIRE (!IS_NULL (state));
  REQUIRE (!IS_NULL (value_out));

  if (IS_NULL (state) || IS_NULL (value_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *value_out = 0u;

  REQUIRE (*state != 0u);

  if (*state == 0u) {
    LEAVE (RESULT_ERR_STATE);
  }

  x          = *state;
  x         ^= (uint32_t) (x << 13);
  x         ^= (uint32_t) (x >> 17);
  x         ^= (uint32_t) (x << 5);
  *state     = x;
  *value_out = x;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

result_t test_random_below(uint32_t *state, uint32_t bound,
  uint32_t *value_out) {
  FUNCTION_ENTER;


  uint32_t limit = 0u;
  uint32_t value = 0u;
  int      tries = 0;


  REQUIRE (!IS_NULL (state));
  REQUIRE (!IS_NULL (value_out));
  REQUIRE (bound > 0u);

  if (IS_NULL (state) || IS_NULL (value_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *value_out = 0u;

  if (bound == 0u) {
    LEAVE (RESULT_ERR_RANGE);
  }

  /* Reject values in the incomplete top bucket so every result is
   * equally likely. The retry count is bounded (Power of 10, rule 2);
   * each try is rejected with probability below 1/2. */
  limit = (uint32_t) (0xFFFFFFFFu - (0xFFFFFFFFu % bound));
  res   = test_random (state, &value);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  for (tries = 0; (tries < 64) && (value >= limit); tries++) {
    res = test_random (state, &value);

    if (!IS_OK (res)) {
      LEAVE_RESULT (res);
    }
  }

  *value_out = value % bound;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
