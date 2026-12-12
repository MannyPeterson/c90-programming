# Undefined, unspecified and implementation-defined behavior in C90

Read this when writing anything non-trivial, and during every review.
Undefined behavior (UB) is the root of most C security bugs: the compiler
may assume it never happens and optimize on that assumption, so "it works
on my machine" proves nothing.

Built from the C90 portability appendix (ANSI X3.159-1989 Appendix A.6 /
ISO 9899:1990 Annex G), restated and grouped by what you are doing.
Clause numbers are ISO 9899:1990. Cross-references: CERT C rule IDs,
MISRA C:2012 rule numbers, ISO/IEC TS 17961 rule tags in brackets.

## Contents
1. The three categories and the policy for each
2. Undefined behavior, grouped, with the house defense
3. Unspecified behavior that bites
4. Implementation-defined behavior this code base depends on
5. Spotting UB in review: the questions to ask of every line

---

## 1. Categories and policy

| Category | Meaning | Policy |
|---|---|---|
| **Undefined** | The standard imposes no requirements at all. | Never. Not even "known to work on our compiler". Every path that could reach UB gets a check first (MISRA 1.3). |
| **Unspecified** | Several outcomes are allowed; the implementation need not say which, and may choose differently each time. | Code must be correct under *every* allowed outcome (MISRA 13.2 for evaluation order). |
| **Implementation-defined** | Unspecified, but the implementation must document its choice. | Avoid. Where unavoidable, depend on it in one place, state the dependency in `port.h`, and check it at compile time (MISRA Dir 1.1). |
| **Locale-specific** | Depends on the current locale. | Libraries never call `setlocale`; do not rely on `isalpha` etc. for protocol parsing (write explicit range tests over the basic character set instead). |

## 2. Undefined behavior, grouped

### 2.1 Source text and preprocessing
| UB | Defense |
|---|---|
| Non-empty source file not ending in a newline, or ending in a backslash-newline or inside a comment/token (5.1.1.2) | Linter rule L046; editors configured to add the final newline |
| Character outside the source character set outside comments/strings (5.2.1) | ASCII-only source files; no `$`, `@`, backquote in code |
| Unmatched `'` or `"` on a logical line (6.1) | Compiler catches it |
| `/*`, `'`, `"`, `\` inside a `<...>` header name, or `'`, `\`, `/*` inside a `"..."` header name (6.1.7) | Plain file names only (MISRA 20.2) |
| `defined` produced by macro expansion inside `#if` (6.8.1) | Write `defined(X)` literally, never inside a macro body (MISRA 1.3) |
| `#include` that does not match `<...>` or `"..."` after expansion (6.8.2) | Never compute header names (MISRA 20.3) |
| A macro argument with no tokens (6.8.3) | Never pass an empty argument |
| Directive-like tokens inside macro arguments (6.8.3) | No `#if` inside a macro call (CERT PRE32-C, MISRA 20.6) |
| `##` producing an invalid token (6.8.3.3) | Use `##` only to glue identifiers (MISRA 20.10 advisory: rare) |
| `#line` not matching its forms (6.8.4) | Do not use `#line` |
| `#define`/`#undef` of `defined`, `__LINE__`, `__FILE__`, `__DATE__`, `__TIME__`, `__STDC__` (6.8.8) | Never (MISRA 21.1) |
| Including a standard header inside a declaration, after using something it declares, or while a keyword is `#define`d (7.1.2) | Includes at the top of the file only, before any code (MISRA 20.1); never `#define` a keyword (MISRA 20.4) |
| Suppressing a library macro (`errno`, `assert`, `setjmp`, `va_*`) to reach a function (7.1.3, 7.2, 7.6, 7.8) | Never `#undef` or parenthesize these |

### 2.2 Identifiers, declarations, linkage
| UB | Defense |
|---|---|
| Two names meant to be the same entity differing only past the significant length (6.1.2) | Names under 31 characters; distinct in the first 31 (MISRA 5.1-5.5) |
| Same identifier with internal and external linkage in one unit (6.1.2.2) | Every file-scope object/function is either `static` everywhere it is declared or `extern` via one header (CERT DCL36-C, MISRA 8.8) |
| External identifier used without exactly one definition in the program (6.1.2.2) | Declare in one header, define in one `.c` (MISRA 8.5, 8.6) |
| Two incompatible declarations of the same object/function (6.1.2.6) | Declarations only in headers; the defining `.c` includes its own header so the compiler compares them (CERT DCL40-C, MISRA 8.3, 8.4) [funcdecl] |
| Declaring or defining a reserved identifier: anything starting `__` or `_` + uppercase anywhere; anything starting `_` at file scope; any standard library name with external linkage (7.1.3) | Linter rule L013 (CERT DCL37-C, MISRA 21.1, 21.2) [resident] |
| Object with no linkage and incomplete type after its declarator (6.5) | Compiler catches most |
| Function declared at block scope with a storage class other than `extern` (6.5.1) | Never declare functions inside functions |
| Bit-field of type other than `int`, `signed int`, `unsigned int` (6.5.2.1) | Only `unsigned int` bit-fields (MISRA 6.1, 6.2); better, masks and shifts on `uint32_t` |
| Tentative definition of an internal-linkage object with incomplete type (6.7.2) | Always give the size |
| Variadic function defined without `...` in its parameter list, or called without a prototype ending in `...` (6.3.2.2, 6.7.1) | Prototypes always in scope (`-Wmissing-prototypes`) |

### 2.3 Objects, lifetime, initialization
| UB | Defense |
|---|---|
| Using a pointer to an automatic object after its block ends (6.1.2.4) | Never return or store the address of a local (CERT DCL30-C, MISRA 18.6) [addrescape] |
| Reading an uninitialized automatic object (6.5.7) | House rule: every variable initialized at its declaration (CERT EXP33-C, MISRA 9.1) [uninitref] |
| Using an lvalue of incomplete type for its value (6.2.2.1) | Compiler catches most |
| Using the value of a `void` expression (6.2.2.2) | Compiler catches it |
| Non-brace-enclosed initializer for an aggregate (6.5.7) | Always brace aggregate initializers fully (MISRA 9.2) |
| Modifying a string literal (6.1.4) | `const char *` for literals, `-Wwrite-strings` (CERT STR30-C, MISRA 7.4) [strmod] |
| Adjacent narrow and wide string literal tokens (6.1.4) | Never mix `"a" L"b"` |
| Modifying a `const` object through a non-`const` lvalue (6.5.3) | Never cast away `const` (CERT EXP40-C, MISRA 11.8) |
| Accessing a `volatile` object through a non-`volatile` lvalue (6.5.3) | Never cast away `volatile` (CERT EXP32-C, MISRA 11.8) |

### 2.4 Arithmetic and conversions
| UB | Defense |
|---|---|
| Signed integer overflow in any operator, including `++`, `*`, unary `-` of the most negative value, `abs(INT_MIN)` (6.3, 7.10.6) | Range-check before the operation (CERT INT32-C, MISRA 1.3) [intoflow]. Patterns in `integers-and-floats.md` |
| Division or remainder by zero (6.3.5) | Check the divisor first (CERT INT33-C) [diverr]. Also `INT_MIN / -1` overflows |
| Shift count negative or >= the width of the promoted left operand (6.3.7) | Check `0 <= n < width` (CERT INT34-C, MISRA 12.2) |
| Left shift of a signed value: C90 makes bitwise operations on signed integers implementation-defined, and a result out of range is undefined (6.3); C99 made shifting a negative value undefined outright | Shift unsigned operands only (MISRA 10.1) |
| Conversion of a value that cannot be represented when the target is a floating type, or float to integer out of range (6.2.1.3, 6.2.1.4) | Range-check before converting (CERT FLP34-C, FLP36-C) |
| Integer to shorter *signed* type that cannot hold the value: implementation-defined, not UB, but treat it the same (6.2.1.2) | Range-check before narrowing (CERT INT31-C, MISRA 10.3) |
| `atoi`/`atol`/`atof` on a value that does not fit (7.10.1) | Banned; use `strtol`/`strtoul`/`strtod` with full error checks (CERT ERR34-C wiki, MISRA 21.7) |
| `abs`, `labs`, `div`, `ldiv` result not representable (7.10.6) | Check for `INT_MIN`/`LONG_MIN` first |

### 2.5 Expressions and evaluation order
| UB | Defense |
|---|---|
| Modifying an object twice, or modifying and reading it (other than to compute the new value), between sequence points: `i = i++`, `a[i] = i++`, `f(i++, i)` (6.3) | One side effect per full expression; `++`/`--` alone on their own line (CERT EXP30-C, MISRA 13.2, 13.3) |
| Accessing an object through an lvalue of an incompatible type ("strict aliasing"), other than through a character type (6.3) | Never cast between unrelated object pointer types; copy bytes with `memcpy` (CERT EXP39-C, MISRA 11.3) [ptrcomp] |
| Calling a function through a pointer of incompatible type (6.3.4) | Never cast function pointers (MISRA 11.1) |
| Converting between function pointers and object pointers (6.3.4) | Never; not even `void *` holds a function pointer portably |
| Casting a pointer to a non-scalar type (6.3.4) | Compiler catches it |
| Argument to a function is a `void` expression (6.3.2.2) | Compiler catches it |
| Calling without a prototype with mismatched argument count or promoted types; calling with a prototype a function defined with an incompatible type (6.3.2.2) | Prototypes always visible (MISRA 8.2, 17.3; CERT EXP37-C) [argcomp] |
| Returning from a non-void function without a value when the caller uses it (6.6.6.4) | House pattern: single `FUNCTION_LEAVE` (CERT MSC37-C, MISRA 17.4) |
| Assigning an object to an overlapping object, other than exactly the same object (6.3.16.1) | No `*p = *q` when the objects might partially overlap (MISRA 19.1) |

### 2.6 Pointers and arrays
| UB | Defense |
|---|---|
| Out-of-bounds subscript, null pointer dereference, dereferencing a pointer to a dead object (6.3.3.2) | Check indexes against lengths, check pointers for NULL at every public entry (CERT ARR30-C, EXP34-C, MISRA 18.1) [invptr] [nullref] |
| Pointer arithmetic that leaves the array (more than one past the end) or uses a non-array object (6.3.6) | Compute with indexes and check them; form pointers only from in-range indexes (CERT ARR30-C, ARR37-C, MISRA 18.1, 18.4) |
| Subtracting pointers into different arrays (6.3.6) | Only within one array (CERT ARR36-C, MISRA 18.2) [ptrobj] |
| Relational comparison (`<`, `>`, `<=`, `>=`) of pointers into different objects (6.3.8) | Only within one array/object; equality (`==`, `!=`) is always fine (MISRA 18.3). To test "does p point into buf", compare with `==` in a loop or keep indexes |
| Using a pointer after `free` or after a `realloc` moved the block (7.10.3) | NULL the handle on free (`mem_free` does); never keep copies across a free (CERT MEM30-C) [accfree] |
| `free`/`realloc` of a pointer not from `malloc`/`calloc`/`realloc`, or freeing twice (7.10.3) | All heap through `mem.c`; one owner per block (CERT MEM34-C, MISRA 22.2) [xfree] [dblfree] |
| `memcpy`/`strcpy`/etc. with overlapping source and destination (7.11.2) | `memmove` when overlap is possible |
| A copying or concatenation function writing past the destination (7.11.2, 7.11.3) | Length checks before every copy (CERT STR31-C, ARR38-C, MISRA 21.17, 21.18) [libptr] |
| `offsetof` with an invalid member or a bit-field (7.1.6) | Only named non-bit-field members |

### 2.7 Library calls
| UB | Defense |
|---|---|
| A library function given an invalid argument (null pointer, out-of-range value) unless the function says otherwise (7.1.6) | Validate before calling (MISRA Dir 4.11) |
| `<ctype.h>` function given a value that is not `EOF` and not representable as `unsigned char` (7.3) | Cast plain `char` to `unsigned char` first (CERT STR37-C, MISRA 21.13) [chrsgnext] |
| `setjmp` used outside the permitted contexts; non-volatile locals read after `longjmp`; `longjmp` from a nested signal handler (7.6) | `<setjmp.h>` banned |
| Signal handler that calls library functions other than `signal`, or touches static data other than writing a `volatile sig_atomic_t` (7.7.1.1) | Handlers only set a `volatile sig_atomic_t` flag (CERT SIG30-C, SIG31-C) [asyncsig] [accsig] |
| `va_arg` with no next argument, or with the wrong type; `va_end` missing; reusing a `va_list` after passing it to another function (7.8) | `<stdarg.h>` only in audited wrappers (CERT MSC39-C, MISRA 17.1) |
| `fflush` on an input stream (7.9.5.2) | Never `fflush(stdin)` |
| Switching between input and output on an update stream without `fflush`/`fseek`/`fsetpos`/`rewind` between (7.9.5.3) | Always position between direction changes (CERT FIO39-C) [ioileave] |
| printf/scanf format not matching the arguments, invalid conversions, or a single conversion over 509 characters (7.9.6) | Literal format strings only; check every conversion's argument type (CERT FIO47-C, FIO30-C) [invfmtstr] [usrfmt] |
| scanf result that does not fit the target (7.9.6.2) | Banned (`scanf` family); use `fgets` + `strtol` |
| `%p` in `scanf` given a value not printed earlier in the same run (7.9.6.2) | Never scan pointers |
| More than one call to `exit` (for example from an `atexit` handler) (7.10.4.3) | Library code never calls `exit` (CERT ENV32-C) |
| Changing `LC_CTYPE` without resetting multibyte shift state (7.10.7) | Libraries never change the locale |
| `strftime` with an invalid conversion (7.12.3.5) | Literal formats only |

## 3. Unspecified behavior that bites

* **Order of evaluation of operands and of function arguments** (6.3,
  6.3.2.2): `f(a(), b())` may call `b` first. Never let two operands or
  arguments have side effects that interact; call into locals first.
* **Order of evaluation of `#` and `##`** in one macro (6.8.3.2): never
  use both on one parameter (MISRA 20.11, 20.12).
* **Layout of struct padding and bit-fields** (6.5.2.1): never `memcmp`
  structs (CERT EXP42-C) [padcomp]; never `fwrite` a struct as a file or
  wire format; serialize field by field.
* **Value of padding bytes and of unused bits**: a struct copy may leak
  stale bytes across a trust boundary (CERT DCL39-C). `memset` the whole
  struct to 0 before filling it when it will be written out.
* **Whether `errno`, `setjmp`, `va_end` are macros or identifiers**: only
  use them as documented.
* **Order and contiguity of separate `malloc` blocks** (7.10.3): never
  compare or subtract pointers from different allocations.
* **Which equal element `bsearch` returns; order of equal elements after
  `qsort`** (7.10.5): `qsort` is not stable; add a tie-break key.
* **`ftell` value for text streams**: only usable with `fseek(..., SEEK_SET)`
  on the same stream.
* **Representation of floating types**: never compare floats by their
  bytes (CERT FLP37-C).

## 4. Implementation-defined behavior this code base depends on

Stated and checked in `port.h`. Any new dependency must be added there.

| Dependency | Check |
|---|---|
| `CHAR_BIT == 8` | `#if CHAR_BIT != 8 #error` |
| Two's complement signed integers | `#if (-1 & 3) != 3 #error` |
| `int` is at least 32 bits (opt out per module with `PORT_ALLOW_16BIT_INT` after review) | `#if INT_MAX < 2147483647 #error` |
| At least 31 significant, case-sensitive characters in external names | Stated in the project README; required by every linker in use |

Implementation-defined behavior the code must *not* depend on (write code
that works either way):

* Whether plain `char` is signed (`-fsigned-char`/`-funsigned-char` both
  pass the tests).
* Result of `/` and `%` with a negative operand.
* Right shift of a negative value.
* Conversion of an out-of-range value to a signed type.
* Whether plain `int` bit-fields are signed; bit-field allocation order.
* `malloc(0)`, `calloc(0, n)`, `realloc(p, 0)` (`mem.c` rejects size 0).
* Size and alignment of types other than the fixed-width ones; struct
  padding; enum's underlying type.
* Pointer-to-integer conversion results (CERT INT36-C, MISRA 11.4).
* Whether a text file's last line needs a newline; trailing spaces in text
  files; NUL padding of binary files.
* File name syntax; whether `remove` works on an open file; what `rename`
  does when the target exists (call `remove` first and handle errors).
* Messages from `strerror`/`perror`; `system`; `getenv` names; signal sets.
* What `volatile` access means to the hardware.
* Values returned by math functions on domain errors; whether underflow
  sets `ERANGE`; `fmod(x, 0)`.

## 5. Spotting UB in review: ask of every line

1. Can any signed operation here overflow? (`+ - * ++ -- <<`, unary `-`,
   `abs`, `/` by `-1`.)
2. Can any divisor or modulus be zero?
3. Can any shift count be negative or too large for the *promoted* type?
4. Can any index be out of bounds, or any pointer leave its array?
5. Can any pointer be NULL, dangling, or freed here?
6. Is any object read before it is written?
7. Does any object get two side effects (or a side effect and a read) in
   one expression?
8. Is any object accessed through a pointer of a different type (other
   than `unsigned char *`)?
9. Does any conversion narrow a value or change its sign without a range
   check?
10. Does any library call get an argument outside its domain (NULL,
    overlapping buffers, non-`unsigned char` to `<ctype.h>`, unterminated
    string, mismatched format)?
11. Do any two pointers being subtracted or compared with `<`/`>` belong
    to different objects?
12. Is a `const` or `volatile` qualifier cast away anywhere?

Any "yes" or "I can't tell" is a finding.
