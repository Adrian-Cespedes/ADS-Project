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

# Benchmark (build once, time count/locate separately)
./build/rindex bench data/corpus.txt 32 1000

# Full genome-scale benchmark suite + plots (see Python setup above)
python scripts/bench.py        # writes bench/*.csv and bench/*.png
```

## Live demo

Interactive Streamlit app driven by the real C++ engine. Three tabs: space
explosion, backward search step by step, and a query at scale that pits the
r-index against a classic suffix array live (same answers, very different
space). Tab 3 builds both structures once via the `serve` command and keeps
them in memory, so changing the pattern reruns the query without rebuilding.

```sh
python scripts/gen_space_demo.py     # precompute slider data (once)
python scripts/gen_data.py data/demo_corpus.txt 50000 60 0.001   # tab 3 corpus (3 MB)
streamlit run scripts/demo_app.py    # launch the app
```

Tab 3 prefers `data/sars1000.txt` (real genomes, see below) if present, and
otherwise falls back to `data/demo_corpus.txt`. You can point it at any file. It
compares the r-index, a classic suffix array, and a compressed suffix tree side
by side (build, count, locate, and size).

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

## Benchmark results (genome-scale simulation)

DNA-like haplotypes (length-100kb reference + per-base SNPs). Suffix array
costs 8 bytes/entry; the r-index stores O(r).

**Scaling at a realistic 0.1% SNP rate** — grow the corpus (more haplotypes):

| n (bases) | r (runs) | suffix array | r-index | smaller | count | locate |
|-----------|----------|--------------|---------|---------|-------|--------|
| 1M  |  80,896 |   7.6 MB | 0.46 MB |  17x | 15 us | 22 us |
| 10M | 138,548 |  76.3 MB | 0.79 MB |  97x | 11 us | 31 us |
| 50M | 401,272 | 381.5 MB | 2.30 MB | 166x | 15 us | 145 us |

The suffix array grows linearly with `n`; the r-index barely moves (50x more
text -> 5x more index). `count` time is essentially flat. `locate` grows with
the number of occurrences (more haplotypes -> more matches per pattern).

**Divergence at n = 10M** — fix the corpus, vary the mutation rate:

| divergence | r (runs) | n/r | r-index | (SA constant) |
|------------|----------|-----|---------|---------------|
| 0.01% |  81,075 | 123 | 0.46 MB | 76.3 MB |
| 0.1%  | 138,548 |  72 | 0.79 MB | 76.3 MB |
| 1%    | 694,635 |  14 | 3.97 MB | 76.3 MB |

The r-index cost tracks the data's *repetitiveness* (`r`), not its length.

See `bench/A_space_vs_n.png` and `bench/B_space_vs_divergence.png`.

## Roadmap

- [x] **M1 — RLBWT + space measurement.** Build the BWT, run-length encode it,
      report `n`, `r`, and compression vs a suffix array.
- [x] **M2 — count.** LF-mapping over the RLBWT + backward search, in O(r)
      space. Validated against a naive baseline (`rindex verify`).
- [x] **M3 — locate.** Suffix-array sampling at run boundaries (the "toehold")
      + the `phi` function to enumerate every occurrence, in O(r) space.
      Validated against a naive baseline (`rindex verify-locate`).
- [ ] (later) Nishimoto–Tabei move structure for O(1) LF (cache-efficient).
- [ ] (later) Serialize the index to disk (build once, query many times).

## Layout

```
include/rindex/   r-index data structures (the project's own work)
src/main.cpp      CLI: info / count / locate / verify / bench
scripts/          test-data generator + benchmark driver
bench/            benchmark results (CSV) and plots (PNG/SVG)
vendor/sdsl-lite  header-only SDSL dependency
```
