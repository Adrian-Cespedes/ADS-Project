#include "corpus.hpp"
#include "reference.hpp"
#include "rindex/r_index.hpp"
#include "testing.hpp"

#include <algorithm>
#include <random>
#include <string>

TEST_CASE(count_banana_known) {
    ri::RIndex idx = ri::RIndex::build("banana");
    CHECK_EQ(idx.count("a"), 3u);
    CHECK_EQ(idx.count("n"), 2u);
    CHECK_EQ(idx.count("b"), 1u);
    CHECK_EQ(idx.count("an"), 2u);
    CHECK_EQ(idx.count("ana"), 2u);  // overlapping occurrences
    CHECK_EQ(idx.count("ban"), 1u);
    CHECK_EQ(idx.count("nana"), 1u);
    CHECK_EQ(idx.count("banana"), 1u);
    CHECK_EQ(idx.count("x"), 0u);
    CHECK_EQ(idx.count("ababa"), 0u);
}

TEST_CASE(count_mississippi_known) {
    ri::RIndex idx = ri::RIndex::build("mississippi");
    CHECK_EQ(idx.count("i"), 4u);
    CHECK_EQ(idx.count("s"), 4u);
    CHECK_EQ(idx.count("ss"), 2u);
    CHECK_EQ(idx.count("issi"), 2u);
    CHECK_EQ(idx.count("ppi"), 1u);
    CHECK_EQ(idx.count("mississippi"), 1u);
}

TEST_CASE(count_overlapping_runs) {
    ri::RIndex idx = ri::RIndex::build("aaaa");
    CHECK_EQ(idx.count("a"), 4u);
    CHECK_EQ(idx.count("aa"), 3u);
    CHECK_EQ(idx.count("aaa"), 2u);
    CHECK_EQ(idx.count("aaaa"), 1u);
    CHECK_EQ(idx.count("aaaaa"), 0u);
}

TEST_CASE(count_empty_and_bounds) {
    ri::RIndex idx = ri::RIndex::build("acgtacgt");
    CHECK_EQ(idx.count(""), 0u);              // empty pattern
    CHECK_EQ(idx.count("acgtacgtA"), 0u);     // longer than text
    CHECK_EQ(idx.count("zzzzzzzzzzzz"), 0u);  // longer and absent
    CHECK_EQ(idx.count("acgtacgt"), 1u);      // the whole text
}

TEST_CASE(count_random_property) {
    std::mt19937_64 rng(1);
    for (int t = 0; t < 150; ++t) {
        std::string text = (t % 3 == 0) ? corpus::random_dna(rng, 50 + (t % 200))
                          : (t % 3 == 1) ? corpus::repetitive(rng, 40, 5, 0.05)
                                         : corpus::binary(rng, 60);
        ri::RIndex idx = ri::RIndex::build(text);

        // Substrings that exist.
        std::uniform_int_distribution<std::size_t> ld(1, std::min<std::size_t>(12, text.size()));
        for (int q = 0; q < 8; ++q) {
            std::size_t len = ld(rng);
            if (len > text.size()) continue;
            std::uniform_int_distribution<std::size_t> sd(0, text.size() - len);
            std::string p = text.substr(sd(rng), len);
            CHECK_EQ(idx.count(p), ref::count(text, p));
        }
        // Random patterns that usually do not exist.
        for (int q = 0; q < 4; ++q) {
            std::string p = corpus::random_dna(rng, 1 + (rng() % 8));
            CHECK_EQ(idx.count(p), ref::count(text, p));
        }
    }
}
