#!/usr/bin/env python
"""Generate a highly repetitive text corpus for r-index experiments.

Produces `copies` near-identical versions of a random base text, mutating a
small fraction of characters in each copy. This mimics the real use case
(many versions of a document, or near-identical genomes) where the BWT has
few runs, so r << n.

Copies are separated by a `$` byte (outside the ACGT alphabet) so a pattern
cannot match across a genome boundary. Alongside the corpus we write a
`<out>.bounds` sidecar (one line `offset\tname` per genome) so the demo can map
any occurrence position back to the genome it belongs to.

Usage:
    gen_data.py <out_file> [base_len] [copies] [mutation_rate]
"""
import random
import sys

ALPHABET = "ACGT"  # DNA-like; small alphabet keeps runs long
SEP = "$"          # genome separator, outside the alphabet


def main() -> None:
    out = sys.argv[1] if len(sys.argv) > 1 else "data/corpus.txt"
    base_len = int(sys.argv[2]) if len(sys.argv) > 2 else 5000
    copies = int(sys.argv[3]) if len(sys.argv) > 3 else 200
    mutation_rate = float(sys.argv[4]) if len(sys.argv) > 4 else 0.01

    rng = random.Random(42)
    base = [rng.choice(ALPHABET) for _ in range(base_len)]

    bounds = []          # (offset, name) per genome
    offset = 0
    with open(out, "w") as f:
        for c in range(copies):
            if c > 0:
                f.write(SEP)
                offset += 1
            copy = base[:]
            for i in range(base_len):
                if rng.random() < mutation_rate:
                    copy[i] = rng.choice(ALPHABET)
            f.write("".join(copy))
            bounds.append((offset, f"genome_{c + 1:04d}"))
            offset += base_len

    with open(out + ".bounds", "w") as b:
        for off, name in bounds:
            b.write(f"{off}\t{name}\n")

    total = offset
    print(f"wrote {out}: {copies} copies x {base_len} chars = {total:,} bytes "
          f"(mutation_rate={mutation_rate})")
    print(f"wrote {out}.bounds: {len(bounds)} genome offsets")


if __name__ == "__main__":
    main()
