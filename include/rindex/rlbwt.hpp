#pragma once

#include <sdsl/suffix_arrays.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace ri {

struct RLBWT {
    uint64_t n = 0;
    uint64_t r = 0;

    std::vector<uint8_t>  run_heads;
    std::vector<uint64_t> run_lengths;

    static RLBWT build(const std::string& text) {
        sdsl::csa_wt<> csa;
        sdsl::construct_im(csa, text.c_str(), 1);

        RLBWT idx;
        idx.n = csa.size();
        if (idx.n == 0) return idx;

        uint8_t  prev = csa.bwt[0];
        uint64_t len  = 1;
        for (uint64_t i = 1; i < idx.n; ++i) {
            uint8_t c = csa.bwt[i];
            if (c == prev) {
                ++len;
            } else {
                idx.run_heads.push_back(prev);
                idx.run_lengths.push_back(len);
                prev = c;
                len  = 1;
            }
        }
        idx.run_heads.push_back(prev);
        idx.run_lengths.push_back(len);
        idx.r = idx.run_heads.size();
        return idx;
    }

    uint64_t suffix_array_bytes() const { return n * 8; }
    uint64_t plain_bwt_bytes()    const { return n; }
    uint64_t rlbwt_bytes()        const { return r * (1 + 5); }
};

}  // namespace ri
