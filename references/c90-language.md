# C90: exactly which language

Read this when deciding whether a construct, header, library function or
printf format is allowed, or when a reviewer needs to say *why* something
is not C90.

## Contents
1. What "C90" means here
2. The one exception: `<stdint.h>` types
3. Clause numbering (ANSI vs ISO)
4. Keywords and headers
5. Features that are NOT C90 (with the C90 replacement)
6. C90 rules that surprise people who learned C99 or later
7. Translation limits (what a C90 compiler must accept)
8. printf/scanf in C90
9. Predefined macros
10. Compiler switches that enforce C90

---

## 1. What "C90" means here

* **ISO/IEC 9899:1990**, which is the same language as **ANSI X3.159-1989**
  ("C89"; adopted for US federal use as FIPS PUB 160). Only the clause
  numbering differs (section 3).
* Plus **Technical Corrigendum 1 (1994)** and **Technical Corrigendum 2
  (1996)**, which fix wording without adding features. Examples from TC1:
  a translation unit that is both a constraint violation and undefined
  must still be diagnosed; static objects with no initializer are set to
  null pointers / zero *recursively, member by member*; aliasing is
  defined in terms of *compatible* types.
* **Not** Amendment 1 (1995, "C95"): no `<wchar.h>`, `<wctype.h>`,
  `<iso646.h>`, no digraphs (`<:` `:>` `<%` `%>` `%:`). The wide-character
  pieces that *are* C90 live in `<stdlib.h>`/`<stddef.h>`: `wchar_t`,
  `mblen`, `mbtowc`, `wctomb`, `mbstowcs`, `wcstombs`, `MB_CUR_MAX`, `L'x'`,
  `L"..."`.
* The goal is a **strictly conforming** program as far as possible: one
  that uses only features the standard specifies and does not depend on
  unspecified, undefined or implementation-defined behavior. Where the
  code *must* depend on implementation-defined behavior (8-bit bytes, two's
  complement, int width), the dependency is stated once in `port.h` and
  checked at compile time (MISRA C Dir 1.1).
* No compiler extensions of any kind in the source: no `__attribute__`,
  `__builtin_*`, `__extension__`, `asm`, `typeof`, statement expressions,
  zero-length arrays, case ranges, `$` in identifiers, `#pragma once`,
  `__declspec`, `__int64`. Compiler *switches* (warnings, sanitizers,
  optimization) are fine: they do not change the source.

## 2. The one exception: `<stdint.h>` types

Allowed: the exact-width types `int8_t`, `int16_t`, `int32_t`, `int64_t`,
`uint8_t`, `uint16_t`, `uint32_t`, `uint64_t`.

Not allowed (they are other C99 features from the same header):
`int_least*_t`, `int_fast*_t`, `intptr_t`, `uintptr_t`, `intmax_t`, the
limit macros (`INT32_MAX`, `SIZE_MAX`, ...), the constant macros
(`INT32_C`, `UINT64_C`), and all of `<inttypes.h>` (`PRId64` etc.).

How:
* Include `port.h`, never `<stdint.h>` directly. `port.h` includes
  `<stdint.h>`, or derives the types from `<limits.h>` when the toolchain
  has no `<stdint.h>` (`-DPORT_NO_STDINT_H`).
* Limits come from `port.h`: `PORT_INT32_MAX`, `PORT_UINT32_MAX`,
  `PORT_SIZE_MAX`, etc. (`(size_t)-1` is the pure C90 way to write the
  largest `size_t`.)
* 64-bit types may not exist. C90 has no `long long`; on the derived path
  `int64_t` exists only where `long` is 64 bits. Guard every use with
  `#if defined(PORT_HAVE_INT64)` and provide a 32-bit path (or `#error` if
  the module truly cannot work without 64-bit arithmetic).
* Printing: C90 `printf` knows nothing about these types. Cast to `long`
  or `unsigned long` for `%ld`/`%lu` (exact for all 8-, 16- and 32-bit
  types because `long` is at least 32 bits). For 64-bit values, cast to
  `unsigned long` only when `ULONG_MAX` covers the range, otherwise format
  the digits yourself (divide by 10 into a buffer).
* Exact-width types are *still subject to integer promotion*: `uint8_t`
  and `uint16_t` operands become `int` before arithmetic. `uint16_t a, b;
  a * b` is signed `int` multiplication and can overflow (undefined) when
  `int` is 32 bits. Cast one operand to `uint32_t` first. See
  `integers-and-floats.md`.

## 3. Clause numbering (ANSI vs ISO)

The ANSI document and the ISO document have the same text with different
numbers. Cite ISO numbers in new writing; recognize both.

| Topic | ANSI X3.159-1989 / FIPS 160 | ISO/IEC 9899:1990 |
|---|---|---|
| Scope, references, definitions, compliance | 1.x | 1 - 4 |
| Environment (translation phases, limits, character sets) | 2.x | 5.x |
| Language (lexical, conversions, expressions, declarations, statements, preprocessor) | 3.x | 6.x |
| Library | 4.x | 7.x |

Rule of thumb: ISO number = ANSI number + 3 in the first component for
sections 2-4 (ANSI 3.3.6 additive operators = ISO 6.3.6; ANSI 4.9.6
formatted I/O = ISO 7.9.6). The ANSI document's Appendix A.6 (ISO Annex G)
lists every unspecified, undefined and implementation-defined behavior;
`undefined-behavior.md` is built from it.

C99 and later renumbered again (C99 6.5 is expressions). CERT C and MISRA
C:2012 cite C99/C11 numbering; translate when quoting C90.

## 4. Keywords and headers

The 32 C90 keywords:

```
auto      break     case      char      const     continue  default   do
double    else      enum      extern    float     for       goto      if
int       long      register  return    short     signed    sizeof    static
struct    switch    typedef   union     unsigned  void      volatile  while
```

Never use as identifiers words that later standards made keywords or
reserved, so the code still compiles as C99/C11/C23 or C++: `inline`,
`restrict`, `bool`, `true`, `false`, `alignas`, `alignof`, `static_assert`,
`thread_local`, `nullptr`, `typeof`, `constexpr`, `class`, `new`, `delete`,
`this`, `template`, `namespace`, `private`, `public`, `try`, `catch`,
`throw`, `operator`, `virtual`, `friend`, `mutable`, `explicit`.

The 15 C90 headers (the only standard headers, plus `<stdint.h>` via
`port.h`):

| Header | Notes for this code base |
|---|---|
| `<assert.h>` | Not used; `debug.h` provides `ASSERT` with house reporting. |
| `<ctype.h>` | Argument must be `EOF` or an `unsigned char` value. Results are locale-dependent. |
| `<errno.h>` | Only `EDOM`, `ERANGE` are standard. Set `errno = 0` before, test only after a failure indicator. |
| `<float.h>` | `DBL_EPSILON`, `DBL_MAX`, ... |
| `<limits.h>` | `CHAR_BIT`, `INT_MAX`, `LONG_MAX`, `UCHAR_MAX`, ... |
| `<locale.h>` | Avoid in libraries; `setlocale` changes global behavior. |
| `<math.h>` | Domain/range errors via `errno`; check inputs instead. No `isnan`, `NAN`, `INFINITY` (C99). |
| `<setjmp.h>` | Banned (bypasses cleanup; MISRA 21.4). |
| `<signal.h>` | Isolate in one platform module if needed at all (MISRA 21.5). |
| `<stdarg.h>` | Only in thin, audited wrappers (MISRA 17.1). |
| `<stddef.h>` | `size_t`, `ptrdiff_t`, `NULL`, `offsetof`, `wchar_t`. |
| `<stdio.h>` | Allowed; see `strings-and-io.md` for the dangerous parts. |
| `<stdlib.h>` | Heap only through `mem.c`; no `atoi`/`atol`/`atof`/`rand`/`system`. |
| `<string.h>` | Length-checked use only; see `strings-and-io.md`. |
| `<time.h>` | `localtime`/`gmtime`/`ctime`/`asctime` return shared static data. |

## 5. Features that are NOT C90 (with the C90 replacement)

| Not C90 (from) | Use instead |
|---|---|
| `//` comments (C99) | `/* */` only |
| Declarations after statements; declarations in `for (int i...)` (C99) | All declarations at the top of the function (house rule: top of the function, not merely top of a block) |
| `long long`, `%lld`, `LL` suffix (C99) | `int64_t` behind `PORT_HAVE_INT64`; see section 2 |
| `inline` (C99) | A `static` function; trust the optimizer. A macro only where the house macro rules allow it |
| `restrict` (C99) | Document the no-alias contract; use `memmove` when overlap is possible |
| `_Bool`, `<stdbool.h>`, `bool`/`true`/`false` (C99) | `int` holding 0 or 1. Never name anything `bool`, `true`, `false` |
| Variable length arrays (C99) | Fixed maximum size with a range check, or heap through `mem.c` |
| Flexible array member `type data[];` (C99) | Separate allocation for the data (see `strbuf.c`). The pre-C99 "struct hack" (`data[1]` over-allocated) is undefined behavior; do not use it |
| Designated initializers `{ .x = 1 }`, `[3] = 5` (C99) | Positional initializers with a comment per member, or assignment statements |
| Compound literals `(struct p){1, 2}` (C99) | A named, initialized variable |
| Non-constant initializers for aggregates with automatic storage, e.g. `int a[2] = { x, y };` (C99) | Initialize with constants, then assign |
| Variadic macros, `__VA_ARGS__` (C99) | A function taking `va_list` in an audited wrapper, or fixed-arity macros |
| Empty macro arguments (C99) | Never pass an empty argument (undefined in C90) |
| `__func__` (C99) | `__FILE__` and `__LINE__` |
| `snprintf`, `vsnprintf`, `va_copy` (C99) | Compute the maximum output length from the format, use a buffer that size, and check `sprintf`'s result is in range; better, build output piecewise. (`sprintf` is still flagged by the linter: justify every use) |
| `isnan`, `isinf`, `NAN`, `INFINITY`, `fpclassify` (C99) | `x != x` is true only for NaN (needs IEEE semantics; document the assumption); compare against `DBL_MAX` for infinity |
| `%zu`, `%td`, `%jd`, `%hhd`, `%a` (C99) | Cast to `unsigned long`/`long` and use `%lu`/`%ld` |
| `%lf` in **printf** (C99) | `%f` (float arguments are promoted to double; `l` with `f` is undefined in C90 printf). `%lf` is correct in **scanf** |
| Hexadecimal floating constants `0x1p-3` (C99) | Decimal constants |
| Universal character names `é` (C99) | Escape sequences of the execution character set, or data files |
| Trailing comma in an `enum` list (C99) | No comma after the last enumerator |
| `_Pragma` (C99), `#pragma once` (extension) | Include guards |
| `main` without `return` meaning success (C99) | `main` must `return` explicitly (house rule makes this automatic) |
| Implicit `int`, implicit function declarations (legal in C90, removed in C99) | Banned: always declare the type, always have a prototype in scope (MISRA 8.1, 17.3) |
| `return;` in a non-void function (legal in C90, constraint in C99) | Banned |
| `static`/qualifiers inside `[ ]` of array parameters (C99) | Plain pointer parameter plus a length parameter |
| `_Static_assert`, `_Alignas`, `_Generic`, `_Noreturn`, threads, atomics (C11) | `PORT_STATIC_ASSERT`; none of the others |

## 6. C90 rules that surprise people who learned C99 or later

* **Integer division of negative numbers is implementation-defined in
  C90.** `-7 / 2` may be `-3` or `-4` and `-7 % 2` may be `-1` or `1`
  (only `(a/b)*b + a%b == a` is guaranteed). C99 fixed truncation toward
  zero. Never divide or take `%` of a negative value; work in unsigned or
  make operands non-negative first. (`div()`/`ldiv()` *are* defined to
  truncate toward zero in C90 and are an option.)
* **Bitwise operations on signed integers are implementation-defined**
  (including right shift of a negative value), and a left shift whose
  result does not fit is undefined; C99 made any left shift of a negative
  value undefined. Shift and mask only unsigned values.
* **Aggregate initializers must be constant expressions**, even for
  automatic variables (C90 6.5.7). `result_t r = { RESULT_ERR, __FILE__,
  __LINE__ };` is fine (all constant); `point_t p = { x, y };` is not.
* **Only 6 significant, possibly case-insensitive characters are
  guaranteed for external identifiers.** `strbuf_append` and
  `strbuf_appendf` are the same name to a minimal C90 linker. Every linker
  in use today supports long, case-sensitive names; this code base relies
  on at least 31 significant case-sensitive characters for external names
  and states that assumption in its documentation (MISRA C Dir 1.1, Rule
  5.1). Still: make external names differ within their first 31
  characters, and never rely on case alone to tell two names apart.
* **Internal identifiers and macro names: 31 significant characters.**
* **String literals are not `const char[]` in C, but modifying one is
  undefined.** Always use `const char *` for them (MISRA 7.4; compile with
  `-Wwrite-strings`).
* **`char` may be signed or unsigned.** See `portability.md`.
* **`size_t` is only guaranteed to be *some* unsigned integer type.** C90
  has no printf conversion for it. Print as `(unsigned long)` with `%lu`,
  but know that on 64-bit Windows `size_t` is 64 bits and `unsigned long`
  is 32, so sizes of 4 GiB and more would be truncated in the message.
  Where that matters, check `size <= ULONG_MAX` first or format the digits
  yourself.
* **A function declared with empty parentheses `int f();` has no
  prototype.** Calls are not checked. Always write `int f(void);`
  (`-Wstrict-prototypes`).
* **Old-style (K&R) definitions are legal C90 and banned here.** Use
  prototype syntax with named parameters (MISRA 8.2).
* **`static` objects with no initializer are zero, automatic ones are
  indeterminate.** House rule: initialize everything anyway.
* **Hexadecimal and octal escapes run until a non-digit**: `"\x41BC"` is
  one character, not `"A" "BC"`. Terminate them by string splitting:
  `"\x41" "BC"` (MISRA 4.1).
* **Trigraphs are always on in C90.** `"??!"` becomes `"|"`. Never write
  two question marks in a row in a string or comment; use `"?\?!"`.
* **The source file must end with a newline** (undefined otherwise; the
  linter checks).

## 7. Translation limits (what a C90 compiler must accept)

C90 5.2.4.1 (ANSI 2.2.4.1). Code that stays inside these compiles on any
conforming compiler; the house limits are tighter anyway.

| Limit | C90 minimum | House guidance |
|---|---|---|
| Nesting of compound/iteration/selection statements | 15 | Keep to 4 or less; extract functions |
| Nesting of conditional inclusion (`#if`) | 8 | 2 or less |
| Pointer/array/function declarators on one declaration | 12 | 2 levels of pointer at most (MISRA 18.5) |
| Parenthesized declarators in one full declarator | 31 | Use typedefs for function pointers |
| Parenthesized expressions in one full expression | 32 | Split long expressions |
| Significant characters, internal identifier or macro | 31 | Keep names under 31 characters |
| Significant characters, external identifier | 6 (monocase) | See section 6 |
| External identifiers in one translation unit | 511 | |
| Identifiers with block scope in one block | 127 | |
| Macros defined at once in one translation unit | 1024 | |
| Parameters in a function definition / arguments in a call | 31 | Keep to about 5; pass a struct |
| Parameters / arguments of a macro | 31 | |
| Characters in a logical source line | 509 | 80 columns (house) |
| Characters in a string literal after concatenation | 509 | Split long text into arrays of lines |
| Bytes in one object (hosted) | 32767 | Large tables: heap, or document the assumption |
| Nesting of `#include` | 8 | |
| `case` labels in one `switch` | 257 | |

## 8. printf/scanf in C90

Length modifiers that exist: `h` (short), `l` (long), `L` (long double).
Conversions: `d i o u x X f e E g G c s p n %`. Undefined in C90 (from the
portability appendix):

* `h` or `l` with anything but `d i n o u x X` in printf (so `%lf` in
  printf is undefined in C90), and `L` with anything but `e E f g G`.
* `#` flag with conversions other than `o x X e E f g G`; `0` flag with
  `c s p n`.
* Passing a struct or union (other than through `%s`/`%p`).
* **Any single conversion producing more than 509 characters.** Do not
  print huge strings through one `%s`; write them with `fputs` or
  `fwrite`.
* A mismatch between a conversion and its argument's type after default
  promotions. `size_t` with `%d` is a bug; cast explicitly.

`%n` writes through a pointer and is a classic exploit primitive (CERT
FIO30-C context): never use it. Never let data choose the format string:
`printf(msg)` is a vulnerability, `printf("%s", msg)` is not.

## 9. Predefined macros

C90 predefines exactly: `__LINE__`, `__FILE__`, `__DATE__`, `__TIME__`,
`__STDC__`. Redefining or `#undef`-ing them (or `defined`) is undefined.
`__STDC_VERSION__` appears with C95 (199409L) and C99 (199901L); under a
strict C90 compiler it is *not defined*, so `#if __STDC_VERSION__ >= ...`
must be written `#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= ...`
(or `-Wundef` will complain, rightly).

Compiler-identification macros (`__GNUC__`, `__clang__`, `_MSC_VER`) may
appear only inside `port.h` (or one similarly named platform header),
never in ordinary modules.

## 10. Compiler switches that enforce C90

| Compiler | Strict C90 | Notes |
|---|---|---|
| GCC | `-std=c90 -pedantic-errors` (`-ansi` is the same as `-std=c90`) | Full warning set in `build-and-tools.md` |
| Clang | `-std=c90 -pedantic-errors` | Same flags as GCC for the most part |
| MSVC | No C90 mode; `/Za` (disable extensions, deprecated), `/W4 /WX` | Compile here as a portability check, but rely on GCC/Clang for C90 enforcement |
| TinyCC | `-std=c90` is accepted but loosely enforced | Useful as a second, very different compiler |
| cproc, chibicc, lcc, pcc | Small independent compilers | Good "does it really compile elsewhere" tests |

`-std=c90 -pedantic-errors` turns C99-isms into errors, but it does not
catch reserved identifiers, banned functions, house-style breaches or most
undefined behavior. Run `scripts/c90check.sh` too.
