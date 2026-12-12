# Portability

Read this when code reads or writes files or network data, deals with
characters beyond ASCII basics, depends on type sizes, or must run on a
second compiler, OS, or CPU (including z/Architecture mainframes, small
embedded targets, and big-endian machines).

Goal: the same source compiles without changes and behaves identically
on every conforming C90 implementation that meets the assumptions stated
in `port.h`.

## Contents
1. The assumptions file
2. Type sizes and representation
3. Byte order and serialization
4. Character sets (ASCII, EBCDIC, the basic set)
5. Signedness of char
6. Struct layout across compilers
7. Environment differences (files, paths, newlines, main)
8. Platform code: isolate it
9. Compiler-identification macros
10. Proving portability

---

## 1. The assumptions file

`port.h` is the only place that may depend on implementation-defined
facts. It states and checks each one:

* 8-bit bytes (`CHAR_BIT == 8`),
* two's complement,
* `int` at least 32 bits (unless `PORT_ALLOW_16BIT_INT`, section 2),
* fixed-width types available (from `<stdint.h>` or derived),
* 64-bit types only where `PORT_HAVE_INT64` is defined.

Adding a new assumption (IEEE floating point, ASCII execution character
set, little-endian, `long` 64-bit) means adding a documented `#error`
check or `PORT_STATIC_ASSERT` there, never relying on it silently in a
module. Each assumption narrows the set of target machines: prefer code
that needs none.

## 2. Type sizes and representation

C90 guarantees only minimum ranges (C90 5.2.4.2.1):

| Type | Guaranteed range | Typical |
|---|---|---|
| `signed char` | -127 .. 127 | -128 .. 127 |
| `unsigned char` | 0 .. 255 | |
| `short` | -32767 .. 32767 | |
| `int` | -32767 .. 32767 (16 bits) | 32 bits (house assumes >= 32) |
| `long` | -2147483647 .. 2147483647 (32 bits) | 32 bits on Windows (LLP64) and 32-bit systems; 64 bits on 64-bit Unix (LP64) |
| pointers | no integer type is guaranteed to hold one | |

* Never assume `sizeof(long) == sizeof(void *)`, `sizeof(int) == 4`, or
  that a pointer fits in any integer.
* **16-bit `int` targets** (AVR, MSP430, 8051, many DSPs and older
  embedded compilers) are common for drivers. `port.h` refuses them unless
  `PORT_ALLOW_16BIT_INT` is defined. Before defining it for a module,
  review it for: `int` arithmetic overflowing above 32767; `uint16_t`
  promoting to `unsigned int` (not `int`); `size_t` possibly being 16
  bits, so size constants above 65535 truncate; `1 << 15` and `0xFFFF`
  changing type; `long` (32 bits) for anything bigger. The infrastructure
  templates themselves are written for 32-bit `int` (`strbuf`'s 1 MiB
  limit, for example, does not fit a 16-bit `size_t`).
* Code that may run with an interrupt handler on the other side (serial
  drivers, ring buffers) needs its sharing rules stated: C90 has no
  atomics, so either the main-line side disables the interrupt around
  each access, or the design is single-producer/single-consumer with
  index variables no wider than the CPU's atomic store, declared
  `volatile`, each written by one side only. Say which in the header.
* Fixed-width types for anything with an external meaning; `size_t` for
  memory sizes; `long` for "at least 32 bits".
* Minimum values: `INT_MIN` may be `-INT_MAX` on non-two's-complement
  machines; `port.h` rules those out.
* Floating types: ranges and precision from `<float.h>`; IEEE 754 is not
  guaranteed (z/Architecture has both hexadecimal and IEEE floating
  point).

## 3. Byte order and serialization

Never write an integer, float, or struct to a file or socket by copying
its bytes (`fwrite(&x, sizeof x, 1, fp)`). Byte order, padding, size and
float format all vary. Serialize field by field with explicit width and
byte order:

```c
static result_t put_u32_be(uint32_t value, uint8_t *dst, size_t room) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (dst));

  if (IS_NULL (dst)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (room < 4u) {
    LEAVE (RESULT_ERR_LIMIT);
  }

  dst[0] = (uint8_t) ((value >> 24) & 0xFFu);
  dst[1] = (uint8_t) ((value >> 16) & 0xFFu);
  dst[2] = (uint8_t) ((value >> 8) & 0xFFu);
  dst[3] = (uint8_t) (value & 0xFFu);
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}

static result_t get_u32_be(const uint8_t *src, size_t avail,
  uint32_t *value_out) {
  FUNCTION_ENTER;

  REQUIRE (!IS_NULL (src));
  REQUIRE (!IS_NULL (value_out));

  if (IS_NULL (src) || IS_NULL (value_out)) {
    LEAVE (RESULT_ERR_NULL);
  }

  *value_out = 0u;

  if (avail < 4u) {
    LEAVE (RESULT_ERR_FORMAT);
  }

  *value_out = ((uint32_t) src[0] << 24) | ((uint32_t) src[1] << 16) |
    ((uint32_t) src[2] << 8) | (uint32_t) src[3];
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
```

This code is correct on big- and little-endian machines alike, needs no
endianness detection, and has no alignment requirements. Signed values:
serialize the two's complement bit pattern as unsigned
(`(uint32_t) value`), and convert back without an out-of-range
conversion: `(bits <= 0x7FFFFFFFu) ? (int32_t) bits :
-(int32_t) (~bits) - 1`.

Floats: serialize as text (with enough digits: `%.17g` for `double`) or
as an integer in fixed units; raw IEEE bits only if the format specifies
IEEE and `port.h` asserts IEEE.

## 4. Character sets

* C90 requires only the **basic character set**: 26 upper and 26 lower
  case letters, 10 digits, the graphic characters
  `! " # % & ' ( ) * + , - . / : ; < = > ? [ \ ] ^ _ { | } ~`, space,
  and control characters for tab, vertical tab, form feed, newline (plus
  alert, backspace, carriage return in the execution set). **`$`, `@` and
  backquote are not in it**: never in identifiers; avoid in source text.
* Only the **digits** are guaranteed contiguous and in order. In EBCDIC
  (IBM mainframes, z/OS) the letters have gaps: `'J' - 'I' != 1`, and
  `'a' < 'A'`. Portable code:
  * never does arithmetic on letters (`c - 'a'`, `'A' + n`);
  * never tests letter ranges (`((c >= 'a') && (c <= 'z'))` also accepts
    non-letters in EBCDIC);
  * converts with a table or `switch`, or uses `isalpha`/`toupper` when
    locale-dependence is acceptable;
  * never assumes `'A' == 65` or `'\n' == 10`.
* **ASCII data on any host**: if a file format or protocol is defined in
  ASCII, treat its bytes as `uint8_t` and compare with numeric constants
  (`0x41u` for `A`), never with character constants, so the code is right
  on an EBCDIC host too.
* `'\n'` is a single `char` in the program but may be several bytes (or
  none, record-oriented files) on the medium; text streams translate.
* Sorting by `strcmp` orders by the execution character set, which
  differs between ASCII and EBCDIC (digits before letters in ASCII, after
  in EBCDIC).
* Keep source files in plain 7-bit ASCII; put non-ASCII text in data
  files.

## 5. Signedness of char

Plain `char` is signed with the usual x86 and x86-64 compilers, but
unsigned on ARM and PowerPC Linux and by default on z/OS. Code must work
both ways:

* bytes: `unsigned char`/`uint8_t`;
* `<ctype.h>` arguments: `(unsigned char)c`;
* comparisons with byte values above 127: convert to `unsigned char`
  first;
* never `char c = getc(fp)`.

Tests are run with `-fsigned-char` and `-funsigned-char`
(`build-and-tools.md`).

## 6. Struct layout across compilers

Padding, alignment, bit-field order and enum size differ between
compilers, compiler versions and flags. Structs are an in-memory
convenience only: never a file format, wire format, or shared-memory
format between differently built programs. Serialize (section 3).

## 7. Environment differences

* **`main`**: `int main(void)` or `int main(int argc, char *argv[])`.
  `argv[0]` may be an empty string; `argc` may be 0. Return
  `EXIT_SUCCESS`/`EXIT_FAILURE` (other values are implementation-defined).
  No third `envp` parameter (common extension, not C90).
* **File names**: syntax is implementation-defined. Keep names short,
  lower case, one dot, letters/digits/underscore. On z/OS, data set names
  look nothing like paths. Pass names in from the application; libraries
  should take `FILE *` or callbacks rather than open paths themselves.
* **Text files**: final newline may be required; trailing spaces may be
  dropped; lines may have a maximum length (record formats). Use binary
  mode for exact bytes.
* **Exit and cleanup**: `atexit` handlers run on `exit` and on return
  from `main`, not on `abort`.
* **Environment variables**: names and availability are
  implementation-defined; `getenv` may return `NULL` everywhere.
* **Time**: `time_t` encoding is unspecified; use `difftime` to subtract
  and `mktime`/`localtime`/`gmtime` to convert. `clock()` measures
  processor time, not wall time, and wraps.
* **Freestanding targets** (embedded, kernels): only `<float.h>`,
  `<limits.h>`, `<stdarg.h>`, `<stddef.h>` are guaranteed (C90 4); no
  `stdio`, no `malloc`. Keep core modules free of hosted-only headers so
  they can be reused on bare metal.

## 8. Platform code: isolate it

Anything outside C90 (POSIX `open`, `pthread`, sockets, Windows API,
hardware registers, `signal` handling, terminal control, directory
listing) goes in a dedicated platform module with a small portable
interface:

```
platform.h        /* portable interface: result_t plat_*(...) */
platform_posix.c  /* one implementation per platform */
platform_win.c
```

The build picks one `.c` file. Ordinary modules never include
`<unistd.h>`, `<windows.h>`, etc., and never test platform macros. The
linter warns (L012) on non-C90 headers outside such modules.

## 9. Compiler-identification macros

`__GNUC__`, `__clang__`, `_MSC_VER`, `__IBMC__`, `__TINYC__` and the
like may appear only in `port.h` (or the platform module), only to work
around a documented compiler defect, and never to enable an extension.
The `cpredef` project (github.com/cpredef/predef) lists them.

## 10. Proving portability

Assertions about portability are worth nothing untested. At minimum:

1. Two different compilers (`gcc` and `clang`) in strict C90 mode with the
   full warning set and `-Werror`.
2. Both `char` signednesses (`-fsigned-char`, `-funsigned-char`).
3. The `<stdint.h>`-less path (`-DPORT_NO_STDINT_H`).
4. A 32-bit build (`-m32`, if the toolchain has 32-bit libraries), where
   `long` is 32 bits and `int64_t` may come from `long long`.
5. Both build modes.
6. Ideally: a big-endian target (for example s390x or PowerPC under
   QEMU user emulation, `gcc` cross compiler), and a third, unrelated
   compiler (TinyCC, cproc, MSVC with `/W4 /WX`).
7. Compiler Explorer (godbolt.org) is a quick way to try many compilers
   and targets on one file.
