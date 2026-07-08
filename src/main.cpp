#include "rindex/r_index.hpp"
#include "rindex/rlbwt.hpp"
#include "rindex/suffix_tree.hpp"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::cerr << "error: cannot open '" << path << "'\n";
        std::exit(1);
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

uint64_t naive_count(const std::string& text, const std::string& pattern) {
    if (pattern.empty() || pattern.size() > text.size()) return 0;
    uint64_t occ = 0;
    std::string::size_type pos = text.find(pattern, 0);
    while (pos != std::string::npos) {
        ++occ;
        pos = text.find(pattern, pos + 1);
    }
    return occ;
}

std::string human_bytes(double bytes) {
    const char* units[] = {"B", "KB", "MB", "GB"};
    int u = 0;
    while (bytes >= 1024.0 && u < 3) { bytes /= 1024.0; ++u; }
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2) << bytes << " " << units[u];
    return ss.str();
}

int cmd_info(const std::string& path) {
    std::string text = read_file(path);
    ri::RLBWT idx = ri::RLBWT::build(text);
    ri::SuffixTree st = ri::SuffixTree::build(text);

    double ratio_vs_sa  = static_cast<double>(idx.suffix_array_bytes()) /
                          static_cast<double>(idx.rlbwt_bytes());
    double runs_density = static_cast<double>(idx.n) /
                          static_cast<double>(idx.r);
    uint64_t cst_bytes = st.cst_bytes();

    std::cout << "file            : " << path << "\n";
    std::cout << "n (with sentinel): " << idx.n << "\n";
    std::cout << "r (BWT runs)     : " << idx.r << "\n";
    std::cout << "n / r            : " << std::fixed << std::setprecision(1)
              << runs_density << "   (higher = more repetitive)\n";
    std::cout << "-----------------------------------------------\n";
    std::cout << "suffix array     : " << human_bytes(idx.suffix_array_bytes()) << "\n";
    std::cout << "plain BWT        : " << human_bytes(idx.plain_bwt_bytes()) << "\n";
    std::cout << "CST (cst_sct3)   : " << human_bytes(cst_bytes) << "\n";
    std::cout << "r-index (RLBWT)  : " << human_bytes(idx.rlbwt_bytes()) << "\n";
    std::cout << "-----------------------------------------------\n";
    std::cout << "r-index is " << std::fixed << std::setprecision(1)
              << ratio_vs_sa << "x smaller than the suffix array\n";
    std::cout << "r-index is " << std::fixed << std::setprecision(1)
              << static_cast<double>(cst_bytes) /
                 static_cast<double>(idx.rlbwt_bytes())
              << "x smaller than the compressed suffix tree\n";
    return 0;
}

int cmd_count(const std::string& path, const std::string& pattern) {
    std::string text = read_file(path);
    ri::RIndex idx = ri::RIndex::build(text);
    std::cout << idx.count(pattern) << "\n";
    return 0;
}

std::vector<uint64_t> naive_locate(const std::string& text, const std::string& pattern) {
    std::vector<uint64_t> pos;
    if (pattern.empty() || pattern.size() > text.size()) return pos;
    std::string::size_type p = text.find(pattern, 0);
    while (p != std::string::npos) {
        pos.push_back(static_cast<uint64_t>(p));
        p = text.find(pattern, p + 1);
    }
    return pos;
}

int cmd_verify(const std::string& path) {
    std::string text = read_file(path);
    ri::RIndex idx = ri::RIndex::build(text);

    std::mt19937_64 rng(12345);
    const int trials = 500;
    int checked = 0, fails = 0;

    auto check = [&](const std::string& pat) {
        uint64_t a = idx.count(pat);
        uint64_t b = naive_count(text, pat);
        ++checked;
        if (a != b) {
            ++fails;
            if (fails <= 10) {
                std::cout << "MISMATCH  pattern=\"" << pat << "\"  rindex=" << a
                          << "  naive=" << b << "\n";
            }
        }
    };

    std::uniform_int_distribution<size_t> len_dist(1, 20);
    if (!text.empty()) {
        for (int t = 0; t < trials; ++t) {
            size_t len = std::min(len_dist(rng), text.size());
            std::uniform_int_distribution<size_t> start_dist(0, text.size() - len);
            check(text.substr(start_dist(rng), len));
        }
    }
    const std::string alpha = "ACGT";
    std::uniform_int_distribution<size_t> ch(0, alpha.size() - 1);
    for (int t = 0; t < trials; ++t) {
        size_t len = len_dist(rng);
        std::string pat(len, ' ');
        for (auto& c : pat) c = alpha[ch(rng)];
        check(pat);
    }

    std::cout << "-----------------------------------------------\n";
    std::cout << "checked " << checked << " patterns, " << fails << " mismatches  ->  "
              << (fails == 0 ? "PASS" : "FAIL") << "\n";
    return fails == 0 ? 0 : 1;
}

int cmd_locate(const std::string& path, const std::string& pattern, int limit) {
    std::string text = read_file(path);
    ri::RIndex idx = ri::RIndex::build(text);
    std::vector<uint64_t> pos = idx.locate(pattern);
    std::sort(pos.begin(), pos.end());
    std::cout << pos.size() << " occurrence(s)";
    if (!pos.empty()) {
        std::cout << ": ";
        int shown = 0;
        for (uint64_t p : pos) {
            if (limit > 0 && shown >= limit) { std::cout << "..."; break; }
            std::cout << p << " ";
            ++shown;
        }
    }
    std::cout << "\n";
    return 0;
}

int cmd_verify_locate(const std::string& path) {
    std::string text = read_file(path);
    ri::RIndex idx = ri::RIndex::build(text);

    std::mt19937_64 rng(999);
    const int trials = 500;
    int checked = 0, fails = 0;
    std::uniform_int_distribution<size_t> len_dist(1, 20);

    if (!text.empty()) {
        for (int t = 0; t < trials; ++t) {
            size_t len = std::min(len_dist(rng), text.size());
            std::uniform_int_distribution<size_t> start_dist(0, text.size() - len);
            std::string pat = text.substr(start_dist(rng), len);

            std::vector<uint64_t> a = idx.locate(pat);
            std::sort(a.begin(), a.end());
            std::vector<uint64_t> b = naive_locate(text, pat);
            ++checked;
            if (a != b) {
                ++fails;
                if (fails <= 10)
                    std::cout << "MISMATCH pattern=\"" << pat << "\" rindex="
                              << a.size() << " naive=" << b.size() << "\n";
            }
        }
    }
    std::cout << "-----------------------------------------------\n";
    std::cout << "checked " << checked << " patterns, " << fails << " mismatches  ->  "
              << (fails == 0 ? "PASS" : "FAIL") << "\n";
    return fails == 0 ? 0 : 1;
}

int cmd_verify_st(const std::string& path) {
    std::string text = read_file(path);
    ri::SuffixTree st = ri::SuffixTree::build(text);

    std::mt19937_64 rng(7);
    const int trials = 500;
    int checked = 0, fails = 0;
    std::uniform_int_distribution<size_t> len_dist(1, 20);

    auto check = [&](const std::string& pat) {
        uint64_t a = st.count(pat);
        uint64_t b = naive_count(text, pat);
        std::vector<uint64_t> la = st.locate(pat);
        std::sort(la.begin(), la.end());
        std::vector<uint64_t> lb = naive_locate(text, pat);
        ++checked;
        if (a != b || la != lb) {
            ++fails;
            if (fails <= 10)
                std::cout << "MISMATCH pattern=\"" << pat << "\" cst_count=" << a
                          << " naive=" << b << " cst_locate=" << la.size()
                          << " naive_locate=" << lb.size() << "\n";
        }
    };

    if (!text.empty()) {
        for (int t = 0; t < trials; ++t) {
            size_t len = std::min(len_dist(rng), text.size());
            std::uniform_int_distribution<size_t> start_dist(0, text.size() - len);
            check(text.substr(start_dist(rng), len));
        }
    }
    const std::string alpha = "ACGT";
    std::uniform_int_distribution<size_t> ch(0, alpha.size() - 1);
    for (int t = 0; t < trials; ++t) {
        size_t len = len_dist(rng);
        std::string pat(len, ' ');
        for (auto& c : pat) c = alpha[ch(rng)];
        check(pat);
    }

    std::cout << "-----------------------------------------------\n";
    std::cout << "checked " << checked << " patterns, " << fails << " mismatches  ->  "
              << (fails == 0 ? "PASS" : "FAIL") << "\n";
    return fails == 0 ? 0 : 1;
}

int cmd_bench(const std::string& path, size_t pat_len, int num_queries) {
    using clock = std::chrono::steady_clock;
    auto now = [] { return clock::now(); };
    auto ms = [](auto d) {
        return std::chrono::duration<double, std::milli>(d).count();
    };
    auto us = [](auto d) {
        return std::chrono::duration<double, std::micro>(d).count();
    };

    std::string text = read_file(path);

    auto t0 = now();
    ri::RIndex idx = ri::RIndex::build(text);
    auto t1 = now();
    double build_ms = ms(t1 - t0);

    auto st0 = now();
    ri::SuffixTree st = ri::SuffixTree::build(text);
    auto st1 = now();
    double cst_build_ms = ms(st1 - st0);

    std::mt19937_64 rng(2024);
    pat_len = std::min(pat_len, text.size());
    std::vector<std::string> pats;
    pats.reserve(num_queries);
    if (!text.empty() && pat_len > 0) {
        std::uniform_int_distribution<size_t> start_dist(0, text.size() - pat_len);
        for (int q = 0; q < num_queries; ++q)
            pats.push_back(text.substr(start_dist(rng), pat_len));
    }

    uint64_t sink = 0;
    auto c0 = now();
    for (auto& p : pats) sink += idx.count(p);
    auto c1 = now();
    double count_us = pats.empty() ? 0 : us(c1 - c0) / pats.size();

    uint64_t total_occ = 0;
    auto l0 = now();
    for (auto& p : pats) total_occ += idx.locate(p).size();
    auto l1 = now();
    double locate_us = pats.empty() ? 0 : us(l1 - l0) / pats.size();
    double avg_occ = pats.empty() ? 0 : static_cast<double>(total_occ) / pats.size();

    uint64_t sink_cst = 0;
    auto cc0 = now();
    for (auto& p : pats) sink_cst += st.count(p);
    auto cc1 = now();
    double cst_count_us = pats.empty() ? 0 : us(cc1 - cc0) / pats.size();
    uint64_t cst_occ = 0;
    auto cl0 = now();
    for (auto& p : pats) cst_occ += st.locate(p).size();
    auto cl1 = now();
    double cst_locate_us = pats.empty() ? 0 : us(cl1 - cl0) / pats.size();

    uint64_t n = idx.bwt.n;
    uint64_t r = idx.bwt.r;
    uint64_t sa_bytes = idx.bwt.suffix_array_bytes();
    uint64_t rl_bytes = idx.bwt.rlbwt_bytes();
    uint64_t cst_bytes = st.cst_bytes();

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "file       : " << path << "\n";
    std::cout << "n          : " << n << "\n";
    std::cout << "r          : " << r << "\n";
    std::cout << "n/r        : " << std::setprecision(1)
              << static_cast<double>(n) / r << std::setprecision(3) << "\n";
    std::cout << "build      : " << build_ms << " ms\n";
    std::cout << "count      : " << count_us << " us/query (len=" << pat_len << ")\n";
    std::cout << "locate     : " << locate_us << " us/query, avg " << avg_occ
              << " occ\n";
    std::cout << "SA bytes   : " << sa_bytes << "\n";
    std::cout << "rindex by  : " << rl_bytes << "  (" << std::setprecision(1)
              << static_cast<double>(sa_bytes) / rl_bytes << "x smaller)\n";
    std::cout << "CST bytes  : " << cst_bytes << "  ("
              << static_cast<double>(cst_bytes) / rl_bytes << "x the r-index)"
              << std::setprecision(3) << "\n";
    // CSV columns: n,r,build_ms,count_us,locate_us,avg_occ,sa_bytes,rlbwt_bytes,
    //              cst_bytes,cst_build_ms,cst_count_us,cst_locate_us
    std::cout << std::setprecision(4);
    std::cout << "CSV:" << n << "," << r << "," << build_ms << "," << count_us
              << "," << locate_us << "," << avg_occ << "," << sa_bytes << ","
              << rl_bytes << "," << cst_bytes << "," << cst_build_ms << ","
              << cst_count_us << "," << cst_locate_us << "\n";
    std::cerr << "# chk=" << (sink ^ total_occ ^ sink_cst ^ cst_occ) << "\n";
    return 0;
}

int cmd_trace(const std::string& path, const std::string& pattern) {
    std::string text = read_file(path);
    ri::RIndex idx = ri::RIndex::build(text);

    std::cout << "N " << idx.bwt.n << "\n";
    std::cout << "R " << idx.bwt.r << "\n";
    auto steps = idx.count_trace(pattern);
    for (size_t k = 0; k < steps.size(); ++k) {
        const auto& s = steps[k];
        std::cout << "STEP " << k << " " << static_cast<char>(s.c) << " "
                  << s.sp << " " << s.ep << " " << (s.empty ? 1 : 0) << "\n";
    }
    std::vector<uint64_t> occ = idx.locate(pattern);
    std::sort(occ.begin(), occ.end());
    std::cout << "RESULT " << occ.size() << "\n";
    std::cout << "OCC";
    for (uint64_t p : occ) std::cout << " " << p;
    std::cout << "\n";
    return 0;
}

uint64_t sa_lower(const std::string& text, const std::vector<uint64_t>& sa,
                  const std::string& pat) {
    uint64_t lo = 0, hi = sa.size();
    while (lo < hi) {
        uint64_t mid = lo + (hi - lo) / 2;
        if (text.compare(sa[mid], pat.size(), pat) < 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}
uint64_t sa_upper(const std::string& text, const std::vector<uint64_t>& sa,
                  const std::string& pat) {
    uint64_t lo = 0, hi = sa.size();
    while (lo < hi) {
        uint64_t mid = lo + (hi - lo) / 2;
        if (text.compare(sa[mid], pat.size(), pat) <= 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

struct ApproxHit { uint64_t pos; int mm; };

std::vector<ApproxHit> approx_search(const ri::RIndex& idx,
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

int cmd_verify_approx(const std::string& path) {
    std::string text = read_file(path);
    ri::RIndex idx = ri::RIndex::build(text);

    auto naive = [&](const std::string& P, int k) {
        std::unordered_map<uint64_t, int> best;
        const uint64_t m = P.size(), tn = text.size();
        if (m == 0 || static_cast<uint64_t>(k) + 1 > m) return best;
        for (uint64_t s = 0; s + m <= tn; ++s) {
            int mm = 0;
            bool ok = true;
            for (uint64_t j = 0; j < m; ++j)
                if (text[s + j] != static_cast<uint8_t>(P[j]) && ++mm > k) { ok = false; break; }
            if (ok) best[s] = mm;
        }
        return best;
    };

    std::mt19937_64 rng(11);
    std::uniform_int_distribution<size_t> len_dist(3, 24);
    std::uniform_int_distribution<int> k_dist(0, 2);
    const int trials = 400;
    int checked = 0, fails = 0;

    auto check = [&](const std::string& pat, int k) {
        bool trunc = false;
        auto got = approx_search(idx, text, pat, k, trunc);
        if (trunc) return;
        auto exp = naive(pat, k);
        std::unordered_map<uint64_t, int> gm;
        for (const auto& h : got) gm[h.pos] = h.mm;
        ++checked;
        if (gm != exp) {
            ++fails;
            if (fails <= 10)
                std::cout << "MISMATCH pattern=\"" << pat << "\" k=" << k
                          << " approx=" << gm.size() << " naive=" << exp.size() << "\n";
        }
    };

    if (!text.empty()) {
        for (int t = 0; t < trials; ++t) {
            size_t len = std::min(len_dist(rng), text.size());
            std::uniform_int_distribution<size_t> sd(0, text.size() - len);
            check(text.substr(sd(rng), len), k_dist(rng));
        }
    }
    const std::string alpha = "ACGT";
    std::uniform_int_distribution<size_t> ch(0, alpha.size() - 1);
    for (int t = 0; t < trials; ++t) {
        size_t len = len_dist(rng);
        std::string pat(len, ' ');
        for (auto& c : pat) c = alpha[ch(rng)];
        check(pat, k_dist(rng));
    }

    std::cout << "-----------------------------------------------\n";
    std::cout << "checked " << checked << " (pattern,k) pairs, " << fails
              << " mismatches  ->  " << (fails == 0 ? "PASS" : "FAIL") << "\n";
    return fails == 0 ? 0 : 1;
}

int cmd_serve(const std::string& path) {
    using clock = std::chrono::steady_clock;
    auto us = [](auto d) {
        return std::chrono::duration<double, std::micro>(d).count();
    };
    auto ms = [](auto d) {
        return std::chrono::duration<double, std::milli>(d).count();
    };

    std::string text = read_file(path);

    auto rb0 = clock::now();
    ri::RIndex idx = ri::RIndex::build(text);
    double ri_build_ms = ms(clock::now() - rb0);

    auto sb0 = clock::now();
    sdsl::csa_bitcompressed<> sa_csa;
    sdsl::construct_im(sa_csa, text.c_str(), 1);
    double sa_build_ms = ms(clock::now() - sb0);

    auto cb0 = clock::now();
    ri::SuffixTree st = ri::SuffixTree::build(text);
    double cst_build_ms = ms(clock::now() - cb0);

    std::vector<uint64_t> sa(sa_csa.size());
    for (uint64_t i = 0; i < sa_csa.size(); ++i) sa[i] = sa_csa[i];

    std::cout << std::fixed << std::setprecision(1);
    std::cout << "N " << idx.bwt.n << "\n";
    std::cout << "CHARS " << text.size() << "\n";
    std::cout << "R " << idx.bwt.r << "\n";
    std::cout << "SA_BYTES " << idx.bwt.suffix_array_bytes() << "\n";
    std::cout << "CST_BYTES " << st.cst_bytes() << "\n";
    std::cout << "RINDEX_BYTES " << idx.bwt.rlbwt_bytes() << "\n";
    std::cout << "RI_BUILD_MS " << ri_build_ms << "\n";
    std::cout << "SA_BUILD_MS " << sa_build_ms << "\n";
    std::cout << "CST_BUILD_MS " << cst_build_ms << "\n";
    std::cout << "READY" << std::endl;

    std::cout << std::fixed << std::setprecision(3);
    std::string pat;
    while (std::getline(std::cin, pat)) {
        if (pat == "__QUIT__") break;

        if (pat.rfind("TRACE ", 0) == 0) {
            const std::string pp = pat.substr(6);
            auto steps = idx.count_trace(pp);
            for (size_t kk = 0; kk < steps.size(); ++kk) {
                const auto& s = steps[kk];
                std::cout << "STEP " << kk << " " << static_cast<char>(s.c) << " "
                          << s.sp << " " << s.ep << " " << (s.empty ? 1 : 0) << "\n";
            }
            std::cout << "END" << std::endl;
            continue;
        }

        if (pat.rfind("APPROX ", 0) == 0) {
            std::istringstream iss(pat.substr(7));
            int kk = -1;
            std::string pp;
            iss >> kk >> pp;
            bool trunc = false;
            std::vector<ApproxHit> hits;
            double approx_us = 0;
            if (!pp.empty() && kk >= 0) {
                auto t0 = clock::now();
                hits = approx_search(idx, text, pp, kk, trunc);
                approx_us = us(clock::now() - t0);
            }
            std::cout << "AN " << hits.size() << "\n";
            std::cout << "APPROX_US " << approx_us << "\n";
            const uint64_t CAP = 200000;
            const uint64_t shown = std::min<uint64_t>(hits.size(), CAP);
            std::cout << "AOCC";
            for (uint64_t i = 0; i < shown; ++i)
                std::cout << " " << hits[i].pos << ":" << hits[i].mm;
            std::cout << "\n";
            std::cout << "TRUNC " << (trunc ? 1 : 0) << "\n";
            std::cout << "END" << std::endl;
            continue;
        }

        double ri_count_us = 0, sa_count_us = 0, ri_locate_us = 0, sa_locate_us = 0;
        double cst_count_us = 0, cst_locate_us = 0;
        uint64_t total = 0;
        std::vector<uint64_t> occ;

        if (!pat.empty()) {
            // barrier: stop the optimizer hoisting the pure query out of the timing loop
            auto barrier = [](uint64_t v) { asm volatile("" : : "r"(v) : "memory"); };

            const int REP = 200;
            uint64_t sink = 0;
            auto a0 = clock::now();
            for (int i = 0; i < REP; ++i) { sink += idx.count(pat); barrier(sink); }
            ri_count_us = us(clock::now() - a0) / REP;
            uint64_t sink2 = 0;
            auto b0 = clock::now();
            for (int i = 0; i < REP; ++i) {
                sink2 += sa_upper(text, sa, pat) - sa_lower(text, sa, pat);
                barrier(sink2);
            }
            sa_count_us = us(clock::now() - b0) / REP;
            uint64_t sink3 = 0;
            auto e0 = clock::now();
            for (int i = 0; i < REP; ++i) { sink3 += st.count(pat); barrier(sink3); }
            cst_count_us = us(clock::now() - e0) / REP;

            uint64_t lo = sa_lower(text, sa, pat), hi = sa_upper(text, sa, pat);
            total = hi - lo;

            const int LREP = 20;
            auto c0 = clock::now();
            for (int i = 0; i < LREP; ++i) occ = idx.locate(pat);
            ri_locate_us = us(clock::now() - c0) / LREP;
            std::vector<uint64_t> occ_sa;
            auto d0 = clock::now();
            for (int i = 0; i < LREP; ++i)
                occ_sa.assign(sa.begin() + lo, sa.begin() + hi);
            sa_locate_us = us(clock::now() - d0) / LREP;
            std::vector<uint64_t> occ_cst;
            auto f0 = clock::now();
            for (int i = 0; i < LREP; ++i) occ_cst = st.locate(pat);
            cst_locate_us = us(clock::now() - f0) / LREP;
            (void)sink3;

            std::sort(occ.begin(), occ.end());
            (void)sink; (void)sink2;
        }

        std::cout << "QN " << total << "\n";
        std::cout << "RI_COUNT_US " << ri_count_us << "\n";
        std::cout << "RI_LOCATE_US " << ri_locate_us << "\n";
        std::cout << "SA_COUNT_US " << sa_count_us << "\n";
        std::cout << "SA_LOCATE_US " << sa_locate_us << "\n";
        std::cout << "CST_COUNT_US " << cst_count_us << "\n";
        std::cout << "CST_LOCATE_US " << cst_locate_us << "\n";
        const uint64_t CAP = 200000;
        uint64_t shown = std::min<uint64_t>(occ.size(), CAP);
        std::cout << "OCC";
        for (uint64_t i = 0; i < shown; ++i) std::cout << " " << occ[i];
        std::cout << "\n";
        std::cout << "END" << std::endl;
    }
    return 0;
}

void usage() {
    std::cerr << "usage:\n"
              << "  rindex info          <file>\n"
              << "  rindex count         <file> <pattern>\n"
              << "  rindex locate        <file> <pattern>\n"
              << "  rindex verify        <file>\n"
              << "  rindex verify-locate <file>\n"
              << "  rindex verify-st     <file>   (compressed suffix tree vs naive)\n"
              << "  rindex verify-approx <file>   (k-mismatch search vs naive)\n"
              << "  rindex bench         <file> [pat_len] [num_queries]\n"
              << "  rindex serve         <file>   (persistent stdin query loop)\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) { usage(); return 1; }
    std::string cmd = argv[1];
    if (cmd == "info") {
        return cmd_info(argv[2]);
    } else if (cmd == "count" && argc >= 4) {
        return cmd_count(argv[2], argv[3]);
    } else if (cmd == "locate" && argc >= 4) {
        return cmd_locate(argv[2], argv[3], 20);
    } else if (cmd == "verify") {
        return cmd_verify(argv[2]);
    } else if (cmd == "verify-locate") {
        return cmd_verify_locate(argv[2]);
    } else if (cmd == "verify-st") {
        return cmd_verify_st(argv[2]);
    } else if (cmd == "verify-approx") {
        return cmd_verify_approx(argv[2]);
    } else if (cmd == "bench") {
        size_t pat_len = (argc >= 4) ? std::stoul(argv[3]) : 32;
        int nq = (argc >= 5) ? std::stoi(argv[4]) : 1000;
        return cmd_bench(argv[2], pat_len, nq);
    } else if (cmd == "trace" && argc >= 4) {
        return cmd_trace(argv[2], argv[3]);
    } else if (cmd == "serve") {
        return cmd_serve(argv[2]);
    }
    usage();
    return 1;
}
