# Integers, conversions and floating point

Read this whenever code does arithmetic on sizes, counts, indexes,
lengths, offsets, bit patterns, or values from outside the program.
Integer errors are the most common route from "harmless bug" to
"exploitable overflow".

## Contents
1. Choosing types
2. Promotions and the usual arithmetic conversions (C90 rules)
3. Overflow: signed is undefined, unsigned wraps
4. Checked arithmetic patterns
5. Conversions and narrowing
6. Shifts and bit manipulation
7. Division and remainder
8. Constants and suffixes
9. Characters are small integers
10. Floating point
11. Printing integer types in C90

---

## 1. Choosing types

| Value | Type |
|---|---|
| Size of an object, length of a buffer, count of elements, array index | `size_t` |
| Value with an externally defined width (file format, protocol, register, hash) | `uint8_t` ... `uint64_t` / `int8_t` ... `int64_t` (via `port.h`) |
| Bit masks, flags | unsigned fixed-width (`uint32_t`) |
| Small counter or general arithmetic where negative values are meaningful | `long` or `int32_t` |
| Boolean | `int`, 0 or 1 |
| Character data | `char` for text, `unsigned char` for bytes and for `<ctype.h>` arguments |
| Result of `getc`/`fgetc`/`getchar` | `int` (it must hold `EOF` and every `unsigned char` value) |
| Difference of two pointers into one array | `ptrdiff_t` (prefer index arithmetic in `size_t`) |

Never use plain `char` for small numbers (its signedness varies). Avoid
`short` (promotes to `int` anyway). `int` is fine for small local values
inside the house assumption that `int` is at least 32 bits.

Don't mix signed and unsigned operands in one expression (MISRA 10.4).
When a comparison needs both, convert explicitly after checking the
signed value is non-negative.

## 2. Promotions and the usual arithmetic conversions

C90 uses **value-preserving** promotion (ISO 6.2.1.1, ANSI 3.2.1.1):

* **Integral promotion**: `char`, `signed char`, `unsigned char`, `short`,
  `unsigned short`, bit-fields, and `enum` values become `int` if `int` can
  represent every value of the original type, otherwise `unsigned int`.
  With 32-bit `int`, **`uint8_t` and `uint16_t` promote to signed `int`**.
* **Usual arithmetic conversions** (6.2.1.5), after promotion:
  1. If either operand is `long double`, `double`, `float`: convert to
     that floating type (highest wins).
  2. Else if either is `unsigned long`: both become `unsigned long`.
  3. Else if one is `long` and the other `unsigned int`: if `long` can
     represent every `unsigned int` value, both become `long`; otherwise
     both become `unsigned long`.
  4. Else if either is `long`: both `long`.
  5. Else if either is `unsigned int`: both `unsigned int`.
  6. Else both `int`.

Consequences that cause real bugs:

* `uint16_t a = 65535u, b = 65535u; uint32_t p = a * b;` is a **signed
  `int` multiplication** that overflows: undefined. Write
  `(uint32_t)a * (uint32_t)b`.
* `uint8_t x = 0x80u; (x << 24)` shifts a signed `int` into its sign bit.
  Write `((uint32_t)x << 24)`.
* `~u8` is a negative `int`: `(uint8_t)~u8` or mask with `0xFFu`.
* `if (-1 < 1u)` is **false**: `-1` converts to `UINT_MAX`. Compile with
  `-Wsign-compare` (in `-Wextra`) and never compare signed with unsigned.
* `for (i = n - 1u; i >= 0u; i--)` with an unsigned `i` never ends
  (`i >= 0u` is always true), and with a signed `i` it mixes signed and
  unsigned. Count down with an unsigned counter that stops at zero:
  `for (i = n; i > 0u; i--) { use (s[i - 1u]); }`.
* `sizeof` is `size_t`; `sizeof(x) - 1` is unsigned and wraps when
  `sizeof(x)` is 0 (cannot happen for objects, can for computed sizes).

MISRA's **essential type model** (Rules 10.1-10.8) formalizes these
dangers: keep operands of one operator in the same essential category
(signed, unsigned, floating, character, boolean, enum), don't assign to a
narrower type, don't cast a composite expression to a wider type
(`(uint32_t)(a * b)` widens *after* a 16-bit-promoted-to-int overflow;
cast the operands instead).

## 3. Overflow

* **Signed overflow is undefined** (6.3). Compilers delete checks written
  *after* the overflow: `if (a + b < a)` for signed `a`, `b` may be
  optimized to `if (b < 0)` or removed entirely. Always check **before**
  computing (CERT INT32-C) [intoflow].
* **Unsigned arithmetic wraps** modulo 2^N. Defined, but a wrapped size
  is still a bug, and the classic source of heap overflows:
  `malloc(count * size)` that wraps to a small number (CERT INT30-C,
  MEM35-C) [insufmem].

## 4. Checked arithmetic patterns

All checks happen before the operation. With `PORT_*` limits from
`port.h` (or `<limits.h>` for `int`/`long`).

**Unsigned (size_t) addition**: `a + b` overflows iff `b > MAX - a`.
```c
if (b > PORT_SIZE_MAX - a) {
  LEAVE (RESULT_ERR_OVERFLOW);
}

total = a + b;
```

**Unsigned multiplication**: `a * b` overflows iff `b != 0 && a > MAX / b`.
```c
if ((b != 0u) && (a > PORT_SIZE_MAX / b)) {
  LEAVE (RESULT_ERR_OVERFLOW);
}

total = a * b;
```

**Unsigned subtraction**: `a - b` wraps iff `b > a`.
```c
if (b > a) {
  LEAVE (RESULT_ERR_RANGE);
}

diff = a - b;
```

**Signed addition** (`long`):
```c
if (((b > 0L) && (a > LONG_MAX - b)) || ((b < 0L) && (a < LONG_MIN - b))) {
  LEAVE (RESULT_ERR_OVERFLOW);
}

sum = a + b;
```

**Signed subtraction**:
```c
if (((b < 0L) && (a > LONG_MAX + b)) || ((b > 0L) && (a < LONG_MIN + b))) {
  LEAVE (RESULT_ERR_OVERFLOW);
}

diff = a - b;
```

**Signed multiplication.** CERT INT32-C's four-case check divides
`LONG_MIN` by a signed value. In C90 the rounding of a negative quotient
is implementation-defined (section 7), and with floor rounding that check
lets one overflowing value through. Do the check on unsigned magnitudes,
where division is exact:

```c
/* Variables declared at the top of the function:
 *   unsigned long mag_a = 0UL, mag_b = 0UL, limit = 0UL;  */
mag_a = (a < 0L) ? (0UL - (unsigned long) a) : (unsigned long) a;
mag_b = (b < 0L) ? (0UL - (unsigned long) b) : (unsigned long) b;
limit = (unsigned long) LONG_MAX; /* positive result */

if ((a < 0L) != (b < 0L)) {
  limit = (unsigned long) LONG_MAX + 1UL; /* |LONG_MIN| (two's compl.) */
}

if ((mag_b != 0UL) && (mag_a > limit / mag_b)) {
  LEAVE (RESULT_ERR_OVERFLOW);
}

product = a * b;
```
(`(unsigned long)a` for negative `a` is defined: it wraps modulo
`ULONG_MAX + 1`, and `0UL - ` that gives the magnitude, even for
`LONG_MIN`. The `+ 1UL` relies on two's complement, which `port.h`
checks.)

**Signed negation and abs**: `-x` and `labs(x)` overflow when
`x == LONG_MIN`. **Signed division**: `LONG_MIN / -1L` overflows.

**Increment of a counter**: check `count >= LIMIT` and
`LEAVE (RESULT_ERR_LIMIT)` before `count++`. Every counter has a
documented maximum.

Wrap repeated checks in static helpers that return `result_t`
(`checked_add_size(a, b, &sum)`), like `checked_mul` in
`assets/templates/src/mem.c`.

**Array index from untrusted data**: check against the array length
before use, as an unsigned value:
```c
if (index >= PORT_COUNT_OF (table)) {
  LEAVE (RESULT_ERR_RANGE);
}
```
A signed index needs `index >= 0` too; prefer converting to `size_t`
only after that check.

## 5. Conversions and narrowing

* Converting to a narrower **unsigned** type keeps the low bits (defined)
  but loses data: check the range first if the value matters.
* Converting to a narrower **signed** type when the value does not fit
  is implementation-defined (6.2.1.2): check the range first, always
  (CERT INT31-C, MISRA 10.3).
* Converting a negative signed value to unsigned yields a huge value:
  check `x >= 0` before converting.
* Every narrowing or sign-changing conversion is written as an explicit
  cast **after** a range check, so `-Wconversion -Wsign-conversion` stays
  quiet for the right reason:

```c
if (length > (size_t) PORT_UINT32_MAX) {
  LEAVE (RESULT_ERR_RANGE);
}

header.length = (uint32_t) length;
```

* Casts never fix a type error; they silence the compiler. A cast without
  a preceding check (or a comment explaining why the range is already
  guaranteed) is a review finding.
* Pointer to integer and integer to pointer conversions are
  implementation-defined (CERT INT36-C, MISRA 11.4) [intptrconv]: don't.
  Use indexes or offsets (`size_t`) instead of addresses as numbers.

## 6. Shifts and bit manipulation

* Shift **unsigned** values only. `x << n` and `x >> n` require
  `0 <= n < width` of the *promoted* left operand (CERT INT34-C,
  MISRA 12.2).
* Make the width explicit: `((uint32_t) 1u << bit)`, after checking
  `bit < 32u`. `1 << 31` is a signed overflow; `1u << 31` is fine on
  32-bit `int`.
* Masks are unsigned constants with a `u` suffix (`0xFF00u`, MISRA 7.2).
* Extracting bytes in a portable byte order (never `memcpy` an integer
  to the wire):

```c
buf[0] = (uint8_t) ((value >> 24) & 0xFFu);
buf[1] = (uint8_t) ((value >> 16) & 0xFFu);
buf[2] = (uint8_t) ((value >> 8) & 0xFFu);
buf[3] = (uint8_t) (value & 0xFFu);
value  = ((uint32_t) buf[0] << 24) | ((uint32_t) buf[1] << 16) |
  ((uint32_t) buf[2] << 8) | (uint32_t) buf[3];
```

* Bit-fields: implementation-defined layout and signedness; avoid them
  for anything stored or transmitted. If used, only `unsigned int`
  (MISRA 6.1, 6.2).
* Never use a bitwise operator on a boolean-like operand (`flag & other`)
  when `&&` was meant (CERT EXP46-C).

## 7. Division and remainder

* Check the divisor is not zero (CERT INT33-C) [diverr].
* Signed: also check for `MIN / -1`.
* **C90 leaves the rounding direction of `/` and the sign of `%`
  implementation-defined when an operand is negative.** Make operands
  non-negative (or unsigned) first, or use `div`/`ldiv`, which C90 defines
  to truncate toward zero.
* Rounding up a division of non-negative values:
  `(a / b) + ((a % b != 0u) ? 1u : 0u)`. Not `(a + b - 1) / b`, which can
  overflow.

## 8. Constants and suffixes

* Unsigned constants carry `u` (MISRA 7.2): `16u`, `0xFFu`.
* `long` constants use **uppercase** `L` (`100000L`, `0xFFFFFFFFUL`);
  lowercase `l` looks like `1` (MISRA 7.3).
* No octal constants other than `0` (MISRA 7.1): `010` is 8.
* The type of an unsuffixed decimal constant is the first of `int`,
  `long`, `unsigned long` that fits; for hex and octal, `int`,
  `unsigned int`, `long`, `unsigned long`. So with 32-bit `int`,
  `0xFFFFFFFF` is `unsigned int`, while `4294967295` is `long` where
  `long` is 64 bits and `unsigned long` where it is 32. Suffix explicitly
  so the type never depends on the platform.
* C90 `#if` arithmetic is done in `long`/`unsigned long`. Never put a
  constant larger than `LONG_MAX` in `#if`.
* Named constants: `#define BUF_SIZE ((size_t)256u)` or enum constants.

## 9. Characters are small integers

* Plain `char` is signed on some platforms, unsigned on others. A byte
  `0xE9` in a `char` may be `-23`.
* Before passing a `char` to `<ctype.h>`, cast to `unsigned char`:
  `isdigit((unsigned char)c)` (CERT STR37-C, MISRA 21.13) [chrsgnext].
* Before comparing a `char` with `EOF` or using it as an array index,
  convert through `unsigned char` (CERT STR34-C) [signconv].
* Store `getc` results in `int`; compare with `EOF` *before* converting to
  `char` (CERT FIO34-C).
* Character arithmetic (`c - '0'`) is safe only for the digits, which
  are contiguous in every character set. Letters are **not** contiguous in
  EBCDIC (`'i' + 1 != 'j'`). Convert hex digits and letters with explicit
  tables or `switch`, not `c - 'a' + 10` (see `portability.md`).
* `'ab'` (multi-character constants) are implementation-defined: never.

## 10. Floating point

* `float`/`double` representation, rounding and range are
  implementation-defined in C90; IEEE 754 is common but not guaranteed.
  If code depends on IEEE behavior (NaN, infinities, exact rounding),
  state the assumption in `port.h` documentation.
* Never use floating point for money, counters, loop control or exact
  equality (CERT FLP30-C, MISRA 14.1). Use integers in the smallest unit.
* Never compare with `==`/`!=` except against values known to be exact
  (`-Wfloat-equal`). Compare with a tolerance scaled to the magnitudes:
  `fabs(a - b) <= DBL_EPSILON * fabs(a) * k`.
* Before converting a `double` to an integer, check it is in range and
  not NaN (CERT FLP34-C). Write the test as "not inside the range": every
  comparison with a NaN is false, so the same test rejects NaN, with no
  `==` on floating values:

```c
if (!((d > -2147483649.0) && (d < 2147483648.0))) {
  LEAVE (RESULT_ERR_RANGE);
}

value = (int32_t) d;
```

* Converting a large integer to `float`/`double` can lose precision
  silently (CERT FLP36-C): a `double` holds every integer only up to 2^53.
* Math library: validate arguments instead of relying on `errno`:
  `sqrt` of a negative, `log` of 0 or less, `pow(0, negative)`, `fmod(x, 0)`
  (CERT FLP32-C). C90 has no `isnan`/`isinf`/`NAN`/`INFINITY`.
* Do not compare floats through their bytes (CERT FLP37-C).

## 11. Printing integer types in C90

C90 `printf` has `h`, `l` and `L` modifiers only.

| Type | How to print |
|---|---|
| `int8_t` .. `int32_t` | `(long)x` with `%ld` |
| `uint8_t` .. `uint32_t` | `(unsigned long)x` with `%lu` (or `%lx`) |
| `size_t` | `(unsigned long)x` with `%lu` (check `x <= ULONG_MAX` where sizes can exceed 4 GiB, e.g. 64-bit Windows) |
| `ptrdiff_t` | `(long)x` with `%ld` |
| `int64_t`/`uint64_t` | `(long)`/`(unsigned long)` only when `LONG_MAX`/`ULONG_MAX` covers the value range (check); otherwise format digits yourself |
| pointers | `(void *)p` with `%p` (output format is implementation-defined) |

A portable unsigned 64-bit formatter (no `printf` support needed):

```c
/* Writes the decimal digits of value into buf (size >= 21) and sets
 * *text_out to the first digit. */

static result_t format_u64(uint64_t value, char *buf, size_t size,
  const char **text_out) {
  FUNCTION_ENTER;


  size_t   pos  = 0u;
  uint64_t rest = value;


  REQUIRE (!IS_NULL (buf));
  REQUIRE (!IS_NULL (text_out));

  if (IS_NULL (buf) || IS_NULL (text_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (size < 21u) {
    LEAVE (RESULT_ERR_RANGE);
  }

  pos      = size - 1u;
  buf[pos] = '\0';
  do {
    pos--;
    buf[pos] = (char) ('0' + (int) (rest % 10u));
    rest    /= 10u;
  } while ((rest != 0u) && (pos > 0u));
  *text_out = buf + pos;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
```
(Wrap uses of `uint64_t` in `#if defined(PORT_HAVE_INT64)`.)
