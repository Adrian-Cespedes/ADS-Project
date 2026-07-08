#!/usr/bin/env bash
# Launch the pangenome marker scanner (custom web UI over the C++ engine).
#
#   scripts/run_app.sh [corpus]
#
# With no argument it uses data/demo_pangenome.txt (built by gen_demo_corpus.py),
# generating it on the fly if missing. Point it at a real corpus to show the
# real numbers, e.g.  scripts/run_app.sh data/sars1000.txt
set -euo pipefail
cd "$(dirname "$0")/.."

CORPUS="${1:-data/demo_pangenome.txt}"

if [ ! -x build/rindex ]; then
  echo "error: build/rindex not found. Build it first:" >&2
  echo "  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j" >&2
  exit 1
fi

if [ ! -f "$CORPUS" ]; then
  if [ "$CORPUS" = "data/demo_pangenome.txt" ]; then
    echo "default corpus missing -- generating it..."
    python scripts/gen_demo_corpus.py
  else
    echo "error: corpus not found: $CORPUS" >&2
    exit 1
  fi
fi

PY=python
[ -x .venv/bin/python ] && PY=.venv/bin/python

echo "serving $CORPUS at http://127.0.0.1:8000"
RINDEX_CORPUS="$CORPUS" exec "$PY" -m uvicorn app.server:app --port 8000
