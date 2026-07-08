#include "corpus.hpp"
#include "reference.hpp"
#include "rindex/r_index.hpp"
#include "testing.hpp"

#include <algorithm>
#include <random>
#include <string>
#include <vector>

static std::vector<uint64_t> sorted_locate(const ri::RIndex& idx, const std::string& p) {
    std::vector<uint64_t> v = idx.locate(p);
    std::sort(v.begin(), v.end());
    return v;
}

TEST_CASE(locate_banana_known) {
    ri::RIndex idx = ri::RIndex::build("banana");
    CHECK(sorted_locate(idx, "ana") == (std::vector<uint64_t>{1, 3}));
    CHECK(sorted_locate(idx, "a") == (std::vector<uint64_t>{1, 3, 5}));
    CHECK(sorted_locate(idx, "banana") == (std::vector<uint64_t>{0}));
    CHECK(idx.locate("x").empty());
    CHECK(idx.locate("").empty());
}

TEST_CASE(locate_mississippi_known) {
    ri::RIndex idx = ri::RIndex::build("mississippi");
    CHECK(sorted_locate(idx, "issi") == (std::vector<uint64_t>{1, 4}));
    CHECK(sorted_locate(idx, "ss") == (std::vector<uint64_t>{2, 5}));
    CHECK(sorted_locate(idx, "i") == (std::vector<uint64_t>{1, 4, 7, 10}));
}

TEST_CASE(locate_positions_match_count) {
    ri::RIndex idx = ri::RIndex::build("aaaa");
    CHECK(sorted_locate(idx, "aa") == (std::vector<uint64_t>{0, 1, 2}));
    CHECK_EQ(static_cast<uint64_t>(idx.locate("aa").size()), idx.count("aa"));
}

TEST_CASE(locate_random_property) {
    std::mt19937_64 rng(2);
    for (int t = 0; t < 150; ++t) {
        std::string text = (t % 3 == 0) ? corpus::random_dna(rng, 40 + (t % 150))
                          : (t % 3 == 1) ? corpus::repetitive(rng, 35, 6, 0.06)
                                         : corpus::binary(rng, 70);
        ri::RIndex idx = ri::RIndex::build(text);

        std::uniform_int_distribution<std::size_t> ld(1, std::min<std::size_t>(12, text.size()));
        for (int q = 0; q < 8; ++q) {
            std::size_t len = ld(rng);
            if (len > text.size()) continue;
            std::uniform_int_distribution<std::size_t> sd(0, text.size() - len);
            std::string p = text.substr(sd(rng), len);
            std::vector<uint64_t> got = sorted_locate(idx, p);
            std::vector<uint64_t> exp = ref::locate(text, p);
            CHECK_EQ(got.size(), exp.size());
            CHECK(got == exp);
        }
        for (int q = 0; q < 4; ++q) {
            std::string p = corpus::random_dna(rng, 1 + (rng() % 8));
            CHECK(sorted_locate(idx, p) == ref::locate(text, p));
        }
    }
}
