#include "corpus.hpp"
#include "reference.hpp"
#include "rindex/approx.hpp"
#include "rindex/r_index.hpp"
#include "testing.hpp"

#include <algorithm>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

static std::unordered_map<uint64_t, int> as_map(const std::vector<ri::ApproxHit>& hits) {
    std::unordered_map<uint64_t, int> m;
    for (const auto& h : hits) m[h.pos] = h.mm;
    return m;
}

TEST_CASE(approx_k0_equals_locate) {
    std::mt19937_64 rng(3);
    for (int t = 0; t < 40; ++t) {
        std::string text = corpus::random_dna(rng, 80);
        ri::RIndex idx = ri::RIndex::build(text);
        std::uniform_int_distribution<std::size_t> ld(2, 8);
        std::size_t len = ld(rng);
        std::uniform_int_distribution<std::size_t> sd(0, text.size() - len);
        std::string p = text.substr(sd(rng), len);

        bool trunc = false;
        auto hits = ri::approx_search(idx, text, p, 0, trunc);
        CHECK(!trunc);
        std::vector<uint64_t> got;
        for (const auto& h : hits) {
            got.push_back(h.pos);
            CHECK_EQ(h.mm, 0);
        }
        std::sort(got.begin(), got.end());
        std::vector<uint64_t> exp = idx.locate(p);
        std::sort(exp.begin(), exp.end());
        CHECK(got == exp);  // k=0 is exact search
    }
}

TEST_CASE(approx_finds_planted_mismatch) {
    // "ACGAAG" differs from the pattern "ACGAAC" only in the last base.
    std::string text = "GGGGACGAACGGGGACGAAGGGGG";
    ri::RIndex idx = ri::RIndex::build(text);
    bool trunc = false;
    auto got = as_map(ri::approx_search(idx, text, "ACGAAC", 1, trunc));

    CHECK(!trunc);
    CHECK(got.count(4) && got[4] == 0);   // exact copy
    CHECK(got.count(14) && got[14] == 1); // 1-mismatch copy
    CHECK(got == ref::kmismatch(text, "ACGAAC", 1));
}

TEST_CASE(approx_pattern_too_short) {
    ri::RIndex idx = ri::RIndex::build("ACGTACGT");
    bool trunc = false;
    CHECK(ri::approx_search(idx, "ACGTACGT", "AC", 5, trunc).empty());  // k+1 > m
    CHECK(ri::approx_search(idx, "ACGTACGT", "", 1, trunc).empty());
}

TEST_CASE(approx_random_property) {
    std::mt19937_64 rng(4);
    std::uniform_int_distribution<int> kd(0, 2);
    for (int t = 0; t < 120; ++t) {
        std::string text = (t % 2 == 0) ? corpus::repetitive(rng, 40, 4, 0.08)
                                        : corpus::random_dna(rng, 60 + (t % 100));
        ri::RIndex idx = ri::RIndex::build(text);

        std::uniform_int_distribution<std::size_t> ld(3, 12);
        std::size_t len = std::min<std::size_t>(ld(rng), text.size());
        if (len < 3) continue;
        std::uniform_int_distribution<std::size_t> sd(0, text.size() - len);
        std::string p = text.substr(sd(rng), len);
        // Sometimes perturb the pattern so the search must tolerate mismatches.
        if (rng() % 2) {
            std::uniform_int_distribution<std::size_t> pd(0, len - 1);
            p[pd(rng)] = "ACGT"[rng() % 4];
        }
        int k = kd(rng);

        bool trunc = false;
        auto hits = ri::approx_search(idx, text, p, k, trunc);
        if (trunc) continue;  // candidate cap: not a correctness case
        auto got = as_map(hits);
        auto exp = ref::kmismatch(text, p, k);
        CHECK_EQ(got.size(), exp.size());
        CHECK(got == exp);
    }
}
