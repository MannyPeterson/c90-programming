#!/bin/sh
# c90check.sh - run every available automatic check over C sources.
#
#   c90check.sh [-I DIR]... [-D MACRO]... [--profile language]
#               [--allow-heap] FILE...
#
#   --profile language  C90 and safety checks only (other people's code)
#   --allow-heap        pass to c90lint: allow malloc/free in these files
#
# 1. Compiles each .c file with every compiler found (gcc, clang, cc) in
#    strict C90 mode with the full warning set, in both BUILD_DEBUG and
#    BUILD_RELEASE modes (syntax and semantics only, no linking).
# 2. Runs c90lint.py (house style + C90 checks) over all files.
# 3. Runs cppcheck when it is installed.
# 4. In the house profile, checks layout against assets/uncrustify.cfg
#    with uncrustify when it is installed (c90format.sh --check).
#
# Exit status 0 only when no compiler printed a diagnostic (warnings are
# errors), c90lint reported no error, cppcheck reported no error, warning
# or portability finding, and (house profile) the layout check passed.
# Lint warnings and notes are printed but do not fail.

here=$(cd "$(dirname "$0")" && pwd)
incs=""
defs=""
lintopts=""
files=""
profile="house"

while [ $# -gt 0 ]; do
  case "$1" in
    -I) incs="$incs -I$2"; lintopts="$lintopts -I$2"; shift 2 ;;
    -I*) incs="$incs $1"; lintopts="$lintopts $1"; shift ;;
    -D) defs="$defs -D$2"; shift 2 ;;
    -D*) defs="$defs $1"; shift ;;
    --profile) lintopts="$lintopts --profile $2"; profile="$2"; shift 2 ;;
    --allow-heap) lintopts="$lintopts --allow-heap"; shift ;;
    *) files="$files $1"; shift ;;
  esac
done

if [ -z "$files" ]; then
  echo "usage: c90check.sh [-I DIR]... [-D MACRO]... [--profile language] [--allow-heap] FILE..." >&2
  exit 2
fi

std="-std=c90 -pedantic-errors -Werror"
warn="-Wall -Wextra -Wshadow -Wconversion -Wsign-conversion \
-Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
-Wdeclaration-after-statement -Wcast-qual -Wcast-align -Wwrite-strings \
-Wundef -Wpointer-arith -Wswitch-default -Wswitch-enum -Wformat=2 \
-Wmissing-declarations -Wredundant-decls -Wnested-externs \
-Wbad-function-cast -Wfloat-equal -Wvla"

status=0
compilers=""
for c in gcc clang; do
  if command -v "$c" >/dev/null 2>&1; then compilers="$compilers $c"; fi
done
if [ -z "$compilers" ] && command -v cc >/dev/null 2>&1; then
  compilers="cc"
fi

echo "== compile (strict C90)"
for f in $files; do
  case "$f" in *.c) ;; *) continue ;; esac
  for c in $compilers; do
    for mode in BUILD_DEBUG BUILD_RELEASE; do
      # shellcheck disable=SC2086
      if ! out=$($c $std $warn -D$mode $defs $incs -fsyntax-only "$f" 2>&1)
      then
        status=1
      fi
      if [ -n "$out" ]; then
        echo "-- $c -D$mode $f"
        echo "$out"
      fi
    done
  done
done
[ -z "$compilers" ] && echo "(no compiler found)"

echo "== c90lint"
# shellcheck disable=SC2086
python3 "$here/c90lint.py" $lintopts $files || status=1

echo "== cppcheck"
if command -v cppcheck >/dev/null 2>&1; then
  # variableScope, unreadVariable and redundantInitialization conflict
  # with the house rule "declare and initialize everything at the top of
  # the function";
  # unusedStructMember fires on alignment unions. Style findings are
  # printed as advice; errors, warnings and portability findings fail.
  # shellcheck disable=SC2086
  out=$(cppcheck --std=c89 --enable=warning,style,portability,performance \
    --suppress=variableScope --suppress=unreadVariable \
    --suppress=unusedStructMember --suppress=redundantInitialization \
    --suppress=missingIncludeSystem \
    --inline-suppr -q $incs $defs $files 2>&1)
  [ -n "$out" ] && echo "$out"
  if echo "$out" | grep -Eq ': (error|warning|portability):'; then
    status=1
  fi
else
  echo "(cppcheck not installed; pip install cppcheck, or your package manager)"
fi

echo "== uncrustify layout"
if [ "$profile" != "house" ]; then
  echo "(skipped: --profile $profile)"
elif command -v "${UNCRUSTIFY:-uncrustify}" >/dev/null 2>&1; then
  # shellcheck disable=SC2086
  sh "$here/c90format.sh" --check $files || status=1
else
  echo "(uncrustify not installed; see c90format.sh for how to install)"
fi

if [ $status -eq 0 ]; then
  echo "== PASS"
else
  echo "== FAIL"
fi
exit $status
