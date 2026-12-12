# House style

Manny's rules for all C written or reviewed with this skill. Where this
file is silent, follow the Linux kernel coding style (v4.10) with the
layout of `assets/uncrustify.cfg`. Where this file conflicts with MISRA C,
CERT C or the Power of 10, this file wins, and the conflict is listed in
section 12 with the discipline that keeps it safe.

## Contents
1. Layout
2. Comments
3. Naming
4. Files and modules
5. Function shape (the template); 5a. Contracts
6. Parameters and return values
7. Variables and scope
8. Macros
9. Control flow
10. Build modes
11. What to fall back on (kernel style, adapted)
12. Deliberate deviations from MISRA / CERT / Power of 10

---

## 1. Layout

**The layout authority is `assets/uncrustify.cfg`** (Manny's Uncrustify
configuration, written for Uncrustify 0.82.0). Format every file with
`scripts/c90format.sh FILE...`; `scripts/c90check.sh` fails any file the
formatter would change. When writing code by hand, write it the way the
formatter will leave it, so formatting changes nothing. The rules it
enforces, in short:

* **2 spaces per indent level. Never tabs.**
* **Opening brace always on the same line** as the statement or
  declaration it opens, including function bodies, `struct`/`union`/`enum`
  definitions and initializers. `} else {`, `} else if (...) {` and
  `} while (cond);` stay on the closing brace's line.
* **Every** `if`, `else`, `for`, `while`, `do` body is a braced block
  (the formatter adds missing braces; MISRA 15.6).
* **Every `case` and `default` body is its own braced block**:
  `case 1: {` ... `break;` ... `}`.
* **A space before the parenthesis of every call, macro calls included**:
  `mem_alloc (size, &block)`, `IS_NULL (sb)`. No space in function
  definitions and prototypes (`result_t strbuf_create(size_t ...)`), and
  none in `sizeof(x)`.
* **`return (value);`** always with parentheses and a space
  (`FUNCTION_LEAVE` expands to `return (res)`).
* **A space after a cast**: `(void) memcpy (...)`, `(uint32_t) value`.
* Spaces around binary, comparison, logical and assignment operators and
  after commas; none inside parentheses or around `->`/`.`; unary
  operators bind tight (`!ok`, `-x`, `*p`, `&v`, `i++`).
* In an `if` condition that combines comparisons with `&&`/`||`, each
  comparison gets its own parentheses: `if ((n == 0u) || (n > max)) {`.
* **Consecutive declarations are aligned** in columns (types, then
  names, then `=`), and consecutive assignments align their `=` signs.
  Alignment never reaches across a blank line.
* **A blank line before and after every `if` statement**, including the
  `if` that usually opens the leave block, so a blank line follows
  `leave:`.
* **Two blank lines after a function's declaration block**; one blank
  line between functions. Uncrustify cannot see that `FUNCTION_ENTER;` is
  a declaration, so it also puts two blank lines between
  `FUNCTION_ENTER;` and the other declarations; that is expected output,
  not a mistake.
* Calls with empty parentheses take no space: `UNREACHABLE();`.
* Wrapped lines (long parameter lists, long conditions) are indented 2
  spaces from the start of the statement, not aligned with the
  parenthesis.
* Preprocessor directives nested inside `#if` blocks are indented 2
  spaces per level, and so is the code inside an `#if` block, even whole
  functions at file scope. Every `#endif`/`#else` carries a comment
  naming its condition; the formatter adds `/* if CHAR_BIT != 8 */` when
  there is none and keeps a shorter one such as `/* BUILD_DEBUG */`.
* The `*` of a pointer declaration sticks to the name: `char *name`.
* Macro continuation lines are indented 8 columns.
* Every file ends with exactly one newline, no trailing whitespace, LF
  line endings, no byte-order mark, UTF-8.
* To protect a region the formatter must not touch (a hand-aligned table,
  a license header), wrap it in `/* *UNCRUSTIFY-OFF* */` and
  `/* *UNCRUSTIFY-ON* */`.

Rules the formatter does not enforce, so they are up to the writer:

* One statement per line. One declaration per line.
* Lines at most 80 columns (the configuration does not wrap code;
  `c90lint.py` warns). Break long expressions after an operator.
* The `leave:` label starts in column 0 so it stands out. It is the
  only label in any function.

```c
static result_t parse_digit(char c, uint32_t *value_out) {
  FUNCTION_ENTER;


  unsigned char uc = (unsigned char) c;


  REQUIRE (!IS_NULL (value_out));

  if (IS_NULL (value_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  switch (uc) {
    case '0': {
        *value_out = 0u;
        break;
      }

    default: {
        if ((uc < (unsigned char) '1') || (uc > (unsigned char) '9')) {
          LEAVE (RESULT_ERR_FORMAT);
        }

        *value_out = (uint32_t) (uc - (unsigned char) '0');
        break;
      }
  }

  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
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
  `debug_contract_handler_t`). Struct, union and enum tags use the same
  name without `_t` (`struct strbuf`). (POSIX reserves the `_t` suffix for
  its own headers; the collision risk with module-prefixed names is nil,
  so the house keeps `_t`.)
* Public macros and enum constants start with the upper-case module name:
  `STRBUF_MAX_CAPACITY`, `RESULT_ERR_NULL`. Private macros in a `.c` file
  need no prefix (`IS_VALID`, `HEADER_BYTES`), but must not reuse a name
  from `result.h`, `debug.h` or `port.h`.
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
  FUNCTION_ENTER;


  module_thing_t *thing = NULL;
  void           *block = NULL;


  REQUIRE (!IS_NULL (cfg));
  REQUIRE (!IS_NULL (thing_out));
  REQUIRE ((count > 0u) && (count <= MODULE_MAX_COUNT));

  if (IS_NULL (cfg) || IS_NULL (thing_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *thing_out = NULL;

  if ((count == 0u) || (count > MODULE_MAX_COUNT)) {
    LEAVE (RESULT_ERR_RANGE);
  }

  if (cfg->version != MODULE_CFG_VERSION) {
    LEAVE (RESULT_ERR_STATE);
  }

  res = mem_alloc (sizeof(*thing), &block);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  thing        = block;
  block        = NULL;
  thing->count = 0u;
  thing->slots = NULL;

  res = mem_alloc_array (count, sizeof(*thing->slots), &block);

  if (!IS_OK (res)) {
    LEAVE_RESULT (res);
  }

  thing->slots = block;
  block        = NULL;
  thing->count = count;

  INVARIANT (THING_VALID (thing));
  *thing_out = thing;
  thing      = NULL;
  LEAVE (RESULT_OK);
leave:

  if (!IS_NULL (thing)) {
    (void) destroy_thing (&thing);
  }

  ENSURE (!IS_OK (res) || THING_VALID (*thing_out));
  FUNCTION_LEAVE;
}
```

The macros, and what they do:

| Macro | Does |
|---|---|
| `FUNCTION_ENTER` | Declares `result_t res`, initialized to `RESULT_ERR` |
| `LEAVE (code)` | Sets `res` to `code` with this file and line, then `goto leave`. **Not a return statement.** |
| `LEAVE_RESULT (r)` | Sets `res = r`, keeping the file and line where `r` was decided, then `goto leave` |
| `FUNCTION_LEAVE` | `return (res);`, the function's one real return, the last line of the leave block |
| `IS_OK (r)`, `IS_NULL (p)` | Predicates for conditions |
| `REQUIRE`, `ENSURE`, `INVARIANT`, `ASSERT`, `UNREACHABLE()` | Contracts (section 5a) |

One vocabulary throughout: a function is **entered** at `FUNCTION_ENTER`
and **left** through its single **leave block**: the `leave:` label, the
release of anything still owned, `ENSURE`, and `FUNCTION_LEAVE`. Every
path gets there with `LEAVE (code)` or `LEAVE_RESULT (r)`, success
included. Nothing else returns, jumps, or exits.

Rules embodied by the template:

1. `FUNCTION_ENTER` is the first line: it declares `res` **initialized as
   an error**. A path that forgets to set success fails safe.
2. Every local variable is declared **and initialized** at the top of the
   function, before any statement. Never inside a nested block, never in
   a `for` header. Pointers start as `NULL`, numbers as `0`/`0u`, structs
   with a brace initializer of constants.
3. **Every decision is an explicit `if` statement.** No macro hides a
   condition. The macros only record the outcome and jump to `leave:`.
4. Validate **every** parameter before touching anything: `REQUIRE` the
   caller's contract (loud in debug builds), then check the same thing
   with an `if` that `LEAVE`s with `RESULT_ERR_NULL`, `RESULT_ERR_RANGE`
   or `RESULT_ERR_STATE` (safe in every build). A public function never
   crashes on bad input.
5. Once an output pointer is known to be non-NULL, set what it points to
   to a safe value (`NULL`, `0`) so a failed call never leaves garbage in
   the caller's variable. Exception: when an output may alias an input
   the function still has to read (the caller passes the same object as
   both), write the output only at the end on success, and set it to the
   safe value in the leave block on failure; say so in a comment.
6. Every call that returns `result_t` assigns `res` and is followed by
   an `if (!IS_OK (res))` block that does `LEAVE_RESULT (res);`, laid out
   as in the template (or local handling; see `error-handling.md`).
7. Leave only through `LEAVE` or `LEAVE_RESULT`. No `return` anywhere
   except `FUNCTION_LEAVE`.
8. Ownership moves explicitly: after handing a pointer to the caller or
   to another owner, set the local to `NULL` so the leave block does not
   free it.
9. `LEAVE (RESULT_OK)` is the last statement of the success path,
   directly before `leave:`. Success is never the default, and every
   path, success or failure, reaches `leave:` the same visible way, so
   every function has a `leave:` label.
10. The leave block releases, in reverse order of acquisition,
    everything the function still owns. It runs on success too, so it
    tests what it frees (`if (!IS_NULL (thing))`).
11. `ENSURE` states the postconditions, guarded so they never dereference
    an output on a failure path (`!IS_OK (res) || ...`).
12. `FUNCTION_LEAVE` (`return (res)`) is the single exit and the last
    statement (MISRA 15.5).

Keep functions short: about 60 lines of code (blank lines and comments
not counted) is the warning threshold (Power of 10, rule 4). Fewer than
about 7 local variables. Deep nesting means a helper function is missing.

## 5a. Contracts

`debug.h` provides five contract checks. They are active only in
`BUILD_DEBUG` (conditional compilation) and compiled out of
`BUILD_RELEASE`:

| Macro | Use for |
|---|---|
| `REQUIRE (cond)` | Preconditions: what the caller must guarantee (non-NULL arguments, ranges, object validity on entry) |
| `ENSURE (cond)` | Postconditions: what the function guarantees on exit (in the leave block, before `FUNCTION_LEAVE`) |
| `INVARIANT (cond)` | Facts about an object or a loop that must always hold, checked after changes (`INVARIANT (IS_VALID (sb))`). Use it for facts the code could actually break; restating a `for` condition inside the loop can never fail and adds nothing |
| `ASSERT (cond)` | Any other internal assumption |
| `UNREACHABLE()` | A path that must never run, such as a `default` for a value already validated |

A failed contract reports its kind, the expression, the file and the line
(`REQUIRE FAILED: !IS_NULL (sb) (strbuf.c:42)`) and, by default, aborts.
Because contracts vanish in release builds, **every contract that can be
violated at run time is followed by an explicit `if` that handles it**,
and `UNREACHABLE()` is followed by a real `LEAVE`:

```c
  switch (kind) {
    case KIND_TEXT: {
        res = write_text (out, item);
        break;
      }

    default: {
        UNREACHABLE();
        LEAVE (RESULT_ERR_STATE);
      }
  }
```

A `case` that ends in `LEAVE` needs no `break` (control never reaches
it); see section 12.

Contracts must have no side effects (they disappear in release builds).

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
* **Every** `result_t` returned is checked: assigning it to `res` and
  testing `!IS_OK (res)` before `LEAVE_RESULT (res)` propagates it; a
  second `result_t` (`sub`) handles it locally. A
  `result_t` may be discarded only in the leave block (undo steps whose
  failure cannot be acted on), visibly: `(void) destroy_thing (&thing);`
  (MISRA 17.7, Dir 4.7).
* Standard library results are checked too. Functions that cannot fail
  and whose result is not needed (`memcpy`, `memset`, `memmove`) are
  discarded with `(void)`; a failing call whose failure cannot be acted
  on (writing a diagnostic to `stderr`) is discarded with `(void)` and a
  comment.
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
   CERT PRE01-C, PRE02-C rec.).
3. A macro that expands to statements is wrapped in
   `do { ... } while (0)` so it behaves as one statement after `if`
   (CERT PRE10-C rec.).
4. A macro **may declare temporary variables only inside its own
   `do { } while (0)` block**: this is the one exception to "no
   declarations inside braces". Name them with a trailing underscore
   (`tmp_`) so they cannot shadow the caller's variables.
5. A parameter is evaluated **once** if at all possible. When a macro
   must evaluate an argument more than once, its name or comment says so,
   and callers never pass an argument with side effects (CERT PRE31-C;
   MISRA 13.1-13.3 spirit).
6. Macros never hide a condition: every decision is an explicit `if` in
   the function. The only macros that transfer control are in
   `result.h`: `LEAVE` and `LEAVE_RESULT`, which set `res` and jump
   forward to the function's `leave:` label, and `FUNCTION_LEAVE`, the
   function's one `return`.
7. Prefer a `static` function when a function would do the same job
   equally clearly (type checking, debuggability; MISRA Dir 4.9). Macros
   earn their place where a function cannot work: capturing `__FILE__` and
   `__LINE__`, `goto leave`, stringizing an expression, compile-time
   constants and array sizes, and removing boilerplate.
8. No `#undef` (MISRA 20.5); no redefining a macro; no macro named like a
   keyword or a library function.
9. `#` and `##` are allowed in the house infrastructure macros (the
   contracts in `debug.h`, the `EXPECT` family, `PORT_STATIC_ASSERT`);
   elsewhere, rarely, and never both on one parameter (MISRA 20.10,
   20.11, 20.12).
10. Constants: `#define` with a suffix and parentheses (`((size_t) 64u)`),
    or an `enum` for related integer constants. `static const` objects are
    not constant expressions in C90, so they cannot size arrays.

## 9. Control flow

* **Single exit** at the end (section 5). No `return` elsewhere, no
  `exit()`/`abort()` in library code (house rule: never error and die).
* **`goto` only forward, only to `leave`**, and only through `LEAVE`/
  `LEAVE_RESULT`, never written by hand (MISRA 15.2, 15.3 satisfied; see
  section 12).
* No `setjmp`/`longjmp`. No recursion, direct or indirect (MISRA 17.2;
  Power of 10 rule 1): use an explicit stack with a fixed maximum depth.
* Every loop has a provable upper bound (Power of 10 rule 2). Loops over
  data use the data's length; retry loops and searches carry an explicit
  maximum iteration count and fail with `RESULT_ERR_LIMIT` when it is hit.
* `for` loops are well-formed: one counter, not modified in the body,
  integer type, simple condition (MISRA 14.1, 14.2).
* At most one `break` per loop (MISRA 15.4); `continue` sparingly.
* Every `switch` has a `default`; every non-empty `case` ends in `break`
  or `LEAVE` (MISRA 16.3, 16.4). No fall-through except stacked empty
  labels. A switch on an enum lists every enumerator (`-Wswitch-enum`)
  *and* has a default for out-of-range values.
* Every `if ... else if` chain ends in a final `else` (MISRA 15.7), even
  if it only holds a comment or an `ASSERT`.
* Conditions are real booleans: `IS_NULL (p)`, `!IS_NULL (p)`,
  `IS_OK (res)`, `count > 0u`; never `if (p)` or `if (count)`
  (MISRA 14.4). No assignment inside a condition (MISRA 13.4).
* No comma operator (MISRA 12.3). Parenthesize mixed operators instead of
  relying on precedence tables (MISRA 12.1).

## 10. Build modes

* Exactly two: `BUILD_DEBUG` and `BUILD_RELEASE`, selected in `build.h`
  (default debug) or with `-DBUILD_DEBUG`/`-DBUILD_RELEASE`. No other
  build stages, no CI configurations.
* `BUILD_DEBUG`: contracts active, `mem.c` guard bytes, poisoning, leak
  counting and fault injection active, `-g -O0`.
* `BUILD_RELEASE`: contracts compiled out; every explicit `if` check
  still active. Behavior on valid input must be identical in both modes;
  tests run in both.
* Never test `NDEBUG` or compiler macros to decide the mode.
* Simple Makefiles: one file, a handful of targets (`assets/templates/
  Makefile`), POSIX make syntax.

## 11. What to fall back on (kernel style, adapted)

Where the rules above are silent, the Linux kernel coding style applies,
with the layout of `assets/uncrustify.cfg` instead of the kernel's:

* Functions do one thing; if a function has more than 5-10 locals or
  more than 3 levels of indentation, split it.
* Centralized exit with `goto` is the kernel's pattern too (its labels
  are named for what they undo; the house uses the single `leave:` label
  and tests ownership instead).
* The kernel avoids typedefs for plain structs; the house deliberately
  typedefs its types with a `_t` name (section 3), as kernel style itself
  allows for opaque types.
* Comments explain what and why at the top of a function, not how inside
  it.
* Don't reinvent existing helpers: the house has `PORT_COUNT_OF`,
  `PORT_STATIC_ASSERT`, the `result.h` macros, and `mem.c`.
* Avoid `#if` in `.c` files; put platform-conditional code in headers or
  separate modules. The expected exceptions are the build mode
  (`#if defined(BUILD_DEBUG)`) and `#if defined(PORT_HAVE_INT64)`.
* Printing: messages are complete, specific, and say which object failed.

## 12. Deliberate deviations from MISRA / CERT / Power of 10

The house rules knowingly differ from these sources. Each deviation is
safe only together with its discipline.

| House rule | Conflicts with | Why the house rule wins | Discipline that keeps it safe |
|---|---|---|---|
| A `switch` clause may end in `LEAVE` instead of `break` | MISRA 16.3 (unconditional `break` ends every clause) | `LEAVE` is an unconditional jump; a `break` after it would be unreachable code (MISRA 2.1). | Only `LEAVE`/`LEAVE_RESULT` may replace the `break`. |
| `goto leave` for the single exit | MISRA 15.1 (advisory: no `goto`); Power of 10 rule 1 | It is the only C90 way to combine a single exit (MISRA 15.5, which the house *does* follow) with complete unwinding. | Forward only, one label named `leave`, only via `LEAVE`/`LEAVE_RESULT`; satisfies MISRA 15.2 and 15.3. Linter rule L034. |
| Heavy use of macros | MISRA Dir 4.9 (prefer functions); Power of 10 rule 8 (only includes and simple macros) | Readability and zero repetition; capturing `__FILE__`/`__LINE__` needs macros. | Section 8 rules 1-10. Linter rules L044, L045. |
| Dynamic memory allowed | MISRA Dir 4.12, Rule 21.3; Power of 10 rule 3 | General-purpose code needs it. | All allocation through `mem.c`: overflow-checked sizes, zero-size rejected, every allocation failure tested by fault injection, leak counts checked in tests, handles NULLed on free. For hard real-time or safety-critical targets, switch to allocate-at-init-only and say so. |
| `<stdio.h>` allowed | MISRA 21.6 | Hosted programs need I/O. | Rules in `strings-and-io.md`; no `scanf` family, no `gets`, literal format strings only. |
| `<stdint.h>` types | Strict C90 | Fixed widths are essential for portable data formats (MISRA Dir 4.6 asks for them). | Only the exact-width types, via `port.h`, with a `<limits.h>` fallback. |
| Contracts that abort (debug builds) | House "never error and die" | They mark programmer errors during development, never run-time conditions. | Every contract that can fail at run time is backed by an explicit `if` that `LEAVE`s with an error. Compiled out of release. The test harness replaces the handler. |
| `result_t` struct returned by value from every function | Nothing forbids it; noted because some embedded ABIs return structs through hidden pointers | Uniform error propagation with the origin's file and line. | Keep `result_t` small (3 members). |
| Test case functions return `void` | House "every function returns result_t" | A test reports through `EXPECT`, not a return value. | Only in test files, only for functions passed to `TEST_RUN`. |
