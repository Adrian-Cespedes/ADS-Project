#pragma once

#include "rindex/r_index.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ri {

struct ApproxHit { uint64_t pos; int mm; };

inline std::vector<ApproxHit> approx_search(const RIndex& idx,
                                            const std::string& text,
                                            const std::string& P, int k,
                                            bool& truncated) {
    truncated = false;
    const uint64_t m = P.size();
    const uint64_t tn = text.size();
    if (m == 0 || static_cast<uint64_t>(k) + 1 > m) return {};

    std::unordered_map<uint64_t, int> best;
    const uint64_t CAND_CAP = 3'000'000;
    uint64_t candidates = 0;

    for (int i = 0; i <= k && !truncated; ++i) {
        const uint64_t o  = static_cast<uint64_t>(i) * m / (k + 1);
        const uint64_t oe = static_cast<uint64_t>(i + 1) * m / (k + 1);
        if (oe <= o) continue;
        const std::string seed = P.substr(o, oe - o);

        for (uint64_t s : idx.locate(seed)) {
            if (++candidates > CAND_CAP) { truncated = true; break; }
            if (s < o) continue;
            const uint64_t start = s - o;
            if (start + m > tn) continue;
            auto it = best.find(start);
            if (it != best.end() && it->second == 0) continue;

            int mm = 0;
            bool ok = true;
            for (uint64_t j = 0; j < m; ++j) {
                if (text[start + j] != static_cast<uint8_t>(P[j]) && ++mm > k) {
                    ok = false;
                    break;
                }
            }
            if (!ok) continue;
            if (it == best.end() || mm < it->second) best[start] = mm;
        }
    }

    std::vector<ApproxHit> out;
    out.reserve(best.size());
    for (const auto& kv : best) out.push_back({kv.first, kv.second});
    std::sort(out.begin(), out.end(),
              [](const ApproxHit& a, const ApproxHit& b) { return a.pos < b.pos; });
    return out;
}

}  // namespace ri
