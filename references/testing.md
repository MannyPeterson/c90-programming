# Testing: tests that try to break the code

Read this whenever writing or reviewing tests, and before declaring any
code finished.

Manny's rule: **massive, brutal unit tests**: positive, negative, fuzzing,
and tests that try to make the code crash. Tests that only confirm the
code does what it is supposed to do on friendly input are worth little.
Every test should be written by someone trying to prove the code wrong.

## Contents
1. The harness
2. What every module's tests must attempt
3. Fault injection: proving every unwind path
4. Fuzzing without external tools
5. Proving "never segfault"
6. Running the tests
7. Test file layout and style

---

## 1. The harness

`assets/templates/tests/test.h` and `test.c`: dependency-free, strict
C90.

| Macro / function | Use |
|---|---|
| `EXPECT(cond)` | Record a check; prints file:line and the expression on failure |
| `EXPECT_OK(call)` | Evaluate the call once; expect `RESULT_OK` |
| `EXPECT_CODE(call, code)` | Expect a specific `RESULT_ERR_*` from a call that keeps every contract |
| `EXPECT_VIOLATION(call, code)` | Expect a specific code from a call that breaks a contract on purpose; in debug builds also expects a contract to fire |
| `TEST_RUN(test_fn)` | Run a `static void test_fn(void)` case |
| `test_finish(&status)` | Summary; `main` returns `status` |
| `test_random`, `test_random_below` | Deterministic xorshift32 PRNG for fuzzing |

In debug builds `TEST_RUN` installs a contract handler that records
failures instead of aborting; a contract failure that no
`EXPECT_VIOLATION` claims fails the case and is reported with its file
and line.

A test never stops at the first failed check: it keeps going and
reports everything. A failing test run returns `EXIT_FAILURE`.

## 2. What every module's tests must attempt

For **every public function**:

1. **Every pointer argument NULL**, one at a time, and in combination:
   expect `RESULT_ERR_NULL`, no crash, outputs set to safe values.
2. **Every numeric argument at its boundaries**: 0, 1, max-1, max, max+1,
   the type's maximum (`(size_t)-1`, `PORT_INT32_MAX`), and for signed
   values -1 and the minimum.
3. **Empty inputs**: empty string, zero-length buffer, empty file.
4. **Maximum inputs**: exactly at every documented capacity, then one
   past it; expect `RESULT_ERR_LIMIT`/`RESULT_ERR_RANGE` and **unchanged
   state** after the failure.
5. **Aliasing**: the same object passed as two arguments; an input
   pointing into the object being modified (the `test_self_append` case).
6. **Wrong state**: calls in the wrong order (use after destroy through
   the NULLed handle, operations on an empty or full object).
7. **Every allocation failure** (section 3), with a leak check after each.
8. **Malformed input** for every parser: truncated, overlong, wrong
   delimiters, embedded `'\0'`, non-ASCII bytes, bytes `0x80..0xFF` (sign
   extension), numbers out of range (`"2147483648"`, `"-0"`, `"+"`,
   `" 1"`, `"1 "`, `"0x10"`), and `EOF` in every position.
9. **Randomized differential tests** (section 4) against a simple model.
10. **Positive cases** too, including round trips (`decode(encode(x)) ==
    x`) and known-answer vectors from specifications.
11. **Contracts**: every call that breaks a contract on purpose (NULL
    arguments, out-of-range sizes, a corrupted block) goes through
    `EXPECT_VIOLATION (call, code)`, which checks the returned code and,
    in debug builds, that a contract fired. Any contract failure no
    `EXPECT_VIOLATION` claims fails the test case, so stray contract
    breaks are never silent (`test_bad_arguments`,
    `test_overrun_is_detected`).

Also after every test: `mem_live_blocks` back to its starting value.

## 3. Fault injection: proving every unwind path

House rule: if step 6 fails, steps 5..1 are backed out. Prove it:

```c
for (fail_at = 1L; fail_at <= MAX_ALLOCS; fail_at++) {
  EXPECT_OK (mem_inject_failure (fail_at));
  r = operation_under_test (...);

  /* r is OK (fewer than fail_at allocations happened) or
   * RESULT_ERR_NOMEM; either way: */
  EXPECT_OK (mem_inject_failure (0L));

  /* state unchanged on failure, no leaks, object still usable */
}
```

`test_every_allocation_failure` in the test template is the full
version. Count how many failures were actually injected and assert the
number, so a change that removes an allocation (or adds one) is noticed.

The same technique applies to other resources: wrap `fopen`/`fwrite`
in a module with an injection counter (debug builds only) to test I/O
failure paths, including a failing `fclose`.

## 4. Fuzzing without external tools

* **Differential fuzzing**: generate random operation sequences with the
  seeded PRNG, apply them to the module and to a trivially correct model
  (a fixed array, a linear search), and compare after every step
  (`test_fuzz_against_model`). Thousands to millions of rounds; fixed
  seeds so failures reproduce, print the seed and round on failure.
* **Mutation fuzzing for parsers**: start from valid inputs, flip random
  bits, truncate, duplicate and splice random spans, and require: no
  crash, no sanitizer report, either success or a clean error code, and
  no leaks.
* **Exhaustive tests** for small domains: every byte value 0..255 through
  a character function; every 16-bit value through a codec.
* Optional, outside the source: libFuzzer or AFL++ harnesses compiled
  with sanitizers can drive the same entry points; they need a small
  non-C90 harness file kept out of the library sources.

## 5. Proving "never segfault"

C90 offers no portable way to catch a segmentation fault (returning from a
`SIGSEGV` handler is undefined). So:

* Feed every hostile input from section 2 in tests; a crash fails the
  test run.
* Run the whole suite under **AddressSanitizer + UndefinedBehaviorSanitizer**
  (`make check`) and under **valgrind** (`make valgrind`). These catch
  out-of-bounds reads that happen not to crash, use after free, leaks,
  signed overflow, misaligned access, and invalid shifts.
* The debug `mem.c` guard bytes catch overruns of heap blocks even without
  sanitizers, but only *writes*, and only when the block is freed. They
  also hide small over-*reads* from AddressSanitizer, because the guard
  bytes are inside the real allocation. That is why `make check` runs the
  sanitizers on the release build too, where `mem_alloc` hands out exactly
  the requested size. When a test needs to catch a one-byte over-read,
  give the input its own exactly-sized block.
* A test that *expects* a crash is not allowed; the code must return an
  error instead.

## 6. Running the tests

```
make            # debug build + run
make release    # release build + run (contracts off; if checks on)
make check      # debug and release under ASan + UBSan (gcc/clang)
make valgrind   # debug under valgrind
```

Before calling code done, run all four, plus at least:
* `CC=clang make` and `CC=gcc make`;
* `-funsigned-char` and `-fsigned-char` builds;
* `-DPORT_NO_STDINT_H`;
* coverage (`gcc --coverage`, then `gcov`): every line and every error
  branch should be reached by some test. Uncovered error paths are
  missing fault-injection tests.

## 7. Test file layout and style

* One test file per module: `tests/test_module.c`.
* Test cases are `static void test_what_it_proves(void)`, named for the
  property ("test_limit_leaves_buffer_unchanged"), and registered in
  `main` with `TEST_RUN`.
* House style applies (layout, declarations at the top, initialized
  variables), with the documented exception that test cases return
  `void`.
* Large test data in `static` arrays at file scope or in data files.
* Tests are deterministic: fixed seeds, no wall-clock time, no
  dependence on file system state other than files the test creates.
* Debug-only tests (fault injection, guard bytes, contract handlers) are
  wrapped in `#if defined(BUILD_DEBUG)`.
