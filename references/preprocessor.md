# Preprocessor

Read this when writing or reviewing macros, include guards, or any `#if`.
House macro *style* rules are in `style.md` section 8; this file covers
the mechanics and the traps.

## Contents
1. Include files and guards
2. Object-like macros (constants)
3. Function-like macros: hygiene checklist
4. Statement macros and the sanctioned control-flow family
5. Stringizing and token pasting
6. Conditional compilation
7. Compile-time assertions in C90
8. Things that are undefined or not C90

---

## 1. Include files and guards

```c
#ifndef STRBUF_H
#define STRBUF_H

/* ... */
#endif /* STRBUF_H */
```

* Every header has a guard as its first and last directives (MISRA Dir
  4.10). Guard name = file name upper-cased, `.` → `_`. Never start it with
  `_` (reserved). `#pragma once` is not standard.
* `#include` lines come first in the file, before any code
  (MISRA 20.1). Standard headers with `<...>`, project headers with
  `"..."`. Header names are plain file names: no `'`, `"`, `\`, `/*` in
  them (MISRA 20.2), no computed names (MISRA 20.3).
* Never include a `.c` file. Never include a standard header inside a
  function or a declaration (undefined, C90 7.1.2).
* Each header includes what *it* needs and nothing else; it compiles on
  its own.
* Use `/` as the directory separator in `#include "dir/file.h"` (the
  mapping is implementation-defined, but `/` is the most widely supported;
  avoid directories in include names when you can and pass `-I`).
* C90 guarantees only 8 levels of `#include` nesting.

## 2. Object-like macros (constants)

```c
#define STRBUF_MAX_CAPACITY ((size_t) 1048576u)
#define PARSER_MAX_DEPTH    16u
```

* Parenthesize any expression (`((size_t) 64u)`), give constants a suffix
  that fixes their type.
* Related integer constants: an `enum` gives names visible in the
  debugger and works in `switch` with `-Wswitch-enum`.
* `static const int x = 4;` is **not** a constant expression in C90: it
  cannot size an array or be a `case` label.
* Never `#define` a keyword, a standard library name, or a reserved name
  (MISRA 20.4, 21.1). Never redefine or `#undef` a macro (MISRA 20.5).

## 3. Function-like macros: hygiene checklist

Every function-like macro must pass all of these:

1. **Every parameter use is parenthesized**: `(x)` (MISRA 20.7; CERT
   PRE01-C rec.). Exception: operands of `#` and `##`.
2. **The whole expansion is parenthesized** if it is an expression
   (CERT PRE02-C rec.).
3. **Each parameter is evaluated exactly once**, or the macro is
   documented as evaluating it several times and never given an argument
   with side effects (CERT PRE31-C). A `MAX(a, b)` macro written as
   `((a) > (b) ? (a) : (b))` evaluates the winner twice, so `MAX(i++, j)`
   is a bug. Prefer a static function for anything computational.
4. **No hidden references to caller variables**, except the documented
   `res` used by the `result.h` family.
5. **No trailing semicolon in the definition**; the caller writes it.
6. **Statement macros use `do { ... } while (0)`** (section 4).
7. **No directives inside macro arguments** (`#if` inside `REQUIRE (...)`)
   (CERT PRE32-C, MISRA 20.6): undefined in C90.
8. **No empty arguments** (undefined in C90) and **no variadic macros**
   (C99).
9. **Temporaries only inside the macro's own block**, named with a
   trailing `_` (`style.md` section 8 rule 4).

Linter rules L044 (unparenthesized parameter) and L045 (multi-statement
macro without `do { } while (0)`) check the mechanical parts.

## 4. Statement macros and the sanctioned control-flow family

Why `do { } while (0)`: a macro that expands to two statements breaks
under an unbraced `if` (house style always braces, but macros must work
in any code), and `{ ... }` alone breaks `if (x) MACRO(); else ...`
because of the semicolon. `do { ... } while (0)` is a single statement
that requires the semicolon.

The `result.h` macros are the only ones allowed to declare or refer to
the caller's `res`, and three of them are the only macros allowed to
transfer control: `LEAVE` and `LEAVE_RESULT` (`goto leave`) and
`FUNCTION_LEAVE` (`return (res)`). The contract macros in `debug.h`
contain an `if` that calls the failure handler, nothing more. No macro
hides a condition the function decides on. New macros must not jump,
return, `break` or `continue` out of their expansion.

## 5. Stringizing and token pasting

* `#x` turns an argument into a string literal (used by the contracts in
  `debug.h` and the `EXPECT` family); `a##b` glues tokens (used by
  `PORT_STATIC_ASSERT`).
* Order of evaluation of several `#`/`##` in one replacement is
  unspecified (6.8.3.2): never `#` and `##` on the same parameter
  (MISRA 20.11), and a parameter used with `#`/`##` that also needs macro
  expansion must go through an extra macro level (MISRA 20.12).
* `##` must produce a valid token (undefined otherwise).
* Outside the house infrastructure macros these operators are rare and
  need a comment (MISRA 20.10, advisory).

## 6. Conditional compilation

* `#if` and `#elif` conditions evaluate to 0 or 1 explicitly
  (MISRA 20.8); every identifier in them is defined or tested with
  `defined(...)` first (MISRA 20.9; `-Wundef`). An undefined identifier in
  `#if` silently becomes 0.
* Write `defined(NAME)` literally; generating `defined` from a macro
  expansion is undefined.
* `#if` arithmetic uses `long`/`unsigned long` in C90: no constants
  beyond `LONG_MAX`, no `sizeof`, no casts, no enum constants.
* `#else`/`#elif`/`#endif` live in the same file as their `#if`
  (MISRA 20.14). Comment every `#endif` with its condition when the block
  is longer than a few lines.
* Keep conditional compilation out of ordinary `.c` files ("#ifdef
  Considered Harmful"): one platform header or platform module holds the
  variations behind a common interface; the build mode (`BUILD_DEBUG`) and
  `PORT_HAVE_INT64` are the expected exceptions.
* Never use `#if 0` to keep dead code (MISRA Dir 4.4); delete it.
* A line starting with `#` must be a valid directive (MISRA 20.13); no
  `#warning` (C23/extension); `#error` is C90 and good for platform checks.
* `#pragma` behavior is implementation-defined and unknown pragmas are
  ignored (C90): none in portable code.

## 7. Compile-time assertions in C90

C90 has no `_Static_assert`. `port.h` provides:

```c
#define PORT_STATIC_ASSERT(name, cond) \
        typedef char port_static_assert_ ## name[(cond) ? 1 : -1]

PORT_STATIC_ASSERT (header_is_8_bytes, sizeof(wire_header_t) == 8u);
```

A false condition declares an array of size -1, which every C90 compiler
must reject. Use at file scope; `name` must be unique in the file. In
`#if`, use `#error` instead:

```c
#if CHAR_BIT != 8
#error "this module needs 8-bit bytes"
#endif /* if CHAR_BIT != 8 */
```

## 8. Undefined or not C90 (quick list)

| Construct | Status |
|---|---|
| `#define __LINE__`, `#undef __FILE__` (and `__DATE__`, `__TIME__`, `__STDC__`, `defined`) | undefined |
| Empty macro argument `M(,x)` | undefined in C90 (legal in C99) |
| Directive inside macro arguments | undefined |
| `##` producing an invalid token | undefined |
| `__VA_ARGS__`, `__VA_OPT__` | C99, C23 |
| `_Pragma`, `#pragma once`, `#warning`, `#elifdef`, `#embed`, `__has_include` | not C90 |
| `__func__`, `__STDC_VERSION__` (absent under strict C90) | not C90 |
| `//` comments, also inside `#if 0` blocks | not C90 (still tokenized) |
| Macro name beginning with `_` + uppercase or `__` | reserved |
| A function-like macro invoked with the wrong number of arguments | constraint violation |
