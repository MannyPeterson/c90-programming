# Error handling and unwinding

Read this when a function can fail in more than one place, acquires more
than one resource, changes state that callers can see, or calls the
standard library.

House principles (Manny):

* **Handle errors; don't just raise them.** Every failure is detected
  where it happens, the function cleans up after itself completely, and
  the caller gets a precise `result_t`.
* **Never error and die.** Library code never calls `exit`, `abort`, or
  lets a crash happen. Only `main` decides what a failure means for the
  program.
* **Back out cleanly.** If step 6 of a process fails, steps 5 through 1 are
  undone, in reverse order, and the system is left as it was before step 1.
* **Never segfault.** Bad input produces an error code, not a crash.

## Contents
1. `result_t` and its codes
2. Propagate, translate, or recover
3. Multi-step operations: backing out
4. Leave caller-visible state untouched on failure
5. Checking the standard library (what each function returns on failure)
6. `errno` done right
7. Parsing numbers safely (`strtol` pattern)
8. Assertion or check? Decision table
9. Reporting errors to people

---

## 1. `result_t` and its codes

`result_t` (`assets/templates/src/result.h`) carries the outcome code and
the `__FILE__`/`__LINE__` where it was set. `FUNCTION_ENTER` starts every
function with `RESULT_ERR`, so a path that forgets to set the result
reports failure. Success is set in one place: `LEAVE (RESULT_OK)`.

| Code | Use when |
|---|---|
| `RESULT_ERR_NULL` | A required pointer argument is NULL |
| `RESULT_ERR_RANGE` | A numeric or size argument is outside its documented range |
| `RESULT_ERR_STATE` | The object is not in a state where the call is legal (not open, already closed, corrupted) |
| `RESULT_ERR_NOMEM` | An allocation failed |
| `RESULT_ERR_OVERFLOW` | A computed value (size, sum, product) would overflow or wrap |
| `RESULT_ERR_LIMIT` | A fixed capacity or iteration bound was hit |
| `RESULT_ERR_FORMAT` | Input data is malformed |
| `RESULT_ERR_NOTFOUND` | A lookup found nothing (only when "absent" is an error; otherwise use a `found_out` flag) |
| `RESULT_ERR_IO` | A stream or file operation failed |
| `RESULT_ERR` | Catch-all default; a function should almost never *return* it on purpose |

Add a code to `result.h` when a caller needs to *act* differently on a
new kind of failure. Do not add codes just to describe; the file and line
already say where.

## 2. Propagate, translate, or recover

* **Propagate** (most common): `LEAVE_RESULT (res)` after a failed call
  keeps the callee's code *and* its origin file and line, then runs this
  function's leave block.
* **Translate** when the low-level code would mislead the caller (an
  `RESULT_ERR_IO` from reading a config file means "config unreadable" to
  the caller; a short read may really mean `RESULT_ERR_FORMAT`). Call into
  a second `result_t`, declared at the top, and `LEAVE` with the new code.
  The formatter splits the initializer over three lines:

```c
  result_t sub = {
    RESULT_ERR, __FILE__, __LINE__
  };

  /* ... */

  sub = read_header (stream, &header);

  if (!IS_OK (sub)) {
    LEAVE (RESULT_ERR_FORMAT);
  }
```

* **Recover** when the function can still meet its contract: a bounded
  retry (with a maximum count), a fallback (smaller buffer, default
  value), or skipping a damaged record and counting it. Recovery must be
  in the function's documented contract; silent recovery that hides data
  loss is a bug.

Never ignore a failure. Never convert a failure into success without the
contract saying so.

## 3. Multi-step operations: backing out

### 3.1 Ownership tracking (default)

Hold every acquired resource in a local initialized to `NULL` (or a
sentinel). Transfer ownership by copying the pointer *and* setting the
local back to `NULL`. The leave block releases whatever is still
non-NULL, in reverse order of acquisition. See `strbuf_create` in
`assets/templates/src/strbuf.c`.

### 3.2 Step counter (for operations that change external state)

When the steps change things outside the function (files, registrations,
hardware, other objects), record how far you got and undo in reverse:

```c
result_t store_commit(store_t *st, const record_t *rec) {
  FUNCTION_ENTER;


  int      done = 0;            /* number of completed steps */
  result_t undo = {
    RESULT_OK, __FILE__, __LINE__
  };


  REQUIRE (!IS_NULL (st));
  REQUIRE (!IS_NULL (rec));

  if (IS_NULL (st) || IS_NULL (rec)) {
    LEAVE (RESULT_ERR_NULL);
  }

  res = lock_index (st);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  done = 1;
  res  = reserve_slot (st, rec->key);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  done = 2;
  res  = write_body (st, rec);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  done = 3;
  res  = update_index (st, rec->key);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  done = 4;
  res  = unlock_index (st);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  LEAVE (RESULT_OK);
leave:

  if (!IS_OK (res)) {
    /* Undo in reverse. Every undo runs even if an earlier one failed,
     * and the caller gets the original error in 'res'. restore_index is
     * the only undo that can fail; its result goes to 'undo' so the
     * module can count or log it. */
    if (done >= 4) {
      undo = restore_index (st, rec->key);
    }

    if (done >= 3) {
      (void) erase_body (st, rec->key);
    }

    if (done >= 2) {
      (void) release_slot (st, rec->key);
    }

    if (done >= 1) {
      (void) unlock_index (st);
    }
  }

  (void) undo;
  FUNCTION_LEAVE;
}
```

Rules for undo code:

* **Undo operations should be unable to fail** (freeing, unlocking,
  restoring a saved value). Design for it: acquire what the undo needs
  *before* the step it undoes (preallocate, save the old value first).
* If an undo can fail, keep undoing the rest anyway, keep the **original**
  error in `res`, and record the undo failure (a second `result_t`, a
  module error counter, or a log through the application).
* Undo is driven by what was *done*, not by what was *attempted*:
  update the counter (or ownership local) only after the step succeeded.

### 3.3 Prepare, then commit

The strongest form: do all fallible work on private copies, then publish
the result with operations that cannot fail (pointer swaps, assignments).
On failure nothing visible changed, so there is nothing to undo.
`grow_and_append` in `strbuf.c` allocates and fills the new block first,
and only then swaps it in and frees the old one.

## 4. Leave caller-visible state untouched on failure

A public function that fails must leave its in/out objects exactly as
they were (or, when that is impossible, in a documented, valid state) and
set its outputs to safe values:

* Set `*x_out = NULL` (or `0`) immediately after validating `x_out`.
* Write `*x_out` with the real result only on the success path, at the
  end.
* Mutate in/out objects only after the last fallible step (prepare/commit).
* Tests prove it: after every injected failure, compare the object with
  its state before the call (`test_every_allocation_failure` in the test
  template).

## 5. Checking the standard library

Every C90 library function that can fail must have its result checked
(CERT ERR33-C, MISRA Dir 4.7, Rule 17.7) [liberr]. What failure looks
like:

| Function | Failure indicator | Notes |
|---|---|---|
| `malloc`, `calloc`, `realloc` | `NULL` | Only through `mem.c`. `realloc` failure leaves the old block valid. Size 0 is implementation-defined |
| `fopen`, `freopen`, `tmpfile` | `NULL` | Whether `errno` is set is not C90 |
| `fclose` | `EOF` | **Check it for output files**: buffered data is written here and can fail (disk full) |
| `fflush` | `EOF` | Same |
| `fgetc`, `getc`, `getchar` | `EOF` | Then `ferror()` vs `feof()` tells error from end of file. Store the result in an `int`, never a `char` (CERT FIO34-C) [chreof] |
| `fgets` | `NULL` | On error the buffer contents are indeterminate: reset them (CERT FIO40-C). A successful read may return an empty string or a line with no `'\n'` (too long, or last line) (CERT FIO37-C) |
| `fputc`, `putc`, `fputs`, `puts` | `EOF` | |
| `fprintf`, `printf`, `vfprintf` | negative | |
| `sprintf` | negative | Plus: overflow is undefined, not reported. Size buffers from the format |
| `fread`, `fwrite` | return value < requested count | Then `ferror`/`feof` |
| `fseek` | non-zero | For text streams only `SEEK_SET` with an `ftell` value, or offset 0 |
| `ftell` | `-1L` | |
| `fgetpos`, `fsetpos` | non-zero | `fsetpos` only with a value from `fgetpos` on the same stream (CERT FIO44-C) [xfilepos] |
| `ungetc` | `EOF` | Only one character of pushback is guaranteed |
| `setvbuf` | non-zero | Call before any other operation on the stream |
| `remove`, `rename` | non-zero | `rename` onto an existing file is implementation-defined |
| `strtol`, `strtoul`, `strtod` | see section 7 | |
| `time`, `clock`, `mktime` | `(time_t)-1`, `(clock_t)-1`, `(time_t)-1` | |
| `gmtime` | `NULL` if UTC is not available | Copy the struct at once; the next call overwrites it |
| `localtime` | (C90 gives none; implementations return `NULL`) | Check for `NULL` anyway; copy the struct at once |
| `signal` | `SIG_ERR` | |
| `getenv` | `NULL` = not set | The string may be overwritten by the next call; copy it |
| `setlocale` | `NULL` | |
| math functions | `errno` (`EDOM`, `ERANGE`) and `HUGE_VAL` | Validate arguments instead (CERT FLP32-C) |

Functions that cannot fail (`strlen`, `memcpy`, `memset`, `strcmp`, ...)
still have preconditions (valid pointers, terminated strings, room in the
destination). Their return values are discarded with `(void)` when not
needed.

## 6. `errno` done right

C90 defines only `EDOM` and `ERANGE`. Rules (CERT ERR30-C, ERR32-C;
MISRA 22.8-22.10) [inverrno]:

1. Set `errno = 0` immediately before calling a function that is
   documented to set it (`strtol`, `strtoul`, `strtod`, math functions;
   `fgetpos`, `fsetpos`, `ftell` set it to implementation-defined values).
2. Look at `errno` only after the function's return value indicates a
   failure, and only for functions documented to set it.
3. Never infer anything from `errno` after a function that does not
   document setting it (in C90 that includes `malloc` and `fopen`; POSIX
   adds guarantees, but this is C90 code).
4. Never use `errno` to report the module's own errors. That is what
   `result_t` is for.
5. After a signal handler runs, `errno` may be anything.

## 7. Parsing numbers safely

`atoi` and friends are banned: no error detection, undefined on overflow
(CERT ERR34-C wiki, MISRA 21.7). Full `strtol` pattern:

```c
#include <errno.h>
#include <stdlib.h>

result_t parse_int32(const char *text, int32_t *value_out) {
  FUNCTION_ENTER;


  char *end   = NULL;
  long  value = 0L;


  REQUIRE (!IS_NULL (text));
  REQUIRE (!IS_NULL (value_out));

  if (IS_NULL (text) || IS_NULL (value_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *value_out = 0;

  if (text[0] == '\0') {
    LEAVE (RESULT_ERR_FORMAT);
  }

  errno = 0;
  value = strtol (text, &end, 10);

  if (end == text) { /* no digits at all */
    LEAVE (RESULT_ERR_FORMAT);
  }

  if (*end != '\0') { /* trailing junk */
    LEAVE (RESULT_ERR_FORMAT);
  }

  if (errno == ERANGE) { /* outside long */
    LEAVE (RESULT_ERR_RANGE);
  }

  /* outside int32_t */
  if ((value < -2147483647L - 1L) || (value > 2147483647L)) {
    LEAVE (RESULT_ERR_RANGE);
  }

  *value_out = (int32_t) value;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
```

Notes:
* `strtol` skips leading white space and accepts a sign; reject leading
  space explicitly if the format does not allow it.
* `strtoul` accepts a leading `-` and negates the value modulo
  `ULONG_MAX + 1`: `"-1"` parses as `ULONG_MAX` with no error. Reject a
  `-` yourself before calling it.
* Base 0 accepts octal for a leading `0` (`"010"` is 8). Use base 10
  unless octal input is intended.
* `strtod`: also check `errno == ERANGE` for overflow (`HUGE_VAL`) and
  underflow (returns a value near zero); reject NaN/inf text if your
  format does not allow them.

## 8. Assertion or check?

| Situation | Use | Why |
|---|---|---|
| Public function gets a NULL or out-of-range argument | `REQUIRE` **and** an `if` that `LEAVE`s | The contract is loud in debug; the `if` keeps release from crashing |
| Input from a file, network, user, other process | `if` checks (full validation), no contract | External data is hostile, not a programmer error (MISRA Dir 4.14) |
| Allocation, I/O, library failure | `if` + `LEAVE`/`LEAVE_RESULT`, no contract | Happens in production |
| An object's invariant (e.g. `length < capacity`) | `REQUIRE` on entry, `INVARIANT` after changes, `ENSURE` on exit | A broken invariant is a bug in this module; loud in debug |
| What the function promises its caller | `ENSURE` in `leave` | Catches a broken promise where it is made |
| A path that cannot happen (`default` after full validation) | `UNREACHABLE()` then `LEAVE (RESULT_ERR_STATE)` | Loud in debug, safe in release |
| Any other internal assumption | `ASSERT`, backed by an `if` when it can fail at run time | |
| Something that can only be wrong at compile time (type sizes) | `PORT_STATIC_ASSERT` | Costs nothing at run time |

Power of 10 rule 5 asks for at least two assertions per function on
average. In this code base every function `REQUIRE`s its preconditions,
backed by `if` checks, and adds `ENSURE` and `INVARIANT` wherever it
changes state or promises something.

## 9. Reporting errors to people

* Library modules never print. They return `result_t`; `res.file` and
  `res.line` say where the failure was decided.
* The application layer (usually `main` or a top-level loop) turns a
  `result_t` into a message: what failed (the operation and the object),
  the code as text, and `file:line` in debug builds. A small
  `result_text(result_code_t code, const char **text_out)` function in
  the application maps codes to words.
* Exit status: `main` returns `EXIT_SUCCESS` or `EXIT_FAILURE` only; other
  values are implementation-defined.
