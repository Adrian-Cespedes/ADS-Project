# Project Documentation


## Modules

| File | Responsibility |
|------|----------------|
| `include/rindex/rlbwt.hpp` | Build the run-length BWT and report space statistics. |
| `include/rindex/r_index.hpp` | Rank/select over runs, backward search (`count`), SA sampling and `phi` (`locate`). |
| `include/rindex/suffix_tree.hpp` | Compressed suffix tree baseline (SDSL `cst_sct3`). |
| `src/main.cpp` | CLI (`info`, `count`, `locate`, the `verify*` gates, `bench`, `serve`) and the k-mismatch search. |
| `app/` | FastAPI adapter over the `serve` process, plus the static frontend. |

## Run-length BWT

The Burrows-Wheeler transform of repetitive text groups equal characters into a
few long runs. `RLBWT` stores only those `r` runs as two parallel arrays,
`run_heads[k]` (the character) and `run_lengths[k]` (how many times it repeats),
never the `n` characters. For a collection of near-identical genomes `r` grows
with the number of distinct edits, not with `n`, so `r` stays far below `n`.

`build` constructs the BWT through an SDSL `csa_wt` and run-length encodes it in
one pass. The space accessors model the structures we compare against: a plain
suffix array is `8n` bytes, a plain BWT is `n` bytes, and the RLBWT is charged
one byte per run head plus a variable-length integer per run length (modeled at
5 bytes as an upper bound; the packed size is smaller).

## Count: backward search

`count` reads the pattern right to left and maintains an interval `[sp, ep]` over
the sorted suffixes. Each character narrows the interval through the LF mapping
`LF(i) = C[c] + rank_c(L, i)`, where `C[c]` is the number of characters smaller
than `c` and `rank_c` counts occurrences of `c` in a BWT prefix. The answer is
`ep - sp + 1`.

`rank` and `select` run over the compressed runs rather than the raw BWT. For a
position we find its run with a predecessor search over `run_start`, then use the
per-character run lists (`c_run_pos[c]`) and their length prefix sums
(`c_len_prefix[c]`) to count occurrences up to that point. Both cost `O(log r)`.

## Locate: toehold and phi

`locate` needs the suffix-array values inside the final interval, but the suffix
array was thrown away. Two `O(r)` structures recover it:

- **SA samples at run boundaries** (`sa_run_first`, `sa_run_last`). During
  backward search we keep one known suffix-array value, the *toehold*, equal to
  `SA[ep]`. At each step the toehold is updated from the sample at the relevant
  run end, so when the search finishes we know one occurrence position exactly.
- **`phi(x) = SA[ISA[x] - 1]`** moves one rank up in the suffix array, expressed
  in text coordinates. It is piecewise linear with breakpoints only at run
  boundaries, so it is stored as `r` samples (`phi_x` sorted, with
  `phi(phi_x[i]) = phi_val[i]`) plus a predecessor search. Applying it
  `ep - sp` times from the toehold enumerates every occurrence. The arithmetic
  is modular in `n` because the suffix array is cyclic.

## Approximate k-mismatch search

The exact index cannot answer whether a marker still occurs when its binding
site has mutated. `approx_search` adds that on top of `locate`:

1. Split the pattern into `k + 1` disjoint seeds. By the pigeonhole principle any
   occurrence with at most `k` mismatches leaves at least one seed matching
   exactly, since `k` mismatches can corrupt at most `k` of the `k + 1` seeds.
2. `locate` each seed with the r-index, turn every seed hit into a candidate
   window for the full pattern, and verify that window against the text in
   `O(m)`, keeping the minimum mismatch count per window start.
3. The web layer aggregates the accepted windows per genome into a conservation
   profile: the fraction of the collection where the marker binds within 0, 1,
   or 2 mismatches.

A candidate cap guards against low-complexity seeds that would explode the
candidate set; when it fires the result is marked truncated and excluded from
correctness checks.

## Correctness

Every query has a `verify*` gate in the CLI that stress-tests hundreds of random
patterns (substrings that exist plus random strings that usually do not) against
a naive baseline:

- `verify` — `count` against a naive `O(nm)` scan.
- `verify-locate` — `locate` against the full naive position set.
- `verify-st` — the compressed suffix tree's `count` and `locate`.
- `verify-approx` — the k-mismatch search against a naive Hamming scan, matching
  both the accepted window starts and the minimum mismatch at each.

## Invariants and gotchas

- SDSL reserves byte `0` as the sentinel, so input text must not contain a `0`
  byte.
- Corpora separate genomes with `$`, a byte outside the `ACGT` alphabet, so a
  pattern cannot match across a genome boundary. A `<corpus>.bounds` sidecar
  maps an occurrence position back to its genome.
- The `bench` and `serve` timing loops use a compiler barrier and print a
  checksum. The queries are pure, so without these the optimizer would hoist
  them out of the loop or delete them and report a fake zero.
- `bench` emits one CSV row prefixed `CSV:` with columns
  `n, r, build_ms, count_us, locate_us, avg_occ, sa_bytes, rlbwt_bytes,
  cst_bytes, cst_build_ms, cst_count_us, cst_locate_us`.
- The `serve` protocol answers one request per line and ends every response with
  a line `END`; `READY` is printed once after the indexes are built.

## Baselines

The suffix array (`8n` bytes) and the compressed suffix tree (`cst_sct3`) are
built from the same text so all three structures answer identical queries. The
CST is not a classic `~20n`-byte explicit tree; it is a compressed full-text
index over a wavelet-tree CSA, which makes it a fair state-of-the-art point of
comparison rather than a straw man.
