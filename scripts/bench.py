#!/usr/bin/env python
"""r-index benchmark driver (genome-scale simulation).

Run with the project environment active (see requirements.txt):
    python scripts/bench.py

Two experiments:
  A. Scaling   -- realistic SNP rate (0.1%), grow n (more haplotypes).
  B. Divergence-- fixed n, vary the mutation rate (pangenome divergence).

Produces CSVs and PNG/SVG plots under bench/.
"""
import csv
import os
import subprocess
import sys

import numpy as np

try:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    HAVE_PLT = True
except Exception:
    HAVE_PLT = False

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RINDEX = os.path.join(ROOT, "build", "rindex")
OUT = os.path.join(ROOT, "bench")
TMP = "/tmp/rindex_bench_corpus.txt"
BASES = np.frombuffer(b"ACGT", dtype=np.uint8)


def gen_corpus(path, base_len, copies, p, seed=42):
    """Write `copies` haplotypes of a length-`base_len` reference, each with
    per-position substitutions at rate p. Vectorized with numpy."""
    rng = np.random.default_rng(seed)
    base = BASES[rng.integers(0, 4, size=base_len, dtype=np.uint8)]
    mat = np.tile(base, (copies, 1))
    mask = rng.random((copies, base_len)) < p
    n_mut = int(mask.sum())
    mat[mask] = BASES[rng.integers(0, 4, size=n_mut, dtype=np.uint8)]
    with open(path, "wb") as f:
        f.write(mat.tobytes())


def run_bench(path, pat_len=32, num_queries=300):
    """Run the C++ bench command and parse its CSV line."""
    res = subprocess.run([RINDEX, "bench", path, str(pat_len), str(num_queries)],
                         capture_output=True, text=True)
    for line in res.stdout.splitlines():
        if line.startswith("CSV:"):
            vals = line[4:].split(",")
            keys = ["n", "r", "build_ms", "count_us", "locate_us",
                    "avg_occ", "sa_bytes", "rlbwt_bytes",
                    "cst_bytes", "cst_build_ms", "cst_count_us", "cst_locate_us"]
            row = dict(zip(keys, (float(v) for v in vals)))
            for k in ("n", "r", "sa_bytes", "rlbwt_bytes", "cst_bytes"):
                row[k] = int(row[k])
            return row
    raise RuntimeError("no CSV line in bench output:\n" + res.stdout + res.stderr)


def save_csv(rows, path, extra_cols):
    keys = extra_cols + ["n", "r", "build_ms", "count_us", "locate_us",
                         "avg_occ", "sa_bytes", "rlbwt_bytes",
                         "cst_bytes", "cst_build_ms", "cst_count_us",
                         "cst_locate_us"]
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=keys)
        w.writeheader()
        for r in rows:
            w.writerow({k: r[k] for k in keys})
    print("wrote", path)


def mb(b):
    return b / (1024 * 1024)


def experiment_scaling():
    print("\n=== Experiment A: scaling at SNP rate 0.1% ===")
    base_len, p = 100_000, 0.001
    rows = []
    for copies in [10, 20, 50, 100, 200, 300]:
        gen_corpus(TMP, base_len, copies, p)
        r = run_bench(TMP)
        r["copies"] = copies
        rows.append(r)
        print(f"  n={r['n']:>9}  r={r['r']:>7}  "
              f"r-index={mb(r['rlbwt_bytes']):6.2f}MB vs SA={mb(r['sa_bytes']):7.2f}MB  "
              f"count={r['count_us']:.2f}us locate={r['locate_us']:.2f}us")
    save_csv(rows, os.path.join(OUT, "scaling.csv"), ["copies"])
    return rows


def experiment_divergence():
    print("\n=== Experiment B: divergence at n=10M ===")
    base_len, copies = 100_000, 100
    rows = []
    for p in [0.0001, 0.0005, 0.001, 0.005, 0.01]:
        gen_corpus(TMP, base_len, copies, p)
        r = run_bench(TMP)
        r["p"] = p
        rows.append(r)
        print(f"  p={p:<7}  r={r['r']:>7}  n/r={r['n']/r['r']:7.1f}  "
              f"r-index={mb(r['rlbwt_bytes']):.2f}MB  locate={r['locate_us']:.2f}us")
    save_csv(rows, os.path.join(OUT, "divergence.csv"), ["p"])
    return rows


def plots(scaling, divergence):
    if not HAVE_PLT:
        print("matplotlib not available; skipping plots")
        return
    ns = [r["n"] / 1e6 for r in scaling]

    # A1: the headline -- space vs n, three structures.
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.plot(ns, [mb(r["sa_bytes"]) for r in scaling], "o-", color="C0",
            label="suffix array (8n bytes)")
    ax.plot(ns, [mb(r["cst_bytes"]) for r in scaling], "^-", color="C1",
            label="compressed suffix tree")
    ax.plot(ns, [mb(r["rlbwt_bytes"]) for r in scaling], "s-", color="C2",
            label="r-index (O(r))")
    ax.set_xlabel("text size n (millions of bases)")
    ax.set_ylabel("index size (MB)")
    ax.set_yscale("log")
    ax.set_title("Index size vs corpus size (SNP rate 0.1%)")
    ax.grid(True, which="both", ls=":", alpha=0.5)
    ax.legend()
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "A_space_vs_n.png"), dpi=140)
    fig.savefig(os.path.join(OUT, "A_space_vs_n.svg"))

    # A2: query time vs n -- r-index vs compressed suffix tree.
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.plot(ns, [r["count_us"] for r in scaling], "o-", color="C2",
            label="r-index count")
    ax.plot(ns, [r["cst_count_us"] for r in scaling], "o--", color="C1",
            label="CST count")
    ax.plot(ns, [r["locate_us"] for r in scaling], "s-", color="C2",
            label="r-index locate")
    ax.plot(ns, [r["cst_locate_us"] for r in scaling], "s--", color="C1",
            label="CST locate")
    ax.set_xlabel("text size n (millions of bases)")
    ax.set_ylabel("time per query (us)")
    ax.set_yscale("log")
    ax.set_title("Query time vs corpus size (r-index vs compressed suffix tree)")
    ax.grid(True, which="both", ls=":", alpha=0.5)
    ax.legend()
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "A_querytime_vs_n.png"), dpi=140)

    # A3: number of runs r vs n.
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.plot(ns, [r["r"] for r in scaling], "^-", color="C2")
    ax.set_xlabel("text size n (millions of bases)")
    ax.set_ylabel("r (number of BWT runs)")
    ax.set_title("BWT runs grow far slower than n")
    ax.grid(True, ls=":", alpha=0.5)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "A_runs_vs_n.png"), dpi=140)

    # B1: r-index size vs divergence.
    ps = [r["p"] * 100 for r in divergence]
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.plot(ps, [mb(r["rlbwt_bytes"]) for r in divergence], "s-", color="C2",
            label="r-index")
    ax.plot(ps, [mb(r["cst_bytes"]) for r in divergence], "^-", color="C1",
            label="compressed suffix tree")
    ax.axhline(mb(divergence[0]["sa_bytes"]), ls="--", color="C0",
               label="suffix array (constant)")
    ax.set_xlabel("divergence / mutation rate (%)")
    ax.set_ylabel("index size (MB)")
    ax.set_title("Index size vs divergence (n = 10M)")
    ax.grid(True, ls=":", alpha=0.5)
    ax.legend()
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "B_space_vs_divergence.png"), dpi=140)
    print("wrote plots to", OUT)


def main():
    os.makedirs(OUT, exist_ok=True)
    if not os.path.exists(RINDEX):
        sys.exit(f"build the project first: {RINDEX} not found")
    scaling = experiment_scaling()
    divergence = experiment_divergence()
    plots(scaling, divergence)


if __name__ == "__main__":
    main()
