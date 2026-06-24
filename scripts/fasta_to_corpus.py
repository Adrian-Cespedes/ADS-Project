#!/usr/bin/env python
"""Turn one or more FASTA files into a raw corpus the r-index CLI can read.

FASTA stores each record as a '>' header line followed by wrapped sequence
lines. The r-index CLI reads raw bytes, so we drop the headers and newlines and
concatenate every sequence into one stream. Concatenating many near-identical
genomes is exactly the repetitive input where the r-index shines (r << n).

Usage:
    fasta_to_corpus.py <out_file> <in.fasta> [more.fasta ...] [--sep CHAR]

--sep inserts a separator byte between records (default: none) so a pattern
cannot match across a genome boundary. Use a character outside the alphabet,
for example: --sep '$'
"""
import sys


def main() -> None:
    args = sys.argv[1:]
    sep = ""
    if "--sep" in args:
        i = args.index("--sep")
        sep = args[i + 1]
        del args[i:i + 2]

    if len(args) < 2:
        print(__doc__.strip())
        sys.exit(1)

    out_path, inputs = args[0], args[1:]
    records = 0
    total = 0
    with open(out_path, "wb") as out:
        first = True
        for path in inputs:
            with open(path) as fin:
                seq_parts = []
                for line in fin:
                    if line.startswith(">"):
                        if seq_parts:  # flush the previous record
                            if not first and sep:
                                out.write(sep.encode())
                            chunk = "".join(seq_parts).upper().encode()
                            out.write(chunk)
                            total += len(chunk)
                            records += 1
                            first = False
                            seq_parts = []
                    else:
                        seq_parts.append(line.strip())
                if seq_parts:  # flush the last record in this file
                    if not first and sep:
                        out.write(sep.encode())
                    chunk = "".join(seq_parts).upper().encode()
                    out.write(chunk)
                    total += len(chunk)
                    records += 1
                    first = False

    print(f"wrote {out_path}: {records} records, {total:,} bytes")


if __name__ == "__main__":
    main()
