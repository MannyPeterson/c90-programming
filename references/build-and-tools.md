# Build, compiler flags and analysis tools

Read this when setting up a project, writing a Makefile, choosing
compiler flags, or running static/dynamic analysis.

## Contents
1. Project layout
2. The Makefile
3. Compiler flags, flag by flag
4. Other compilers
5. The checker scripts
6. Static analyzers
7. Dynamic analysis
8. Portability test matrix

---

## 1. Project layout

```
project/
  Makefile
  src/
    port.h  build.h  result.h  debug.h  debug.c  mem.h  mem.c
    module.h  module.c ...
  tests/
    test.h  test.c  test_module.c ...
```

Start a new project by copying `assets/templates/` (the infrastructure
files plus the `strbuf` example module and its tests), then replace the
example module with real ones.

## 2. The Makefile

`assets/templates/Makefile`: POSIX make, no GNU extensions, six targets
(`all`/`debug`, `release`, `check`, `valgrind`, `clean`). It compiles all
sources in one command (fine up to a few dozen files; add per-object
rules only when build time demands it). Manny wants it simple: one file,
no generated configuration, no CI stages.

To add a module: append `src/module.c` to `SRC` and `tests/test_module.c`
to `TESTS`. For a library plus several test programs, give each test
program its own target with the same pattern.

## 3. Compiler flags, flag by flag (GCC and Clang)

| Flag | Why |
|---|---|
| `-std=c90` | ISO C90 (same as `-ansi`, `-std=c89`) |
| `-pedantic-errors` | Every diagnostic the standard requires becomes an error; C99 features are rejected |
| `-Wall -Wextra` | Baseline warnings |
| `-Werror` | Zero warnings, always (Power of 10 rule 10) |
| `-Wshadow` | Inner names hiding outer ones (MISRA 5.3) |
| `-Wconversion -Wsign-conversion` | Implicit narrowing and sign changes (MISRA 10.3) |
| `-Wstrict-prototypes -Wold-style-definition -Wmissing-prototypes -Wmissing-declarations` | Prototypes everywhere (MISRA 8.2, 8.4, 17.3) |
| `-Wdeclaration-after-statement` | Redundant with `-pedantic-errors` in C90 mode, kept so the flag set also works if someone builds in C99 mode |
| `-Wcast-qual` | Casting away `const`/`volatile` (MISRA 11.8) |
| `-Wcast-align` | Casts to stricter alignment (CERT EXP36-C) |
| `-Wwrite-strings` | String literals become `const char[]`, so writes are caught (CERT STR30-C) |
| `-Wundef` | Undefined identifiers in `#if` (MISRA 20.9) |
| `-Wpointer-arith` | Arithmetic on `void *` / function pointers (GNU extension) |
| `-Wswitch-default -Wswitch-enum` | Missing `default`, unhandled enumerators (MISRA 16.4) |
| `-Wformat=2` | printf/scanf argument checking, non-literal formats (CERT FIO30-C, FIO47-C) |
| `-Wredundant-decls -Wnested-externs` | Duplicate or block-scope declarations |
| `-Wbad-function-cast` | Casting a call result to a non-matching type |
| `-Wfloat-equal` | `==` on floating values |
| `-Wvla` | VLAs (already errors under `-pedantic-errors` in C90) |

Debug: `-DBUILD_DEBUG -g -O0`. Release: `-DBUILD_RELEASE -O2`. Some
warnings (uninitialized use, null dereference) only appear with
optimization, so the release build doubles as an extra check; also try
`-O2 -Wnull-dereference` (GCC) occasionally.

Never `-fno-strict-aliasing`, `-fwrapv`, `-fno-delete-null-pointer-checks`
to "fix" code: they hide undefined behavior on one compiler instead of
removing it from the source.

## 4. Other compilers

| Compiler | Strict, max warnings |
|---|---|
| MSVC | `/W4 /WX /Za` (C mode; `/Za` disables extensions, deprecated in newer versions; no C90 mode, so GCC/Clang stay the C90 authority) |
| IBM XL C / z/OS XL C | `LANGLVL(ANSI)` (z/OS) or `-qlanglvl=stdc89`; check `-qinfo=all` |
| TinyCC | `tcc -Wall -Werror` (no strict C90 mode; a second-opinion compiler) |
| cproc / chibicc / lcc / pcc | Small independent compilers; good "does it really compile elsewhere" checks |
| Embedded (IAR, Keil, TI, SDCC, cc65) | Enable strict ANSI/ISO mode and the highest warning level; 16-bit `int` targets fail `port.h`'s `int` >= 32 bits check by design; after reviewing a module for 16-bit `int` (`portability.md` section 2), build it with `-DPORT_ALLOW_16BIT_INT` |

## 5. The checker scripts

`scripts/c90check.sh [-I dir]... [-D MACRO]... [--profile language] [--allow-heap] files...`
1. Compiles every `.c` with each available compiler (gcc, clang) in strict
   C90 mode with the full warning set, in `BUILD_DEBUG` and
   `BUILD_RELEASE` (`-fsyntax-only`).
2. Runs `scripts/c90lint.py` over all files.
3. Runs `cppcheck` when installed (`pip install cppcheck` works where no
   package manager does), with the house-style conflicts suppressed.
4. In the house profile, runs `c90format.sh --check` when `uncrustify` is
   installed: any file the formatter would change fails.
Exit status 0 means no errors from any of them.

`scripts/c90format.sh [--check] files...` formats with
`assets/uncrustify.cfg`, Manny's Uncrustify configuration (written for
Uncrustify 0.82.0; other versions may format slightly differently). The
binary comes from `$UNCRUSTIFY` or `PATH`. Install: `brew install
uncrustify` (macOS), `apt install uncrustify` (Debian/Ubuntu), or build
from source (`git clone --branch uncrustify-0.82.0
https://github.com/uncrustify/uncrustify.git`, then `cmake` and `make`).
The configuration has two changes from Manny's original:

* `nl_end_of_file = force` with `nl_end_of_file_min = 1`: the original
  removed the final newline, which is undefined behavior for a C90 source
  file.
* `align_assign_span = 1` and `align_var_def_span = 1`: alignment of `=`
  and of declarations reaches only consecutive lines, never across a
  blank line.

`scripts/c90lint.py` checks what compilers don't. Rules:

| Rule | Checks |
|---|---|
| L001 | tab characters |
| L002 | indentation not a multiple of 2 (house) |
| L003 | opening brace on its own line (house) |
| L004 | `else` / `while` not on the line of the closing brace (house) |
| L005 | line longer than 80 columns (house) |
| L006 | trailing whitespace |
| L007 | `//` comments |
| L008 | `/*` inside a comment |
| L009 | unterminated comment |
| L010 | C99+ keywords and features, `long long`, `for (int ...)`, designated initializers, compiler extensions, `$` |
| L011 | non-C90 standard headers (only `<stdint.h>` allowed) |
| L012 | non-standard headers (warning; isolate platform code) |
| L013 | reserved identifiers |
| L014 | `#include` of a `.c` file |
| L015 | `#undef` |
| L016 | `#pragma` |
| L017 | compiler-identification macros in `#if` (note) |
| L020 | banned or restricted library functions |
| L021 | heap functions outside `mem.c` (house) |
| L022 | local variable without an initializer (house) |
| L023 | function not returning `result_t` (house, warning) |
| L024 | naming: mixed case, lowercase macros, module prefix rules (house) |
| L025 | more than one exit, or the exit not last (house) |
| L026 | declarations in nested blocks or after statements (house) |
| L027 | control-statement bodies without braces |
| L028 | function longer than 60 lines (house, warning) |
| L029 | `switch` without `default` |
| L030 | octal constants |
| L031 | lowercase `l` suffix |
| L032 | header without include guard |
| L033 | `(void **)&p` |
| L034 | hand-written `goto` (use `LEAVE`/`LEAVE_RESULT`); a target other than a forward `leave`; extra labels (house) |
| L035 | assignment inside an `if`/`while` condition |
| L036 | direct recursion (warning) |
| L037 | ignored `result_t` return value |
| L038 | `<stdarg.h>` use (note) |
| L040 | `<ctype.h>` call without an `unsigned char` cast (note) |
| L041 | `while (!feof(...))` |
| L042 | `fflush(stdin)` |
| L043 | trigraph sequences |
| L044 | unparenthesized macro parameter |
| L045 | multi-statement macro without `do { } while (0)` |
| L046 | file not ending in a newline |

`--profile language` drops the house-only rules for reviewing other
people's code. A finding is accepted at one spot with a comment
`/* c90lint: allow L020 -- reason */` on that line. The linter is
token-based, not a parser: treat findings as leads and confirm them.

## 6. Static analyzers

| Tool | Use |
|---|---|
| cppcheck | Bundled in `c90check.sh`; `--std=c89`; MISRA addon exists (needs the rule texts you own) |
| Clang Static Analyzer | `scan-build make` finds path-sensitive bugs (null dereference, leaks, use after free) |
| clang-tidy | `clang-tidy file.c -- -std=c90 -Isrc`; checks `cert-*`, `bugprone-*`, `clang-analyzer-*` |
| GCC `-fanalyzer` | GCC 10+: interprocedural leaks, double free, use after free (compiler flag, not a source extension) |
| Frama-C (EVA / WP) | Proves absence of run-time errors; heavier, very strong |
| Splint | Old, C89-oriented annotation checker; useful for its strict mode |
| IKOS (NASA) | Abstract interpretation for run-time errors |
| Commercial | Polyspace, Astrée, Helix QAC, PC-lint Plus, Coverity, CodeSonar: MISRA/CERT conformance reports |

Run the static analyzers at least before every release; their
`cert-*`/MISRA rule IDs map to `rules-crosswalk.md`.

## 7. Dynamic analysis

* **AddressSanitizer + UBSan**: `-fsanitize=address,undefined
  -fno-omit-frame-pointer -fno-sanitize-recover=all` (`make check`).
  Sanitizers are compiler instrumentation, not language extensions; the
  source stays C90.
* **valgrind** (`make valgrind`): leaks, uninitialized reads,
  invalid accesses, without recompiling.
* **MemorySanitizer** (clang, `-fsanitize=memory`): uninitialized reads.
* **gcov / llvm-cov**: coverage of error paths.

## 8. Portability test matrix

| Axis | How |
|---|---|
| Compilers | `CC=gcc`, `CC=clang`, plus one unrelated compiler when possible |
| `char` signedness | `-fsigned-char`, `-funsigned-char` |
| No `<stdint.h>` | `-DPORT_NO_STDINT_H` |
| 32-bit `long` / pointers | `-m32` (needs 32-bit libc) |
| Build modes | `BUILD_DEBUG`, `BUILD_RELEASE` |
| Byte order | big-endian cross build (s390x, PowerPC) under QEMU user mode |
| Optimization | `-O0`, `-O2`, `-O3` (UB often shows up only when optimizing) |
