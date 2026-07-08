#pragma once

#include <sdsl/suffix_trees.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace ri {

struct SuffixTree {
    using cst_type = sdsl::cst_sct3<>;

    cst_type cst;
    uint64_t n = 0;

    static SuffixTree build(const std::string& text) {
        SuffixTree st;
        if (!text.empty()) {
            sdsl::construct_im(st.cst, text.c_str(), 1);
            st.n = st.cst.size();
        }
        return st;
    }

    uint64_t count(const std::string& pattern) const {
        if (pattern.empty() || n == 0) return 0;
        return sdsl::count(cst.csa, pattern.begin(), pattern.end());
    }

    std::vector<uint64_t> locate(const std::string& pattern) const {
        std::vector<uint64_t> out;
        if (pattern.empty() || n == 0) return out;
        auto occ = sdsl::locate(cst.csa, pattern.begin(), pattern.end());
        out.reserve(occ.size());
        for (auto p : occ) out.push_back(static_cast<uint64_t>(p));
        return out;
    }

    uint64_t cst_bytes() const { return sdsl::size_in_bytes(cst); }
    uint64_t num_nodes() const { return n == 0 ? 0 : cst.nodes(); }
};

}  // namespace ri
