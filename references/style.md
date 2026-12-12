# House style

Manny's rules for all C written or reviewed with this skill. Where this
file is silent, follow the Linux kernel coding style (v4.10) adapted to
2-space indentation. Where this file conflicts with MISRA C, CERT C or the
Power of 10, this file wins, and the conflict is listed in section 12 with
the discipline that keeps it safe.

## Contents
1. Layout
2. Comments
3. Naming
4. Files and modules
5. Function shape (the template)
6. Parameters and return values
7. Variables and scope
8. Macros
9. Control flow
10. Build modes
11. What to fall back on (kernel style, adapted)
12. Deliberate deviations from MISRA / CERT / Power of 10

---

## 1. Layout

* **2 spaces per indent level. Never tabs**, anywhere, including in
  comments and macro continuations.
* **Opening brace always on the same line** as the statement or
  declaration it opens, *including function bodies, struct/union/enum
  definitions and initializers*.
* `else` and `else if` go on the same line as the closing brace:
  `} else {`. The `while` of a `do` loop likewise: `} while (cond);`.
* **Every** `if`, `else`, `for`, `while`, `do` body is a braced block, even
  a one-liner (MISRA 15.6).
* One statement per line. One declaration per line.
* Lines at most 80 columns. Break long expressions after an operator and
  align continuation lines with the opening parenthesis, or indent them 4
  spaces when that reads better.
* Spaces: after keywords (`if (`, `for (`, `while (`, `switch (`,
  `return res`, `sizeof(x)` is the exception: no space), around binary and
  ternary operators, after commas. No space between a function name and
  `(`, after `(`, before `)`, or around `->` and `.`. Unary operators bind
  tight: `!ok`, `-x`, `*p`, `&v`, `i++`.
* The `*` of a pointer declaration sticks to the name: `char *name`,
  `strbuf_t **sb_out`.
* `case` labels indented one level inside `switch`; their statements one
  more.
* One blank line between the declaration block and the first statement of
  a function, and between functions. No double blank lines. No trailing
  whitespace. Every file ends with exactly one newline.
* The `cleanup:` label starts in column 0 (one level out from the
  function body), so it stands out. It is the only label in any function.

```c
static result_t parse_digit(char c, uint32_t *value_out) {
  FUNCTION_ENTER;
  unsigned char uc = (unsigned char)c;

  CHECK_NULL(value_out);
  switch (uc) {
    case '0':
      *value_out = 0u;
      break;
    default:
      CHECK(uc >= (unsigned char)'1' && uc <= (unsigned char)'9',
            RESULT_ERR_FORMAT);
      *value_out = (uint32_t)(uc - (unsigned char)'0');
      break;
  }
  SUCCEED();
cleanup:
  FUNCTION_EXIT;
}
```

(The digits `'0'`..`'9'` are guaranteed contiguous in every C character
set, including EBCDIC; letters are not. See `portability.md`.)

## 2. Comments

* `/* ... */` only. Never `//` (not C90). Never `/*` inside a comment
  (MISRA 3.1).
* Multi-line comments use the leading ` * ` column, as in the templates.
* Every file starts with a comment naming the file and saying what the
  module is for.
* Every public function is documented **in its header**: what it does,
  valid input ranges, which outputs are set on success and on failure,
  ownership of anything returned, and which `RESULT_ERR_*` codes it can
  return.
* Comments say *why*, not *what*. A comment that restates the code is
  noise.
* No commented-out code (MISRA Dir 4.4). Delete it; version control
  remembers.
* A justified deviation from any rule carries a comment at the spot:
  what rule, why it is safe here. For linter rules:
  `/* c90lint: allow L020 -- reason */`.

## 3. Naming

* **All identifiers are lower snake case**, except macros and enumeration
  constants, which are UPPER SNAKE CASE.
* **Short but readable.** `str_copy` or `strcopy`, never `sc`. Common,
  well-known abbreviations are fine (`len`, `buf`, `idx`, `ptr`, `src`,
  `dst`, `cfg`, `msg`); invented ones are not.
* **Public (external linkage) functions start with the module name**:
  `strbuf_append`, `mem_alloc`. The module name is the file's base name.
* **Static (module-only) functions do not carry the module name**:
  `grow_and_append`, `checked_mul`. The absence of the prefix is the
  marker that a function is private.
* Public types: `module_t` or `module_thing_t` (`strbuf_t`, `result_t`,
  `debug_assert_handler_t`). Struct, union and enum tags use the same
  name without `_t` (`struct strbuf`). (POSIX reserves the `_t` suffix for
  its own headers; the collision risk with module-prefixed names is nil,
  so the house keeps `_t`.)
* Public macros and enum constants start with the upper-case module name:
  `STRBUF_MAX_CAPACITY`, `RESULT_ERR_NULL`. Private macros in a `.c` file
  need no prefix (`INVARIANT`, `HEADER_BYTES`).
* Header guard: `MODULE_H`.
* Output parameters end in `_out` (`sb_out`, `length_out`). Booleans held
  in `int` read as a question (`is_open`, `has_data`).
* Never start a name with `_`, and never use `__` at the start of a name:
  those are reserved (C90 7.1.3; CERT DCL37-C; MISRA 21.2). Never reuse a
  standard library name, even in a different scope.
* Names in the same scope must not differ only by case or by look-alike
  characters (`l`/`1`, `O`/`0`, `rn`/`m`) (MISRA Dir 4.5). Inner names
  never hide outer ones (MISRA 5.3; `-Wshadow`).
* Keep names distinct within 31 characters (`c90-language.md` section 6).
* Do not use words that are keywords in C99 and later or in C++ as names
  (`bool`, `new`, `class`, `restrict`, ...).

## 4. Files and modules

* One module = one `module.h` (interface) + one `module.c`
  (implementation). File names are lower case.
* A header contains only what callers need: include guard, the includes
  the header itself needs, public macros, typedefs, opaque struct
  declarations, and prototypes. No object definitions, no function
  bodies, no `static` anything (MISRA 8.5).
* **Opaque types**: callers see `typedef struct strbuf strbuf_t;` only; the
  struct body lives in the `.c` (MISRA Dir 4.8).
* Every header compiles on its own (a `.c` containing only
  `#include "module.h"` must compile cleanly).
* The `.c` file includes its own header so the compiler checks the
  prototypes against the definitions (MISRA 8.4).
* Order inside a `.c` file: file comment; standard headers (alphabetical);
  project headers (alphabetical); private macros; private types; static
  variables; static function prototypes; static function definitions;
  public function definitions in the order the header declares them.
* Every module that needs fixed-width types includes `port.h` (usually
  via `result.h`), never `<stdint.h>`.
* No cyclic dependencies between modules. No module reaches into another
  module's data; it calls its functions.
* Platform-specific code (anything POSIX, Windows, hardware) lives in its
  own module behind a portable interface, never sprinkled through
  `#ifdef`s ("#ifdef Considered Harmful", Spencer & Collyer).

## 5. Function shape (the template)

Every function follows this shape. The macros come from `result.h` and
`debug.h` (templates in `assets/templates/src/`).

```c
result_t module_make_thing(const module_cfg_t *cfg, size_t count,
                           module_thing_t **thing_out) {
  FUNCTION_ENTER;                     /* res = RESULT_ERR (fail-safe) */
  module_thing_t *thing = NULL;       /* every variable: top, initialized */
  void *block = NULL;

  CHECK_NULL(cfg);                    /* 1. validate every input */
  CHECK_NULL(thing_out);
  *thing_out = NULL;                  /* 2. outputs to a safe value */
  CHECK(count > 0u && count <= MODULE_MAX_COUNT, RESULT_ERR_RANGE);
  ASSERT_ENTRY(cfg->version == MODULE_CFG_VERSION); /* 3. contracts */

  CALL(mem_alloc(sizeof(*thing), &block));          /* 4. the work: */
  thing = block;                                    /* leave only via  */
  block = NULL;                                     /* CHECK/CALL/FAIL */
  CALL(init_slots(thing, count));

  *thing_out = thing;                 /* 5. publish, transfer ownership */
  thing = NULL;
  SUCCEED();                          /* 6. success is explicit, last */
cleanup:                              /* 7. undo whatever is still owned */
  if (thing != NULL) {
    (void)destroy_thing(&thing);
  }
  ASSERT_EXIT(RESULT_FAILED(res) || *thing_out != NULL); /* 8. contracts */
  FUNCTION_EXIT;                      /* 9. the one and only exit */
}
```

Rules embodied by the template:

1. `FUNCTION_ENTER` is the first line: it declares `res` **initialized as
   an error**. A path that forgets to set success fails safe.
2. Every local variable is declared **and initialized** at the top of the
   function, before any statement. Never inside a nested block, never in
   a `for` header. Pointers start as `NULL`, numbers as `0`/`0u`, structs
   with a brace initializer of constants.
3. Validate **every** parameter before touching anything: NULL checks for
   pointers, range checks for numbers and sizes, state checks for
   objects. A public function never crashes on bad input; it returns
   `RESULT_ERR_NULL`/`RESULT_ERR_RANGE`/`RESULT_ERR_STATE`.
4. Once an output pointer is known to be non-NULL, set what it points to
   to a safe value (`NULL`, `0`) so a failed call never leaves garbage in
   the caller's variable. Exception: when an output could alias an input
   the function still has to read (a `uint32_t *value_out` pointing into
   the text being parsed), write the output only at the end on success,
   and set it to the safe value in `cleanup` on failure; say so in a
   comment.
5. Leave early only through `CHECK`, `CHECK_NULL`, `CALL` or `FAIL`. They
   jump forward to `cleanup`. No `return` anywhere except
   `FUNCTION_EXIT`.
6. Ownership moves explicitly: after handing a pointer to the caller or
   to another owner, set the local to `NULL` so the cleanup block does not
   free it.
7. `SUCCEED()` is the last statement of the happy path, directly before
   `cleanup:`. Success is never the default.
8. The cleanup block releases, in reverse order of acquisition, everything
   the function still owns. It runs on success too, so it tests what it
   frees (`if (thing != NULL)`).
9. `ASSERT_EXIT` states the postconditions, guarded so they never
   dereference an output on a failure path.
10. `FUNCTION_EXIT` (`return res`) is the single exit and the last
    statement (MISRA 15.5).

Functions with no failure path (no `CHECK`/`CALL`/`FAIL`) have no
`cleanup:` label (an unused label is a warning) but still end with
`SUCCEED(); FUNCTION_EXIT;`.

Keep functions short: one screen (about 60 lines including the
declaration block) is the warning threshold (Power of 10, rule 4). Fewer
than about 7 local variables. Deep nesting means a helper function is
missing.

## 6. Parameters and return values

* **Every function returns `result_t`** (`result.h`). Exceptions, and only
  these: `main` (returns `int`); callbacks whose signature the standard
  library fixes (`qsort`/`bsearch` comparators return `int`, `atexit`
  handlers return `void`, `signal` handlers return `void`); unit test case
  functions (`static void test_x(void)`).
* **Inputs before outputs.**
* **Inputs**: scalars by value (`size_t count`); objects through a single
  pointer, `const`-qualified when the function only reads them
  (`const strbuf_t *sb`; MISRA 8.13). An object the function modifies in
  place is passed as a single non-const pointer (`strbuf_t *sb`).
* **Outputs**: anything the function produces and hands to the caller
  goes through a double pointer (`strbuf_t **sb_out`, `const char
  **text_out`). Exception agreed with Manny: caller-owned scalar outputs
  (a count, a flag, a length) are single pointers (`size_t *length_out`,
  `int *found_out`).
* Destroy functions take the handle by double pointer and set it to NULL
  (`strbuf_destroy(&sb)`), so the same handle cannot be freed twice.
* Data values never travel in `result_t`; it carries only the outcome
  and where it was decided.
* **Every** `result_t` returned is checked: `CALL(...)` propagates,
  `res2 = f(); if (RESULT_FAILED(res2)) {...}` handles locally. Discarding
  is allowed only in cleanup paths and must be visible: `(void)f();` with
  a comment if it is not obvious why (MISRA 17.7, Dir 4.7). The same
  applies to standard library return values.
* Never pass the address of a typed pointer as `void **`
  (`(void **)&sb`): writing a `void *` through it into a `strbuf_t *` is
  undefined (CERT EXP39-C). Use a `void *` temporary, as in the template.
* Parameters are not modified inside the function (MISRA 17.8); copy to a
  local if a working value is needed.
* At most about 5 parameters; group more into a `const` config struct.

## 7. Variables and scope

* The smallest scope that works: a variable used in one function is a
  local; module state is `static` at file scope; nothing is shared between
  modules through globals (Power of 10 rule 6; MISRA 8.7, 8.9).
* No `static` local variables in ordinary code (hidden state, not
  reentrant). Exception: large constant tables (`static const`), and
  test code.
* `const` on everything that does not change: pointed-to data, lookup
  tables, and parameters' pointees.
* `volatile` only for memory-mapped hardware and `sig_atomic_t` flags.
  Never as a threading tool.
* No `register` (meaningless today, forbids `&`).
* Unsigned types for sizes, counts, indexes, bit patterns; `size_t` for
  anything that measures memory. Signed types only for values that can
  really be negative. Fixed-width types for anything with a defined
  external size (files, protocols, hardware) (MISRA Dir 4.6).

## 8. Macros

Manny likes macros that make code read better and remove repetition. Use
them freely, under these rules (they make macros as safe as functions):

1. Names are UPPERCASE; public ones carry the module prefix.
2. Every use of a parameter in the body is parenthesized `(x)`, and an
   expression macro is wrapped in parentheses as a whole (MISRA 20.7;
   CERT PRE01-C, PRE02-C).
3. A macro that expands to statements is wrapped in
   `do { ... } while (0)` so it behaves as one statement after `if`
   (CERT PRE10-C).
4. A macro **may declare temporary variables only inside its own
   `do { } while (0)` block**: this is the one exception to "no
   declarations inside braces". Name them with a trailing underscore
   (`tmp_`) so they cannot shadow the caller's variables.
5. A parameter is evaluated **once** if at all possible. When a macro
   must evaluate an argument more than once, its name or comment says so,
   and callers never pass an argument with side effects (CERT PRE31-C;
   MISRA 13.1-13.3 spirit).
6. Macros do not hide control flow, **except** the sanctioned family in
   `result.h` (`FAIL`, `CHECK`, `CHECK_NULL`, `CALL`), which only ever
   jumps forward to the function's `cleanup` label.
7. Prefer a `static` function when a function would do the same job
   equally clearly (type checking, debuggability; MISRA Dir 4.9). Macros
   earn their place where a function cannot work: capturing `__FILE__` and
   `__LINE__`, `goto cleanup`, stringizing an expression, compile-time
   constants and array sizes, and removing boilerplate.
8. No `#undef` (MISRA 20.5); no redefining a macro; no macro named like a
   keyword or a library function.
9. `#` and `##` are allowed in the house infrastructure macros
   (`ASSERT`, `EXPECT`, `PORT_STATIC_ASSERT`); elsewhere, rarely, and
   never both on one parameter (MISRA 20.10, 20.11, 20.12).
10. Constants: `#define` with a suffix and parentheses (`((size_t)64u)`),
    or an `enum` for related integer constants. `static const` objects are
    not constant expressions in C90, so they cannot size arrays.

## 9. Control flow

* **Single exit** at the end (section 5). No `return` elsewhere, no
  `exit()`/`abort()` in library code (house rule: never error and die).
* **`goto` only forward, only to `cleanup`**, and normally only through
  the `result.h` macros (MISRA 15.2, 15.3 satisfied; see section 12).
* No `setjmp`/`longjmp`. No recursion, direct or indirect (MISRA 17.2;
  Power of 10 rule 1): use an explicit stack with a fixed maximum depth.
* Every loop has a provable upper bound (Power of 10 rule 2). Loops over
  data use the data's length; retry loops and searches carry an explicit
  maximum iteration count and fail with `RESULT_ERR_LIMIT` when it is hit.
* `for` loops are well-formed: one counter, not modified in the body,
  integer type, simple condition (MISRA 14.1, 14.2).
* At most one `break` per loop (MISRA 15.4); `continue` sparingly.
* Every `switch` has a `default`; every non-empty `case` ends in `break`
  (MISRA 16.3, 16.4). No fall-through except stacked empty labels. Switch
  on enums lists every enumerator (`-Wswitch-enum`) *and* has a default
  for out-of-range values.
* Every `if ... else if` chain ends in a final `else` (MISRA 15.7), even
  if it only holds a comment or an `ASSERT`.
* Conditions are real booleans: compare explicitly (`p != NULL`,
  `count > 0u`), never `if (p)` or `if (count)` (MISRA 14.4). No
  assignment inside a condition (MISRA 13.4).
* No comma operator (MISRA 12.3). Parenthesize mixed operators instead of
  relying on precedence tables (MISRA 12.1).

## 10. Build modes

* Exactly two: `BUILD_DEBUG` and `BUILD_RELEASE`, selected in `build.h`
  (default debug) or with `-DBUILD_DEBUG`/`-DBUILD_RELEASE`. No other
  build stages, no CI configurations.
* `BUILD_DEBUG`: assertions active, `mem.c` guard bytes, poisoning, leak
  counting and fault injection active, `-g -O0`.
* `BUILD_RELEASE`: assertions compiled out; every `CHECK` still active.
  Behavior on valid input must be identical in both modes; tests run in
  both.
* Never test `NDEBUG` or compiler macros to decide the mode.
* Simple Makefiles: one file, a handful of targets (`assets/templates/
  Makefile`), POSIX make syntax.

## 11. What to fall back on (kernel style, adapted)

Where the rules above are silent, the Linux kernel coding style applies,
with 2-space indentation instead of 8-wide tabs:

* Functions do one thing; if a function has more than 5-10 locals or
  more than 3 levels of indentation, split it.
* Centralized exit with `goto` is the kernel's pattern too (its labels
  are named for what they undo; the house uses the single `cleanup` label
  and tests ownership instead).
* No typedefs for plain structs *unless* the type is opaque (the house
  typedefs opaque module types; kernel style agrees for opaque types).
* Comments explain what and why at the top of a function, not how inside
  it.
* Don't reinvent existing helpers: the house has `PORT_COUNT_OF`,
  `PORT_STATIC_ASSERT`, the `result.h` macros, and `mem.c`.
* Avoid `#if` in `.c` files; put conditional code in headers or separate
  modules.
* Printing: messages are complete, specific, and say which object failed.

## 12. Deliberate deviations from MISRA / CERT / Power of 10

The house rules knowingly differ from these sources. Each deviation is
safe only together with its discipline.

| House rule | Conflicts with | Why the house rule wins | Discipline that keeps it safe |
|---|---|---|---|
| `goto cleanup` for the single exit | MISRA 15.1 (advisory: no `goto`); Power of 10 rule 1 | It is the only C90 way to combine a single exit (MISRA 15.5, which the house *does* follow) with complete unwinding. | Forward only, one label named `cleanup`, normally via `FAIL`/`CHECK`/`CALL`; satisfies MISRA 15.2 and 15.3. Linter rule L034. |
| Heavy use of macros | MISRA Dir 4.9 (prefer functions); Power of 10 rule 8 (only includes and simple macros) | Readability and zero repetition; capturing `__FILE__`/`__LINE__` needs macros. | Section 8 rules 1-10. Linter rules L044, L045. |
| Dynamic memory allowed | MISRA Dir 4.12, Rule 21.3; Power of 10 rule 3 | General-purpose code needs it. | All allocation through `mem.c`: overflow-checked sizes, zero-size rejected, every allocation failure tested by fault injection, leak counts checked in tests, handles NULLed on free. For hard real-time or safety-critical targets, switch to allocate-at-init-only and say so. |
| `<stdio.h>` allowed | MISRA 21.6 | Hosted programs need I/O. | Rules in `strings-and-io.md`; no `scanf` family, no `gets`, literal format strings only. |
| `<stdint.h>` types | Strict C90 | Fixed widths are essential for portable data formats (MISRA Dir 4.6 asks for them). | Only the exact-width types, via `port.h`, with a `<limits.h>` fallback. |
| Assertions that abort (debug builds) | House "never error and die" | They mark programmer errors during development, never run-time conditions. | Every asserted condition that can occur at run time is also handled with `CHECK`. Compiled out of release. Tests replace the handler. |
| `result_t` struct returned by value from every function | Nothing forbids it; noted because some embedded ABIs return structs through hidden pointers | Uniform error propagation with the origin's file and line. | Keep `result_t` small (3 members). |
| Test case functions return `void` | House "every function returns result_t" | A test reports through `EXPECT`, not a return value. | Only in test files, only for functions passed to `TEST_RUN`. |
