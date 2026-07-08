#!/usr/bin/env bash
#
# One-shot setup for the r-index project: fetches the C++ dependency, builds the
# engine, and creates the Python environment used by the demo. Safe to re-run.
#
set -euo pipefail
cd "$(dirname "$0")"

PY=python3
command -v python3 >/dev/null 2>&1 || PY=python

if [ ! -d vendor/sdsl-lite ]; then
  echo "[1/3] fetching the SDSL C++ dependency"
  git clone --depth 1 https://github.com/xxsds/sdsl-lite vendor/sdsl-lite
else
  echo "[1/3] SDSL dependency already present"
fi

echo "[2/3] building the r-index engine"
cmake -S . -B build
cmake --build build -j

echo "[3/3] creating the Python environment for the demo"
if [ ! -d .venv ]; then
  "$PY" -m venv .venv
fi
.venv/bin/python -m pip install -r requirements.txt

echo
echo "Setup complete. Launch the demo with:"
echo "    scripts/run_app.sh"
