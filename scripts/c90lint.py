#!/usr/bin/env python3
"""c90lint - static checks for strict C90 plus the house style.

Catches what compilers in -std=c90 -pedantic mode do not: banned library
calls, reserved identifiers, C99+ headers, house layout (2 spaces, no
tabs, opening brace on the same line), house structure (single exit,
declarations only at the top of a function and always initialized,
goto only forward to `leave`, braces on every control body, default
in every switch), and naming (lower snake case; public functions start
with the module name, static functions do not).

It is a heuristic token-level checker, not a C parser. Treat findings as
leads to verify, and treat silence as "nothing obvious", never as proof.

Usage:
  c90lint.py [options] FILE...

Options:
  --profile house|language  house (default) = every check;
                            language = only C90/safety checks, for
                            reviewing code that does not follow the
                            house style
  --max-line N              line length limit (default 80)
  --max-function N          function length warning (default 60 lines of code)
  -IDIR                     also look in DIR for project headers (used
                            to learn which functions return result_t)
  --allow-heap              do not flag malloc/calloc/realloc/free
                            outside the mem module
  --json                    machine-readable output

Deviations: put "c90lint: allow L020" (one or more rule IDs) in a
comment on the reported line to accept a finding there, and say why in
the same comment. Every deviation must be justified in writing.

Exit status: 0 = no errors, 1 = errors found, 2 = usage problem.
"""

import json
import os
import re
import sys

# ----------------------------------------------------------------------
# Tables
# ----------------------------------------------------------------------

C90_KEYWORDS = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if", "int",
    "long", "register", "return", "short", "signed", "sizeof", "static",
    "struct", "switch", "typedef", "union", "unsigned", "void", "volatile",
    "while",
}

POST_C90_KEYWORDS = {
    "inline": "C99 keyword; use a static function or a macro",
    "restrict": "C99 qualifier; document the no-alias contract instead",
    "_Bool": "C99 type; use int with 0/1 (or a typedef)",
    "_Complex": "C99 type",
    "_Imaginary": "C99 type",
    "_Static_assert": "C11; use PORT_STATIC_ASSERT from port.h",
    "_Alignas": "C11", "_Alignof": "C11", "_Noreturn": "C11",
    "_Thread_local": "C11", "_Generic": "C11", "_Atomic": "C11",
    "__func__": "C99 predefined identifier; use __FILE__ and __LINE__",
    "typeof": "extension (C23 keyword)",
    "__typeof__": "GCC extension",
    "__attribute__": "GCC extension",
    "__extension__": "GCC extension",
    "__asm__": "compiler extension", "asm": "common extension, not C90",
    "__inline": "compiler extension", "__inline__": "GCC extension",
    "__restrict": "compiler extension", "__restrict__": "GCC extension",
    "__declspec": "MSVC extension", "__int64": "MSVC extension",
    "__thread": "GCC extension",
}

TYPE_KEYWORDS = {
    "char", "short", "int", "long", "float", "double", "signed", "unsigned",
    "void", "struct", "union", "enum", "const", "volatile", "static",
    "register", "auto", "extern", "typedef",
}

STD_TYPE_NAMES = {
    "size_t", "ptrdiff_t", "wchar_t", "FILE", "fpos_t", "va_list",
    "jmp_buf", "sig_atomic_t", "clock_t", "time_t", "div_t", "ldiv_t",
    "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
    "uint32_t", "uint64_t",
}

C90_HEADERS = {
    "assert.h", "ctype.h", "errno.h", "float.h", "limits.h", "locale.h",
    "math.h", "setjmp.h", "signal.h", "stdarg.h", "stddef.h", "stdio.h",
    "stdlib.h", "string.h", "time.h",
}
ALLOWED_EXTRA_HEADERS = {"stdint.h"}
POST_C90_HEADERS = {
    "stdbool.h", "inttypes.h", "complex.h", "fenv.h", "tgmath.h",
    "stdalign.h", "stdatomic.h", "stdnoreturn.h", "threads.h", "uchar.h",
    "wchar.h", "wctype.h", "iso646.h", "stdckdint.h", "stdbit.h",
}

# name -> (severity, message)
BANNED_CALLS = {
    "gets": ("error", "no bounds; removed in C11. Use fgets"),
    "strcpy": ("error", "unbounded copy; copy with a known length (memcpy) "
               "after checking it fits"),
    "strcat": ("error", "unbounded append; track lengths and memcpy"),
    "sprintf": ("error", "unbounded output; C90 has no snprintf. Size the "
                "buffer from the format, or build strings piecewise"),
    "vsprintf": ("error", "unbounded output"),
    "snprintf": ("error", "C99 function"),
    "vsnprintf": ("error", "C99 function"),
    "scanf": ("error", "unchecked parsing; read lines with fgets, parse "
              "with strtol/strtoul/strtod"),
    "fscanf": ("error", "unchecked parsing; use fgets + strtol family"),
    "sscanf": ("error", "overflow on %d is undefined; parse with strtol/"
               "strtoul/strtod"),
    "atoi": ("error", "no error detection, overflow is undefined; use "
             "strtol (CERT ERR34-C wiki, MISRA 21.7)"),
    "atol": ("error", "use strtol (CERT ERR34-C wiki, MISRA 21.7)"),
    "atof": ("error", "use strtod (CERT ERR34-C wiki, MISRA 21.7)"),
    "strtok": ("error", "hidden static state, modifies input; write a "
               "tokenizer that takes explicit state"),
    "rand": ("error", "poor, implementation-specific PRNG (CERT MSC30-C)"),
    "srand": ("error", "see rand (CERT MSC32-C)"),
    "system": ("error", "command injection risk (CERT ENV33-C, "
               "MISRA 21.8)"),
    "setjmp": ("error", "non-local jumps bypass cleanup (MISRA 21.4)"),
    "longjmp": ("error", "non-local jumps bypass cleanup (MISRA 21.4)"),
    "tmpnam": ("error", "race between naming and opening (CERT FIO21-C rec.)"),
    "tmpfile": ("warning", "file location and permissions are "
                "implementation-defined"),
    "signal": ("warning", "signal handling is almost entirely "
               "implementation-defined (MISRA 21.5); isolate it"),
    "raise": ("warning", "see signal (MISRA 21.5)"),
    "asctime": ("warning", "static buffer, overflow on odd dates "
                "(CERT MSC33-C)"),
    "ctime": ("warning", "static buffer (MISRA 21.20)"),
    "gmtime": ("warning", "static buffer; copy the result at once"),
    "localtime": ("warning", "static buffer; copy the result at once"),
    "abort": ("warning", "library code must return an error, never "
              "terminate (house rule; MISRA 21.8)"),
    "exit": ("warning", "library code must return an error, never "
             "terminate (house rule; MISRA 21.8)"),
    "getenv": ("warning", "returned string is shared and may be "
               "overwritten (CERT ENV34-C); copy it"),
    "alloca": ("error", "not standard; unbounded stack use"),
    "strdup": ("error", "not C90 (POSIX/C23)"),
    "strndup": ("error", "not C90"),
    "strlcpy": ("error", "not standard C"),
    "strlcat": ("error", "not standard C"),
    "bzero": ("error", "not standard C; use memset"),
    "bcopy": ("error", "not standard C; use memmove"),
    "itoa": ("error", "not standard C"),
    "strncpy": ("warning", "does not always NUL-terminate and pads with "
                "zeros; prefer an explicit length check + memcpy"),
    "strncat": ("warning", "size argument is easy to get wrong "
                "(CERT STR31-C)"),
    "memcpy": (None, None),  # placeholder, checked elsewhere
}
HEAP_CALLS = {"malloc", "calloc", "realloc", "free"}
CTYPE_CALLS = {
    "isalnum", "isalpha", "iscntrl", "isdigit", "isgraph", "islower",
    "isprint", "ispunct", "isspace", "isupper", "isxdigit", "tolower",
    "toupper",
}
ALLOWED_DUNDER = {"__FILE__", "__LINE__", "__DATE__", "__TIME__",
                  "__STDC__", "_IOFBF", "_IOLBF", "_IONBF"}
CONDITIONAL_DUNDER = {"__STDC_VERSION__", "__GNUC__", "__clang__",
                      "_MSC_VER", "__cplusplus"}

TOKEN_RE = re.compile(r"""
    (?P<ws>[ \t\f\v\r]+)
  | (?P<nl>\n)
  | (?P<ident>[A-Za-z_][A-Za-z0-9_]*)
  | (?P<number>\.?[0-9](?:[eEpP][+-]|[A-Za-z0-9_.])*)
  | (?P<string>"(?:[^"\\\n]|\\.)*")
  | (?P<char>'(?:[^'\\\n]|\\.)*')
  | (?P<punct>\.\.\.|<<=|>>=|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||
              \*=|/=|%=|\+=|-=|&=|\^=|\|=|\#\#|[][(){}.&*+\-~!/%<>^|?:;=,#])
  | (?P<other>.)
""", re.VERBOSE)


class Finding(object):
    def __init__(self, path, line, rule, severity, message):
        self.path = path
        self.line = line
        self.rule = rule
        self.severity = severity
        self.message = message

    def text(self):
        return "%s:%d: [%s] %s: %s" % (self.path, self.line, self.rule,
                                       self.severity, self.message)


class Token(object):
    def __init__(self, kind, value, line):
        self.kind = kind
        self.value = value
        self.line = line

    def __repr__(self):
        return "%s(%r)@%d" % (self.kind, self.value, self.line)


# ----------------------------------------------------------------------
# Source preparation
# ----------------------------------------------------------------------

def strip_comments(src, findings, path):
    """Blank out comments (keeping newlines and columns) and report //
    comments, nested /* and unterminated comments. Returns the code text.
    """
    out = []
    i = 0
    n = len(src)
    line = 1
    state = "code"
    while i < n:
        c = src[i]
        nxt = src[i + 1] if i + 1 < n else ""
        if state == "code":
            if c == "/" and nxt == "*":
                state = "block"
                out.append("  ")
                i += 2
                continue
            if c == "/" and nxt == "/":
                findings.append(Finding(path, line, "L007", "error",
                                        "// comment is not C90; use /* */"))
                state = "line"
                out.append("  ")
                i += 2
                continue
            if c == '"' or c == "'":
                quote = c
                out.append(c)
                i += 1
                while i < n and src[i] != quote and src[i] != "\n":
                    if src[i] == "\\" and i + 1 < n:
                        out.append(src[i:i + 2])
                        if src[i + 1] == "\n":
                            line += 1
                        i += 2
                        continue
                    out.append(src[i])
                    i += 1
                if i < n and src[i] == quote:
                    out.append(quote)
                    i += 1
                continue
            if c == "\n":
                line += 1
            out.append(c)
            i += 1
        elif state == "block":
            if c == "/" and nxt == "*":
                findings.append(Finding(path, line, "L008", "warning",
                                        "/* inside a comment (MISRA 3.1)"))
            if c == "*" and nxt == "/":
                state = "code"
                out.append("  ")
                i += 2
                continue
            if c == "\n":
                line += 1
                out.append("\n")
            else:
                out.append(" ")
            i += 1
        else:  # line comment
            if c == "\n":
                state = "code"
                line += 1
                out.append("\n")
            else:
                out.append(" ")
            i += 1
    if state == "block":
        findings.append(Finding(path, line, "L009", "error",
                                "unterminated comment"))
    return "".join(out)


def split_directives(code):
    """Separate preprocessor directives from code.

    Returns (code_without_directives, directives) where directives is a
    list of (line_number, text) with continuations joined.
    """
    lines = code.split("\n")
    kept = []
    directives = []
    i = 0
    while i < len(lines):
        ln = lines[i]
        if ln.lstrip().startswith("#"):
            start = i
            text = ln
            kept.append("")
            while text.endswith("\\") and i + 1 < len(lines):
                i += 1
                text = text[:-1] + " " + lines[i]
                kept.append("")
            directives.append((start + 1, text.strip()))
        else:
            kept.append(ln)
        i += 1
    return "\n".join(kept), directives


def tokenize(code):
    tokens = []
    line = 1
    for m in TOKEN_RE.finditer(code):
        kind = m.lastgroup
        value = m.group(kind)
        if kind == "nl":
            line += 1
            continue
        if kind == "ws":
            continue
        tokens.append(Token(kind, value, line))
        line += value.count("\n")
    return tokens


# ----------------------------------------------------------------------
# Checks
# ----------------------------------------------------------------------

class Linter(object):
    def __init__(self, path, src, opts):
        self.path = path
        self.src = src
        self.opts = opts
        self.findings = []
        self.module = os.path.splitext(os.path.basename(path))[0]
        self.is_header = path.endswith(".h")
        self.house = opts["profile"] == "house"
        self.macros = set()
        self.typedefs = set(STD_TYPE_NAMES)
        self.result_funcs = set()

    def add(self, line, rule, severity, message):
        self.findings.append(Finding(self.path, line, rule, severity,
                                     message))

    # -- layout ---------------------------------------------------------
    def check_layout(self, raw_lines):
        for idx, ln in enumerate(raw_lines, 1):
            if "\t" in ln:
                self.add(idx, "L001", "error", "tab character; indent with "
                         "spaces only")
            if ln.rstrip("\n") != ln.rstrip():
                self.add(idx, "L006", "warning", "trailing whitespace")
            if len(ln.rstrip("\n")) > self.opts["max_line"]:
                self.add(idx, "L005", "warning",
                         "line longer than %d columns" %
                         self.opts["max_line"])
            if re.search(r"\?\?[=/'()!<>\-]", ln):
                self.add(idx, "L043", "warning",
                         "trigraph sequence (??x) is replaced in C90 "
                         "even inside strings (MISRA 4.2)")

    def check_layout_code(self, code_lines):
        """Layout checks that must ignore comments."""
        prev = ""
        for idx, ln in enumerate(code_lines, 1):
            stripped = ln.strip()
            if not stripped:
                continue
            if stripped == "{" and self.house:
                self.add(idx, "L003", "error", "opening brace on its own "
                         "line; put it at the end of the previous line")
            if self.house and re.match(r"^(else\b|while\s*\(.*\)\s*;)",
                                       stripped) and prev == "}":
                self.add(idx, "L004", "error", "'%s' must follow '}' on the "
                         "same line" % stripped.split()[0])
            if self.house and not stripped.startswith("#"):
                indent = len(ln) - len(ln.lstrip(" "))
                if indent % 2 != 0 and prev.endswith((";", "{", "}")):
                    self.add(idx, "L002", "error", "indentation is not a "
                             "multiple of 2 spaces")
            prev = stripped

    # -- directives -----------------------------------------------------
    def check_directives(self, directives):
        guard_ok = False
        first = None
        for (line, text) in directives:
            m = re.match(r"#\s*(\w+)\s*(.*)", text)
            if not m:
                continue
            name, rest = m.group(1), m.group(2).strip()
            if first is None:
                first = (name, rest, line)
            if name == "include":
                hm = re.match(r'[<"]([^>"]+)[>"]', rest)
                if hm:
                    header = hm.group(1)
                    base = os.path.basename(header)
                    if header.endswith(".c"):
                        self.add(line, "L014", "error",
                                 "never #include a .c file")
                    elif rest.startswith("<"):
                        if base in POST_C90_HEADERS:
                            self.add(line, "L011", "error",
                                     "<%s> is not C90 (only <stdint.h> is "
                                     "allowed beyond C90)" % header)
                        elif (base not in C90_HEADERS and
                              base not in ALLOWED_EXTRA_HEADERS):
                            self.add(line, "L012", "warning",
                                     "<%s> is not a standard C90 header; "
                                     "confine platform code to one module"
                                     % header)
            elif name == "define":
                dm = re.match(r"([A-Za-z_]\w*)(\(([^)]*)\))?\s*(.*)", rest)
                if dm:
                    macro = dm.group(1)
                    self.macros.add(macro)
                    self.check_reserved(macro, line)
                    if self.house and macro != macro.upper():
                        self.add(line, "L024", "error",
                                 "macro '%s' must be UPPERCASE" % macro)
                    if dm.group(2) is not None:
                        params = [p.strip() for p in
                                  dm.group(3).split(",") if p.strip()]
                        self.check_macro_body(macro, params,
                                              dm.group(4), line)
            elif name in ("undef",):
                self.add(line, "L015", "warning",
                         "#undef (MISRA 20.5)")
            elif name == "pragma":
                self.add(line, "L016", "warning",
                         "#pragma behavior is implementation-defined")
            elif name in ("if", "elif"):
                if re.search(r"\b(__GNUC__|__clang__|_MSC_VER)\b", rest):
                    self.add(line, "L017", "note",
                             "compiler-specific conditional; keep these in "
                             "one portability header")
        if self.is_header:
            if first is not None and first[0] == "ifndef":
                guard = first[1].split()[0] if first[1] else ""
                for (line, text) in directives[1:2]:
                    if re.match(r"#\s*define\s+%s\b" % re.escape(guard),
                                text):
                        guard_ok = True
                if guard.startswith("_"):
                    self.add(first[2], "L013", "error",
                             "include guard '%s' is a reserved identifier"
                             % guard)
            if not guard_ok:
                self.add(1, "L032", "error", "header has no include guard "
                         "(#ifndef NAME_H / #define NAME_H first; "
                         "MISRA Dir 4.10)")

    def check_macro_body(self, macro, params, body, line):
        toks = [t for t in tokenize(body)]
        for i, t in enumerate(toks):
            if t.kind != "ident" or t.value not in params:
                continue
            prev = toks[i - 1].value if i > 0 else ""
            nxt = toks[i + 1].value if i + 1 < len(toks) else ""
            if prev in ("#", "##") or nxt == "##":
                continue
            if prev in ("(", ",") and nxt in (")", ","):
                continue
            self.add(line, "L044", "warning",
                     "parameter '%s' of macro %s is not parenthesized "
                     "(MISRA 20.7, CERT PRE01-C rec.)" % (t.value, macro))
            break
        semis = [t for t in toks if t.value == ";"]
        if semis and toks and toks[0].value != "do":
            self.add(line, "L045", "warning",
                     "multi-statement macro %s should be wrapped in "
                     "do { ... } while (0) (CERT PRE10-C rec.)" % macro)

    def check_reserved(self, name, line):
        if name in ALLOWED_DUNDER or name in CONDITIONAL_DUNDER:
            return
        if name.startswith("__") or re.match(r"^_[A-Z]", name):
            self.add(line, "L013", "error", "'%s' is reserved for the "
                     "implementation in every scope (C90 7.1.3; CERT "
                     "DCL37-C; MISRA 21.2)" % name)
        elif name.startswith("_"):
            self.add(line, "L013", "error", "'%s': identifiers starting "
                     "with '_' are reserved at file scope (C90 7.1.3)"
                     % name)

    # -- tokens -----------------------------------------------------------
    def check_tokens(self, toks):
        n = len(toks)
        for i, t in enumerate(toks):
            v = t.value
            if t.kind == "ident":
                if v in POST_C90_KEYWORDS:
                    self.add(t.line, "L010", "error", "'%s': %s" %
                             (v, POST_C90_KEYWORDS[v]))
                if v == "long" and i + 1 < n and toks[i + 1].value == "long":
                    self.add(t.line, "L010", "error",
                             "'long long' is not C90; use int64_t from "
                             "port.h where PORT_HAVE_INT64 is defined")
                if v == "for" and i + 2 < n and toks[i + 1].value == "(" \
                        and (toks[i + 2].value in TYPE_KEYWORDS or
                             toks[i + 2].value in self.typedefs or
                             toks[i + 2].value.endswith("_t")):
                    self.add(t.line, "L010", "error",
                             "declaration in a for statement is C99; "
                             "declare the counter at the top of the "
                             "function")
                if v.startswith("__builtin_"):
                    self.add(t.line, "L010", "error",
                             "'%s' is a compiler extension" % v)
                if v not in POST_C90_KEYWORDS:
                    self.check_reserved(v, t.line)
                if (self.house and re.search(r"[a-z]", v) and
                        re.search(r"[A-Z]", v) and v not in self.macros):
                    self.add(t.line, "L024", "error",
                             "'%s' mixes case; identifiers are lower snake "
                             "case, macros UPPERCASE" % v)
                is_call = i + 1 < n and toks[i + 1].value == "("
                prev_v = toks[i - 1].value if i > 0 else ""
                if is_call and prev_v not in (".", "->"):
                    self.check_call(v, toks, i)
            elif t.kind == "number":
                if re.match(r"^0[0-9]+[uUlL]*$", v):
                    self.add(t.line, "L030", "error",
                             "octal constant %s (MISRA 7.1); write it in "
                             "decimal or hex" % v)
                if re.search(r"[0-9a-fA-F.]l[uU]?$|[0-9]u?l$", v):
                    self.add(t.line, "L031", "error",
                             "lowercase 'l' suffix in %s looks like 1 "
                             "(MISRA 7.3)" % v)
            elif t.kind == "punct" and v == "(":
                # (void **)&x : casting the address of a typed pointer
                window = "".join(x.value for x in toks[i:i + 6])
                if window.startswith("(void**)&"):
                    self.add(t.line, "L033", "error",
                             "(void **)&p: writing a void * through it "
                             "into a typed pointer is undefined (CERT "
                             "EXP39-C). Use a void * temporary")
            elif t.kind == "punct" and v == "{" and i > 0:
                # designated initializers: { .x = or , .x =
                if (i + 2 < n and toks[i + 1].value == "." and
                        toks[i + 2].kind == "ident"):
                    self.add(t.line, "L010", "error",
                             "designated initializer is C99")
            elif t.kind == "punct" and v == "," and i + 3 < n:
                if (toks[i + 1].value == "." and toks[i + 2].kind == "ident"
                        and toks[i + 3].value == "="):
                    self.add(t.line, "L010", "error",
                             "designated initializer is C99")
            elif t.kind == "other" and v == "$":
                self.add(t.line, "L010", "error",
                         "'$' in identifiers is an extension")

    def check_call(self, name, toks, i):
        if name in BANNED_CALLS and BANNED_CALLS[name][0] is not None:
            sev, msg = BANNED_CALLS[name]
            if name in ("abort", "exit") and self.module.startswith("test"):
                return
            self.add(toks[i].line, "L020", sev, "%s(): %s" % (name, msg))
        if (name in HEAP_CALLS and self.house and
                not self.opts["allow_heap"] and self.module != "mem"):
            self.add(toks[i].line, "L021", "warning",
                     "%s() outside the mem module; use mem_alloc/"
                     "mem_free so every allocation is checked and "
                     "testable" % name)
        if name in CTYPE_CALLS:
            arg = "".join(x.value for x in toks[i + 2:i + 6])
            if not arg.startswith("(unsignedchar)") and not arg.startswith(
                    "(int)(unsignedchar)"):
                self.add(toks[i].line, "L040", "note",
                         "%s(): the argument must be EOF or an unsigned "
                         "char value; cast plain char with (unsigned char) "
                         "(CERT STR37-C, MISRA 21.13)" % name)
        if name == "fflush":
            arg = "".join(x.value for x in toks[i + 2:i + 4])
            if arg.startswith("stdin"):
                self.add(toks[i].line, "L042", "error",
                         "fflush(stdin) is undefined")
        if name == "feof":
            j = i - 1
            while j >= 0 and j > i - 6:
                if toks[j].value == "while":
                    self.add(toks[i].line, "L041", "warning",
                             "while (!feof(...)) runs one iteration too "
                             "many; test the read function's return value "
                             "instead (CERT FIO34-C spirit)")
                    break
                j -= 1
        if name in ("va_start", "va_arg"):
            self.add(toks[i].line, "L038", "note",
                     "<stdarg.h> use (MISRA 17.1): keep it to one thin "
                     "wrapper and validate every argument type")

    # -- structure: functions ---------------------------------------------
    def collect_result_funcs(self, src):
        """Names of functions declared to return result_t, from this file
        and from the project headers it includes (searched next to the
        file and in -I directories)."""
        texts = [src]
        dirs = [os.path.dirname(self.path) or "."] + self.opts["include"]
        for m in re.finditer(r'#\s*include\s*"([^"]+)"', src):
            for d in dirs:
                cand = os.path.join(d, m.group(1))
                if os.path.isfile(cand):
                    try:
                        with open(cand, "r") as fh:
                            texts.append(fh.read())
                    except (IOError, OSError):
                        pass
                    break
        for text in texts:
            for m in re.finditer(r"\bresult_t\s*\(?\s*\*?\s*([a-z_][a-z0-9_]*)"
                                 r"\s*\(", text):
                self.result_funcs.add(m.group(1))

    def find_typedefs(self, toks):
        n = len(toks)
        i = 0
        while i < n:
            if toks[i].value == "typedef":
                depth = 0
                j = i + 1
                last_ident = None
                paren_ident = None
                while j < n:
                    v = toks[j].value
                    if v in ("{", "("):
                        depth += 1
                        if v == "(" and j + 2 < n and toks[j + 1].value == "*":
                            paren_ident = toks[j + 2].value
                    elif v in ("}", ")"):
                        depth -= 1
                    elif v == ";" and depth == 0:
                        break
                    elif toks[j].kind == "ident" and depth == 0:
                        last_ident = v
                    j += 1
                name = paren_ident or last_ident
                if name:
                    self.typedefs.add(name)
                i = j
            i += 1

    def find_functions(self, toks):
        """Yield (name, is_static, ret_tokens, body_start, body_end)."""
        n = len(toks)
        depth = 0
        stmt_start = 0
        i = 0
        while i < n:
            v = toks[i].value
            if v == "{":
                if depth == 0 and i > 0 and toks[i - 1].value == ")":
                    # find the matching '(' of the parameter list
                    j = i - 1
                    pd = 0
                    while j >= stmt_start:
                        if toks[j].value == ")":
                            pd += 1
                        elif toks[j].value == "(":
                            pd -= 1
                            if pd == 0:
                                break
                        j -= 1
                    name_idx = j - 1
                    end = self.match_brace(toks, i)
                    if name_idx >= stmt_start and toks[name_idx].kind == "ident":
                        head = toks[stmt_start:name_idx]
                        yield (toks[name_idx].value,
                               any(t.value == "static" for t in head),
                               head, i, end, toks[name_idx].line)
                    i = end + 1
                    stmt_start = i
                    continue
                depth += 1
            elif v == "}":
                depth -= 1
                if depth == 0:
                    stmt_start = i + 1
            elif v == ";" and depth == 0:
                stmt_start = i + 1
            i += 1

    @staticmethod
    def match_brace(toks, i):
        depth = 0
        for j in range(i, len(toks)):
            if toks[j].value == "{":
                depth += 1
            elif toks[j].value == "}":
                depth -= 1
                if depth == 0:
                    return j
        return len(toks) - 1

    @staticmethod
    def match_paren(toks, i):
        depth = 0
        for j in range(i, len(toks)):
            if toks[j].value == "(":
                depth += 1
            elif toks[j].value == ")":
                depth -= 1
                if depth == 0:
                    return j
        return len(toks) - 1

    def is_type_start(self, toks, k):
        t = toks[k]
        if t.value in TYPE_KEYWORDS:
            return True
        if t.kind == "ident" and (t.value in self.typedefs or
                                  t.value.endswith("_t")):
            if k + 1 < len(toks):
                nxt = toks[k + 1]
                return nxt.kind == "ident" or nxt.value == "*"
        if t.value == "FUNCTION_ENTER":
            return True
        return False

    def check_function(self, name, is_static, head, start, end, line, toks):
        body = toks[start:end + 1]
        # Count lines that hold code (blank and comment-only lines are
        # free, so formatter-inserted spacing does not count).
        length = len(set(t.line for t in body))
        if self.house and length > self.opts["max_function"]:
            self.add(line, "L028", "warning",
                     "function %s has %d lines of code; keep functions "
                     "short enough to read on one screen (Power of 10, "
                     "rule 4)" % (name, length))

        # naming
        if self.house and name != "main":
            prefix = self.module + "_"
            if is_static and name.startswith(prefix):
                self.add(line, "L024", "error",
                         "static function %s must not carry the module "
                         "prefix '%s'" % (name, prefix))
            if not is_static and not name.startswith(prefix) and \
                    not self.module.startswith("test"):
                self.add(line, "L024", "error",
                         "public function %s must start with '%s' (or be "
                         "static if only this file uses it)" %
                         (name, prefix))
            ret = " ".join(t.value for t in head if t.value not in
                           ("static", "extern"))
            if ret != "result_t" and not (self.module.startswith("test")
                                          and is_static):
                self.add(line, "L023", "warning",
                         "%s returns '%s'; house style returns result_t "
                         "(exceptions: main, test cases, callbacks whose "
                         "signature is fixed by the standard library)"
                         % (name, ret))

        # returns: exactly one, and it must be the last statement
        exits = [k for k in range(len(body)) if body[k].value in
                 ("return", "FUNCTION_LEAVE")]
        if self.house and len(exits) > 1:
            self.add(body[exits[1]].line, "L025", "error",
                     "function %s has %d exits; use one exit at the end "
                     "(goto leave) (MISRA 15.5)" % (name, len(exits)))
        elif self.house and len(exits) == 1:
            k = exits[0]
            semi = k
            while semi < len(body) and body[semi].value != ";":
                semi += 1
            if semi + 1 != len(body) - 1:
                self.add(body[k].line, "L025", "error",
                         "the return in %s is not the last statement" % name)

        depth = 0
        decl_phase = True
        k = 1
        prev = "{"
        labels = {}
        gotos = []
        while k < len(body) - 1:
            t = body[k]
            v = t.value
            stmt_start = prev in ("{", "}", ";") or (
                prev == ":" and k >= 2 and body[k - 2].kind == "ident")
            if v == "{":
                depth += 1
            elif v == "}":
                depth -= 1
            if stmt_start and v not in ("{", "}"):
                if self.is_type_start(body, k):
                    stmt_end = k
                    while stmt_end < len(body) and body[stmt_end].value != ";":
                        if body[stmt_end].value == "{":
                            stmt_end = self.match_brace(body, stmt_end)
                        stmt_end += 1
                    if self.house and depth > 0:
                        self.add(t.line, "L026", "error",
                                 "declaration inside a nested block; "
                                 "declare every variable at the top of "
                                 "the function")
                    elif self.house and not decl_phase:
                        self.add(t.line, "L026", "error",
                                 "declaration after statements")
                    elif self.house and v != "FUNCTION_ENTER":
                        self.check_initialized(body[k:stmt_end], t.line)
                    prev = ";"
                    k = stmt_end + 1
                    continue
                else:
                    decl_phase = False
            if stmt_start and t.kind == "ident" and \
                    v in self.result_funcs and k + 1 < len(body) and \
                    body[k + 1].value == "(":
                close = self.match_paren(body, k + 1)
                if close + 1 < len(body) and body[close + 1].value == ";":
                    self.add(t.line, "L037", "error",
                             "result of %s() is ignored; assign it to res "
                             "and test it with if (!IS_OK (res)), or "
                             "discard it with (void) in the leave block "
                             "(MISRA 17.7, Dir 4.7)" % v)
            if t.kind == "ident" and k + 1 < len(body) and \
                    body[k + 1].value == ":" and stmt_start and \
                    v not in ("default",):
                labels[v] = k
            if v == "goto" and k + 1 < len(body):
                gotos.append((body[k + 1].value, k, t.line))
            if v in ("if", "while", "for", "switch") and \
                    k + 1 < len(body) and body[k + 1].value == "(":
                close = self.match_paren(body, k + 1)
                if v in ("if", "while"):
                    self.check_condition(body[k + 2:close], t.line)
                nxt = body[close + 1].value if close + 1 < len(body) else ""
                is_do_while = v == "while" and nxt == ";"
                if v != "switch" and not is_do_while and nxt != "{":
                    self.add(t.line, "L027", "error",
                             "'%s' body must be a { } block (MISRA 15.6)"
                             % v)
                if v == "switch" and nxt == "{":
                    send = self.match_brace(body, close + 1)
                    sdepth = 0
                    has_default = False
                    for q in range(close + 1, send + 1):
                        if body[q].value == "{":
                            sdepth += 1
                        elif body[q].value == "}":
                            sdepth -= 1
                        elif body[q].value == "default" and sdepth == 1:
                            has_default = True
                        elif body[q].value == "switch" and sdepth >= 1:
                            break
                    if not has_default:
                        self.add(t.line, "L029", "error",
                                 "switch without default (MISRA 16.4)")
            if v == "else" and k + 1 < len(body) and \
                    body[k + 1].value not in ("{", "if"):
                self.add(t.line, "L027", "error",
                         "'else' body must be a { } block (MISRA 15.6)")
            if v == "do" and k + 1 < len(body) and body[k + 1].value != "{":
                self.add(t.line, "L027", "error",
                         "'do' body must be a { } block (MISRA 15.6)")
            if t.kind == "ident" and v == name and k + 1 < len(body) and \
                    body[k + 1].value == "(":
                self.add(t.line, "L036", "warning",
                         "%s calls itself; recursion has no provable stack "
                         "bound (MISRA 17.2, Power of 10 rule 1)" % name)
            prev = v
            k += 1

        uses_leave_macros = any(b.value in ("LEAVE", "LEAVE_RESULT")
                                  for b in body)
        for (target, pos, gline) in gotos:
            if self.house:
                self.add(gline, "L034", "error",
                         "hand-written goto; use LEAVE (code) or "
                         "LEAVE_RESULT (r), which jump to leave")
            if target != "leave":
                self.add(gline, "L034", "error",
                         "goto %s: the only allowed target is the single "
                         "'leave' label" % target)
            elif "leave" in labels and labels["leave"] < pos:
                self.add(gline, "L034", "error",
                         "backward goto (MISRA 15.2)")
        for lab in labels:
            if lab != "leave" and self.house:
                self.add(body[labels[lab]].line, "L034", "warning",
                         "label '%s': the only label should be 'leave'"
                         % lab)
        if uses_leave_macros and "leave" not in labels:
            self.add(line, "L034", "error",
                     "%s uses LEAVE/LEAVE_RESULT but has no `leave:` label"
                     % name)

    def check_initialized(self, decl, line):
        # split declarators on top-level commas
        depth = 0
        parts = [[]]
        for t in decl:
            if t.value in ("(", "[", "{"):
                depth += 1
            elif t.value in (")", "]", "}"):
                depth -= 1
            if t.value == "," and depth == 0:
                parts.append([])
                continue
            parts[-1].append(t)
        for p in parts:
            vals = [t.value for t in p]
            if "=" in vals:
                continue
            if "(" in vals and vals.index("(") > 0 and \
                    "extern" not in vals:
                # block-scope function declaration
                continue
            if "typedef" in vals or "extern" in vals:
                continue
            if vals and vals[0] == "static":
                continue  # static locals are zero-initialized
            self.add(line, "L022", "error",
                     "variable declared without an initializer; define "
                     "and initialize every variable at the top of the "
                     "function")
            return

    def check_condition(self, cond, line):
        for t in cond:
            if t.value == "=":
                self.add(line, "L035", "error",
                         "assignment inside a condition (MISRA 13.4, "
                         "CERT EXP45-C); assign first, then test")
                return

    # -- driver -------------------------------------------------------------
    def run(self):
        raw_lines = self.src.split("\n")
        self.check_layout(raw_lines)
        code = strip_comments(self.src, self.findings, self.path)
        self.check_layout_code(code.split("\n"))
        code_nodir, directives = split_directives(code)
        self.check_directives(directives)
        toks = tokenize(code_nodir)
        self.collect_result_funcs(self.src)
        self.find_typedefs(toks)
        self.check_tokens(toks)
        for (name, is_static, head, start, end, line) in \
                self.find_functions(toks):
            self.check_function(name, is_static, head, start, end, line,
                                toks)
        if not self.src.endswith("\n"):
            self.add(len(raw_lines), "L046", "error",
                     "file does not end with a newline (undefined in C90)")
        if not self.house:
            self.findings = [f for f in self.findings if f.rule not in
                             HOUSE_ONLY]
        # Documented deviations: a comment "c90lint: allow L020" on the
        # reported line suppresses that rule on that line only.
        kept = []
        for f in self.findings:
            text = raw_lines[f.line - 1] if 0 < f.line <= len(raw_lines) \
                else ""
            m = re.search(r"c90lint:\s*allow\s+([L0-9, ]+)", text)
            if m and f.rule in re.findall(r"L[0-9]+", m.group(1)):
                continue
            kept.append(f)
        self.findings = kept
        return self.findings


HOUSE_ONLY = {"L002", "L003", "L004", "L005", "L021", "L022", "L023",
              "L024", "L025", "L026", "L028", "L034"}


def main(argv):
    opts = {"profile": "house", "max_line": 80, "max_function": 60,
            "allow_heap": False, "json": False, "include": []}
    files = []
    i = 1
    while i < len(argv):
        a = argv[i]
        if a == "--profile" and i + 1 < len(argv):
            opts["profile"] = argv[i + 1]
            i += 2
            continue
        if a == "--max-line" and i + 1 < len(argv):
            opts["max_line"] = int(argv[i + 1])
            i += 2
            continue
        if a == "--max-function" and i + 1 < len(argv):
            opts["max_function"] = int(argv[i + 1])
            i += 2
            continue
        if a.startswith("-I") and len(a) > 2:
            opts["include"].append(a[2:])
            i += 1
            continue
        if a == "--allow-heap":
            opts["allow_heap"] = True
        elif a == "--json":
            opts["json"] = True
        elif a in ("-h", "--help"):
            print(__doc__)
            return 0
        elif a.startswith("--"):
            sys.stderr.write("unknown option %s\n" % a)
            return 2
        else:
            files.append(a)
        i += 1
    if opts["profile"] not in ("house", "language") or not files:
        sys.stderr.write(__doc__)
        return 2
    findings = []
    for path in files:
        try:
            with open(path, "r") as fh:
                src = fh.read()
        except (IOError, OSError) as exc:
            sys.stderr.write("%s: %s\n" % (path, exc))
            return 2
        findings.extend(Linter(path, src, opts).run())
    order = {"error": 0, "warning": 1, "note": 2}
    findings.sort(key=lambda f: (f.path, f.line, order[f.severity], f.rule))
    if opts["json"]:
        print(json.dumps([f.__dict__ for f in findings], indent=2))
    else:
        for f in findings:
            print(f.text())
        counts = {}
        for f in findings:
            counts[f.severity] = counts.get(f.severity, 0) + 1
        print("%d error(s), %d warning(s), %d note(s)" % (
            counts.get("error", 0), counts.get("warning", 0),
            counts.get("note", 0)))
    return 1 if any(f.severity == "error" for f in findings) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
