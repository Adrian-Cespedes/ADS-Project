#!/usr/bin/env python
"""Precompute the 'space explosion' data for the live demo slider.

For a range of haplotype counts, build the index and record the suffix-array
size vs the r-index size. Writes bench/space_demo.csv so the Streamlit slider
is instant during the talk.

Run with:  python scripts/gen_space_demo.py
"""
import csv
import os
import subprocess

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RINDEX = os.path.join(ROOT, "build", "rindex")
OUT = os.path.join(ROOT, "bench", "space_demo.csv")
TMP = "/tmp/rindex_space_demo.txt"
BASES = np.frombuffer(b"ACGT", dtype=np.uint8)

BASE_LEN = 50_000
P = 0.001
GENOMES = [1, 2, 5, 10, 25, 50, 100, 200, 400, 800]


def gen(path, copies, seed=7):
    rng = np.random.default_rng(seed)
    base = BASES[rng.integers(0, 4, size=BASE_LEN, dtype=np.uint8)]
    mat = np.tile(base, (copies, 1))
    mask = rng.random((copies, BASE_LEN)) < P
    mat[mask] = BASES[rng.integers(0, 4, size=int(mask.sum()), dtype=np.uint8)]
    with open(path, "wb") as f:
        f.write(mat.tobytes())


def bench(path):
    out = subprocess.run([RINDEX, "bench", path, "32", "50"],
                         capture_output=True, text=True).stdout
    for line in out.splitlines():
        if line.startswith("CSV:"):
            v = line[4:].split(",")
            return {"n": int(v[0]), "r": int(v[1]),
                    "sa_bytes": int(v[6]), "rlbwt_bytes": int(v[7]),
                    "cst_bytes": int(v[8])}
    raise RuntimeError("no CSV from bench")


def main():
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    rows = []
    for g in GENOMES:
        gen(TMP, g)
        r = bench(TMP)
        r["genomes"] = g
        rows.append(r)
        print(f"  genomes={g:>4}  n={r['n']:>9}  r={r['r']:>7}  "
              f"SA={r['sa_bytes']/1e6:7.2f}MB  r-index={r['rlbwt_bytes']/1e6:5.2f}MB")
    with open(OUT, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["genomes", "n", "r", "sa_bytes",
                                          "cst_bytes", "rlbwt_bytes"])
        w.writeheader()
        w.writerows(rows)
    print("wrote", OUT)


if __name__ == "__main__":
    main()
