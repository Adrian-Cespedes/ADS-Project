"""Thin Python adapter over the C++ `serve` process.

The C++ engine builds the r-index, suffix array and compressed suffix tree once
and answers queries line by line. This class owns one such process per corpus
and turns its text protocol into JSON-friendly dicts. It adds nothing to the
index logic -- correctness lives in C++ (validated by `rindex verify`).

Genome mapping (position -> which genome) uses the `<corpus>.bounds` sidecar
written by the corpus generators.
"""
from __future__ import annotations

import bisect
import os
import subprocess
import threading

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RINDEX = os.path.join(ROOT, "build", "rindex")


class IndexServer:
    def __init__(self, corpus_path: str):
        if not os.path.exists(RINDEX):
            raise RuntimeError(f"engine binary not found at {RINDEX} -- build it first")
        if not os.path.exists(corpus_path):
            raise RuntimeError(f"corpus not found: {corpus_path}")

        self.corpus_path = corpus_path
        self._lock = threading.Lock()
        self._load_bounds(corpus_path + ".bounds")

        self.proc = subprocess.Popen(
            [RINDEX, "serve", corpus_path],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            text=True, bufsize=1)
        self.meta: dict[str, float] = {}
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise RuntimeError("serve process died while building the index")
            line = line.strip()
            if line == "READY":
                break
            parts = line.split()
            if len(parts) == 2:
                v = parts[1]
                self.meta[parts[0]] = int(v) if v.isdigit() else float(v)
        self._finalize_lengths()

    # -- genome boundaries ---------------------------------------------------
    def _load_bounds(self, path: str):
        self.offsets: list[int] = []
        self.names: list[str] = []
        if os.path.exists(path):
            with open(path) as f:
                for line in f:
                    parts = line.rstrip("\n").split("\t")
                    if len(parts) >= 2:
                        self.offsets.append(int(parts[0]))
                        self.names.append(parts[1])
        # Genome lengths are finalized once CHARS is known (see _finalize_lengths).
        self.lengths: list[int] = [-1] * len(self.offsets)

    def _finalize_lengths(self):
        # Called after meta is known so the last genome length is real.
        total = int(self.meta.get("CHARS", 0))
        for i, off in enumerate(self.offsets):
            if i + 1 < len(self.offsets):
                self.lengths[i] = self.offsets[i + 1] - 1 - off
            else:
                self.lengths[i] = max(total - off, 1)

    def genome_of(self, pos: int) -> int:
        if not self.offsets:
            return -1
        return bisect.bisect_right(self.offsets, pos) - 1

    @property
    def num_genomes(self) -> int:
        return len(self.offsets)

    # -- protocol helpers ----------------------------------------------------
    def _send(self, line: str) -> list[str]:
        out: list[str] = []
        self.proc.stdin.write(line + "\n")
        self.proc.stdin.flush()
        while True:
            resp = self.proc.stdout.readline()
            if not resp:
                raise RuntimeError("serve process died during a query")
            resp = resp.rstrip("\n")
            if resp == "END":
                break
            out.append(resp)
        return out

    def _annotate(self, positions_mm):
        """Turn [(pos, mm)] into per-hit dicts + a per-genome summary."""
        hits = []
        per_genome_min = {}  # genome idx -> min mm
        for pos, mm in positions_mm:
            g = self.genome_of(pos)
            glen = self.lengths[g] if 0 <= g < len(self.lengths) and self.lengths[g] > 0 else 1
            lp = pos - self.offsets[g] if g >= 0 else pos
            frac = min(max(lp / glen, 0.0), 1.0)
            gname = self.names[g] if 0 <= g < len(self.names) else "?"
            hits.append({"pos": pos, "mm": mm, "g": g, "gname": gname, "f": round(frac, 5)})
            if g >= 0 and (g not in per_genome_min or mm < per_genome_min[g]):
                per_genome_min[g] = mm
        return hits, per_genome_min

    def _conservation(self, per_genome_min: dict[int, int], max_k: int):
        """Cumulative: how many genomes have a hit within <= t mismatches."""
        total = self.num_genomes or 1
        cum = []
        for t in range(0, max_k + 1):
            n = sum(1 for v in per_genome_min.values() if v <= t)
            cum.append({"mm": t, "genomes": n, "pct": round(100.0 * n / total, 1)})
        return cum

    # -- public queries ------------------------------------------------------
    def state(self) -> dict:
        m = self.meta
        sa = int(m.get("SA_BYTES", 0))
        cst = int(m.get("CST_BYTES", 0))
        ri = max(int(m.get("RINDEX_BYTES", 1)), 1)
        return {
            "corpus": os.path.basename(self.corpus_path),
            "chars": int(m.get("CHARS", 0)),
            "n": int(m.get("N", 0)),
            "r": int(m.get("R", 0)),
            "genomes": self.num_genomes,
            "sizes": {"sa": sa, "cst": cst, "ri": ri},
            "build_ms": {"sa": m.get("SA_BUILD_MS", 0), "cst": m.get("CST_BUILD_MS", 0),
                         "ri": m.get("RI_BUILD_MS", 0)},
            "ratio_sa": round(sa / ri, 1),
            "ratio_cst": round(cst / ri, 1) if cst else None,
        }

    def trace(self, pattern: str) -> dict:
        with self._lock:
            lines = self._send("TRACE " + pattern)
        steps = []
        for ln in lines:
            p = ln.split()
            if p and p[0] == "STEP":
                steps.append({"k": int(p[1]), "c": p[2], "sp": int(p[3]),
                              "ep": int(p[4]), "empty": p[5] == "1"})
        return {"n": int(self.meta.get("N", 0)), "steps": steps}

    def query(self, pattern: str) -> dict:
        """Exact search across all three structures (the head-to-head)."""
        with self._lock:
            lines = self._send(pattern.replace("\n", ""))
        res = {"count": 0, "occ": []}
        keymap = {"QN": "count", "RI_COUNT_US": "ri_count_us",
                  "RI_LOCATE_US": "ri_locate_us", "SA_COUNT_US": "sa_count_us",
                  "SA_LOCATE_US": "sa_locate_us", "CST_COUNT_US": "cst_count_us",
                  "CST_LOCATE_US": "cst_locate_us"}
        for ln in lines:
            p = ln.split()
            if not p:
                continue
            if p[0] == "OCC":
                res["occ"] = [int(x) for x in p[1:]]
            elif p[0] in keymap:
                res[keymap[p[0]]] = int(p[1]) if p[0] == "QN" else float(p[1])
        hits, per_genome = self._annotate((pos, 0) for pos in res["occ"])
        res["hits"] = hits
        res["genomes_hit"] = len(per_genome)
        res["genomes_total"] = self.num_genomes
        return res

    def approx(self, pattern: str, k: int) -> dict:
        """k-mismatch search on the r-index (the original contribution)."""
        with self._lock:
            lines = self._send(f"APPROX {k} {pattern}")
        total = 0
        approx_us = 0.0
        truncated = False
        pos_mm = []
        for ln in lines:
            p = ln.split()
            if not p:
                continue
            if p[0] == "AN":
                total = int(p[1])
            elif p[0] == "APPROX_US":
                approx_us = float(p[1])
            elif p[0] == "TRUNC":
                truncated = p[1] == "1"
            elif p[0] == "AOCC":
                for tok in p[1:]:
                    a, b = tok.split(":")
                    pos_mm.append((int(a), int(b)))
        hits, per_genome = self._annotate(pos_mm)
        by_mm = {}
        for _, mm in pos_mm:
            by_mm[mm] = by_mm.get(mm, 0) + 1
        return {
            "total": total,
            "shown": len(hits),
            "approx_us": approx_us,
            "truncated": truncated,
            "k": k,
            "hits": hits,
            "by_mm": [{"mm": mm, "count": by_mm[mm]} for mm in sorted(by_mm)],
            "conservation": self._conservation(per_genome, k),
            "genomes_hit": len(per_genome),
            "genomes_total": self.num_genomes,
        }

    def close(self):
        try:
            self.proc.stdin.write("__QUIT__\n")
            self.proc.stdin.flush()
            self.proc.wait(timeout=2)
        except Exception:
            self.proc.kill()
