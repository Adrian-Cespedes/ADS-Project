#!/usr/bin/env bash
# Fetch real SARS-CoV-2 genomes and build the "real numbers" corpus for the demo.
# One-time setup; needs network access to NCBI. After this, run:
#
#   scripts/run_app.sh data/sars.txt
#
# Usage: scripts/setup_demo.sh [count]   (default 300 genomes, ~9 MB)
set -euo pipefail
cd "$(dirname "$0")/.."

COUNT="${1:-300}"
PY=python
[ -x .venv/bin/python ] && PY=.venv/bin/python

echo "1/3  fetching $COUNT complete SARS-CoV-2 genomes from NCBI..."
"$PY" scripts/fetch_sarscov2.py data/sars.fasta "$COUNT"

echo "2/3  building the corpus + genome boundaries..."
"$PY" scripts/fasta_to_corpus.py data/sars.txt data/sars.fasta --sep '$'

echo "3/3  index stats:"
./build/rindex info data/sars.txt

echo
echo "done. Launch the demo on the real corpus with:"
echo "  scripts/run_app.sh data/sars.txt"
