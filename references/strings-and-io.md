# Strings, characters and I/O

Read this whenever code handles text, copies strings, reads input,
formats output, or touches files and streams.

## Contents
1. Strings: the rules
2. String functions: allowed, restricted, banned
3. Safe copy and concatenation patterns
4. Character classification and conversion
5. Reading input
6. Formatted output
7. Files and streams
8. Text vs binary, newlines, encodings
9. Untrusted input (taint)

---

## 1. Strings: the rules

* A C string is a `char` array with a terminating `'\0'`. Every function
  that takes one assumes the terminator is there and within the object
  (CERT STR32-C) [nonnullcs].
* Every buffer that will hold a string has room for the terminator
  (CERT STR31-C). Track lengths explicitly (`size_t`) instead of calling
  `strlen` repeatedly on growing data.
* String literals are read-only: `const char *msg = "x";` (CERT STR30-C,
  MISRA 7.4) [strmod]. Compile with `-Wwrite-strings`.
* Prefer counted byte buffers (`const uint8_t *data, size_t length`) for
  binary data and protocol fields; strings only for text.
* Terminate strings with `'\0'`, not `0` or `NULL` (readability; `NULL`
  may be `((void *)0)`).
* A string literal longer than 509 characters (after concatenation) is
  beyond the C90 translation limit; split it into an array of lines.
* Never put `??` followed by `= ( ) / ' < > ! -` in a string or comment:
  trigraphs are replaced in C90. Write `"?\?!"`.

## 2. String functions: allowed, restricted, banned

| Function | Status | Reason / safe use |
|---|---|---|
| `strlen` | allowed | Argument must be terminated within its object |
| `memcpy` | allowed | Non-overlapping regions (MISRA 19.1), size checked against the destination (MISRA 21.18) |
| `memmove` | allowed | Use whenever regions may overlap |
| `memset` | allowed | Size from the destination object; see `memory-and-pointers.md` for wiping secrets |
| `memcmp` | allowed | Not for strings (MISRA 21.14), not for structs (padding) |
| `memchr`, `strchr`, `strrchr`, `strstr`, `strspn`, `strcspn`, `strpbrk` | allowed | Returned pointers point into the *argument*; `strchr` returns `char *` from a `const char *`: never write through it (CERT EXP40-C) |
| `strcmp`, `strncmp` | allowed | Terminated arguments |
| `strcoll`, `strxfrm` | avoid | Locale-dependent |
| `strncpy` | restricted | Does not terminate when the source is too long; pads the rest with zeros. Prefer pattern 3.1 |
| `strncat` | restricted | Its size is "maximum characters to append", not the buffer size; easy to misuse. Prefer pattern 3.2 |
| `strcpy`, `strcat` | **banned** | No bounds (CERT STR31-C) [taintstrcpy] |
| `sprintf`, `vsprintf` | **banned** (justify every exception) | No bounds, and C90 has no `snprintf`. If unavoidable: compute the maximum length from the format (e.g. `%lu` of a 64-bit value is at most 20 digits), size the buffer from that, check the return value is non-negative and less than the buffer size |
| `strtok` | **banned** | Hidden static state, modifies its input, not reentrant. Write a tokenizer that takes an explicit position |
| `strerror` | restricted | Returns a shared string; never modify it, copy before the next call (CERT ENV30-C, MISRA 21.19, 21.20) |
| `atoi`, `atol`, `atof` | **banned** | `error-handling.md` section 7 |
| `gets` | **banned** | Cannot be used safely; removed in C11 |

## 3. Safe copy and concatenation patterns

### 3.1 Copy with truncation detection

```c
/* Copy src into dst (capacity bytes, including the NUL). Fails with
 * RESULT_ERR_LIMIT if src does not fit; dst is then an empty string. */

result_t text_copy(const char *src, char *dst, size_t capacity) {
  FUNCTION_ENTER;


  size_t len = 0u;


  REQUIRE (!IS_NULL (src));
  REQUIRE (!IS_NULL (dst));

  if (IS_NULL (src) || IS_NULL (dst)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (capacity == 0u) {
    LEAVE (RESULT_ERR_RANGE);
  }

  dst[0] = '\0';
  len    = strlen (src);

  if (len >= capacity) {
    LEAVE (RESULT_ERR_LIMIT);
  }

  (void) memcpy (dst, src, len + 1u);
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
```
(If `src` may point into `dst`, use `memmove`.)

### 3.2 Append with an explicit length

```c
/* dst holds *dst_len characters plus a NUL in capacity bytes. */
result_t text_append(char *dst, size_t capacity, size_t *dst_len,
  const char *src) {
  FUNCTION_ENTER;


  size_t add = 0u;


  REQUIRE (!IS_NULL (dst));
  REQUIRE (!IS_NULL (dst_len));
  REQUIRE (!IS_NULL (src));

  if (IS_NULL (dst) || IS_NULL (dst_len) || IS_NULL (src)) {
    LEAVE (RESULT_ERR_NULL);
  }

  if (*dst_len >= capacity) {
    LEAVE (RESULT_ERR_STATE);
  }

  add = strlen (src);

  if (add >= capacity - *dst_len) {
    LEAVE (RESULT_ERR_LIMIT);
  }

  (void) memmove (&dst[*dst_len], src, add + 1u);
  *dst_len += add;
  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
```

Better still for anything that grows: a buffer object (`strbuf` in the
templates).

### 3.3 Fixed-size field from untrusted data

When reading a fixed-size text field (record, packet), the field may not
contain a `'\0'`. Use `memchr(field, '\0', field_size)` to find it; if
absent, reject (or copy `field_size` bytes into a buffer of `field_size +
1` and terminate it yourself).

## 4. Character classification and conversion

* `<ctype.h>` functions take an `int` that must be `EOF` or an `unsigned
  char` value. Always `isdigit((unsigned char)c)` for a `char c` (CERT
  STR37-C, MISRA 21.13) [chrsgnext].
* Their results depend on the locale (C90 7.3). For protocols, file
  formats and identifiers, test explicit ranges instead:
  `((c >= '0') && (c <= '9'))` is portable everywhere; letter ranges are
  **not** portable to EBCDIC (letters are not contiguous). Use a
  `switch` or a lookup string: `memchr("abcdefABCDEF", c, 12u)`.
* Digit value: `c - '0'` is portable (digits are contiguous in every C
  character set; C90 5.2.1). Letter value: never `c - 'a'`.
* `toupper`/`tolower`: same argument rule; locale-dependent.

## 5. Reading input

* Read lines with `fgets` into a fixed buffer, then parse the buffer.
  Never `scanf`/`fscanf` (overflow on numeric conversions is undefined;
  `%s` is unbounded) (CERT FIO47-C context, MISRA 21.6 rationale).
* `fgets` details (CERT FIO37-C, FIO40-C):
  * returns `NULL` at end of file *or* on error: tell them apart with
    `ferror`/`feof`;
  * on error the buffer is indeterminate: set `buf[0] = '\0'`;
  * a successful read may have no `'\n'`: the line was longer than the
    buffer (read and discard or grow), or it was the last line of a file
    without a final newline;
  * a line may contain `'\0'` bytes; `strlen` then stops early. Treat
    such input as malformed if the format forbids it.
* Removing the newline: find it with `strchr (buf, '\n')` and overwrite
  it with `'\0'` when the result is not `NULL`. Never write
  `buf[strlen (buf) - 1u]`: on an empty string the index wraps.
* Reading characters: `int c = getc(stream);` and compare with `EOF`
  before converting to `char` (CERT FIO34-C) [chreof]. On a platform where
  `int` and `char` have the same size, a valid character can equal `EOF`;
  then also check `feof`/`ferror`.
* **Never `while (!feof(fp))`.** `feof` only becomes true *after* a read
  fails, so the loop processes one bogus extra item. Loop on the read
  function's result.
* `getc`/`putc` may be macros that evaluate the stream argument more than
  once: never pass an expression with side effects (CERT FIO41-C).
* Binary reads: `fread` returns the count of complete items; check it
  against the request, then `ferror`/`feof`.

## 6. Formatted output

* The format string is always a **literal** (CERT FIO30-C) [usrfmt]:
  `printf("%s", msg)`, never `printf(msg)`.
* Every conversion matches its argument's type after default promotion
  (CERT FIO47-C) [invfmtstr]. `-Wformat=2` checks literals.
  `c90-language.md` section 8 lists what C90 supports; `%zu`, `%lld`,
  `%lf` (in printf) are not C90.
* No `%n`.
* A single conversion producing more than 509 characters is undefined
  in C90: write long strings with `fputs`/`fwrite`.
* Check the result: `printf`/`fprintf` return a negative value on error.
  For diagnostic output where nothing can be done about a failure,
  discard explicitly with `(void)`.

## 7. Files and streams

* `fopen` result checked for `NULL`. Mode strings: only the C90 ones
  (`"r" "w" "a" "rb" "wb" "ab" "r+" "w+" "a+"` and `b` variants). `"x"`
  (exclusive create) is C11.
* **Check `fclose` on output streams**: buffered data is flushed there and
  the write can fail (CERT ERR33-C). Close every file you open on every
  path (CERT FIO42-C, MISRA 22.1) [fileclose]; own `FILE *` like heap
  memory (NULL after close).
* Never use a `FILE *` after `fclose` (CERT FIO46-C, MISRA 22.6); never
  copy or dereference a `FILE` object (CERT FIO38-C, MISRA 22.5)
  [filecpy].
* Update streams (`"r+"`, `"w+"`): between output and input call `fflush`
  or a positioning function; between input and output call a positioning
  function (CERT FIO39-C) [ioileave].
* Don't open the same file twice at once for reading and writing
  (MISRA 22.3); don't write to a stream opened read-only (MISRA 22.4).
* `fseek`/`ftell` on text streams: only `fseek(fp, ftell_value,
  SEEK_SET)` or `fseek(fp, 0L, SEEK_SET/SEEK_END)`. `ftell` returns `long`,
  so files beyond `LONG_MAX` bytes are out of reach in C90.
* `fsetpos` only with a value from `fgetpos` on the same stream (CERT
  FIO44-C).
* `tmpnam` is banned (race between choosing a name and opening it) (CERT
  FIO21-C rec.); `tmpfile` location and permissions are implementation-defined.
* Time-of-check to time-of-use races: checking that a file exists, then
  opening it, is racy (CERT FIO45-C). Open and handle failure instead.
* `remove`/`rename` results checked; `rename` onto an existing file is
  implementation-defined (remove first, accepting a window, or keep both
  names and document).
* Device files (`/dev/...`, `CON`, `COM1`) behave differently from regular
  files (CERT FIO32-C): validate that a path given by a user is a regular
  file through the platform module if it matters.
* `setvbuf` before any other operation on the stream; the buffer must
  outlive the stream.

## 8. Text vs binary, newlines, encodings

* Text streams may translate `'\n'` to the platform's line ending and may
  strip trailing spaces or need a final newline (implementation-defined).
  Use binary mode (`"rb"`, `"wb"`) for anything whose bytes matter.
* Binary streams may be padded with NUL bytes at the end
  (implementation-defined).
* Source and execution character sets need not be ASCII (EBCDIC exists,
  and on z/OS is the norm). Code that must handle ASCII data on any
  platform treats it as bytes (`uint8_t`) and compares against numeric
  values (`0x41u`), not character constants.
* Multibyte/wide characters: C90 has `mblen`, `mbtowc`, `wctomb`,
  `mbstowcs`, `wcstombs`, but their behavior depends on the locale, and
  `<wchar.h>` is not C90. For UTF-8 handle bytes explicitly.

## 9. Untrusted input (taint)

Anything from outside the program (files, network, environment variables,
command-line arguments, other processes, hardware) is hostile until
validated (MISRA Dir 4.14; TS 17961 taint rules):

* Validate lengths before copying [taintstrcpy], numeric ranges before
  using them as sizes, indexes, loop bounds or allocation sizes
  [taintsink].
* Never use tainted data as a format string [usrfmt] or as a target of a
  formatted read [taintformatio].
* Never pass tainted data to `system` (banned) or to anything that
  interprets it as code or a command (CERT ENV33-C) [syscall].
* `getenv` strings: length-check and copy at once (CERT ENV34-C); they can
  be overwritten by the next call.
* Parse with a strict grammar: reject anything not explicitly allowed
  rather than trying to remove bad parts.
