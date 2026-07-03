# r-index: pattern search in compressed space for repetitive collections

Final project — Advanced Data Structures.

An implementation of the **r-index**, a run-length compressed FM-index that
searches a text in space proportional to the number of BWT runs `r` instead of
the text length `n`. For highly repetitive collections (many near-identical
documents or genomes) `r << n`, so the index is orders of magnitude smaller
than a classic suffix array while still answering `count` and `locate` queries.

## The idea

```
Suffix Array  →  BWT / FM-index  →  r-index (run-length BWT, O(r) space)
```

The BWT of repetitive text collapses into a few long equal-letter runs. We
store only those `r` runs, not all `n` characters.

## The demo application: a pangenome marker scanner

A pangenome is a collection of near-identical genomes of one organism. Given
such a collection and a short **marker** (a diagnostic PCR primer, a probe, a
regulatory motif), a biologist asks: *does this marker still occur across every
genome, and where?* The r-index answers that over the whole collection in
kilobytes instead of the hundreds of megabytes a suffix array would need.

The custom web app (`app/`) turns this into a live, visual use case with three
moments, each of which exercises the data structure:

1. **Space thesis** — grow the collection and watch the suffix array and
   compressed suffix tree explode while the r-index barely moves.
2. **Scan a marker** — pick a marker and watch *backward search* run on the live
   index (the `[sp, ep]` interval shrinking character by character), then locate
   every occurrence.
3. **Where it binds, and what it costs** — a per-genome map of the hits, a
   conservation profile, and a head-to-head of the three structures (same
   answer, very different space and query cost).

### Original contribution — approximate (k-mismatch) marker search

Real primers must tolerate the mutations that accumulate in a variant's binding
site: a primer designed on the original genome may silently fail on a later
variant. The exact index cannot answer *"does this marker still bind if we allow
k mismatches?"* — so we add a layer that does, on top of the r-index:

- Split the pattern into `k+1` disjoint seeds. By the **pigeonhole principle**,
  any occurrence with at most `k` mismatches leaves at least one seed matching
  *exactly*.
- Locate each seed with the r-index (its cheap, `O(r)`-space operation), turn
  every seed hit into a candidate window, and verify it against the text in
  `O(m)`.
- Aggregate per genome into a **conservation profile**: the fraction of the
  collection where the marker binds at 0, 1, 2 mismatches.

This leverages the r-index's strength (tiny-space exact `locate`) to build a
mismatch-tolerant search it did not originally have. Correctness is validated
against a naive Hamming scan:

```sh
./build/rindex verify-approx data/demo_pangenome.txt   # PASS
```

### Run it

```sh
# 1. build the engine (see Build below), then generate the bundled demo corpus
python scripts/gen_demo_corpus.py          # data/demo_pangenome.txt (+ .bounds)

# 2. launch the app  ->  http://127.0.0.1:8000
scripts/run_app.sh
```

For the real numbers, fetch actual genomes once and point the app at them:

```sh
scripts/setup_demo.sh 300                   # fetch + build data/sars.txt
scripts/run_app.sh data/sars.txt
```

A scan can be deep-linked for the talk/video: `?q=<sequence>&k=<0|1|2>` pre-fills
and auto-runs, e.g. `http://127.0.0.1:8000/?q=GACCCCAAAATCAGCGAAAT&k=1`.

## Quick start

Clone the dependency, build, generate a corpus, and query:

```sh
# 1. Fetch the header-only SDSL dependency
git clone --depth 1 https://github.com/xxsds/sdsl-lite vendor/sdsl-lite

# 2. Build (Release)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# 3. Generate a repetitive DNA corpus (200 copies x 5000 bases, 1% mutations)
python scripts/gen_data.py data/corpus.txt 5000 200 0.01

# 4. See the space win, then query
./build/rindex info   data/corpus.txt
./build/rindex count  data/corpus.txt "ACGTACGT"
./build/rindex locate data/corpus.txt "ACGTACGT"
```

## Build

SDSL (xxsds header-only fork) is used only for suffix-array construction and
rank/select primitives; the r-index logic is implemented in `include/rindex/`.
Fetch it once into `vendor/`:

```sh
git clone --depth 1 https://github.com/xxsds/sdsl-lite vendor/sdsl-lite
```

Then build:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Python setup

The benchmark scripts and the live demo need a few Python packages (listed in
`requirements.txt`); the C++ engine needs none. Set up an environment with
either uv or conda, then run every `python` / `streamlit` command below with it
active.

```sh
# Option A: uv
uv venv
source .venv/bin/activate
uv pip install -r requirements.txt

# Option B: conda
conda create -n rindex python=3.11 -y
conda activate rindex
pip install -r requirements.txt
```

## Usage

```sh
# Generate a repetitive corpus (DNA-like): 200 copies, 1% mutations
python scripts/gen_data.py data/corpus.txt 5000 200 0.01

# Headline space numbers: n, r, and r-index vs suffix array
./build/rindex info data/corpus.txt

# Count occurrences (r-index backward search)
./build/rindex count data/corpus.txt "ACGTACGT"

# Locate all occurrence positions (0-indexed)
./build/rindex locate data/corpus.txt "ACGTACGT"

# Stress-test correctness against a naive baseline
./build/rindex verify        data/corpus.txt   # count
./build/rindex verify-locate data/corpus.txt   # locate (full position sets)
./build/rindex verify-approx data/corpus.txt   # k-mismatch search (the contribution)

# Benchmark (build once, time count/locate separately)
./build/rindex bench data/corpus.txt 32 1000

# Full genome-scale benchmark suite + plots (see Python setup above)
python scripts/bench.py        # writes bench/*.csv and bench/*.png
```

## Live demo

The primary demo is the custom web app described in
[The demo application](#the-demo-application-a-pangenome-marker-scanner) above
(`scripts/run_app.sh`). It is a thin FastAPI wrapper (`app/`) over the C++
`serve` process, so the r-index, suffix array and compressed suffix tree are
built once and every query runs on the live structures.

A legacy Streamlit app (`scripts/demo_app.py`) is kept for reference:

```sh
python scripts/gen_space_demo.py     # precompute slider data (once)
python scripts/gen_data.py data/demo_corpus.txt 50000 60 0.001   # a small corpus
streamlit run scripts/demo_app.py    # launch the legacy app
```

Safety net for the talk: pre-rendered animations (no server needed).

```sh
python scripts/gen_gifs.py                    # writes bench/*.gif
```

## Real genome data

The r-index shines on collections of near-identical sequences, so the best demo
is many real genomes. `fetch_sarscov2.py` pulls complete SARS-CoV-2 genomes from
NCBI (public E-utilities, no install), and `fasta_to_corpus.py` strips the FASTA
headers and newlines into the raw stream the CLI reads:

```sh
python scripts/fetch_sarscov2.py data/sars1000.fasta 1000
python scripts/fasta_to_corpus.py data/sars1000.txt data/sars1000.fasta
./build/rindex info data/sars1000.txt
```

On 1000 genomes (~30 MB) the r-index is about **430x smaller** than the suffix
array, and `verify` / `verify-locate` pass against the naive baseline. Querying
the transcription-regulatory core `ACGAAC` returns ~9 hits per genome, and the
leader `ACGAACAAAC` about one, as expected for a coronavirus.

A release-date window targets a specific wave (an approximation of a lineage;
exact Pango lineages need the NCBI `datasets` CLI with `--lineage`):

```sh
# early Omicron period (December 2021)
python scripts/fetch_sarscov2.py data/omicron.fasta 800 --since 2021/12/01 --until 2021/12/20
python scripts/fasta_to_corpus.py data/omicron.txt data/omicron.fasta
```

## How it works

The Burrows-Wheeler transform (BWT) of repetitive text groups equal characters
into a few long runs. The r-index stores only those `r` runs plus a handful of
samples, never the `n` characters, and still answers both queries:

- **count** uses *backward search*: read the pattern right to left, and at each
  step shrink an interval `[sp, ep]` of the sorted suffixes with the LF mapping
  `LF(i) = C[c] + rank_c(L, i)`. `rank` is computed over the runs, so it costs
  `O(log r)` instead of `O(n)`. The answer is `ep - sp + 1`.
- **locate** needs the suffix-array values of that interval, which were thrown
  away. The r-index keeps SA samples at the `2r` run boundaries to carry one
  known position (the *toehold*) through backward search, then recovers the rest
  with the function `phi(x) = SA[ISA[x] - 1]`. `phi` is piecewise linear with
  breakpoints only at run boundaries, so `r` samples plus a predecessor search
  reconstruct every occurrence.

Both queries therefore run in space proportional to `r`, not `n`. Full
derivations and worked examples are in `notes/r-index-notes.pdf`.

## Benchmark results (real SARS-CoV-2 genomes)

Complete SARS-CoV-2 genomes from NCBI (see [Real genome data](#real-genome-data)),
concatenated into one corpus. All three structures are built in memory and
measured by the `serve` command; sizes are the real serialized footprints.

**Three structures head to head** (1000 genomes, n = 29.7 M, pattern `ACGAAC`,
8,955 occurrences):

| metric | r-index | compressed suffix tree | suffix array |
|--------|---------|------------------------|--------------|
| size              | **543.89 KB** | 87.70 MB  | 226.66 MB |
| build (once)      | 22.4 s        | 6.5 s     | 4.1 s     |
| count (per query) | 0.335 us      | 0.132 us  | 0.233 us  |
| locate (per query)| 750.8 us      | 5567.3 us | 1.5 us    |

The r-index is **427x smaller** than the suffix array and **165x smaller** than
the compressed suffix tree. It pays for that with a slower build and locate;
`count` is sub-microsecond for all three.

**Size scaling** — add more near-identical genomes:

| genomes | n (chars) | r (runs) | suffix array | CST | r-index | r-index vs SA |
|---------|-----------|----------|--------------|-----|---------|---------------|
| 100  |  2,975,352 | 30,793 |  22.70 MB |  8.78 MB | 180.43 KB | 129x |
| 500  | 14,860,896 | 61,489 | 113.38 MB | 43.51 MB | 360.29 KB | 322x |
| 1000 | 29,709,215 | 92,824 | 226.66 MB | 87.70 MB | 543.89 KB | 427x |

The suffix array grows linearly with `n`, the compressed suffix tree close
behind; the r-index barely moves because its cost tracks the number of BWT runs
`r`, which grows slowly as near-identical genomes are added. Synthetic scaling
and divergence experiments are in `scripts/bench.py` (plots in `bench/`).

See `bench/A_space_vs_n.png` and `bench/B_space_vs_divergence.png`.

## Roadmap

- [x] **M1 — RLBWT + space measurement.** Build the BWT, run-length encode it,
      report `n`, `r`, and compression vs a suffix array.
- [x] **M2 — count.** LF-mapping over the RLBWT + backward search, in O(r)
      space. Validated against a naive baseline (`rindex verify`).
- [x] **M3 — locate.** Suffix-array sampling at run boundaries (the "toehold")
      + the `phi` function to enumerate every occurrence, in O(r) space.
      Validated against a naive baseline (`rindex verify-locate`).
- [x] **M4 — approximate search (contribution).** k-mismatch marker search via
      pigeonhole seeding + verification over the r-index, surfaced as a
      per-genome conservation profile. Validated (`rindex verify-approx`).
- [ ] (later) Indels in approximate search (gapped verification).
- [ ] (later) Nishimoto–Tabei move structure for O(1) LF (cache-efficient).
- [ ] (later) Serialize the index to disk (build once, query many times).

## Layout

```
include/rindex/   r-index data structures (the project's own work)
src/main.cpp      CLI: info / count / locate / verify / verify-approx / serve
app/              custom web UI: FastAPI backend + static frontend
scripts/          data generators, benchmark driver, run/setup helpers
data/             corpora (+ .bounds sidecars) and markers.json
bench/            benchmark results (CSV) and plots (PNG/SVG)
docs/DECISIONS.md design decisions and the rubric/originality rationale
vendor/sdsl-lite  header-only SDSL dependency
```
