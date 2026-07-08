#include "testing.hpp"

#include <cstdio>
#include <string>

// Runs the registered test cases. An optional argument filters by substring, so
// CTest can group them (e.g. `rindex_tests count_`); `--list` prints the names.
int main(int argc, char** argv) {
    const std::string filter = argc > 1 ? argv[1] : "";
    auto& tests = testing::Registry::get().tests;

    if (filter == "--list") {
        for (auto& t : tests) std::printf("%s\n", t.first.c_str());
        return 0;
    }

    int run = 0, failed_cases = 0;
    for (auto& t : tests) {
        if (!filter.empty() && t.first.find(filter) == std::string::npos) continue;
        const int before = testing::failures();
        t.second();
        ++run;
        const bool ok = testing::failures() == before;
        if (!ok) ++failed_cases;
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", t.first.c_str());
    }

    std::printf("\n%d cases (%d failed), %d checks, %d failed\n",
                run, failed_cases, testing::checks(), testing::failures());
    return testing::failures() == 0 ? 0 : 1;
}
