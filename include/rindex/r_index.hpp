#pragma once

#include "rindex/rlbwt.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace ri {

// The r-index: count AND locate over a run-length compressed BWT, in O(r) space.
//
// count  -> backward search with C[] and rank(c, .) over runs (Milestone 2).
// locate -> two extra ingredients, both O(r):
//   * SA samples at run boundaries (sa_run_first/last). They let us carry one
//     known suffix-array value (the "toehold") through backward search, so we
//     finish knowing one occurrence position SA[ep].
//   * phi(x) = SA[ISA[x]-1]: "move one rank up in SA, in text coordinates".
//     Applying it ep-sp times from the toehold enumerates every occurrence.
//     phi is piecewise-linear with breakpoints only at run boundaries, so it
//     is stored with r samples + predecessor search.
struct RIndex {
    RLBWT bwt;  // n, r, run_heads, run_lengths (space stats live here)

    std::vector<uint64_t> run_start;  // run_start[k] = first BWT position of run k

    uint64_t C[256] = {0};
    uint64_t char_count[256] = {0};
    std::vector<uint64_t> c_run_pos[256];     // run indices with head c (ascending)
    std::vector<uint64_t> c_len_prefix[256];  // prefix sums of those runs' lengths

    std::vector<uint64_t> sa_run_first;  // SA value at first position of each run
    std::vector<uint64_t> sa_run_last;   // SA value at last  position of each run

    // phi samples: phi_x sorted; phi(phi_x[i]) == phi_val[i].
    std::vector<uint64_t> phi_x;
    std::vector<uint64_t> phi_val;

    // Build the r-index. If out_sa is non-null, the full suffix array is also
    // written there (extracted from the same csa, no extra construction). This
    // lets callers run a classic suffix-array baseline side by side.
    static RIndex build(const std::string& text,
                        std::vector<uint64_t>* out_sa = nullptr) {
        RIndex idx;
        sdsl::csa_wt<> csa;
        sdsl::construct_im(csa, text.c_str(), 1);

        const uint64_t n = csa.size();
        idx.bwt.n = n;
        if (n == 0) { idx.bwt.r = 0; if (out_sa) out_sa->clear(); return idx; }
        if (out_sa) out_sa->resize(n);

        // --- Pass 1: run-length encode the BWT and sample SA at run boundaries.
        std::vector<uint64_t> rstart;
        uint8_t  prev   = csa.bwt[0];
        uint64_t len    = 1;
        uint64_t rbegin = 0;
        uint64_t sa_first_of_run = csa[0];
        uint64_t sa_prev = csa[0];  // SA value at the previous position (run end candidate)
        if (out_sa) (*out_sa)[0] = sa_prev;

        auto close_run = [&](uint64_t head, uint64_t length, uint64_t start,
                             uint64_t sa_f, uint64_t sa_l) {
            idx.bwt.run_heads.push_back(static_cast<uint8_t>(head));
            idx.bwt.run_lengths.push_back(length);
            rstart.push_back(start);
            idx.sa_run_first.push_back(sa_f);
            idx.sa_run_last.push_back(sa_l);
        };

        for (uint64_t i = 1; i < n; ++i) {
            uint8_t c    = csa.bwt[i];
            uint64_t sa_i = csa[i];
            if (out_sa) (*out_sa)[i] = sa_i;
            if (c == prev) {
                ++len;
            } else {
                close_run(prev, len, rbegin, sa_first_of_run, sa_prev);
                prev = c;
                len = 1;
                rbegin = i;
                sa_first_of_run = sa_i;
            }
            sa_prev = sa_i;
        }
        close_run(prev, len, rbegin, sa_first_of_run, sa_prev);

        idx.bwt.r       = idx.bwt.run_heads.size();
        idx.run_start   = std::move(rstart);
        const uint64_t r = idx.bwt.r;

        // --- C[], char counts, per-character run lists (for rank/select).
        for (uint64_t k = 0; k < r; ++k)
            idx.char_count[idx.bwt.run_heads[k]] += idx.bwt.run_lengths[k];
        uint64_t acc = 0;
        for (int ch = 0; ch < 256; ++ch) { idx.C[ch] = acc; acc += idx.char_count[ch]; }

        for (int ch = 0; ch < 256; ++ch) idx.c_len_prefix[ch].push_back(0);
        for (uint64_t k = 0; k < r; ++k) {
            uint8_t h = idx.bwt.run_heads[k];
            idx.c_run_pos[h].push_back(k);
            idx.c_len_prefix[h].push_back(idx.c_len_prefix[h].back() +
                                          idx.bwt.run_lengths[k]);
        }

        // --- phi samples: for each run k>0, x = SA[start of run k],
        //     phi(x) = SA[start-1] = SA at end of run k-1.
        std::vector<std::pair<uint64_t, uint64_t>> samples;
        samples.reserve(r);
        for (uint64_t k = 1; k < r; ++k)
            samples.emplace_back(idx.sa_run_first[k], idx.sa_run_last[k - 1]);
        std::sort(samples.begin(), samples.end());
        idx.phi_x.reserve(samples.size());
        idx.phi_val.reserve(samples.size());
        for (auto& s : samples) { idx.phi_x.push_back(s.first); idx.phi_val.push_back(s.second); }

        return idx;
    }

    // --- rank / select over the run-compressed BWT (O(log r)) ---

    // Number of occurrences of c in BWT[0..j-1], j in [0, n].
    uint64_t rank(uint8_t c, uint64_t j) const {
        if (j == 0) return 0;
        const uint64_t p = j - 1;
        uint64_t k = run_of_pos(p);
        const uint64_t partial = j - run_start[k];
        const std::vector<uint64_t>& pos = c_run_pos[c];
        uint64_t nc = std::lower_bound(pos.begin(), pos.end(), k) - pos.begin();
        uint64_t total = c_len_prefix[c][nc];
        if (bwt.run_heads[k] == c) total += partial;
        return total;
    }

    // Position of the t-th occurrence of c (1-based).
    uint64_t select(uint8_t c, uint64_t t) const {
        const std::vector<uint64_t>& pref = c_len_prefix[c];
        uint64_t m = std::lower_bound(pref.begin(), pref.end(), t) - pref.begin();
        uint64_t run = c_run_pos[c][m - 1];
        uint64_t offset = t - pref[m - 1] - 1;
        return run_start[run] + offset;
    }

    uint64_t run_of_pos(uint64_t p) const {
        return std::upper_bound(run_start.begin(), run_start.end(), p) -
               run_start.begin() - 1;
    }
    uint8_t bwt_at(uint64_t p) const { return bwt.run_heads[run_of_pos(p)]; }

    // phi(x) = SA[ISA[x]-1], via predecessor over the run-boundary samples.
    uint64_t phi(uint64_t x) const {
        const uint64_t n = bwt.n;
        auto it = std::upper_bound(phi_x.begin(), phi_x.end(), x);
        if (it == phi_x.begin()) {
            // x below all samples: wrap to the largest sample (cyclic).
            uint64_t idx = phi_x.size() - 1;
            return (phi_val[idx] + x + n - phi_x[idx]) % n;
        }
        uint64_t idx = (it - phi_x.begin()) - 1;
        return (phi_val[idx] + (x - phi_x[idx])) % n;
    }

    // --- queries ---

    uint64_t count(const std::string& pattern) const {
        if (pattern.empty() || bwt.n == 0) return 0;
        uint64_t sp = 0, ep = bwt.n - 1;
        for (int k = static_cast<int>(pattern.size()) - 1; k >= 0; --k) {
            uint8_t c = static_cast<uint8_t>(pattern[k]);
            if (char_count[c] == 0) return 0;
            sp = C[c] + rank(c, sp);
            ep = C[c] + rank(c, ep + 1) - 1;
            if (sp > ep) return 0;
        }
        return ep - sp + 1;
    }

    // One backward-search step, for visualization/tracing.
    struct Step { uint8_t c; uint64_t sp; uint64_t ep; bool empty; };

    // Backward search that records the interval [sp,ep] after each character
    // (processed right to left). Drives the live demo animation.
    std::vector<Step> count_trace(const std::string& pattern) const {
        std::vector<Step> steps;
        if (pattern.empty() || bwt.n == 0) return steps;
        uint64_t sp = 0, ep = bwt.n - 1;
        for (int k = static_cast<int>(pattern.size()) - 1; k >= 0; --k) {
            uint8_t c = static_cast<uint8_t>(pattern[k]);
            Step s; s.c = c;
            if (char_count[c] == 0) { s.sp = 1; s.ep = 0; s.empty = true; steps.push_back(s); break; }
            sp = C[c] + rank(c, sp);
            ep = C[c] + rank(c, ep + 1) - 1;
            s.sp = sp; s.ep = ep; s.empty = (sp > ep);
            steps.push_back(s);
            if (sp > ep) break;
        }
        return steps;
    }

    // All occurrence positions (0-indexed in the original text), unsorted.
    std::vector<uint64_t> locate(const std::string& pattern) const {
        std::vector<uint64_t> out;
        if (pattern.empty() || bwt.r == 0) return out;
        const uint64_t n = bwt.n;

        uint64_t sp = 0, ep = n - 1;
        uint64_t toehold = sa_run_last[bwt.r - 1];  // = SA[n-1]

        for (int k = static_cast<int>(pattern.size()) - 1; k >= 0; --k) {
            uint8_t c = static_cast<uint8_t>(pattern[k]);
            if (char_count[c] == 0) return out;

            // Update the toehold to SA[new ep] before narrowing.
            uint64_t cnt_upto = rank(c, ep + 1);          // # c in [0..ep]
            if (cnt_upto == 0) return out;
            uint64_t j = select(c, cnt_upto);             // last c at or before ep
            if (j < sp) return out;                        // no c inside [sp..ep]
            if (bwt_at(ep) == c) {                          // j == ep, SA[ep] known
                toehold = (toehold + n - 1) % n;
            } else {                                        // j < ep is a run end
                toehold = (sa_run_last[run_of_pos(j)] + n - 1) % n;
            }

            sp = C[c] + rank(c, sp);
            ep = C[c] + rank(c, ep + 1) - 1;
            if (sp > ep) return out;
        }

        // toehold == SA[ep]; walk phi upward to enumerate SA[ep], SA[ep-1], ...
        uint64_t occ = ep - sp + 1;
        out.reserve(occ);
        uint64_t cur = toehold;
        out.push_back(cur);
        for (uint64_t t = 1; t < occ; ++t) {
            cur = phi(cur);
            out.push_back(cur);
        }
        return out;
    }
};

}  // namespace ri
