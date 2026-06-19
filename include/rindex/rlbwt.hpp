#pragma once

#include <sdsl/suffix_arrays.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace ri {

// Run-length encoded Burrows-Wheeler Transform of a text.
//
// This is the space-defining core of the r-index. For a highly repetitive
// text the BWT collapses into a few long equal-letter "runs", so instead of
// storing all n characters we store only the r runs. For repetitive inputs
// r << n, which is the whole point of the structure.
//
// Milestone 1 only *builds* and *measures* the RLBWT. LF-mapping, backward
// search (count) and SA sampling (locate) are layered on top in later steps.
struct RLBWT {
    uint64_t n = 0;  // text length, including the appended sentinel
    uint64_t r = 0;  // number of equal-letter runs in the BWT

    std::vector<uint8_t>  run_heads;    // run_heads[k]   = character of run k  (size r)
    std::vector<uint64_t> run_lengths;  // run_lengths[k] = length  of run k    (size r)

    // Build the BWT via SDSL suffix-array construction, then run-length encode.
    // `text` is treated as a byte string; it must not contain a 0 byte (SDSL
    // reserves it as the sentinel).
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

    // --- Space accounting (for the demo's headline numbers) ---

    // A plain suffix array stores n integers of 8 bytes each.
    uint64_t suffix_array_bytes() const { return n * 8; }

    // A plain, uncompressed BWT stores n bytes.
    uint64_t plain_bwt_bytes() const { return n; }

    // This RLBWT: one byte per run head + a variable-length integer per run
    // length. We approximate the length encoding at 5 bytes/run as an upper
    // bound; the real packed size is smaller.
    uint64_t rlbwt_bytes() const { return r * (1 + 5); }
};

}  // namespace ri
