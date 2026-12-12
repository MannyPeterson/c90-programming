---
name: c90-programming
description: Write and review bulletproof, maximally portable C in strict C90 (ANSI/ISO C89/C90) in Manny's house style. Use for ANY C task - writing, fixing, refactoring, reviewing, auditing, testing, or explaining C code, headers, macros, Makefiles for C - even if the user doesn't say C90, ANSI C, MISRA or CERT.
---

# C90 programming: write and review bulletproof C

This skill makes Claude write C the way Manny wants it and review C the
way a strict security and safety auditor would:

* **Strict C90** (ISO/IEC 9899:1990 = ANSI X3.159-1989, with its two
  Technical Corrigenda). The only thing allowed beyond C90 is the
  exact-width integer types from `<stdint.h>` (through `port.h`). No
  compiler extensions of any kind. Maximum portability.
* **Bulletproof**: no undefined behavior, no crash on any input, every
  error detected and handled, every failure unwound completely.
* **Manny's house style** (`references/style.md`), which takes precedence
  over MISRA C, CERT C and the Power of 10 where they conflict.

## Priorities (when rules collide, the higher one wins)

1. No undefined behavior; no crash; no security hole.
2. Correct error handling: detect, unwind, report; never die.
3. Strict C90 (+ `<stdint.h>` exact-width types), no extensions.
4. Manny's house style.
5. MISRA C:2012, CERT C, ISO/IEC TS 17961, Power of 10 (see the
   deliberate deviations in `references/style.md` section 12).
6. Linux kernel coding style for anything still undecided.

## Non-negotiable rules (memorize these)

Language:
* `/* */` comments only. All declarations at the top of the function,
  never in nested blocks or `for` headers. No `long long`, `inline`,
  `restrict`, `bool`, VLAs, flexible array members, designated
  initializers, compound literals, variadic macros, `__func__`,
  `snprintf`, `%zu`/`%lld`/printf-`%lf`, `//`, trailing enum commas.
* Only the 15 C90 headers, plus fixed-width types via `port.h`. No
  `__attribute__`, `__builtin_*`, `asm`, `typeof`, `#pragma once`.
* No reserved identifiers (`_x` at file scope, `__x`, `_X` anywhere).

Layout:
* Layout is whatever `assets/uncrustify.cfg` produces: format with
  `scripts/c90format.sh`. In short: **2 spaces, never tabs; opening brace
  always on the same line** (functions too); `} else {`; braces on every
  body and every `case`; a space before call parentheses
  (`mem_alloc (n, &p)`) but not in definitions or `sizeof(x)`;
  `return (x);`; `(void) f ()` with a space after casts; consecutive
  declarations and assignments aligned on `=`; a blank line around every
  `if`. 80 columns.

Structure (every function):
* Returns `result_t` (exceptions: `main`, standard-library-fixed callback
  signatures, test case functions).
* `FUNCTION_ENTER;` first (sets `res` to an **error**), then every local
  declared **and initialized**, then validate **every** parameter:
  `REQUIRE (...)` the contract, then an explicit `if` that
  `LEAVE (RESULT_ERR_...)`s. Set outputs to safe values. Check every
  call: `res = f (...);`, then `if (!IS_OK (res))` with
  `LEAVE_RESULT (res);` inside. Publish
  outputs, `LEAVE (RESULT_OK);`, then `leave:` releases everything still
  owned in reverse order, `ENSURE (...)`, and `FUNCTION_LEAVE;` is the one
  real `return`.
* **Every decision is a visible `if`.** `LEAVE (code)` and
  `LEAVE_RESULT (r)` only set `res` and `goto leave`; no macro hides a
  condition. Conditions use `IS_OK (r)` and `IS_NULL (p)`.
* Contracts: `REQUIRE`, `ENSURE`, `INVARIANT`, `ASSERT`, `UNREACHABLE()`,
  active in `BUILD_DEBUG` only; each one that can fail at run time is
  backed by an `if` so release builds stay safe.
* Inputs before outputs. Objects produced for the caller come out
  through double pointers (`thing_out`); caller-owned scalar outputs
  through single pointers.
* `goto` only forward to `leave`, and only inside `LEAVE`/`LEAVE_RESULT`
  (never written by hand). No recursion. Every loop bounded.
  Every `switch` has `default`. No `exit`/`abort` in library code.

Naming:
* lower_snake_case. Public functions start with the module name
  (`strbuf_append`); **static functions do not** (`grow_and_append`).
  Macros and enum constants UPPERCASE. Short but readable names.

Safety:
* Check before every operation that can overflow, divide by zero, shift
  out of range, index out of bounds, or narrow a value.
* All heap through `mem.c` (`mem_alloc`, `mem_alloc_array`, `mem_resize`,
  `mem_free`); never `(void **)&typed_ptr`.
* Banned: `gets`, `strcpy`, `strcat`, `sprintf`, `scanf` family, `atoi`/
  `atol`/`atof`, `strtok`, `rand`, `system`, `setjmp`/`longjmp`, `tmpnam`.
* Every `result_t` and library return value is checked, or visibly
  discarded with `(void)` where a failure cannot be acted on.

## Mode 1: writing C

1. **Pin down the contract** before coding: inputs and their valid
   ranges, outputs, ownership, error codes, who controls the input
   (trust), capacity limits, target platforms. Ask only if a wrong guess
   would be expensive; otherwise state the assumptions in the header
   comment. For drivers and embedded code also settle: heap or no heap
   (offer a `module_init` over caller-supplied storage next to
   `module_create`), interrupt or concurrent access (state the sharing
   rule; single-producer/single-consumer designs need no locks), and
   16-bit `int` targets (`references/portability.md` section 2).
2. **Start from the templates.** A new project copies
   `assets/templates/` (infrastructure: `port.h`, `build.h`, `result.h`,
   `debug.h/.c`, `mem.h/.c`; test harness; Makefile; `strbuf` as a worked
   example module). A single module or function still uses `result.h`,
   `debug.h` and `mem.h`; include them (or say they are assumed) rather
   than inventing a parallel error scheme.
3. **Write the header first**: include guard, opaque type, documented
   prototypes (what, ranges, outputs on success/failure, ownership,
   error codes).
4. **Write the implementation** using the function template in
   `references/style.md` section 5. Read the reference files for the
   areas the code touches (table below) *before* writing that part.
5. **Write brutal tests** (`references/testing.md`): NULLs, boundaries,
   limits with unchanged state after failure, aliasing, every allocation
   failure via fault injection, malformed input, a seeded differential
   fuzz test, leak checks. Calls that break a contract on purpose go
   through `EXPECT_VIOLATION`.
6. **Format** with `scripts/c90format.sh` (or write it formatted).
   **Verify** when files can be run: `scripts/c90check.sh -I src -I tests
   src/*.[ch] tests/*.[ch]` must pass; build and run the tests in debug,
   release and sanitizer modes (`make`, `make release`, `make check`).
   Fix everything; don't silence warnings with casts.
7. **Self-review** with the checklist in `references/review.md` section 3
   before presenting the code. Then deliver: the files, how to build and
   test them, and any assumptions or implementation-defined dependencies.

## Mode 2: reviewing C

Follow `references/review.md` exactly:
1. Context and trust boundary; state assumptions.
2. Run `scripts/c90check.sh` (add `--profile language` for code not
   written in the house style), compile and run any tests under
   sanitizers; confirm each tool finding by reading the code.
3. Read every line against the checklist: undefined behavior first
   (`references/undefined-behavior.md` section 5), then memory, integers,
   strings/I/O, error handling, C90 conformance, house style, tests.
4. Report findings ordered Critical → High → Medium → Low → Note, each
   with location, rule citations (CERT / MISRA / TS 17961 / Power of 10,
   from `references/rules-crosswalk.md`), a concrete failure scenario, and
   a fix in house style. One finding per root cause. Never report what
   you have not verified.
5. Offer (or, when asked, produce) the corrected code, verified with the
   tools.

## Reference files: read the ones the task touches

| File | Read when |
|---|---|
| `references/style.md` | Always for writing; for reviewing house code. The full house style, function template, macro rules, deviations table |
| `references/c90-language.md` | Is X allowed in C90? Headers, keywords, C99+ features and replacements, translation limits, printf in C90, ANSI vs ISO clause numbers |
| `references/undefined-behavior.md` | Every non-trivial write and every review: the C90 UB catalog by topic and the 12 review questions |
| `references/error-handling.md` | Functions that can fail in several places; unwinding multi-step operations; library failure indicators; `errno`; `strtol` |
| `references/integers-and-floats.md` | Arithmetic on sizes/counts/indexes; promotions; overflow checks; shifts; division in C90; floats; printing fixed-width types |
| `references/memory-and-pointers.md` | Allocation, ownership, freeing, bounds, pointer arithmetic, aliasing, alignment, struct layout, variable-size data |
| `references/strings-and-io.md` | Strings, `<ctype.h>`, input parsing, printf, files and streams, untrusted input |
| `references/preprocessor.md` | Macros, include guards, `#if`, compile-time asserts |
| `references/portability.md` | Files/network formats, byte order, EBCDIC and character sets, `char` signedness, platform isolation |
| `references/library.md` | Any other standard library call: `<stdlib.h>`, `<time.h>`, `<signal.h>`, `<stdarg.h>`, `<math.h>`, `<locale.h>` |
| `references/rules-crosswalk.md` | Citing rules in reviews; whether a CERT/MISRA/TS 17961/P10 rule applies to C90; house stance per rule |
| `references/review.md` | Every review: procedure, checklist, severity scale, report format |
| `references/testing.md` | Writing or judging tests |
| `references/build-and-tools.md` | Makefiles, compiler flags, linter rule list, analyzers, sanitizers, portability matrix |
| `references/sources.md` | Where a rule comes from; links to the standards |

## Bundled assets and scripts

* `assets/templates/src/`: `port.h` (stdint + limits + static assert +
  platform assumptions), `build.h` (DEBUG/RELEASE), `result.h`
  (`result_t`, `FUNCTION_ENTER`, `LEAVE`, `LEAVE_RESULT`, `FUNCTION_LEAVE`,
  `IS_OK`, `IS_NULL`), `debug.h/.c` (`REQUIRE`/`ENSURE`/`INVARIANT`/
  `ASSERT`/`UNREACHABLE()` with a replaceable failure handler), `mem.h/.c`
  (checked allocation, debug guard bytes, poisoning, leak counting, fault
  injection), `strbuf.h/.c` (complete example module). `result.h`,
  `debug.h` and `test.h` stop the build with `#error` if another header
  already defines one of their short macro names.
* `assets/templates/tests/`: `test.h/.c` (harness with
  `EXPECT_VIOLATION` for deliberate contract breaks, PRNG), `test_strbuf.c`
  (example of brutal tests: NULLs, limits, aliasing, every allocation
  failure, overrun detection, differential fuzzing).
* `assets/templates/Makefile`: POSIX make; `make`, `make release`,
  `make check` (ASan+UBSan, debug and release), `make valgrind`,
  `make clean`.
* `scripts/c90check.sh`: strict C90 compile (gcc + clang, both modes,
  warnings are errors) + `c90lint.py` + cppcheck + the Uncrustify layout
  check.
* `scripts/c90lint.py`: house style and C90 checks compilers miss (rule
  list in `references/build-and-tools.md`).
* `scripts/c90format.sh`: formats files with `assets/uncrustify.cfg`
  (Manny's Uncrustify 0.82.0 configuration); `--check` lists files that
  are not formatted. `c90check.sh` runs the check when `uncrustify` is
  installed.

All templates compile with `-std=c90 -pedantic-errors` and the full
warning set under gcc and clang with zero warnings, and their tests pass
in debug, release, sanitizer and valgrind runs.

## Output conventions

* Code is delivered as files when it is more than a snippet. Each `.c`
  has a matching `.h`; tests come with the module.
* Say which assumptions were made (input trust, limits, platforms) and
  list any implementation-defined dependency added to `port.h`.
* When showing a fix in a review, show the corrected function in house
  style, not a diff fragment that leaves the surrounding code broken.
* When the user's own code conflicts with these rules and they ask for a
  narrow change, make the change in their style and note the
  conflicts briefly; offer a full conversion instead of forcing one.
