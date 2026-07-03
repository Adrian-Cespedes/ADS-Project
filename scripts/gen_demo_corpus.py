#!/usr/bin/env python
"""Build the bundled, zero-setup demo pangenome.

This is a SYNTHETIC stand-in for a real collection of near-identical genomes,
used so the app runs and every marker lights up without a network fetch. The
"real numbers" in the report come from fetched SARS-CoV-2 genomes (see
scripts/setup_demo.sh). We build it here on purpose because:

  * it reproduces the repetitive structure the r-index needs (r << n);
  * the real markers in data/markers.json are planted at fixed loci, so exact
    search finds them;
  * a few copies get an extra point mutation inside a marker, so exact search
    MISSES them while k=1 recovers them -- which is exactly the k-mismatch
    conservation story the demo is built to show.

Copies are '$'-separated and a <out>.bounds sidecar records each genome offset.

Usage:
    gen_demo_corpus.py [out_file] [base_len] [copies] [mutation_rate]
"""
import json
import os
import random
import sys

ALPHABET = "ACGT"
SEP = "$"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def load_markers():
    with open(os.path.join(ROOT, "data", "markers.json")) as f:
        return [m["sequence"] for m in json.load(f)["markers"]]


def main() -> None:
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "data", "demo_pangenome.txt")
    base_len = int(sys.argv[2]) if len(sys.argv) > 2 else 1800
    copies = int(sys.argv[3]) if len(sys.argv) > 3 else 150
    mutation_rate = float(sys.argv[4]) if len(sys.argv) > 4 else 0.004

    rng = random.Random(7)
    base = [rng.choice(ALPHABET) for _ in range(base_len)]

    # Plant markers at spread-out, non-overlapping loci. The TRS core is short
    # and recurs biologically, so plant it several times.
    markers = load_markers()
    plant = []
    for seq in markers:
        plant.append(seq)
    plant += ["ACGAAC"] * 5  # extra TRS-core copies, as in a real genome

    loci = []
    cursor = 60
    for seq in plant:
        if cursor + len(seq) + 40 > base_len:
            break
        loci.append((cursor, seq))
        cursor += len(seq) + max(60, base_len // (len(plant) + 2))
    for pos, seq in loci:
        base[pos:pos + len(seq)] = list(seq)

    marker_spans = [(pos, pos + len(seq)) for pos, seq in loci]

    bounds = []
    offset = 0
    with open(out, "w") as f:
        for c in range(copies):
            if c > 0:
                f.write(SEP)
                offset += 1
            copy = base[:]
            # Background drift across the whole genome.
            for i in range(base_len):
                if rng.random() < mutation_rate:
                    copy[i] = rng.choice(ALPHABET)
            # Occasionally knock a single base inside a planted marker: exact
            # search will miss these copies, k=1 will recover them.
            for a, b in marker_spans:
                if rng.random() < 0.06:
                    j = rng.randrange(a, b)
                    copy[j] = rng.choice([x for x in ALPHABET if x != copy[j]])
            f.write("".join(copy))
            bounds.append((offset, f"genome_{c + 1:04d}"))
            offset += base_len

    with open(out + ".bounds", "w") as b:
        for off, name in bounds:
            b.write(f"{off}\t{name}\n")

    print(f"wrote {out}: {copies} genomes x {base_len} bases = {offset:,} bytes")
    print(f"wrote {out}.bounds: {len(bounds)} genome offsets")
    print(f"planted {len(loci)} marker loci")


if __name__ == "__main__":
    main()
