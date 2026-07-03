# Speaker script — The r-index

The slides carry almost no text on purpose. This is what you SAY. Everything
below is spoken, not shown. Target ~8 minutes. Times are cumulative budgets per
section, not per slide.

---

## §1 Introduction — ~1:20

**Title.** Who you are, one line: "We implemented the r-index and used it to
search patterns across whole collections of genomes."

**Outline.** One breath: the six parts.

**Reading genomes is everywhere.** Sequencing is now cheap and routine —
diagnostics, variant tracking, pangenomes. Every one of these is, underneath,
searching for patterns in DNA.

**The genome wall of text.** This is one genome — three billion letters. Now
imagine a thousand of them, almost identical. That is what we search. Let the
slide sit for a second; say nothing else.

**The problem.** We no longer keep one genome, we keep thousands of near-
identical ones — a pangenome. A classic index over that collection costs space
proportional to its total length. The collection is huge but almost all
repetition. The question: can the index cost the repetition, not the length?

---

## §2 Background & Related Work — ~1:30

**Suffix array.** You have seen this. Sort every suffix; a pattern's occurrences
are one contiguous range found by binary search. Fast, but it stores n integers
— eight bytes per character.

**Compressed suffix tree.** Adds tree navigation — parent, child, suffix links —
in compressed space. More powerful, but it still scales with n and pays on
locate.

**The wall.** Both grow with n, the total length. But a pangenome is thousands
of near-identical genomes: almost all repetition. So stop paying for length —
pay for repetition.

**Related work.** The FM-index searches over the Burrows–Wheeler transform.
Sadakane's CST adds tree operations. Gagie, Navarro and Prezza's r-index makes
the space depend on r, the number of BWT runs. We implement it, compare it, and
extend it.

---

## §3 R-Index — ~2:00 (spend time here; this is the concept)

**BWT collapses into runs.** The Burrows–Wheeler transform reorders the text so
that, on repetitive input, equal letters cluster into a few long runs. Here,
twelve characters become five runs. The r-index stores the r runs, not the n
characters — and r is much smaller than n.

**Store only the runs.** Keep run heads, run lengths, and a few samples. Space
is O(r), independent of the text length.

**Count — backward search.** Read the pattern right to left. Start with the full
range of sorted suffixes; each character shrinks an interval to just the rows
that end in the pattern so far. One rank query per step, computed over the runs.
The count is the interval width, ep minus sp plus one.

**Locate — one foothold, then walk.** Counting throws the positions away. We keep
samples at the run boundaries so one occurrence's position rides through the
search for free — the foothold. A function called phi then hops from that one
position to all the others, using only r samples. So both count and locate run
in O(r) space.

---

## §4 Evaluation & Results — ~1:20

**Index size vs. collection.** Real measurements. Log scale. Suffix array and CST
climb straight up as we add genomes. The r-index barely lifts off the floor.

**Why r grows slowly.** Same x-axis. n, the text length, shoots up. r, the number
of runs, crawls. The index tracks r, so it crawls too. That is the whole trick.

**On real genomes.** A thousand real SARS-CoV-2 genomes, thirty million bases.
The r-index is four hundred and twenty-seven times smaller than the suffix array
— five hundred kilobytes against two hundred megabytes — and it answers the exact
same queries.

---

## §5 Approximate Search — ~1:20 (our contribution)

**The question exact search cannot answer.** A diagnostic primer is a short DNA
probe. It must still bind when the target mutates. Exact search misses a variant
with a single changed base — which is exactly the variant you care about.

**Pigeonhole seeding.** Our addition. Split the pattern into k+1 pieces. If it
occurs with at most k mismatches, at least one piece must still match exactly —
the pigeonhole principle. So we locate each piece with the r-index — its cheap
operation — and verify the full window around each hit. We build approximate
search out of the index's own strength.

**Conservation across the collection.** One diagnostic primer over a hundred and
fifty genomes. Exact search finds it in a hundred and twenty-nine. Allow a single
mismatch and it is a hundred and forty-eight of a hundred and fifty. That gap is
the variants an exact index would have silently missed.

---

## §6 Conclusions — ~0:40

**Conclusions.** Three points. On repetitive collections the r-index answers the
same queries in space proportional to r, not n. Head to head on real genomes it
is orders of magnitude smaller. And pigeonhole seeding turns it into a
mismatch-tolerant marker scanner. One line: pay for repetition, not length — and
still ask richer questions.

**References.** Leave it up; move to questions.

---

## Anticipated questions (be ready)

- **Why is r-index locate slower than the suffix array?** It trades a little
  query time for a lot of space; it walks phi instead of reading an array. On our
  1000-genome run it is sub-millisecond, still practical.
- **Does the contribution handle insertions/deletions?** No — Hamming
  (substitutions) only, which fits primer-binding degradation. Indels are stated
  future work via gapped verification.
- **Is r really that small on real data?** Yes: r grew from ~31k (100 genomes)
  to ~93k (1000 genomes) while n grew from 3M to 30M.
- **What is the foothold / phi, concretely?** phi(x) = SA[ISA[x] − 1]; it is
  piecewise-linear with breakpoints only at run boundaries, so r samples suffice.
