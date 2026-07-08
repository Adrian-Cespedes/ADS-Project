# r-index: compressed pattern search for pangenomes

An implementation of the **r-index**, a run-length compressed FM-index that
searches a text in space proportional to the number of BWT runs `r` rather than
its length `n`, extended with **approximate (k-mismatch) search** to find
markers whose binding site has mutated across a collection of genomes.

For highly repetitive collections such as a pangenome (hundreds of
near-identical genomes of one organism) `r` is far smaller than `n`, so the
index is hundreds of times smaller than a suffix array while still answering
`count` and `locate`. On 1,000 SARS-CoV-2 genomes it is **427× smaller** than a
plain suffix array.

## What it does

- **Exact search in O(r) space.** `count` (how often a pattern occurs) via
  backward search, and `locate` (every position) via suffix-array sampling at
  run boundaries plus the `phi` function.
- **Approximate search (this work's contribution).** k-mismatch marker search by
  pigeonhole seeding: split the pattern into `k+1` seeds, locate each one
  exactly with the r-index, verify the candidate windows, and report a
  per-genome **conservation profile**: the fraction of the collection where a
  marker still binds at 0, 1, or 2 mismatches. This answers what the exact
  index cannot: *does this primer still bind once the site mutates?*
- **A live web demo** that scans a marker across a pangenome, animates backward
  search on the real index, and compares the r-index against a suffix
  array and a compressed suffix tree.

## Quick start

Clone the repository and run the setup script. It fetches the C++ dependency,
builds the engine, and creates the Python environment for the demo:

```sh
git clone https://github.com/Adrian-Cespedes/ADS-Project
cd ADS-Project
./setup.sh
```

On Windows, run `setup.bat` instead. **Note:** dependencies might not compile in all Windows C++ Toolchains due to `sys/mman.h` being required. WSL is fully supported and is the recommended route.

Launch the demo:

```sh
scripts/run_app.sh
```

The scanner is served at http://127.0.0.1:8000 on a small synthetic pangenome
built on first run. Open the URL in your browser; that is the whole thing.

Prefer to run each step on its own? Build only the C++ engine, generate your own
corpus, query from the terminal, or point the demo at real genomes. See
[Command-line usage](#command-line-usage) below.

## Dependencies

- **C++ engine:** a C++17 compiler and CMake ≥ 3.16. Its only library is
  [SDSL (xxsds fork)](https://github.com/xxsds/sdsl-lite), used for suffix-array
  construction and rank/select. It is header-only and fetched automatically by
  `setup.sh`; the r-index itself lives in `include/rindex/`.
- **Demo and benchmarks (Python 3.11+):** FastAPI and Uvicorn for the web app,
  plus NumPy, Matplotlib, Plotly, and Streamlit for the benchmark suite and
  plots. All pinned in `requirements.txt`; the C++ engine needs none of them.

## Command-line usage

`setup.sh` automates the steps below, and each one can also be run by hand.
Fetch the dependency and build the engine:

```sh
git clone --depth 1 https://github.com/xxsds/sdsl-lite vendor/sdsl-lite
cmake -S . -B build
cmake --build build -j
```

Generate a repetitive corpus of 200 near-identical copies of 5,000 bases with 1%
mutations, then query it directly:

```sh
python scripts/gen_data.py data/corpus.txt 5000 200 0.01
./build/rindex info   data/corpus.txt
./build/rindex count  data/corpus.txt ACGTACGT
./build/rindex locate data/corpus.txt ACGTACGT
```

`info` reports `n`, `r`, and the space against a suffix array; `count` returns
the number of occurrences and `locate` returns every position. Each query is
also checked against a naive baseline over hundreds of random patterns, covering
count, locate, and the k-mismatch contribution:

```sh
./build/rindex verify        data/corpus.txt
./build/rindex verify-locate data/corpus.txt
./build/rindex verify-approx data/corpus.txt
```

To run the demo on real data, fetch complete SARS-CoV-2 genomes from NCBI (this
needs network access) and point the app at them:

```sh
scripts/setup_demo.sh 300
scripts/run_app.sh data/sars.txt
```

To regenerate the benchmark figures, run the suite (`setup.sh` already installed
the dependencies):

```sh
.venv/bin/python scripts/bench.py
```

## Tests

A unit-test battery checks the index against brute-force reference
implementations across construction, `count`, `locate`, rank/select, the
k-mismatch search, and edge cases. `setup.sh` builds it; run it with CTest:

```sh
ctest --test-dir build --output-on-failure
```

The `verify*` commands above are corpus-scale integration checks. These unit
tests are the fast, self-contained battery: thousands of randomized property
checks against naive baselines, plus hand-verified cases. A total of approximately
7,600 tests in total are run to guarantee correctness on every individual step, as well
as overall correctness of the structure and the added approximate search.

## How it works

The Burrows-Wheeler transform of repetitive text collapses into a few long
equal-letter runs. The r-index stores only those `r` runs plus a handful of
samples, never the `n` characters:

- **count** runs *backward search*: read the pattern right to left and shrink an
  interval `[sp, ep]` with the LF mapping `LF(i) = C[c] + rank_c(L, i)`. `rank`
  is computed over the runs, so it costs `O(log r)`. The answer is `ep - sp + 1`.
- **locate** keeps suffix-array samples at the `2r` run boundaries to carry one
  known position (the *toehold*) through backward search, then recovers the rest
  with `phi(x) = SA[ISA[x] - 1]`. `phi` is piecewise linear with breakpoints only
  at run boundaries, so `r` samples plus a predecessor search rebuild every
  occurrence.
- **k-mismatch** splits the pattern into `k+1` disjoint seeds. By the pigeonhole
  principle any occurrence with at most `k` mismatches leaves one seed matching
  exactly, so we locate each seed with the r-index and verify the resulting
  windows in `O(m)`.

Both exact queries run in space proportional to `r`, not `n`.

## Results

Real SARS-CoV-2 genomes from NCBI, concatenated into one corpus and measured by
the `serve` command; sizes are real serialized footprints.

**1,000 genomes** (`n` = 29.7 M, pattern `ACGAAC`, 8,955 occurrences):

| | r-index | compressed suffix tree | suffix array |
|---|---|---|---|
| size            | **543.89 KB** | 87.70 MB   | 226.66 MB |
| build (once)    | 22.4 s        | 6.5 s      | 4.1 s     |
| count / query   | 0.335 µs      | 0.132 µs   | 0.233 µs  |
| locate / query  | 750.8 µs      | 5567.3 µs  | 1.5 µs    |

The r-index is **427× smaller** than the suffix array and **165× smaller** than
the compressed suffix tree, in exchange for a slower build and locate.

**Space scaling** as near-identical genomes are added:

| genomes | n | r | suffix array | CST | r-index | vs SA |
|---|---|---|---|---|---|---|
| 100  | 2.98 M  | 30,793 | 22.70 MB  | 8.78 MB  | 180.43 KB | 129× |
| 500  | 14.86 M | 61,489 | 113.38 MB | 43.51 MB | 360.29 KB | 322× |
| 1000 | 29.71 M | 92,824 | 226.66 MB | 87.70 MB | 543.89 KB | 427× |

The suffix array grows linearly with `n`; the r-index barely moves because its
cost tracks `r`, the number of BWT runs, which grows slowly as similar genomes
are added.

## Repository layout

```
setup.sh          one-shot setup: dependency, engine build, Python env (setup.bat on Windows)
include/rindex/   the r-index (RLBWT, count, locate, phi), the project's own work
src/main.cpp      CLI: info / count / locate / verify / verify-approx / serve
app/              web demo: FastAPI backend + static frontend
scripts/          corpus generators, benchmark driver, run/setup helpers
docs/             project documentation
```

## Authors

- Lucas Carranza
- Adrian Cespedes
