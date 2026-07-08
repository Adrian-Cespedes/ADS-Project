#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Brute-force reference implementations the r-index is checked against.
namespace ref {

inline uint64_t count(const std::string& text, const std::string& pat) {
    if (pat.empty() || pat.size() > text.size()) return 0;
    uint64_t c = 0;
    auto pos = text.find(pat, 0);
    while (pos != std::string::npos) {
        ++c;
        pos = text.find(pat, pos + 1);
    }
    return c;
}

inline std::vector<uint64_t> locate(const std::string& text, const std::string& pat) {
    std::vector<uint64_t> out;
    if (pat.empty() || pat.size() > text.size()) return out;
    auto pos = text.find(pat, 0);
    while (pos != std::string::npos) {
        out.push_back(static_cast<uint64_t>(pos));
        pos = text.find(pat, pos + 1);
    }
    return out;
}

// Every window start with at most k Hamming mismatches, mapped to its minimum
// mismatch count -- the ground truth for the pigeonhole k-mismatch search.
inline std::unordered_map<uint64_t, int> kmismatch(const std::string& text,
                                                   const std::string& pat, int k) {
    std::unordered_map<uint64_t, int> best;
    const uint64_t m = pat.size(), n = text.size();
    if (m == 0 || static_cast<uint64_t>(k) + 1 > m) return best;
    for (uint64_t s = 0; s + m <= n; ++s) {
        int mm = 0;
        bool ok = true;
        for (uint64_t j = 0; j < m; ++j)
            if (text[s + j] != pat[j] && ++mm > k) { ok = false; break; }
        if (ok) best[s] = mm;
    }
    return best;
}

}  // namespace ref
