#include "corpus.hpp"
#include "rindex/r_index.hpp"
#include "testing.hpp"

#include <algorithm>
#include <random>
#include <string>
#include <vector>

TEST_CASE(edge_empty_text) {
    ri::RIndex idx = ri::RIndex::build("");
    CHECK_EQ(idx.count("A"), 0u);
    CHECK(idx.locate("A").empty());
    CHECK(idx.locate("").empty());
}

TEST_CASE(edge_single_char_text) {
    ri::RIndex idx = ri::RIndex::build("A");
    CHECK_EQ(idx.count("A"), 1u);
    CHECK_EQ(idx.count("B"), 0u);
    CHECK_EQ(idx.count("AA"), 0u);
    std::vector<uint64_t> p = idx.locate("A");
    std::sort(p.begin(), p.end());
    CHECK(p == (std::vector<uint64_t>{0}));
}

TEST_CASE(edge_pattern_char_absent) {
    ri::RIndex idx = ri::RIndex::build("ACGTACGT");
    CHECK_EQ(idx.count("Z"), 0u);
    CHECK_EQ(idx.count("ACGTZ"), 0u);
    CHECK(idx.locate("Z").empty());
}

TEST_CASE(edge_build_is_deterministic) {
    std::mt19937_64 rng(7);
    std::string text = corpus::repetitive(rng, 60, 6, 0.05);
    ri::RIndex a = ri::RIndex::build(text);
    ri::RIndex b = ri::RIndex::build(text);
    CHECK_EQ(a.bwt.n, b.bwt.n);
    CHECK_EQ(a.bwt.r, b.bwt.r);
    CHECK_EQ(a.count("ACG"), b.count("ACG"));
    std::vector<uint64_t> la = a.locate("A"), lb = b.locate("A");
    std::sort(la.begin(), la.end());
    std::sort(lb.begin(), lb.end());
    CHECK(la == lb);
}

// select and rank must invert each other over the run-compressed BWT.
TEST_CASE(edge_rank_select_inverse) {
    ri::RIndex idx = ri::RIndex::build("mississippi");
    for (char c : std::string("imps")) {
        uint8_t uc = static_cast<uint8_t>(c);
        uint64_t total = idx.char_count[uc];
        CHECK(total > 0u);
        for (uint64_t t = 1; t <= total; ++t) {
            uint64_t pos = idx.select(uc, t);       // 0-based position of the t-th c
            CHECK_EQ(idx.bwt_at(pos), uc);
            CHECK_EQ(idx.rank(uc, pos + 1), t);      // c's in [0..pos]
            CHECK_EQ(idx.rank(uc, pos), t - 1);      // c's in [0..pos)
        }
    }
}

TEST_CASE(edge_count_equals_locate_size) {
    std::mt19937_64 rng(8);
    for (int t = 0; t < 60; ++t) {
        std::string text = corpus::random_dna(rng, 40 + t);
        ri::RIndex idx = ri::RIndex::build(text);
        std::uniform_int_distribution<std::size_t> ld(1, 6);
        std::size_t len = ld(rng);
        std::uniform_int_distribution<std::size_t> sd(0, text.size() - len);
        std::string p = text.substr(sd(rng), len);
        CHECK_EQ(idx.count(p), static_cast<uint64_t>(idx.locate(p).size()));
    }
}
