#include "corpus.hpp"
#include "reference.hpp"
#include "rindex/suffix_tree.hpp"
#include "testing.hpp"

#include <algorithm>
#include <random>
#include <string>
#include <vector>

TEST_CASE(cst_known_queries) {
    ri::SuffixTree st = ri::SuffixTree::build("mississippi");
    CHECK_EQ(st.count("issi"), 2u);
    CHECK_EQ(st.count("s"), 4u);
    CHECK_EQ(st.count("absent"), 0u);
    std::vector<uint64_t> pos = st.locate("issi");
    std::sort(pos.begin(), pos.end());
    CHECK(pos == (std::vector<uint64_t>{1, 4}));
}

// The CST is a comparison baseline, so it must agree with the same ground truth
// as the r-index.
TEST_CASE(cst_matches_reference_property) {
    std::mt19937_64 rng(5);
    for (int t = 0; t < 60; ++t) {
        std::string text = (t % 2) ? corpus::random_dna(rng, 60)
                                   : corpus::repetitive(rng, 40, 4, 0.05);
        ri::SuffixTree st = ri::SuffixTree::build(text);

        std::uniform_int_distribution<std::size_t> ld(1, std::min<std::size_t>(10, text.size()));
        std::size_t len = ld(rng);
        std::uniform_int_distribution<std::size_t> sd(0, text.size() - len);
        std::string p = text.substr(sd(rng), len);

        CHECK_EQ(st.count(p), ref::count(text, p));
        std::vector<uint64_t> got = st.locate(p);
        std::sort(got.begin(), got.end());
        CHECK(got == ref::locate(text, p));
    }
}
