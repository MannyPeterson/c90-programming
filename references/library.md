# The C90 standard library, header by header

Read this when calling any standard library function not covered in
`strings-and-io.md` (strings, ctype, stdio) or `error-handling.md`
(failure indicators, errno, strtol).

General rules for every library call (MISRA Dir 4.11, CERT ERR33-C):
1. Check the arguments are inside the function's domain *before* the
   call (non-NULL, terminated strings, sizes that fit, values in range).
2. Check the result for failure.
3. Never declare a library function yourself; include its header
   (undefined otherwise for variadic functions; MISRA 17.3).
4. Never use a library name for your own identifier, even `static`
   (reserved, C90 7.1.3).
5. Never `#undef` or parenthesize a library macro to get the function.

## `<stdlib.h>`

| Function | Status | Notes |
|---|---|---|
| `malloc`, `calloc`, `realloc`, `free` | only in `mem.c` | `memory-and-pointers.md` |
| `strtol`, `strtoul`, `strtod` | allowed | Full checks: `error-handling.md` section 7 |
| `atoi`, `atol`, `atof` | banned | Undefined on overflow, no error reporting |
| `abs`, `labs` | allowed | Undefined for `INT_MIN`/`LONG_MIN` |
| `div`, `ldiv` | allowed | Truncate toward zero (defined in C90, unlike `/` on negatives); undefined if the quotient overflows |
| `qsort` | allowed | Comparator returns `<0`, `0`, `>0` consistently, never subtracts (`a - b` overflows): use `(a > b) - (a < b)`. Not stable: add a tie-break. Comparator signature is fixed (`int (*)(const void *, const void *)`), the allowed exception to returning `result_t` |
| `bsearch` | allowed | Array must be sorted by the same comparator; result may be any equal element |
| `rand`, `srand` | banned | Weak, implementation-specific (CERT MSC30-C, MSC32-C). Use a documented generator (`test_random`, an xorshift32, in the test harness) for non-security uses; security needs a platform CSPRNG in the platform module |
| `exit`, `abort` | not in library code | Only `main`/application may decide to stop (house rule; MISRA 21.8). `abort` skips `atexit` handlers and may not flush streams |
| `atexit` | application only | Handlers must return normally (CERT ENV32-C); at least 32 are guaranteed |
| `getenv` | allowed with care | May return `NULL`; string may be overwritten by the next call (CERT ENV34-C); copy immediately; never modify it (ENV30-C) |
| `system` | banned | Command injection, implementation-defined semantics (CERT ENV33-C) |
| `mblen`, `mbtowc`, `wctomb`, `mbstowcs`, `wcstombs` | avoid | Locale-dependent, hidden shift state |
| `EXIT_SUCCESS`, `EXIT_FAILURE` | use | The only portable exit statuses besides 0 |
| `MB_CUR_MAX`, `RAND_MAX` | | `RAND_MAX` may be as small as 32767 |

## `<time.h>`

* `time_t` and `clock_t` encodings are unspecified. Subtract with
  `difftime`, never `t2 - t1`.
* `time(NULL)` returns `(time_t)-1` on failure.
* `localtime`, `gmtime`, `ctime`, `asctime` return pointers to shared
  static objects that the next call overwrites (MISRA 21.20): copy the
  `struct tm` at once. `asctime` overflows its buffer for years beyond
  9999 or out-of-range fields (CERT MSC33-C): format with `strftime`.
* `strftime` with a literal format; check the return value (0 = did not
  fit, buffer contents indeterminate).
* `mktime` normalizes fields and returns `(time_t)-1` on failure; set
  `tm_isdst = -1` to let it decide.
* `clock()` is processor time, may wrap, `(clock_t)-1` if unavailable.
* In C90, `tm_sec` ranges 0..61 (room for two leap seconds; C99 changed it
  to 0..60). Validate `struct tm` fields against the C90 ranges when they
  come from outside.

## `<signal.h>`

Signal behavior is almost entirely implementation-defined in C90
(which signals exist, whether handlers are reset, what is blocked).
MISRA 21.5 bans the header; the house allows it only inside a platform
module, following these rules:

* A handler only sets a `volatile sig_atomic_t` flag and returns
  (CERT SIG30-C, SIG31-C) [asyncsig] [accsig]. No `printf`, no `malloc`,
  no `longjmp`, no touching other static data.
* Don't call `signal` from inside a handler that can be interrupted
  (CERT SIG34-C) [sigcall].
* Never return from a handler for `SIGFPE`, `SIGILL`, `SIGSEGV`
  (computational exceptions): undefined (CERT SIG35-C).
* `errno` is indeterminate after a handler runs.
* `raise` is allowed for testing a handler.
* POSIX `sigaction` is better but not C90: platform module only.

## `<stdarg.h>`

MISRA 17.1 bans it; the house allows it only in thin wrappers (a logging
function that forwards to `vfprintf`) with:

* a prototype ending in `...` visible at every call;
* a format string or count that tells the callee every argument's type,
  checked against the arguments (`-Wformat=2` only checks the standard
  functions, so these wrappers need extra care in review);
* `va_start` / `va_end` in the same function, on every path (CERT
  MSC39-C context); never `return` between them without `va_end`;
* a `va_list` passed to another function is indeterminate afterwards:
  don't use it again (C90 has no `va_copy`);
* the parameter before `...` is not `register`, not an array, not a
  function, and not a type that promotes (`char`, `short`, `float`).

## `<setjmp.h>`

Banned (MISRA 21.4). `longjmp` skips every leave block between the
jump and the target, leaks resources, and leaves non-`volatile` locals
indeterminate. The house error model (`result_t` + `goto leave`) does
the same job safely.

## `<locale.h>`

Libraries never call `setlocale`: it changes the behavior of `<ctype.h>`,
`printf` decimal points, `strtod`, `strcoll`, and multibyte functions
for the whole program. Applications that need it call it once at
startup. Don't parse protocols or file formats with locale-dependent
functions.

## `<math.h>`

* Validate arguments to stay inside each function's domain (CERT
  FLP32-C): `sqrt(x)` needs `x >= 0`; `log`, `log10` need `x > 0`;
  `pow(x, y)` fails for `x == 0 && y <= 0` and for negative `x` with
  non-integer `y`; `acos`/`asin` need `-1 <= x <= 1`; `fmod(x, 0)` is
  implementation-defined.
* Range errors return `HUGE_VAL` and set `errno = ERANGE`; whether
  underflow sets `ERANGE` is implementation-defined.
* C90 has no `float`/`long double` versions (`sqrtf`, `sqrtl`), no
  `round`, `trunc`, `isnan`, `fmin`, `fmax`, `hypot`, `cbrt`, `log2`,
  `exp2`, `expm1`, `log1p`, `copysign`, `nan` (all C99). Use `floor`,
  `ceil`, `fabs`, `fmod`, `modf`, `frexp`, `ldexp`.
* `floor(x + 0.5)` is not correct rounding for all inputs (it misrounds
  0.49999999999999994 and large odd values); say what rounding you need
  and test the edges.

## `<assert.h>`

Not used. `debug.h` provides `REQUIRE`, `ENSURE`, `INVARIANT`, `ASSERT`
and `UNREACHABLE()` with house reporting and a test hook. Standard `assert` is controlled by
`NDEBUG`, which the house does not use, and its failure behavior is
implementation-defined.

## `<stddef.h>`, `<limits.h>`, `<float.h>`

* `NULL`, `size_t`, `ptrdiff_t`, `wchar_t`, `offsetof`.
* `<limits.h>`: `CHAR_BIT`, `SCHAR_MIN/MAX`, `UCHAR_MAX`, `CHAR_MIN/MAX`,
  `MB_LEN_MAX`, `SHRT_*`, `USHRT_MAX`, `INT_*`, `UINT_MAX`, `LONG_*`,
  `ULONG_MAX`. No `LLONG_*` (C99), no `SIZE_MAX` (C99 `<stdint.h>`; use
  `PORT_SIZE_MAX` or `(size_t)-1`).
* `<float.h>`: `FLT_RADIX`, `DBL_DIG`, `DBL_EPSILON`, `DBL_MIN`, `DBL_MAX`,
  `DBL_MANT_DIG`, ... `FLT_ROUNDS`. No `DECIMAL_DIG`, no `FLT_EVAL_METHOD`
  (C99).

## `<errno.h>`

`errno`, `EDOM`, `ERANGE` only. See `error-handling.md` section 6. Never
declare `extern int errno;` yourself (it may be a macro).
