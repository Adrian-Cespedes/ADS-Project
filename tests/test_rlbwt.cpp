#include "corpus.hpp"
#include "rindex/rlbwt.hpp"
#include "testing.hpp"

#include <random>
#include <string>

TEST_CASE(rlbwt_structure_banana) {
    ri::RLBWT b = ri::RLBWT::build("banana");
    CHECK_EQ(b.n, 7u);  // "banana" + sentinel

    uint64_t sum = 0;
    for (auto len : b.run_lengths) sum += len;
    CHECK_EQ(sum, b.n);
    CHECK_EQ(b.run_heads.size(), b.run_lengths.size());
    CHECK_EQ(b.run_heads.size(), b.r);

    for (auto len : b.run_lengths) CHECK(len >= 1u);
    for (std::size_t i = 1; i < b.run_heads.size(); ++i)
        CHECK(b.run_heads[i] != b.run_heads[i - 1]);  // runs are maximal
    CHECK(b.r <= b.n);
}

TEST_CASE(rlbwt_space_model) {
    ri::RLBWT b = ri::RLBWT::build("ACGTACGTACGT");
    CHECK_EQ(b.suffix_array_bytes(), b.n * 8);
    CHECK_EQ(b.plain_bwt_bytes(), b.n);
    CHECK_EQ(b.rlbwt_bytes(), b.r * 6u);
}

TEST_CASE(rlbwt_all_same_char_two_runs) {
    ri::RLBWT b = ri::RLBWT::build(std::string(100, 'A'));
    CHECK_EQ(b.n, 101u);
    CHECK(b.r <= 3u);  // A-run plus the sentinel
}

TEST_CASE(rlbwt_repetitive_compresses) {
    std::mt19937_64 rng(9);
    std::string text = corpus::repetitive(rng, 200, 20, 0.01);
    ri::RLBWT b = ri::RLBWT::build(text);
    CHECK(b.r < b.n);
    CHECK(b.r * 4 < b.n);  // near-identical copies keep r well below n
}

TEST_CASE(rlbwt_runs_wellformed_random) {
    std::mt19937_64 rng(21);
    for (int t = 0; t < 40; ++t) {
        std::string text = (t % 2) ? corpus::random_dna(rng, 60 + t)
                                   : corpus::binary(rng, 80);
        ri::RLBWT b = ri::RLBWT::build(text);
        uint64_t sum = 0;
        for (auto len : b.run_lengths) sum += len;
        CHECK_EQ(sum, b.n);
        CHECK_EQ(b.r, b.run_heads.size());
        for (std::size_t i = 1; i < b.run_heads.size(); ++i)
            CHECK(b.run_heads[i] != b.run_heads[i - 1]);
    }
}
