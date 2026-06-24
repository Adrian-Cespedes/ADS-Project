#!/usr/bin/env python
"""Download complete SARS-CoV-2 genomes from NCBI as one FASTA file.

Uses the public Entrez E-utilities (no API key, no install). Genomes are
filtered to the complete length range (29-30 kb). An optional release-date
window lets you target a wave, for example the early Omicron surge of
December 2021.

Usage:
    fetch_sarscov2.py <out.fasta> [count] [--since YYYY/MM/DD] [--until YYYY/MM/DD]

Examples:
    # 1000 complete genomes
    fetch_sarscov2.py data/sars1000.fasta 1000

    # ~800 genomes from the early Omicron wave (date window, not a pure lineage)
    fetch_sarscov2.py data/omicron.fasta 800 --since 2021/12/01 --until 2021/12/20

Note: filtering by an exact Pango lineage (e.g. BA.1) needs the NCBI `datasets`
CLI: `datasets download virus genome taxon SARS-CoV-2 --lineage BA.1`. The date
window above is the no-install approximation of an early-variant collection.
"""
import sys
import time
import urllib.parse
import urllib.request

EUTILS = "https://eutils.ncbi.nlm.nih.gov/entrez/eutils"
TOOL = "rindex-demo"
TXID = "txid2697049[Organism]"   # SARS-CoV-2
LEN = "29000:30000[SLEN]"        # complete-genome length range
BATCH = 500


def _get(endpoint: str, params: dict) -> str:
    url = f"{EUTILS}/{endpoint}?" + urllib.parse.urlencode(params)
    with urllib.request.urlopen(url, timeout=180) as r:
        return r.read().decode("utf-8", "replace")


def main() -> None:
    args = sys.argv[1:]
    since = until = None
    for flag in ("--since", "--until"):
        if flag in args:
            i = args.index(flag)
            val = args[i + 1]
            if flag == "--since":
                since = val
            else:
                until = val
            del args[i:i + 2]

    if not args:
        print(__doc__.strip())
        sys.exit(1)
    out_path = args[0]
    count = int(args[1]) if len(args) > 1 else 1000

    term = f"{TXID} AND {LEN}"
    if since or until:
        lo = since or "2019/12/01"
        hi = until or "2030/12/31"
        term += f" AND {lo}:{hi}[PDAT]"

    # 1. esearch with history server.
    xml = _get("esearch.fcgi", {"db": "nuccore", "term": term, "retmax": 0,
                                "usehistory": "y", "tool": TOOL})

    def grab(tag):
        a, b = f"<{tag}>", f"</{tag}>"
        return xml[xml.index(a) + len(a):xml.index(b)]

    total = int(grab("Count"))
    webenv, qkey = grab("WebEnv"), grab("QueryKey")
    target = min(count, total)
    print(f"matches: {total:,}; downloading {target:,} -> {out_path}")

    # 2. efetch in batches off the history server.
    written = 0
    with open(out_path, "w") as out:
        for start in range(0, target, BATCH):
            n = min(BATCH, target - start)
            fasta = _get("efetch.fcgi",
                         {"db": "nuccore", "query_key": qkey, "WebEnv": webenv,
                          "retstart": start, "retmax": n, "rettype": "fasta",
                          "retmode": "text", "tool": TOOL})
            out.write(fasta)
            written += fasta.count(">")
            print(f"  {written:,}/{target:,}")
            time.sleep(0.4)  # be polite to the public endpoint

    print(f"done: {written:,} sequences in {out_path}")
    print(f"next: python scripts/fasta_to_corpus.py {out_path.rsplit('.', 1)[0]}.txt "
          f"{out_path}")


if __name__ == "__main__":
    main()
