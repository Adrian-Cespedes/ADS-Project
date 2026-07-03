# Design Decisions — Pangenome Marker Scanner (final demo)

Internal reference. Records every design/architecture decision for the final
version of the project, with justifications. Not a user-facing deliverable
(safe to `.gitignore` from the submission if desired). Branch:
`feature/pangenome-demo-ui`.

---

## 0. Framing: what the rubric actually rewards

The grading rubric (see `project-and-rubric.txt`) has four axes. This project is
strong on two of them almost for free and weak on one that we must actively fix:

| Rubric axis | Where we stand | Action |
|---|---|---|
| 1. Objectives / implementation quality | Strong: working r-index with `count`/`locate`, validated against a naive baseline, plus SA and CST baselines. | Keep. Add tests + polish. |
| 2. **Originality of content** | **Weak by default.** Implementing the r-index is *reproducing existing work* (Gagie–Navarro–Prezza 2018) → scores ~1/2. | **This document's main job.** See §2. |
| 3. Understanding / concepts / independence | Strong: the r-index internals (BWT runs, LF, toehold, phi) are non-trivial and ours. | Keep the algorithmic core student-owned (see §7). |
| 4. Presentation | Out of scope here (slides + video). | The UI feeds it: every screen is a slide. |

**Key strategic decision:** the demo is not just "an app that uses the r-index."
It is *the evidence surface* for an original contribution (§2) and a rigorous
comparison study (§2.3). The UI exists to make the data structure — and our
addition to it — visible and measurable.

---

## 1. Architecture

### 1.1 UI stack — custom SPA + thin FastAPI wrapper over the C++ engine
**Decision.** A single-page custom frontend (vanilla HTML/CSS/JS, hand-rolled
SVG for the visualizations) talking JSON to a thin FastAPI backend that drives
the existing C++ `serve`/`trace` binary.

**Why.**
- The stated bar is "dead-drop gorgeous." Streamlit re-runs the whole script on
  every interaction, fights custom animation and layout, and has a low visual
  ceiling — that ceiling *is* the current app's problem. A custom frontend is
  the only path to full control over the backward-search animation and the
  genome map.
- The C++ engine already does 100% of the heavy lifting and already speaks a
  clean line protocol (`serve` keeps all three structures in memory; `trace`
  emits backward-search steps). The backend is a ~100-line adapter, not new
  logic.
- Frontend logic is trivial (fetch JSON, render SVG). This is exactly the
  "boilerplate" tier where assisted authoring is acceptable; the *algorithmic*
  core stays hand-written (§7).

**Rejected alternatives.**
- *Streamlit reinforced (custom CSS + Plotly).* Faster to a running state, but
  the look ceiling is capped and animation is awkward. It would reproduce the
  current complaint.
- *Gradio.* Even more generic-looking. No.

### 1.2 Backend framework — FastAPI (not Flask)
**Decision.** FastAPI + `uvicorn`.
**Why.** Native JSON, async endpoints (so a long `locate` does not block the UI),
auto-generated `/docs` for free debugging, tiny footprint. Flask would work but
buys us nothing here.

### 1.3 Frontend — no framework, hand-rolled SVG/CSS
**Decision.** Plain HTML/CSS/JS. Visualizations drawn as inline SVG built in JS.
No React/Vue, no build step, no bundler. One optional lightweight dependency
allowed *only* if hand-rolling a chart becomes unreasonable (kept vendored, no
CDN).
**Why.**
- Zero build step → `uvicorn` serves static files; a grader runs one command.
- The two hero visualizations (backward-search interval bar, genome map) are
  bespoke anyway — a charting library would fight us more than help.
- Minimal dependencies = minimal "black box," which matters for the oral
  defense (criterion 3).

### 1.4 C++ engine is the single source of truth
**Decision.** No index logic is re-implemented in Python/JS. The backend only
parses the C++ text protocol into JSON. The persistent-process pattern already
prototyped in `scripts/demo_app.py` (`IndexServer`) is ported into the FastAPI
app as a singleton per corpus.
**Why.** Correctness lives in one place (already validated by `verify` /
`verify-locate`). The demo must not introduce a second, drifting implementation.

### 1.5 Process model
**Decision.**
- One long-lived `serve` process per loaded corpus, owned by the backend,
  built once at startup / on corpus switch. Answers `count`/`locate` + timings.
- `trace` spawned per request (cheap; used only for the small-text animation
  step data and for short markers).
**Why.** Mirrors the existing, working design; keeps queries off the build path.

---

## 2. Originality contribution (the point of the whole thing)

### 2.1 The gap
Implementing the r-index = reproducing a known structure → rubric criterion 2
caps at ~1 ("existing work with small modifications"). We need something *new,
useful, and formalizable* layered on top.

### 2.2 The contribution — approximate marker search → conservation profiles
**Decision.** Add **k-mismatch (Hamming) search over the r-index via pigeonhole
seeding**, surfaced as a **per-genome marker conservation profile** across the
pangenome.

**Biological motivation (why it's *useful*, not just clever).** PCR primers,
qPCR probes and CRISPR guides must tolerate the mutations that accumulate in a
variant's binding site. A primer designed on Wuhan may silently fail on Omicron.
The question a biologist actually asks is not "does this bind exactly?" but
"**does this marker still bind across the whole collection, allowing up to k
mismatches — and where does it break?**" The exact r-index cannot answer that;
our layer can.

**Algorithm.**
1. Pattern `P`, length `m`, tolerance `k` substitutions (no indels; substitution
   is the dominant mode for primer-binding degradation and keeps the framework
   clean).
2. Partition `P` into `k+1` disjoint contiguous seeds `P_0..P_k` of near-equal
   length. **Pigeonhole:** any occurrence of `P` with ≤ k mismatches leaves at
   least one seed matching exactly (k mismatches can corrupt at most k of the
   k+1 seeds).
3. For each seed, use the r-index `locate` (its cheap, O(r)-space operation) to
   get every exact position. Seed position `q` with in-pattern offset `o_i`
   implies a candidate full-pattern window starting at `q - o_i`.
4. Verify each candidate window in O(m) by direct comparison against the raw
   text (already in memory in `serve`), counting mismatches; accept if ≤ k.
   Deduplicate windows found via multiple seeds.
5. Map each accepted position to its genome (§4.1) and record, per genome, the
   minimum mismatch count. Aggregate → **conservation profile**: fraction of the
   M genomes where the marker binds at 0, 1, 2 mismatches.

**Why it scores.**
- It is a genuine algorithmic addition *on top of* the r-index — moves from
  "small modifications" to "new and useful aspects" (→ 1.5).
- The seed-and-verify framework is cleanly formalizable and extends naturally
  (more mismatches; indels via gapped verification as stated future work),
  satisfying "formalized to allow future extensions" (→ toward 2).
- It leverages the r-index's *strength* (tiny-space exact locate) to build the
  approximate layer — the contribution and the structure reinforce each other,
  which is exactly the story the oral defense needs.

**Honest limitations (state them; they earn credibility).**
- Hamming only, no indels.
- Low-complexity / very short seeds can produce many candidate windows; we cap
  the candidate count and surface the cap in the UI. A pattern shorter than
  ~(k+1)·(short) is rejected with an explanation.
- Verification cost is `Σ (seed occurrences) · O(m)`; cheap for conserved
  markers, and we report it in the timing panel.

### 2.3 Supporting original element — a reproducible comparison study
**Decision.** Keep and formalize the three-way study (r-index vs suffix array vs
CST) as the reproducible experimental backbone, with clear axes: index size and
query cost vs (a) number of genomes, (b) divergence, (c) pattern length. The
rubric explicitly names "a comparison study … showing a complete set of
experiments" as a valid original direction. `scripts/bench.py` already produces
most of this; we tidy the methodology and wire the results into the report.

**Net originality story:** *a compressed pangenomic index turned into a
mismatch-tolerant marker-conservation tool, backed by a reproducible three-way
comparison study.* That is defensible at the 1.5–2 level.

---

## 3. Product / UX — one page, three acts

Each act proves one property of the structure. No theory text in the UI (that is
the presentation's job); the UI proves it *works*.

**Act I — The collection (space thesis, always visible).** Pick a pangenome
(e.g. SARS-CoV-2, 1000 genomes, 29.7 Mb). Hero stat: r-index 544 KB · CST 88 MB
· SA 227 MB → **427× smaller**. A "grow the collection" slider (reuses
`bench/space_demo.csv`) makes SA/CST explode while the r-index barely moves —
the opening hook.

**Act II — Marker panel + search (the string search, made visible).** A curated
list of named markers with one-line biological context (CDC N1 primer, TRS core
`ACGAAC`, leader `ACGAACAAAC`, …) plus a custom-sequence input and a mismatch
tolerance `k` control. On search:
- **Backward-search animation** (from `trace`): the pattern is consumed
  right-to-left, the `[sp, ep]` interval bar shrinks per character, count updates
  live. This is the explicit, visible "string search step."
- For `k > 0`, the seed decomposition is shown (P split into k+1 colored seeds),
  then each seed's exact hits, then verified windows.

**Act III — Genome map + head-to-head (locate, comparison, conservation).**
- A horizontal genome-map strip, faceted per genome: occurrences as ticks, so
  the marker visibly lands in the same locus across near-identical genomes
  (repetitiveness made visual). Ticks colored by mismatch count.
- **Conservation profile** bars: % of genomes hit at 0 / 1 / 2 mismatches.
- **The race:** same answer, three structures, live count/locate timings + size
  bars. r-index wins on space, competes on count, pays on locate — shown
  honestly.

---

## 4. Data pipeline changes required

### 4.1 Genome boundary sidecar
**Decision.** Extend `scripts/fasta_to_corpus.py` to also emit
`<corpus>.bounds`: for each record, its byte offset in the concatenated stream
and its FASTA accession/name. Non-invasive (the corpus bytes are unchanged); the
backend loads it to map any text position → genome id/name for the map and the
conservation profile.
**Why.** Per-genome faceting and the conservation metric need boundaries, and
the current concatenation discards them.

### 4.2 Marker panel data
**Decision.** A small `data/markers.json` (curated): name, sequence, one-line
biological description, category (primer / TRS / motif). Seeded with a handful
of real, verifiable SARS-CoV-2 markers. Users can also type custom sequences.
**Why.** The "battery of known sequences" is the contextualization; keeping it as
data (not hard-coded) makes it extensible and honest.

### 4.3 Bundled default corpus
**Decision.** Ship a small default corpus so the app runs out-of-the-box;
document fetching the full 1000-genome set (existing `fetch_sarscov2.py` +
`fasta_to_corpus.py`) for the "real numbers."
**Why.** A grader must be able to run it in one step; the headline numbers stay
reproducible on demand.

### 4.4 Dataset — stays SARS-CoV-2
**Decision.** Keep SARS-CoV-2. Fetch scripts exist, numbers are validated
(129×–427×), and the marker/primer context is real. No reason to switch
organisms.

---

## 5. New C++ surface (minimal, additive)

**Decision.** Add one `serve`-side capability: an approximate-search query that,
given `P` and `k`, runs the pigeonhole algorithm (§2.2) using the existing
`locate`, verifies against the in-memory text, and emits accepted positions with
their mismatch counts. No change to the r-index core (`include/rindex/`); this is
a new consumer of `locate`. Boundaries from §4.1 let it emit per-genome results.
**Why.** Keeps the validated index untouched; the contribution is a clean layer,
which is also easier to reason about and defend.

---

## 6. Non-goals
- No theory/explanation panels in the UI (presentation's job).
- No indels in approximate search (future work; stated explicitly).
- No re-implementation of index logic outside C++.
- No authentication, no persistence DB, no deployment — it is a local demo.
- No pushing / no AI-attributed commits (per project constraint).

---

## 7. Ownership boundary (matters for criterion 3)
- **Student-owned (hand-written, deeply understood):** the r-index core and the
  approximate-search algorithm (§2.2, §5). This is the original contribution and
  the material for the oral defense. AI assistance here stays lowkey —
  design discussion and scaffolding at most.
- **Assisted (boilerplate acceptable):** FastAPI adapter, frontend HTML/CSS/JS,
  SVG rendering, marker JSON, docs.

---

## 8. Implementation milestones
1. `fasta_to_corpus.py` → emit `.bounds`; add `data/markers.json`; bundle a small
   default corpus.
2. C++ approximate-search query in `serve` (pigeonhole + verify + per-genome).
   *(student-owned core)*
3. FastAPI backend: port `IndexServer`, expose `/corpus`, `/trace`, `/search`,
   `/approx`, `/space` as JSON.
4. Frontend Act I (space thesis + grow slider).
5. Frontend Act II (marker panel + backward-search animation + seed view).
6. Frontend Act III (genome map + conservation profile + the race).
7. Visual polish pass; tests; README + 2–3 page PDF report wiring.

---

## 9. Decisions flagged for explicit buy-in
Everything above is decided per instruction. One item is worth conscious
confirmation because it adds core scope and is the thing defended orally:

- **The approximate-search contribution (§2, §5).** It is the strongest
  originality play and requires student-owned C++ work. If scope must shrink,
  the fallback is Act I–III with the exact index only + the §2.3 comparison
  study (solidly ~1.5, no new core code). Recommendation: keep the full
  contribution — it is what pushes toward 2.
