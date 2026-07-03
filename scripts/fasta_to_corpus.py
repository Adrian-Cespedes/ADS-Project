#!/usr/bin/env python
"""Turn one or more FASTA files into a raw corpus the r-index CLI can read.

FASTA stores each record as a '>' header line followed by wrapped sequence
lines. The r-index CLI reads raw bytes, so we drop the headers and newlines and
concatenate every sequence into one stream. Concatenating many near-identical
genomes is exactly the repetitive input where the r-index shines (r << n).

We also write a `<out>.bounds` sidecar (one line `offset\tname` per genome, name
taken from the FASTA header) so the demo can map any occurrence position back to
the genome it belongs to.

Usage:
    fasta_to_corpus.py <out_file> <in.fasta> [more.fasta ...] [--sep CHAR]

--sep inserts a separator byte between records so a pattern cannot match across
a genome boundary (default: '$', outside the ACGT alphabet). Pass --sep '' to
disable it.
"""
import sys


def main() -> None:
    args = sys.argv[1:]
    sep = "$"
    if "--sep" in args:
        i = args.index("--sep")
        sep = args[i + 1]
        del args[i:i + 2]

    if len(args) < 2:
        print((__doc__ or "").strip())
        sys.exit(1)

    out_path, inputs = args[0], args[1:]
    bounds = []          # (offset, name) per genome
    offset = 0
    records = 0

    with open(out_path, "wb") as out:
        def flush(name, parts):
            nonlocal offset, records
            if not parts:
                return
            if records > 0 and sep:
                out.write(sep.encode())
                offset += len(sep.encode())
            chunk = "".join(parts).upper().encode()
            out.write(chunk)
            bounds.append((offset, name or f"record_{records + 1}"))
            offset += len(chunk)
            records += 1

        for path in inputs:
            with open(path) as fin:
                name = None
                seq_parts = []
                for line in fin:
                    if line.startswith(">"):
                        flush(name, seq_parts)
                        # accession = first token of the header, without '>'
                        name = line[1:].strip().split()[0] if line[1:].strip() else f"record_{records + 1}"
                        seq_parts = []
                    else:
                        seq_parts.append(line.strip())
                flush(name, seq_parts)

    with open(out_path + ".bounds", "w") as b:
        for off, name in bounds:
            b.write(f"{off}\t{name}\n")

    print(f"wrote {out_path}: {records} records, {offset:,} bytes")
    print(f"wrote {out_path}.bounds: {len(bounds)} genome offsets")


if __name__ == "__main__":
    main()
