#!/bin/sh
# c90format.sh - format C sources with the house Uncrustify configuration.
#
#   c90format.sh FILE...          rewrite the files in place
#   c90format.sh --check FILE...  change nothing; list files that are not
#                                 formatted (exit 1 if any)
#
# The configuration is assets/uncrustify.cfg (written for Uncrustify
# 0.82.0). The uncrustify binary is taken from $UNCRUSTIFY, else PATH.

here=$(cd "$(dirname "$0")" && pwd)
cfg="$here/../assets/uncrustify.cfg"
bin="${UNCRUSTIFY:-uncrustify}"
check=0

if [ "$1" = "--check" ]; then
  check=1
  shift
fi
if [ $# -eq 0 ]; then
  echo "usage: c90format.sh [--check] FILE..." >&2
  exit 2
fi
if ! command -v "$bin" >/dev/null 2>&1; then
  cat >&2 <<'EOF'
uncrustify not found. Install it, then re-run:
  macOS:          brew install uncrustify
  Debian/Ubuntu:  sudo apt install uncrustify
  from source:    git clone --depth 1 --branch uncrustify-0.82.0 \
                    https://github.com/uncrustify/uncrustify.git
                  cd uncrustify && mkdir b && cd b && cmake .. && make
                  (then put b/uncrustify on PATH or set UNCRUSTIFY)
EOF
  exit 2
fi
case "$("$bin" --version 2>/dev/null)" in
  *0.82*) ;;
  *) echo "note: config written for Uncrustify 0.82.0; found $("$bin" --version 2>/dev/null)" >&2 ;;
esac

status=0
for f in "$@"; do
  if [ $check -eq 1 ]; then
    if ! "$bin" -c "$cfg" --check -q "$f" >/dev/null 2>&1; then
      echo "not formatted: $f"
      status=1
    fi
  else
    "$bin" -c "$cfg" --replace --no-backup -q "$f" || status=1
  fi
done
exit $status
