#pragma once

#include <sdsl/suffix_trees.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace ri {

// Compressed Suffix Tree baseline (SDSL cst_sct3) for the metrics comparison.
//
// This is NOT a classic ~20n-byte explicit suffix tree. cst_sct3 is a
// *compressed* full-text index: a CST built on top of a wavelet-tree CSA plus
// a succinct (balanced-parentheses) tree topology and an LCP representation.
// It answers count/locate and reports a real, measured byte size, so we can
// put a state-of-the-art suffix tree head to head against the plain suffix
// array (8n bytes) and the r-index (O(r)).
//
// We deliberately reuse the same csa_wt<> default that the r-index builds on,
// so the two compressed structures are compared on equal footing.
struct SuffixTree {
    using cst_type = sdsl::cst_sct3<>;

    cst_type cst;
    uint64_t n = 0;  // text length, including the appended sentinel

    // Build via SDSL in-memory construction. `text` is a byte string and must
    // not contain a 0 byte (SDSL reserves it as the sentinel).
    static SuffixTree build(const std::string& text) {
        SuffixTree st;
        if (!text.empty()) {
            sdsl::construct_im(st.cst, text.c_str(), 1);
            st.n = st.cst.size();
        }
        return st;
    }

    // Number of occurrences of `pattern` (backward search over the CST's CSA).
    uint64_t count(const std::string& pattern) const {
        if (pattern.empty() || n == 0) return 0;
        return sdsl::count(cst.csa, pattern.begin(), pattern.end());
    }

    // All occurrence positions (0-indexed in the original text), unsorted.
    std::vector<uint64_t> locate(const std::string& pattern) const {
        std::vector<uint64_t> out;
        if (pattern.empty() || n == 0) return out;
        auto occ = sdsl::locate(cst.csa, pattern.begin(), pattern.end());
        out.reserve(occ.size());
        for (auto p : occ) out.push_back(static_cast<uint64_t>(p));
        return out;
    }

    // --- Space accounting (measured, not modeled) ---

    // Real serialized footprint of the whole compressed suffix tree.
    uint64_t cst_bytes() const { return sdsl::size_in_bytes(cst); }

    // Number of nodes (internal + leaves) in the suffix tree topology.
    uint64_t num_nodes() const { return n == 0 ? 0 : cst.nodes(); }
};

}  // namespace ri
