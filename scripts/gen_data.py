#!/usr/bin/env python3
"""Generate a highly repetitive text corpus for r-index experiments.

Produces `copies` near-identical versions of a random base text, mutating a
small fraction of characters in each copy. This mimics the real use case
(many versions of a document, or near-identical genomes) where the BWT has
few runs, so r << n.

Usage:
    gen_data.py <out_file> [base_len] [copies] [mutation_rate]
"""
import random
import sys

ALPHABET = "ACGT"  # DNA-like; small alphabet keeps runs long


def main() -> None:
    out = sys.argv[1] if len(sys.argv) > 1 else "data/corpus.txt"
    base_len = int(sys.argv[2]) if len(sys.argv) > 2 else 5000
    copies = int(sys.argv[3]) if len(sys.argv) > 3 else 200
    mutation_rate = float(sys.argv[4]) if len(sys.argv) > 4 else 0.01

    rng = random.Random(42)
    base = [rng.choice(ALPHABET) for _ in range(base_len)]

    with open(out, "w") as f:
        for _ in range(copies):
            copy = base[:]
            for i in range(base_len):
                if rng.random() < mutation_rate:
                    copy[i] = rng.choice(ALPHABET)
            f.write("".join(copy))

    total = base_len * copies
    print(f"wrote {out}: {copies} copies x {base_len} chars = {total} bytes "
          f"(mutation_rate={mutation_rate})")


if __name__ == "__main__":
    main()
