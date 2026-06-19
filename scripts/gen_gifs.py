"""Render the three demo animations as GIFs (safety net for the live talk).

These need no live server, so they always work when projected in slides.

Run with:  ~/miniforge3/envs/artificio/bin/python scripts/gen_gifs.py
"""
import csv
import os
import subprocess

import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation, PillowWriter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RINDEX = os.path.join(ROOT, "build", "rindex")
OUT = os.path.join(ROOT, "bench")


def trace(path, pattern):
    out = subprocess.run([RINDEX, "trace", path, pattern],
                         capture_output=True, text=True).stdout
    res = {"steps": [], "occ": []}
    for line in out.splitlines():
        p = line.split()
        if not p:
            continue
        if p[0] == "STEP":
            res["steps"].append((p[2], int(p[3]), int(p[4]), p[5] == "1"))
        elif p[0] == "OCC":
            res["occ"] = [int(x) for x in p[1:]]
    return res


def sorted_suffixes(text):
    t = text + "\x00"
    order = sorted(range(len(t)), key=lambda i: t[i:])
    return [(sa, t[sa:].replace("\x00", "$")) for sa in order]


# 1) Space explosion: bars grow as genomes increase.
def gif_space():
    rows = []
    with open(os.path.join(OUT, "space_demo.csv")) as f:
        for r in csv.DictReader(f):
            rows.append({k: int(v) for k, v in r.items()})
    fig, ax = plt.subplots(figsize=(6, 4))

    def draw(i):
        ax.clear()
        r = rows[i]
        sa, ri = r["sa_bytes"] / 1e6, r["rlbwt_bytes"] / 1e6
        ax.bar(["suffix array", "r-index"], [sa, ri], color=["#1f77b4", "#ff7f0e"])
        ax.set_ylim(0, rows[-1]["sa_bytes"] / 1e6 * 1.1)
        ax.set_ylabel("index size (MB)")
        ax.set_title(f"{r['genomes']} genomes ({r['n']/1e6:.1f} M bases)")
        ax.text(0, sa, f" {sa:.1f} MB", ha="center", va="bottom")
        ax.text(1, ri, f" {ri:.2f} MB", ha="center", va="bottom")
        ax.text(0.5, rows[-1]["sa_bytes"] / 1e6 * 0.95,
                f"{sa/ri:.0f}x smaller", ha="center", color="#c00", fontsize=12)

    frames = list(range(len(rows))) + [len(rows) - 1] * 4
    anim = FuncAnimation(fig, draw, frames=frames, interval=600)
    anim.save(os.path.join(OUT, "space_explosion.gif"), writer=PillowWriter(fps=2))
    plt.close(fig)
    print("wrote space_explosion.gif")


# 2) Backward search: highlight the interval per step.
def gif_backward(text="banana", pattern="ana"):
    fd = "/tmp/gif_bw.txt"
    with open(fd, "w") as f:
        f.write(text)
    tr = trace(fd, pattern)
    rows = sorted_suffixes(text)
    fig, ax = plt.subplots(figsize=(5.5, 4))

    def draw(i):
        ax.clear()
        ax.axis("off")
        c, sp, ep, empty = tr["steps"][i]
        matched = pattern[len(pattern) - (i + 1):]
        ax.set_title(f"backward search '{pattern}'   read so far: '{matched}'",
                     fontsize=12)
        for rank, (sa, suf) in enumerate(rows):
            hit = (not empty) and (sp <= rank <= ep)
            y = 1 - (rank + 1) / (len(rows) + 1)
            if hit:
                ax.add_patch(plt.Rectangle((0.02, y - 0.03), 0.96, 0.06,
                             transform=ax.transAxes, color="#ffe08a", zorder=0))
            ax.text(0.05, y, f"{rank}", transform=ax.transAxes, family="monospace",
                    va="center", color="#888")
            ax.text(0.18, y, suf, transform=ax.transAxes, family="monospace",
                    va="center", fontweight="bold" if hit else "normal")
        n = 0 if empty else ep - sp + 1
        ax.text(0.5, 0.02, f"interval [{sp}, {ep}]  ->  count = {n}",
                transform=ax.transAxes, ha="center", color="#c00", fontsize=12)

    frames = list(range(len(tr["steps"]))) + [len(tr["steps"]) - 1] * 3
    anim = FuncAnimation(fig, draw, frames=frames, interval=1200)
    anim.save(os.path.join(OUT, "backward_search.gif"), writer=PillowWriter(fps=1))
    plt.close(fig)
    print("wrote backward_search.gif")


# 3) Locate: occurrences light up along a repetitive text.
def gif_locate():
    unit = "ACGTTGCAxxACGTTGCAyy"  # a small repetitive text
    text = unit * 6
    pattern = "ACGTTGCA"
    fd = "/tmp/gif_loc.txt"
    with open(fd, "w") as f:
        f.write(text)
    tr = trace(fd, pattern)
    occ = sorted(tr["occ"])
    m = len(pattern)
    fig, ax = plt.subplots(figsize=(9, 1.8))

    def draw(i):
        ax.clear()
        ax.axis("off")
        shown = set(occ[:i])
        ax.set_title(f"locate '{pattern}'   found {i}/{len(occ)}", fontsize=12)
        for idx, ch in enumerate(text):
            inhit = any(p <= idx < p + m for p in shown)
            ax.text(idx * 0.0083 + 0.01, 0.5, ch, transform=ax.transAxes,
                    family="monospace", fontsize=11,
                    color="white" if inhit else "black",
                    bbox=dict(boxstyle="square,pad=0.05", fc="#ff7f0e", ec="none")
                    if inhit else None)

    frames = list(range(len(occ) + 1)) + [len(occ)] * 3
    anim = FuncAnimation(fig, draw, frames=frames, interval=500)
    anim.save(os.path.join(OUT, "locate_highlight.gif"), writer=PillowWriter(fps=3))
    plt.close(fig)
    print("wrote locate_highlight.gif")


if __name__ == "__main__":
    gif_space()
    gif_backward()
    gif_locate()
    print("done ->", OUT)
