"""Live demo for the r-index, driven by the real C++ engine.

Run with:
    ~/miniforge3/envs/artificio/bin/streamlit run scripts/demo_app.py

Three tabs:
  1. Space explosion  -- the thesis: index size vs number of genomes.
  2. How it works     -- animate backward search and highlight occurrences.
  3. At scale         -- r-index vs suffix array on a large corpus, kept in
                         memory (the `serve` command) so queries do not rebuild.
"""
import csv
import os
import subprocess
import tempfile
import time

import matplotlib.pyplot as plt
import streamlit as st

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RINDEX = os.path.join(ROOT, "build", "rindex")
SPACE_CSV = os.path.join(ROOT, "bench", "space_demo.csv")

st.set_page_config(page_title="r-index live demo", layout="wide")


# --------------------------------------------------------------------------
# Helpers that call the real C++ engine
# --------------------------------------------------------------------------
def write_tmp(text: str) -> str:
    fd, path = tempfile.mkstemp(suffix=".txt")
    with os.fdopen(fd, "w") as f:
        f.write(text)
    return path


def run_trace(path: str, pattern: str) -> dict:
    out = subprocess.run([RINDEX, "trace", path, pattern],
                         capture_output=True, text=True).stdout
    res = {"n": 0, "r": 0, "steps": [], "count": 0, "occ": []}
    for line in out.splitlines():
        p = line.split()
        if not p:
            continue
        if p[0] == "N":
            res["n"] = int(p[1])
        elif p[0] == "R":
            res["r"] = int(p[1])
        elif p[0] == "STEP":
            res["steps"].append({"k": int(p[1]), "c": p[2],
                                 "sp": int(p[3]), "ep": int(p[4]),
                                 "empty": p[5] == "1"})
        elif p[0] == "RESULT":
            res["count"] = int(p[1])
        elif p[0] == "OCC":
            res["occ"] = [int(x) for x in p[1:]]
    return res


def human_bytes(b: float) -> str:
    for unit in ("B", "KB", "MB", "GB"):
        if b < 1024:
            return f"{b:.1f} {unit}"
        b /= 1024
    return f"{b:.1f} TB"


def sorted_suffixes(text: str):
    """Reproduce the C++ suffix order (sentinel byte 0 sorts first)."""
    t = text + "\x00"
    order = sorted(range(len(t)), key=lambda i: t[i:])
    rows = []
    for sa in order:
        suf = t[sa:].replace("\x00", "$")
        rows.append((sa, suf))
    return rows


@st.cache_data
def load_space():
    rows = []
    with open(SPACE_CSV) as f:
        for r in csv.DictReader(f):
            rows.append({k: int(v) for k, v in r.items()})
    return rows


class IndexServer:
    """Persistent r-index + suffix-array process for a single corpus.

    The C++ `serve` command builds both structures once and then answers
    patterns line by line over stdin, so changing the query never rebuilds.
    """

    def __init__(self, corpus_path: str):
        self.proc = subprocess.Popen(
            [RINDEX, "serve", corpus_path],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            text=True, bufsize=1)
        self.meta = {}
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise RuntimeError("serve process died while building the index")
            line = line.strip()
            if line == "READY":
                break
            parts = line.split()
            if len(parts) == 2:
                self.meta[parts[0]] = int(parts[1])

    def query(self, pattern: str) -> dict:
        self.proc.stdin.write(pattern.replace("\n", "") + "\n")
        self.proc.stdin.flush()
        res = {"count": 0, "ri_count_us": 0.0, "ri_locate_us": 0.0,
               "sa_count_us": 0.0, "sa_locate_us": 0.0, "occ": []}
        keymap = {"QN": "count", "RI_COUNT_US": "ri_count_us",
                  "RI_LOCATE_US": "ri_locate_us", "SA_COUNT_US": "sa_count_us",
                  "SA_LOCATE_US": "sa_locate_us"}
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise RuntimeError("serve process died during the query")
            line = line.rstrip("\n")
            if line == "END":
                break
            p = line.split()
            if not p:
                continue
            if p[0] == "OCC":
                res["occ"] = [int(x) for x in p[1:]]
            elif p[0] in keymap:
                res[keymap[p[0]]] = float(p[1]) if p[0] != "QN" else int(p[1])
        return res


@st.cache_resource(show_spinner=False)
def get_server(corpus_path: str, mtime: float) -> IndexServer:
    # mtime is part of the cache key: editing the corpus spawns a fresh server.
    return IndexServer(corpus_path)


# --------------------------------------------------------------------------
st.title("The r-index: full-text search in compressed space")

tab1, tab2, tab3 = st.tabs(
    ["1 - Space explosion", "2 - How it works", "3 - At scale"])

# ===== Tab 1: space =======================================================
with tab1:
    st.header("Why bother? The thesis in one slider")
    st.write("A pangenome is thousands of near-identical genomes. Watch the "
             "suffix array explode while the r-index barely moves.")
    rows = load_space()
    gvals = [r["genomes"] for r in rows]
    g = st.select_slider("Number of genomes", options=gvals, value=gvals[len(gvals) // 2])
    row = next(r for r in rows if r["genomes"] == g)
    sa_mb = row["sa_bytes"] / 1e6
    ri_mb = row["rlbwt_bytes"] / 1e6

    c1, c2, c3 = st.columns(3)
    c1.metric("Text size", f"{row['n']/1e6:.1f} M bases")
    c2.metric("Suffix array", f"{sa_mb:.1f} MB")
    c3.metric("r-index", f"{ri_mb:.2f} MB", f"{sa_mb/ri_mb:.0f}x smaller",
              delta_color="inverse")

    fig, ax = plt.subplots(figsize=(5.2, 3.2), dpi=120)
    ax.bar(["suffix array", "r-index"], [sa_mb, ri_mb], color=["#1f77b4", "#ff7f0e"])
    ax.set_ylabel("index size (MB)")
    noun = "genome" if g == 1 else "genomes"
    ax.set_title(f"{g} {noun}  ({row['n']/1e6:.1f} M bases,  r = {row['r']:,})",
                 fontsize=10)
    ax.set_ylim(0, sa_mb * 1.18)  # headroom so the bar label clears the title
    for i, v in enumerate([sa_mb, ri_mb]):
        ax.text(i, v, f" {v:.2f} MB", va="bottom", ha="center", fontsize=9)
    fig.tight_layout()
    _, mid, _ = st.columns([1, 2, 1])
    with mid:
        st.pyplot(fig, width="content")
        st.caption("The r-index cost follows r (the number of BWT runs), not n.")

# ===== Tab 2: how it works ================================================
with tab2:
    st.header("Backward search, step by step")
    st.write("Type a short text and a pattern. The interval [sp, ep] is computed "
             "by the actual C++ engine; count = ep - sp + 1.")

    colL, colR = st.columns([1, 1])
    with colL:
        text = st.text_input("Text", value="banana")
        pattern = st.text_input("Pattern", value="ana")

    if text and pattern:
        path = write_tmp(text)
        try:
            tr = run_trace(path, pattern)
        finally:
            os.unlink(path)

        steps = tr["steps"]
        rows = sorted_suffixes(text)

        with colR:
            st.metric("count", tr["count"])
            st.caption(f"n = {tr['n']},  r = {tr['r']}")
            if steps:
                smax = len(steps)
                if smax > 1:
                    s_idx = st.slider("Backward search step", 1, smax, smax) - 1
                else:
                    # st.slider requires min < max, so skip it for a single step
                    # (one-character pattern, or last character absent).
                    s_idx = 0
                    st.caption("Single step.")
            else:
                s_idx = None

        # Determine current interval and matched pattern suffix.
        if steps and s_idx is not None:
            cur = steps[s_idx]
            matched = pattern[len(pattern) - (s_idx + 1):]
            sp, ep, empty = cur["sp"], cur["ep"], cur["empty"]
            st.markdown(f"After reading **`{matched}`** (right to left): "
                        f"interval = **[{sp}, {ep}]**"
                        + ("  (empty: no match)" if empty else
                           f"  ->  {ep - sp + 1} occurrence(s)"))
        else:
            sp, ep, empty = -1, -2, True

        # Render the sorted-suffix list with the interval highlighted.
        html = ["<table style='font-family:monospace;border-collapse:collapse'>"]
        html.append("<tr><th style='padding:2px 8px'>rank</th>"
                    "<th style='padding:2px 8px'>SA</th>"
                    "<th style='padding:2px 8px;text-align:left'>sorted suffix</th></tr>")
        for rank, (sa, suf) in enumerate(rows):
            hit = (not empty) and (sp <= rank <= ep)
            bg = "background:#ffe08a;font-weight:bold" if hit else ""
            html.append(f"<tr style='{bg}'>"
                        f"<td style='padding:1px 8px;text-align:right'>{rank}</td>"
                        f"<td style='padding:1px 8px;text-align:right'>{sa}</td>"
                        f"<td style='padding:1px 8px;text-align:left'>{suf}</td></tr>")
        html.append("</table>")
        st.markdown("".join(html), unsafe_allow_html=True)

        # Highlight occurrences inline in the text.
        if tr["occ"]:
            m = len(pattern)
            marks = [False] * len(text)
            for p in tr["occ"]:
                for i in range(p, min(p + m, len(text))):
                    marks[i] = True
            out = []
            for i, ch in enumerate(text):
                if marks[i]:
                    out.append(f"<mark>{ch}</mark>")
                else:
                    out.append(ch)
            st.markdown("**Occurrences in the text:**", unsafe_allow_html=True)
            st.markdown("<div style='font-family:monospace;font-size:18px'>"
                        + "".join(out) + "</div>", unsafe_allow_html=True)
            st.caption(f"positions: {sorted(tr['occ'])}")

# ===== Tab 3: at scale ====================================================
with tab3:
    st.header("It also works on real data")
    st.write("The r-index and a classic suffix array are built once and kept in "
             "memory, so changing the pattern reruns the query without "
             "rebuilding either structure.")
    # A moderate corpus keeps the live demo snappy. Point this at a larger file
    # (for example a 20 MB data/corpus.txt) to show the same query at scale.
    default_corpus = os.path.join(ROOT, "data", "demo_corpus.txt")
    corpus = st.text_input("Corpus file", value=default_corpus)
    pat = st.text_input("Pattern to locate", value="ACGTACGT", key="scale_pat")

    if not os.path.exists(corpus):
        st.warning(f"file not found: {corpus}  (generate one with scripts/gen_data.py)")
    else:
        size = os.path.getsize(corpus)
        server = None
        try:
            with st.spinner(f"Building r-index + suffix array over "
                            f"{size/1e6:.0f} MB (first time only)..."):
                server = get_server(corpus, os.path.getmtime(corpus))
        except Exception as e:  # noqa: BLE001
            st.error(f"could not start the index server: {e}")

        if server is not None:
            m = server.meta
            sa_b = m.get("SA_BYTES", 0)
            ri_b = max(m.get("RINDEX_BYTES", 1), 1)

            c1, c2, c3, c4 = st.columns(4)
            c1.metric("Characters", f"{m.get('CHARS', 0):,}")
            c2.metric("BWT runs r", f"{m.get('R', 0):,}")
            c3.metric("Suffix array", human_bytes(sa_b))
            c4.metric("r-index", human_bytes(ri_b),
                      f"{sa_b/ri_b:.0f}x smaller", delta_color="inverse")

            if st.button("Run query") and pat:
                res = server.query(pat)
                st.metric("Occurrences", f"{res['count']:,}")

                # Same answers, different cost: a live r-index vs suffix array.
                st.markdown("**r-index vs suffix array** (same result, per query)")
                st.table([
                    {"query": "count",
                     "r-index": f"{res['ri_count_us']:.3f} µs",
                     "suffix array": f"{res['sa_count_us']:.3f} µs"},
                    {"query": "locate",
                     "r-index": f"{res['ri_locate_us']:.2f} µs",
                     "suffix array": f"{res['sa_locate_us']:.2f} µs"},
                ])
                st.caption("The suffix array answers fast but stores n integers; "
                           "the r-index is O(r) and far smaller, trading a little "
                           "query time for a lot of space.")

                # Occurrence density strip along the text. Constrain the parent
                # column so Streamlit does not upscale the figure (and its fonts).
                if res["occ"]:
                    fig, ax = plt.subplots(figsize=(7.8, 1.7), dpi=120)
                    ax.hist(res["occ"], bins=120, color="#ff7f0e")
                    ax.set_yticks([])
                    ax.set_xlabel("position in text")
                    ax.set_title("where the pattern occurs", fontsize=10)
                    fig.tight_layout()
                    _, mid, _ = st.columns([1, 8, 1])
                    with mid:
                        st.pyplot(fig, width="content")
                    if len(res["occ"]) < res["count"]:
                        st.caption(f"(showing the first {len(res['occ']):,} of "
                                   f"{res['count']:,} positions)")
