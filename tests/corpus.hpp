#pragma once

#include <random>
#include <string>

// Deterministic text generators for property-based tests. None emit a 0 byte
// (SDSL reserves it as the sentinel).
namespace corpus {

inline std::string random_dna(std::mt19937_64& rng, std::size_t len) {
    static const char A[] = "ACGT";
    std::uniform_int_distribution<int> d(0, 3);
    std::string s;
    s.reserve(len);
    for (std::size_t i = 0; i < len; ++i) s.push_back(A[d(rng)]);
    return s;
}

inline std::string binary(std::mt19937_64& rng, std::size_t len) {
    std::uniform_int_distribution<int> d(0, 1);
    std::string s;
    s.reserve(len);
    for (std::size_t i = 0; i < len; ++i) s.push_back(d(rng) ? 'A' : 'B');
    return s;
}

// `copies` mutated near-identical versions of one base string, '$'-separated:
// the repetitive regime the r-index is built for (r far below n).
inline std::string repetitive(std::mt19937_64& rng, std::size_t base_len,
                              int copies, double mut_rate) {
    const std::string base = random_dna(rng, base_len);
    static const char A[] = "ACGT";
    std::uniform_int_distribution<int> d(0, 3);
    std::uniform_real_distribution<double> u(0.0, 1.0);
    std::string s;
    s.reserve((base_len + 1) * copies);
    for (int c = 0; c < copies; ++c) {
        if (c) s.push_back('$');
        std::string copy = base;
        for (auto& ch : copy)
            if (u(rng) < mut_rate) ch = A[d(rng)];
        s += copy;
    }
    return s;
}

}  // namespace corpus
