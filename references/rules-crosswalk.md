# Rules crosswalk: CERT C, MISRA C:2012, ISO/IEC TS 17961, Power of 10

Read this when a review finding needs a rule citation, when deciding
whether an external rule applies to C90 code, or when someone asks
"which standard says that?".

Every rule is summarized **in this skill's own words**; the summaries are
not the official text. Consult the source document for the normative
wording before quoting a rule to anyone. Sources:

* **CERT**: SEI CERT C Coding Standard, 2016 Edition (rules only). The
  CERT wiki also has *recommendations* such as PRE01-C, which this skill
  cites occasionally and marks "rec.", and a few rules added after 2016
  (ERR34-C, string-to-number conversion), marked "wiki".
* **MISRA**: MISRA C:2012 Third Edition, First Revision (February 2019),
  which includes Amendment 1. Categories: **M** mandatory, **R** required,
  **A** advisory.
* **TS 17961**: ISO/IEC TS 17961 draft N1718 (2013), with Technical
  Corrigendum 1 (N2010, 2016), which changed rule 5.21. Cited by tag, e.g.
  [insufmem].
* **P10**: Gerard J. Holzmann, "The Power of 10: Rules for Developing
  Safety-Critical Code", IEEE Computer, June 2006.

House stance column: **Adopt** = followed as is; **Adapt** = followed with
a house variation (explained); **Deviate** = knowingly not followed (see
`style.md` section 12); **N/A** = cannot arise in C90 or in house code.

## Contents
1. Power of 10
2. CERT C rules (2016)
3. MISRA C:2012 directives
4. MISRA C:2012 rules
5. ISO/IEC TS 17961 rules
6. Topic index (find all rules about one subject)

---

## 1. Power of 10

| # | Gist | Stance |
|---|---|---|
| 1 | Only simple control flow: no `goto`, `setjmp`/`longjmp`, or recursion | **Adapt**: no `setjmp`, no recursion; `goto` only forward to `leave` |
| 2 | Every loop has a fixed upper bound a tool can prove | **Adopt** (`style.md` section 9) |
| 3 | No dynamic allocation after initialization | **Deviate** for general code (all heap through `mem.c`); adopt for safety-critical targets |
| 4 | A function fits on one printed page (~60 lines) | **Adopt** as a warning (linter L028) |
| 5 | At least two assertions per function on average; assertions are side-effect free and trigger explicit recovery | **Adapt**: debug-build `REQUIRE`/`ENSURE`/`INVARIANT`/`ASSERT`, each backed by a run-time `if` check |
| 6 | Declare data at the smallest possible scope | **Adapt**: smallest *function or module* scope; variables at the top of the function (house rule) |
| 7 | Check every non-void return value; check every parameter inside the function | **Adopt** |
| 8 | Preprocessor limited to includes and simple macros; no token pasting, no variadic macros, minimal conditional compilation | **Deviate** on macros (house likes them, with hygiene rules); adopt on conditional compilation |
| 9 | Restrict pointers: one level of dereference per expression, no hidden dereferences, no function pointers | **Adapt**: at most two levels in declarations; function pointers only for documented callbacks |
| 10 | All warnings on from day one, zero warnings, daily static analysis | **Adopt** (`-Werror`, `c90check.sh`) |

## 2. CERT C rules (2016 edition)

### Preprocessor (PRE)
| Rule | Gist | Stance |
|---|---|---|
| PRE30-C | Don't build a universal character name by token pasting | N/A (no UCNs in C90) |
| PRE31-C | No side effects in arguments to macros that may evaluate them more than once | Adopt |
| PRE32-C | No preprocessor directives inside a function-like macro's arguments | Adopt |

### Declarations and initialization (DCL)
| Rule | Gist | Stance |
|---|---|---|
| DCL30-C | Objects must not be used beyond their storage duration (no escaping locals) | Adopt |
| DCL31-C | Declare every identifier before use (no implicit int, no implicit function declarations) | Adopt |
| DCL36-C | An identifier must not end up with both internal and external linkage | Adopt |
| DCL37-C | Don't declare or define reserved identifiers | Adopt (linter L013) |
| DCL38-C | Declare flexible array members correctly | N/A (flexible array members are C99; banned) |
| DCL39-C | Don't leak padding/uninitialized bytes when passing structs across a trust boundary | Adopt |
| DCL40-C | No incompatible declarations of the same function or object | Adopt |
| DCL41-C | No declarations in a `switch` before the first `case` | Adopt (house forbids declarations in blocks anyway) |

### Expressions (EXP)
| Rule | Gist | Stance |
|---|---|---|
| EXP30-C | Don't depend on evaluation order for side effects | Adopt |
| EXP32-C | Don't access a `volatile` object through a non-`volatile` lvalue | Adopt |
| EXP33-C | Don't read uninitialized memory | Adopt (initialize everything) |
| EXP34-C | Don't dereference null pointers | Adopt |
| EXP35-C | Don't modify objects with temporary lifetime (arrays in returned structs) | Adopt in spirit: never index an array member of a returned struct |
| EXP36-C | Don't cast to a more strictly aligned pointer type | Adopt |
| EXP37-C | Call functions with the right number and types of arguments | Adopt |
| EXP39-C | Don't access an object through a pointer to an incompatible type | Adopt (includes the `(void **)&p` trap; linter L033) |
| EXP40-C | Don't modify `const` objects | Adopt |
| EXP42-C | Don't compare padding bytes (`memcmp` on structs) | Adopt |
| EXP43-C | Avoid undefined behavior with `restrict` | N/A (`restrict` is C99) |
| EXP44-C | No side effects in operands of `sizeof` (and C11 `_Alignof`, `_Generic`) | Adopt for `sizeof` |
| EXP45-C | No assignments in selection statements | Adopt (linter L035) |
| EXP46-C | Don't use bitwise operators on boolean-like operands | Adopt |

### Integers (INT)
| Rule | Gist | Stance |
|---|---|---|
| INT30-C | Unsigned operations must not wrap (where wrap is not intended) | Adopt |
| INT31-C | Integer conversions must not lose or misinterpret data | Adopt |
| INT32-C | Signed operations must not overflow | Adopt (C90 note on division in `integers-and-floats.md`) |
| INT33-C | No division or remainder by zero | Adopt |
| INT34-C | No shifts by negative counts or counts >= the width | Adopt |
| INT35-C | Use the type's precision (value bits), not its size, in bit arithmetic | Adopt |
| INT36-C | Pointer/integer conversions are implementation-defined; avoid | Adopt |

### Floating point (FLP)
| Rule | Gist | Stance |
|---|---|---|
| FLP30-C | No floating-point loop counters | Adopt |
| FLP32-C | Prevent or detect math library domain and range errors | Adopt |
| FLP34-C | Floating conversions must be in range of the new type | Adopt |
| FLP36-C | Keep precision when converting integers to floating point | Adopt |
| FLP37-C | Don't compare floats through their object representation | Adopt |

### Arrays (ARR)
| Rule | Gist | Stance |
|---|---|---|
| ARR30-C | Don't form or use out-of-bounds pointers or subscripts | Adopt |
| ARR32-C | VLA size arguments must be valid | N/A (VLAs are C99; banned) |
| ARR36-C | Don't subtract or compare pointers to different arrays | Adopt |
| ARR37-C | Don't do pointer arithmetic on a pointer to a non-array object | Adopt |
| ARR38-C | Library functions must not form invalid pointers (size arguments must fit) | Adopt |
| ARR39-C | Don't add an already-scaled integer to a pointer | Adopt |

### Characters and strings (STR)
| Rule | Gist | Stance |
|---|---|---|
| STR30-C | Don't modify string literals | Adopt |
| STR31-C | String storage must fit the data plus the terminator | Adopt |
| STR32-C | Don't pass unterminated character sequences to string functions | Adopt |
| STR34-C | Cast characters to `unsigned char` before widening | Adopt |
| STR37-C | `<ctype.h>` arguments must be representable as `unsigned char` (or EOF) | Adopt |
| STR38-C | Don't mix up narrow and wide string functions | Mostly N/A (`<wchar.h>` is not C90) |

### Memory management (MEM)
| Rule | Gist | Stance |
|---|---|---|
| MEM30-C | Don't access freed memory | Adopt |
| MEM31-C | Free dynamic memory when it is no longer needed | Adopt |
| MEM33-C | Allocate and copy structs with flexible array members dynamically | N/A |
| MEM34-C | Only free memory that was dynamically allocated | Adopt |
| MEM35-C | Allocate enough memory for the object | Adopt (`mem_alloc_array` checks the multiplication) |
| MEM36-C | Don't change an object's alignment with `realloc` | Adopt |

### Input/output (FIO)
| Rule | Gist | Stance |
|---|---|---|
| FIO30-C | Keep user input out of format strings | Adopt |
| FIO32-C | Don't use file-only operations on devices | Adopt (platform module) |
| FIO34-C | Tell characters read from a file apart from EOF | Adopt |
| FIO37-C | Don't assume `fgets` returned a non-empty string | Adopt |
| FIO38-C | Don't copy a `FILE` object | Adopt |
| FIO39-C | Don't alternate input and output on a stream without flushing or positioning | Adopt |
| FIO40-C | Reset strings when `fgets` fails | Adopt |
| FIO41-C | Don't pass stream arguments with side effects to `getc`/`putc` | Adopt |
| FIO42-C | Close files when they are no longer needed | Adopt |
| FIO44-C | Only pass `fsetpos` values from `fgetpos` | Adopt |
| FIO45-C | Avoid time-of-check/time-of-use races on files | Adopt |
| FIO46-C | Don't use a closed file | Adopt |
| FIO47-C | Use valid format strings | Adopt |

### Environment (ENV)
| Rule | Gist | Stance |
|---|---|---|
| ENV30-C | Don't modify strings returned by `getenv`, `setlocale`, `localeconv`, `strerror` | Adopt |
| ENV31-C | Don't rely on an environment pointer after the environment changes | Adopt (no `envp`) |
| ENV32-C | `atexit` handlers must return normally | Adopt |
| ENV33-C | Don't call `system` | Adopt (banned) |
| ENV34-C | Don't keep pointers returned by `getenv`-like functions; copy | Adopt |

### Signals (SIG)
| Rule | Gist | Stance |
|---|---|---|
| SIG30-C | Only async-safe functions in signal handlers | Adopt |
| SIG31-C | Don't touch shared objects in handlers (except `volatile sig_atomic_t`) | Adopt |
| SIG34-C | Don't call `signal` from interruptible handlers | Adopt |
| SIG35-C | Don't return from handlers for computational exceptions | Adopt |

### Error handling (ERR)
| Rule | Gist | Stance |
|---|---|---|
| ERR30-C | Zero `errno` before calls that set it; read it only after a failure indicator | Adopt |
| ERR32-C | Don't rely on indeterminate `errno` values | Adopt |
| ERR33-C | Detect and handle standard library errors | Adopt |
| ERR34-C (wiki) | Detect errors when converting a string to a number (`atoi` cannot) | Adopt (`atoi` family banned; `strtol` pattern) |

### Concurrency (CON)
CON30-C .. CON41-C concern C11 threads and atomics: **N/A** in C90.
POSIX or Windows threads, if used, live in a platform module and follow
the same ideas (lock ordering, no data races on bit-fields, condition
variable loops).

### Miscellaneous (MSC)
| Rule | Gist | Stance |
|---|---|---|
| MSC30-C | Don't use `rand` | Adopt (banned) |
| MSC32-C | Seed pseudorandom generators properly | Adopt |
| MSC33-C | Don't pass invalid data to `asctime` | Adopt (prefer `strftime`) |
| MSC37-C | Control must not reach the end of a non-void function | Adopt (single `FUNCTION_LEAVE`) |
| MSC38-C | Don't treat a library name that may be a macro as an object | Adopt |
| MSC39-C | Don't `va_arg` a `va_list` with an indeterminate value | Adopt |
| MSC40-C | Don't violate constraints | Adopt |

## 3. MISRA C:2012 directives

| Dir | Cat | Gist | Stance |
|---|---|---|---|
| 1.1 | R | Document and understand every implementation-defined behavior the output depends on | Adopt (`port.h`) |
| 2.1 | R | Everything compiles without errors | Adopt |
| 3.1 | R | Code traces to requirements | Process; out of scope |
| 4.1 | R | Minimize run-time failures | Adopt (the whole skill) |
| 4.2 | A | Document assembly language | N/A (no assembly) |
| 4.3 | R | Encapsulate and isolate assembly | N/A |
| 4.4 | A | No commented-out code | Adopt |
| 4.5 | A | Visible names in one name space must not look alike | Adopt |
| 4.6 | A | Use size- and sign-explicit typedefs instead of basic numeric types | Adapt: fixed-width types for external data; `size_t`, `long`, `int` where the standard dictates |
| 4.7 | R | Test the error information a function returns | Adopt |
| 4.8 | A | Hide the implementation of structs never dereferenced in a unit | Adopt (opaque types) |
| 4.9 | A | Prefer functions to function-like macros | **Deviate** (house macros; hygiene rules) |
| 4.10 | R | Guard headers against multiple inclusion | Adopt |
| 4.11 | R | Check values passed to library functions | Adopt |
| 4.12 | R | No dynamic memory allocation | **Deviate** (via `mem.c`) |
| 4.13 | A | Call resource functions in the right sequence (open/use/close) | Adopt |
| 4.14 | R | Check values from external sources | Adopt |

## 4. MISRA C:2012 rules

"C99 only" rules cannot arise in C90 code. Rule 8.1 and 17.3 apply to
C90 only.

| Rule | Cat | Gist | Stance |
|---|---|---|---|
| 1.1 | R | No syntax or constraint violations; stay within translation limits | Adopt |
| 1.2 | A | No language extensions | Adopt (stricter: none at all) |
| 1.3 | R | No undefined or critical unspecified behavior | Adopt |
| 2.1 | R | No unreachable code | Adopt |
| 2.2 | R | No dead code (operations with no effect) | Adopt |
| 2.3 | A | No unused type declarations | Adopt |
| 2.4 | A | No unused tags | Adopt |
| 2.5 | A | No unused macros | Adopt |
| 2.6 | A | No unused labels | Adopt |
| 2.7 | A | No unused parameters | Adopt (cast to `(void)` when a fixed signature forces one) |
| 3.1 | R | No `/*` or `//` inside comments | Adopt |
| 3.2 | R | No line splicing in `//` comments | C99 only |
| 4.1 | R | Terminate octal and hex escape sequences | Adopt |
| 4.2 | A | No trigraphs | Adopt |
| 5.1 | R | External identifiers distinct | Adapt: distinct within 31 characters (documented assumption) |
| 5.2 | R | Identifiers in one scope and name space distinct | Adopt |
| 5.3 | R | Inner identifiers don't hide outer ones | Adopt (`-Wshadow`) |
| 5.4 | R | Macro identifiers distinct | Adopt |
| 5.5 | R | Identifiers distinct from macro names | Adopt |
| 5.6 | R | Typedef names unique | Adopt |
| 5.7 | R | Tag names unique | Adopt |
| 5.8 | R | External-linkage identifiers unique | Adopt |
| 5.9 | A | Internal-linkage identifiers unique | Adopt where practical (static helpers in different modules may share a name; avoid it) |
| 6.1 | R | Bit-fields only of appropriate types | Adopt (`unsigned int` only) |
| 6.2 | R | Single-bit named bit-fields not signed | Adopt |
| 7.1 | R | No octal constants | Adopt (linter L030) |
| 7.2 | R | `u` suffix on unsigned constants | Adopt |
| 7.3 | R | No lowercase `l` suffix | Adopt (linter L031) |
| 7.4 | R | String literals only to `const char *` | Adopt |
| 8.1 | R | Types explicitly specified (no implicit int) | Adopt (C90 only) |
| 8.2 | R | Prototype form with named parameters | Adopt |
| 8.3 | R | All declarations use the same names and qualifiers | Adopt |
| 8.4 | R | A compatible declaration is visible at an external definition | Adopt (each `.c` includes its own header) |
| 8.5 | R | An external object/function is declared once, in one file | Adopt |
| 8.6 | R | One external definition per external identifier | Adopt |
| 8.7 | A | Don't give external linkage to things used in one unit | Adopt (`static`) |
| 8.8 | R | `static` on all internal-linkage declarations | Adopt |
| 8.9 | A | Objects used in one function are defined in it | Adopt |
| 8.10 | R | Inline functions are static | C99 only |
| 8.11 | A | External arrays declared with explicit size | Adopt |
| 8.12 | R | Implicitly valued enumerators are unique | Adopt |
| 8.13 | A | Point to `const` whenever possible | Adopt |
| 8.14 | R | No `restrict` | C99 only (and banned) |
| 9.1 | M | No reading automatic objects before setting them | Adopt |
| 9.2 | R | Aggregate initializers enclosed in braces | Adopt |
| 9.3 | R | Arrays not partially initialized | Adapt: `{ 0 }` zero-fill allowed with a comment |
| 9.4 | R | No element initialized twice | C99 only |
| 9.5 | R | Arrays with designated initializers have explicit size | C99 only |
| 10.1 | R | Operands of appropriate essential type | Adopt |
| 10.2 | R | Character-type expressions used properly in `+`/`-` | Adopt |
| 10.3 | R | No assignment to a narrower or different essential type | Adopt (explicit, checked casts) |
| 10.4 | R | Both operands of the usual conversions in one category | Adopt |
| 10.5 | A | No casts to inappropriate essential types | Adopt |
| 10.6 | R | Composite expressions not assigned to wider types | Adopt |
| 10.7 | R | Composite expression operand not mixed with a wider type | Adopt |
| 10.8 | R | Composite expressions not cast to wider or other-category types | Adopt |
| 11.1 | R | No conversions between function pointers and other types | Adopt |
| 11.2 | R | No conversions involving pointers to incomplete types | Adopt |
| 11.3 | R | No casts between different object pointer types | Adopt (except to `unsigned char *` for byte access) |
| 11.4 | A | No conversions between object pointers and integers | Adopt |
| 11.5 | A | No conversion from `void *` to object pointers | Adapt: implicit `void *` conversion from allocation only (`sb = block;`) |
| 11.6 | R | No casts between `void *` and arithmetic types | Adopt |
| 11.7 | R | No casts between object pointers and non-integer arithmetic | Adopt |
| 11.8 | R | Don't cast away `const`/`volatile` | Adopt |
| 11.9 | R | `NULL` is the only null pointer constant | Adopt |
| 12.1 | A | Make operator precedence explicit | Adopt |
| 12.2 | R | Shift counts in range | Adopt |
| 12.3 | A | No comma operator | Adopt |
| 12.4 | A | Constant expressions don't wrap | Adopt |
| 12.5 | M | No `sizeof` on an array parameter | Adopt |
| 13.1 | R | No persistent side effects in initializer lists | C99 only (C90 initializers are constant) |
| 13.2 | R | Same result under all evaluation orders | Adopt |
| 13.3 | A | A full expression with `++`/`--` has no other side effects | Adopt |
| 13.4 | A | Don't use the result of an assignment | Adopt |
| 13.5 | R | No persistent side effects on the right of `&&`/`||` | Adopt |
| 13.6 | M | No side effects in `sizeof` operands | Adopt |
| 14.1 | R | No floating loop counters | Adopt |
| 14.2 | R | Well-formed `for` loops | Adopt |
| 14.3 | R | No invariant controlling expressions | Adopt (except `while (0)` in macros) |
| 14.4 | R | Controlling expressions essentially Boolean | Adopt (`!IS_NULL (p)`, not `p`) |
| 15.1 | A | No `goto` | **Deviate** (forward to `leave` only) |
| 15.2 | R | `goto` only forward, same function | Adopt |
| 15.3 | R | `goto` label in the same or an enclosing block | Adopt |
| 15.4 | A | At most one `break`/`goto` to leave a loop | Adapt: one `break`; `LEAVE`/`LEAVE_RESULT` inside loops may also jump to `leave` |
| 15.5 | A | Single point of exit at the end | Adopt (house rule) |
| 15.6 | R | Bodies of loops and selections are compound statements | Adopt |
| 15.7 | R | `if ... else if` ends with `else` | Adopt |
| 16.1 | R | Well-formed `switch` | Adopt |
| 16.2 | R | `case`/`default` only directly in the switch body | Adopt |
| 16.3 | R | Unconditional `break` ends every clause | **Deviate** only in that a clause may end in `LEAVE`/`LEAVE_RESULT` instead (`style.md` section 12) |
| 16.4 | R | Every `switch` has `default` | Adopt (linter L029) |
| 16.5 | R | `default` is first or last | Adopt (last) |
| 16.6 | R | At least two clauses | Adopt |
| 16.7 | R | No Boolean switch expression | Adopt |
| 17.1 | R | No `<stdarg.h>` | Adapt: thin audited wrappers only |
| 17.2 | R | No recursion | Adopt |
| 17.3 | M | No implicit function declarations | Adopt (C90 only) |
| 17.4 | M | Every exit of a non-void function returns a value | Adopt |
| 17.5 | A | Array arguments have enough elements | Adopt |
| 17.6 | M | No `static` in array parameter brackets | C99 only |
| 17.7 | R | Use the return value of non-void functions | Adopt (`(void)` when deliberately discarded) |
| 17.8 | A | Don't modify parameters | Adopt |
| 18.1 | R | Pointer arithmetic stays in the same array | Adopt |
| 18.2 | R | Pointer subtraction only within one array | Adopt |
| 18.3 | R | Relational pointer comparison only within one object | Adopt |
| 18.4 | A | Avoid `+`, `-`, `+=`, `-=` on pointers | Adopt (use subscripts) |
| 18.5 | A | At most two levels of pointer nesting | Adopt |
| 18.6 | R | Don't let an automatic object's address outlive it | Adopt |
| 18.7 | R | No flexible array members | C99 only (banned) |
| 18.8 | R | No variable-length arrays | C99 only (banned) |
| 19.1 | M | No assignment or copy to an overlapping object | Adopt (`memmove`) |
| 19.2 | A | Avoid `union` | Adopt where practical; tagged unions allowed for storage, never for punning |
| 20.1 | A | `#include` only after directives/comments | Adopt |
| 20.2 | R | No `'`, `"`, `\`, `/*`, `//` in header names | Adopt |
| 20.3 | R | `#include` followed by `<file>` or `"file"` | Adopt |
| 20.4 | R | No macro named like a keyword | Adopt |
| 20.5 | A | No `#undef` | Adopt |
| 20.6 | R | No directive-like tokens in macro arguments | Adopt |
| 20.7 | R | Parenthesize macro parameter expansions | Adopt (linter L044) |
| 20.8 | R | `#if`/`#elif` evaluate to 0 or 1 | Adopt |
| 20.9 | R | `#if` identifiers are defined first | Adopt (`-Wundef`) |
| 20.10 | A | Avoid `#` and `##` | Adapt: house infrastructure macros only |
| 20.11 | R | A `#` parameter is not immediately followed by `##` | Adopt |
| 20.12 | R | `#`/`##` operand parameters subject to expansion used only with those operators | Adopt |
| 20.13 | R | Lines starting with `#` are valid directives | Adopt |
| 20.14 | R | `#else`/`#elif`/`#endif` in the same file as their `#if` | Adopt |
| 21.1 | R | No `#define`/`#undef` of reserved names | Adopt |
| 21.2 | R | No declaring reserved names | Adopt |
| 21.3 | R | No `<stdlib.h>` allocation functions | **Deviate** (only in `mem.c`) |
| 21.4 | R | No `<setjmp.h>` | Adopt |
| 21.5 | R | No `<signal.h>` | Adapt: platform module only |
| 21.6 | R | No standard I/O functions | **Deviate** for hosted programs (rules in `strings-and-io.md`) |
| 21.7 | R | No `atof`, `atoi`, `atol` (`atoll`) | Adopt |
| 21.8 | R | No `abort`, `exit`, `system` | Adapt: `system` banned; `abort`/`exit` only in `main`/application |
| 21.9 | R | No `bsearch`, `qsort` | Adapt: allowed with correct comparators |
| 21.10 | R | No time and date functions | Adapt: allowed with the `library.md` rules |
| 21.11 | R | No `<tgmath.h>` | C99 only |
| 21.12 | A | No `<fenv.h>` exception features | C99 only |
| 21.13 | M | `<ctype.h>` arguments are `unsigned char` values or EOF | Adopt |
| 21.14 | R | No `memcmp` on strings | Adopt |
| 21.15 | R | `memcpy`/`memmove`/`memcmp` pointer arguments of compatible types | Adopt |
| 21.16 | R | `memcmp` only on pointer, integer, Boolean or enum data | Adopt |
| 21.17 | M | String functions stay within their objects | Adopt |
| 21.18 | M | `size_t` arguments to `<string.h>` functions are valid | Adopt |
| 21.19 | M | Treat `localeconv`, `getenv`, `setlocale`, `strerror` results as `const` | Adopt |
| 21.20 | M | Don't use their (and `asctime`, `ctime`, `gmtime`, `localtime`) results after the next call | Adopt |
| 22.1 | R | Release every dynamically obtained resource | Adopt |
| 22.2 | M | Free only memory from the allocator | Adopt |
| 22.3 | R | Don't open one file for read and write on different streams at once | Adopt |
| 22.4 | M | Don't write to read-only streams | Adopt |
| 22.5 | M | Don't dereference `FILE *` | Adopt |
| 22.6 | M | Don't use a `FILE *` after closing | Adopt |
| 22.7 | R | Compare `EOF` only with unmodified library return values | Adopt |
| 22.8 | R | Zero `errno` before errno-setting calls | Adopt |
| 22.9 | R | Test `errno` after errno-setting calls | Adopt |
| 22.10 | R | Test `errno` only right after an errno-setting call | Adopt |

## 5. ISO/IEC TS 17961 rules

Each rule describes a defect an analyzer must diagnose. Tags in brackets
are used throughout this skill.

| Rule | Tag | Gist | CERT counterpart |
|---|---|---|---|
| 5.1 | ptrcomp | Access through an incompatible pointer type | EXP39-C |
| 5.2 | accfree | Accessing freed memory | MEM30-C |
| 5.3 | accsig | Shared objects in signal handlers | SIG31-C |
| 5.4 | boolasgn | Assignment in a condition | EXP45-C |
| 5.5 | asyncsig | Library calls (other than `abort`, `_Exit`, `signal`) in handlers | SIG30-C |
| 5.6 | argcomp | Calls with wrong arguments | EXP37-C |
| 5.7 | sigcall | `signal` from interruptible handlers | SIG34-C |
| 5.8 | syscall | Calling `system` | ENV33-C |
| 5.9 | padcomp | Comparing padding | EXP42-C |
| 5.10 | intptrconv | Pointer/integer conversions | INT36-C |
| 5.11 | alignconv | Converting to more strictly aligned pointers | EXP36-C |
| 5.12 | filecpy | Copying a `FILE` | FIO38-C |
| 5.13 | funcdecl | Incompatible declarations | DCL40-C |
| 5.14 | nullref | Dereferencing an out-of-domain (null) pointer | EXP34-C |
| 5.15 | addrescape | Address of an automatic object escapes | DCL30-C |
| 5.16 | signconv | Widening signed chars before an EOF check | STR34-C |
| 5.17 | swtchdflt | Implied default in a `switch` (missing cases for enum) | (MISRA 16.4) |
| 5.18 | fileclose | Not closing files / freeing memory | FIO42-C, MEM31-C |
| 5.19 | liberr | Not detecting library errors | ERR33-C |
| 5.20 | libptr | Library forms invalid pointers (pointer + size arguments) | ARR38-C |
| 5.21 | insufmem | Allocating too little memory (as amended by TC1: allocation treated as an array of n / sizeof(T) elements; diagnose N == 0 and out-of-bounds uses) | MEM35-C |
| 5.22 | invptr | Out-of-bounds pointers or subscripts | ARR30-C |
| 5.23 | dblfree | Freeing memory twice | MEM30-C |
| 5.24 | usrfmt | Tainted data in a format string | FIO30-C |
| 5.25 | inverrno | Setting and using `errno` incorrectly | ERR30-C |
| 5.26 | diverr | Integer division errors | INT33-C |
| 5.27 | ioileave | Interleaving input and output without flush/position | FIO39-C |
| 5.28 | strmod | Modifying string literals | STR30-C |
| 5.29 | libmod | Modifying strings from `getenv`, `localeconv`, `setlocale`, `strerror` | ENV30-C |
| 5.30 | intoflow | Signed overflow | INT32-C |
| 5.31 | nonnullcs | Unterminated sequence passed as a string | STR32-C |
| 5.32 | chrsgnext | `<ctype.h>` arguments not representable as `unsigned char` | STR37-C |
| 5.33 | restrict | Overlapping arguments to `restrict` parameters | N/A in C90 (but overlap in `memcpy` etc. is still UB) |
| 5.34 | xfree | Freeing or reallocating non-heap memory | MEM34-C |
| 5.35 | uninitref | Reading uninitialized memory | EXP33-C |
| 5.36 | ptrobj | Subtracting/comparing pointers to different objects | ARR36-C |
| 5.37 | taintstrcpy | Tainted strings to string copy functions | STR31-C |
| 5.38 | sizeofptr | `sizeof` a pointer used as the size of the pointed-to type | (ARR01-C rec.) |
| 5.39 | taintnoproto | Tainted argument through an unprototyped function pointer | EXP37-C |
| 5.40 | taintformatio | Tainted value as a formatted I/O target | FIO47-C |
| 5.41 | xfilepos | `fsetpos` value not from `fgetpos` | FIO44-C |
| 5.42 | libuse | Using an object overwritten by `getenv` etc. | ENV34-C |
| 5.43 | chreof | Character values indistinguishable from EOF | FIO34-C |
| 5.44 | resident | Reserved identifiers | DCL37-C |
| 5.45 | invfmtstr | Invalid format strings | FIO47-C |
| 5.46 | taintsink | Tainted integers in restricted sinks (sizes, indexes, loop bounds) | INT04-C rec. |

## 6. Topic index

| Topic | CERT | MISRA | TS 17961 | P10 |
|---|---|---|---|---|
| Null pointers | EXP34-C | 1.3, Dir 4.11 | nullref | 7 |
| Buffer bounds | ARR30-C, ARR38-C, STR31-C | 18.1, 21.17, 21.18 | invptr, libptr | |
| Use after free / double free | MEM30-C | 22.2 | accfree, dblfree | 3 |
| Leaks | MEM31-C, FIO42-C | 22.1 | fileclose | |
| Allocation size | MEM35-C, INT30-C | Dir 4.12, 21.3 | insufmem | 3 |
| Signed overflow | INT32-C | 1.3, 12.4 | intoflow | |
| Conversions | INT31-C, FLP34-C | 10.1-10.8 | | |
| Shifts | INT34-C | 12.2 | | |
| Division | INT33-C | 1.3 | diverr | |
| Uninitialized data | EXP33-C | 9.1 | uninitref | |
| Evaluation order | EXP30-C | 13.2-13.5 | | |
| Aliasing | EXP39-C | 11.3 | ptrcomp | |
| Strings | STR30-32-C | 7.4, 21.14 | strmod, nonnullcs, taintstrcpy | |
| ctype | STR37-C | 21.13 | chrsgnext | |
| Format strings | FIO30-C, FIO47-C | 1.3 | usrfmt, invfmtstr | |
| errno | ERR30-C, ERR32-C | 22.8-22.10 | inverrno | |
| Library errors | ERR33-C | Dir 4.7, 17.7 | liberr | 7 |
| Reserved names | DCL37-C | 21.1, 21.2 | resident | |
| Declarations | DCL31-C, DCL40-C | 8.1-8.8, 17.3 | funcdecl, argcomp | |
| Macros | PRE31-C, PRE32-C | Dir 4.9, 20.x | | 8 |
| Control flow | MSC37-C | 15.x, 16.x, 17.2 | swtchdflt | 1, 2 |
| Return values | MSC37-C | 17.4, 17.7 | liberr | 7 |
| Signals | SIG30-35-C | 21.5 | asyncsig, accsig, sigcall | |
| Files | FIO3x-4x-C | 22.3-22.7 | filecpy, ioileave, xfilepos | |
| Environment | ENV30-34-C | 21.8, 21.19, 21.20 | syscall, libmod, libuse | |
| Assertions | | | | 5 |
| Scope | DCL30-C | 8.7, 8.9, 18.6 | addrescape | 6 |
| Warnings and analysis | MSC40-C | 1.1, Dir 2.1 | | 10 |
