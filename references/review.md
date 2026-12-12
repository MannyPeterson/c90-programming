# Reviewing C code

Read this at the start of every review. It defines the procedure, the
checklist, the severity scale and the report format.

## Contents
1. Procedure
2. Severity scale
3. The checklist
4. Report format
5. Reviewing code that does not follow the house style
6. Common false alarms (don't report these)

---

## 1. Procedure

1. **Establish context.** What is the code for, what are its inputs and
   who controls them (trust boundary), what platform(s), is it house code
   or someone else's (section 5). If the user gave no context, state your
   assumptions at the top of the report.
2. **Run the tools** when the files are available:
   `scripts/c90check.sh [-I dir] files...` (strict C90 compile with gcc
   and clang in both build modes, `c90lint.py`, `cppcheck`, and for house
   code the Uncrustify layout check). For code that
   builds into a program with tests, also build and run the tests under
   AddressSanitizer/UBSan (`make check`) or valgrind. Tool output is
   evidence, not the review: every tool finding is confirmed by reading
   the code, and silence proves nothing.
3. **Read every line**, top to bottom, with the checklist (section 3).
   For each function, also read it from the perspective of an attacker
   (what input breaks it?) and of the error path (what if each call
   fails?).
4. **Trace data**: follow every externally controlled value to every
   place it is used as a size, index, loop bound, allocation size, format
   string, or file name.
5. **Trace ownership**: for every allocation, open, or acquisition, find
   the release on every path, including every failure path.
6. **Write the report** (section 4): findings ordered by severity, each
   with location, rule citation, why it is wrong, a concrete failure
   scenario, and a fix.
7. **Offer the fix.** When asked, or when it is clearly wanted, rewrite
   the code following the house style and check it with the tools.

## 2. Severity scale

| Severity | Meaning | Examples |
|---|---|---|
| **Critical** | Undefined behavior or memory corruption reachable from external input; exploitable | Unbounded copy of input into a fixed buffer; format string from input; size overflow before allocation |
| **High** | Undefined behavior or crash reachable under plausible conditions; data loss; resource exhaustion | NULL dereference on allocation failure; use after free on an error path; signed overflow in a size computation; unchecked `fclose` on an output file |
| **Medium** | Incorrect behavior in edge cases; portability failure on a supported platform; leaks on error paths; missing error checks | `char` passed to `isdigit`; `while (!feof(fp))`; leak when the second allocation fails; reliance on `/` rounding of negatives |
| **Low** | Violations of C90 strictness, house style or standards that do not currently cause a bug | `//` comment; declaration after statement; missing `default`; brace placement; naming |
| **Note** | Suggestions, readability, test gaps | Missing test for allocation failure; function too long |

Report the *highest plausible* severity, and say what it depends on
("Critical if `name` comes from the network; Medium if only from the
config file").

## 3. The checklist

### A. Undefined behavior (always first)
- [ ] Every question in `undefined-behavior.md` section 5 answered "no"
      for every line.

### B. Memory and pointers
- [ ] Every pointer parameter checked for NULL before use in public
      functions.
- [ ] Every index and length checked before indexing or copying; no
      off-by-one (`<=` vs `<`, room for `'\0'`).
- [ ] Every allocation size computed with overflow checks.
- [ ] Every allocation result checked; every allocation freed on every
      path; no use after free; no double free; handles NULLed after free.
- [ ] `realloc` result assigned to a temporary.
- [ ] No address of a local escapes; no pointer into a freed or moved
      block survives.
- [ ] No pointer arithmetic outside an array; no cross-object pointer
      comparison or subtraction.
- [ ] No type punning through casts; no `(void **)&typed_ptr`; no casts
      that drop `const`/`volatile`; no casts to stricter alignment.
- [ ] `sizeof` applied to the object (`sizeof(*p)`), never to a pointer
      when the pointee size was meant, never to an array parameter.
- [ ] Overlapping copies use `memmove`.

### C. Integers and floating point
- [ ] No signed overflow possible (check before the operation).
- [ ] No unchecked narrowing or sign-changing conversions; casts preceded
      by range checks.
- [ ] No mixing of signed and unsigned in comparisons or arithmetic.
- [ ] Small unsigned types widened before arithmetic that can exceed
      `int` (promotion trap).
- [ ] Divisors checked non-zero; no `MIN / -1`; no reliance on rounding
      of negative division (C90).
- [ ] Shift counts in range; only unsigned values shifted.
- [ ] Floating values range-checked before conversion to integers; no
      float equality; no float loop counters.

### D. Strings and I/O
- [ ] No banned functions (`gets`, `strcpy`, `strcat`, `sprintf`,
      `scanf` family, `atoi` family, `strtok`, `rand`, `system`, `tmpnam`,
      `setjmp`).
- [ ] Every string guaranteed terminated; every copy length-checked.
- [ ] `<ctype.h>` arguments cast to `unsigned char`.
- [ ] `getc` results stored in `int`; EOF loops test the read call, not
      `feof`.
- [ ] Format strings are literals and match their arguments (C90
      conversions only: no `%zu`, `%lld`, printf `%lf`).
- [ ] Every stream closed on every path; output `fclose` checked;
      positioning between input and output on update streams.
- [ ] External input validated before use (length, range, format).

### E. Error handling
- [ ] Every function that can fail reports failure (`result_t`); every
      returned `result_t` and library result is checked or visibly
      discarded with a reason.
- [ ] On failure, everything acquired is released and caller-visible
      state is unchanged (or documented); outputs set to safe values.
- [ ] Multi-step operations undo completed steps in reverse order.
- [ ] No `exit`/`abort` in library code; no crash on any input.
- [ ] `errno` zeroed before and read only after a failure indicator.

### F. C90 conformance
- [ ] Compiles with `-std=c90 -pedantic-errors` and the full warning set
      on gcc and clang with zero warnings.
- [ ] No C99+ features (`c90-language.md` section 5); only `<stdint.h>`
      exact-width types beyond C90, via `port.h`.
- [ ] No compiler extensions; compiler macros only in `port.h`.
- [ ] No reserved identifiers; no names that are later keywords.
- [ ] Implementation-defined dependencies stated in `port.h`.

### G. House style (house code only)
- [ ] Layout matches `assets/uncrustify.cfg` (`c90format.sh --check`
      reports nothing): 2-space indentation, no tabs, braces on the same
      line, braces on every body and `case`, space before call
      parentheses, `return (x);`.
- [ ] Every function returns `result_t` (except the listed exceptions);
      `FUNCTION_ENTER` first; all variables declared and initialized at
      the top; single `FUNCTION_LEAVE`; `goto` only to `leave`.
- [ ] Inputs before outputs; produced objects through double pointers,
      scalar results through single pointers; `const` on read-only inputs.
- [ ] Naming: lower snake case; public functions prefixed with the module
      name, static functions not; macros UPPERCASE.
- [ ] Macros follow the hygiene rules.
- [ ] `REQUIRE`/`ENSURE`/`INVARIANT`/`ASSERT`/`UNREACHABLE()` for
      contracts; explicit `if` checks with `LEAVE` for everything that
      can happen at run time.
- [ ] Every loop bounded; no recursion; every `switch` has `default`.
- [ ] Headers guarded, self-contained, opaque types where possible.

### H. Tests
- [ ] Tests exist and try to break the code: NULLs, zero, maximum sizes,
      off-by-one boundaries, aliasing arguments, every allocation failure,
      malformed input, fuzzing.
- [ ] Tests run in both build modes and under a memory checker.

## 4. Report format

```
## Review: <file(s)>

**Context and assumptions:** <what the code does, trust boundary,
platforms; assumptions made where unknown>

**Tool results:** <compiler/linter/cppcheck/sanitizer summary, or "not
run: files not available">

**Verdict:** <one or two sentences: is it safe to ship, what must change>

### Findings

#### 1. [Critical] Heap overflow when the name is longer than 31 bytes
- **Where:** `user.c:42`, `user_set_name`
- **Rules:** CERT STR31-C; MISRA 21.17; TS 17961 [taintstrcpy]
- **Problem:** `strcpy(u->name, name)` copies an unbounded string into a
  32-byte member. `name` comes from the login packet.
- **Failure scenario:** a 200-byte name overwrites the following members
  and heap metadata; with a crafted name this is remote code execution.
- **Fix:** check `strlen(name) < sizeof(u->name)` and fail with
  `RESULT_ERR_LIMIT`, then `memcpy` including the terminator (pattern in
  `strings-and-io.md` 3.1).

#### 2. [High] ...

### Summary table
| # | Severity | Location | Issue | Rule |
|---|---|---|---|---|

### Test gaps
<which tests are missing, especially failure paths>

### Positive notes
<what is done well, briefly; only if true>
```

Rules for findings:
* One finding per root cause; list all locations it affects.
* Cite rules as evidence, not as the argument: the failure scenario is
  the argument. A rule citation without a concrete consequence is a
  Low/Note.
* Cite only rules whose scope really covers the code (check
  `rules-crosswalk.md`): ARR38-C is about library calls that take a size
  argument, not `strcpy`; MISRA 14.2 is about malformed `for` loops, not
  off-by-one bounds. A wrong citation costs credibility; omit rather than
  stretch.
* Even style and conformance findings get a citation where one exists
  (`//` comments and mixed declarations: C90 itself plus MISRA 1.1;
  braces: MISRA 15.6; single exit: MISRA 15.5). "House style" alone is the
  citation only for rules no standard states (indentation width, naming
  prefixes).
* Verify claims about consequences by running the code when possible
  (sanitizer builds, small driver programs). "Processes the last line
  twice" or "the optimizer may delete this check" must be true of *this*
  code, not of the bug pattern in general.
* Never report something you have not verified in the code. If you are
  unsure, say what would confirm it.
* Quote the problematic line(s) briefly; give the fix as code in house
  style when it is short.
* Order: Critical, High, Medium, Low, Note.
* If the code is good, say so plainly; don't invent findings.

## 5. Reviewing code that does not follow the house style

For third-party or legacy code, or code the user did not write in the
house style:

* Run the linter with `--profile language` (C90 and safety checks only).
* Report safety, correctness and C90 conformance findings at full
  severity.
* Report house-style differences **once**, as a single Low/Note
  ("Style differs from the house style in N ways: ..."), unless the user
  asked for a house-style conversion.
* When asked to fix such code, ask (or decide, if the user is away and
  say which) whether to make minimal fixes in the existing style or
  convert to the house style; minimal fixes are the default for code the
  user does not own.

## 6. Common false alarms (don't report these)

* `(void) memcpy (...)`, `(void) fprintf (...)`: deliberate, visible
  discards.
* `LEAVE`/`LEAVE_RESULT` containing `goto leave`: sanctioned.
* `LEAVE (RESULT_OK);` directly before `leave:`: a deliberate jump to
  the next line that sets success.
* `do { ... } while (0)` in macros: invariant condition is intended.
* `char` vs `unsigned char` when the value is only copied, never
  compared or classified.
* `mem.c` calling `malloc`/`free`: it is the one module that may.
* cppcheck `variableScope`, `unreadVariable` or
  `redundantInitialization` on top-of-function initialized declarations:
  house rule.
* Struct return by value of `result_t`: house design.
