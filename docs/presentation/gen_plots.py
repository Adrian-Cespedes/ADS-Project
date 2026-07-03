#!/usr/bin/env python
"""Generate the presentation figures as vector PDFs from existing benchmark data.

No new experiments: reads bench/space_demo.csv (the space-scaling sweep) and uses
the verified demo numbers for the conservation figure. Output -> figs/*.pdf.

Run:  python docs/presentation/gen_plots.py
"""
import csv
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
FIGS = os.path.join(HERE, "figs")
CSV = os.path.join(ROOT, "bench", "space_demo.csv")

NAVY = "#143972"
SA = "#4C78A8"
CST = "#F58518"
RI = "#54A24B"
GRAY = "#8A8A8A"

plt.rcParams.update({
    "font.size": 15,
    "font.family": "sans-serif",
    "axes.edgecolor": NAVY,
    "axes.labelcolor": NAVY,
    "xtick.color": NAVY,
    "ytick.color": NAVY,
    "axes.linewidth": 1.2,
    "figure.dpi": 120,
})


def style(ax):
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    ax.grid(axis="y", color="#000000", alpha=0.07)
    ax.tick_params(length=4)


def load():
    rows = []
    with open(CSV) as f:
        for r in csv.DictReader(f):
            rows.append({k: int(v) for k, v in r.items()})
    return rows


def space_vs_genomes(rows):
    g = [r["genomes"] for r in rows]
    sa = [r["sa_bytes"] / 1e6 for r in rows]
    cst = [r["cst_bytes"] / 1e6 for r in rows]
    ri = [r["rlbwt_bytes"] / 1e6 for r in rows]

    fig, ax = plt.subplots(figsize=(8.2, 4.6))
    ax.plot(g, sa, "-o", color=SA, lw=2.6, ms=6, label="suffix array")
    ax.plot(g, cst, "-o", color=CST, lw=2.6, ms=6, label="compressed suffix tree")
    ax.plot(g, ri, "-o", color=RI, lw=2.8, ms=6, label="r-index")
    ax.set_yscale("log")
    ax.set_xlabel("genomes in the collection")
    ax.set_ylabel("index size (MB, log)")
    ax.legend(frameon=False, fontsize=13, loc="upper left")
    ax.annotate("barely moves", xy=(800, ri[-1]), xytext=(360, 0.42),
                color=RI, fontsize=13, fontweight="bold",
                arrowprops=dict(arrowstyle="->", color=RI, lw=1.6))
    style(ax)
    fig.tight_layout()
    fig.savefig(os.path.join(FIGS, "space_vs_genomes.pdf"))
    plt.close(fig)


def r_vs_genomes(rows):
    g = [r["genomes"] for r in rows]
    n = [r["n"] / 1e6 for r in rows]           # text length, millions of bases
    r = [r["r"] / 1e6 for r in rows]           # BWT runs, millions

    fig, ax = plt.subplots(figsize=(8.2, 4.6))
    ax.plot(g, n, "-o", color=GRAY, lw=2.6, ms=6, label="n  (text length)")
    ax.plot(g, r, "-o", color=RI, lw=2.8, ms=6, label="r  (BWT runs)")
    ax.set_yscale("log")
    ax.set_xlabel("genomes in the collection")
    ax.set_ylabel("millions (log)")
    ax.legend(frameon=False, fontsize=13, loc="upper left")
    ax.annotate("index tracks r, not n", xy=(800, r[-1]), xytext=(250, 2.0),
                color=RI, fontsize=13, fontweight="bold",
                arrowprops=dict(arrowstyle="->", color=RI, lw=1.6))
    style(ax)
    fig.tight_layout()
    fig.savefig(os.path.join(FIGS, "r_vs_genomes.pdf"))
    plt.close(fig)


def conservation():
    # Verified demo numbers: CDC N1 forward primer over 150 genomes.
    total = 150
    exact = 129
    within1 = 148

    fig, ax = plt.subplots(figsize=(7.6, 4.6))
    labels = ["exact", "$\\leq$ 1 mismatch"]
    vals = [exact, within1]
    bars = ax.bar(labels, vals, color=[SA, RI], width=0.55, zorder=3)
    ax.axhline(total, color=GRAY, lw=1.4, ls="--", zorder=2)
    ax.text(0.5, total + 4, f"all {total} genomes", color=GRAY,
            fontsize=12, ha="center")
    ax.set_ylim(0, total + 14)
    ax.set_ylabel("genomes where the primer binds")
    for b, v in zip(bars, vals):
        ax.text(b.get_x() + b.get_width() / 2, v + 2,
                f"{v}\n{100*v/total:.0f}%", ha="center", va="bottom",
                fontsize=14, fontweight="bold", color=NAVY)
    style(ax)
    fig.tight_layout()
    fig.savefig(os.path.join(FIGS, "conservation.pdf"))
    plt.close(fig)


def main():
    os.makedirs(FIGS, exist_ok=True)
    rows = load()
    space_vs_genomes(rows)
    r_vs_genomes(rows)
    conservation()
    print("wrote figures to", FIGS)


if __name__ == "__main__":
    main()
