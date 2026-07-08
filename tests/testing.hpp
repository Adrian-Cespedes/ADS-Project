#pragma once

#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace testing {

struct Registry {
    std::vector<std::pair<std::string, std::function<void()>>> tests;
    static Registry& get() {
        static Registry r;
        return r;
    }
};

struct Registrar {
    Registrar(const std::string& name, std::function<void()> fn) {
        Registry::get().tests.emplace_back(name, std::move(fn));
    }
};

inline int& failures() { static int f = 0; return f; }
inline int& checks() { static int c = 0; return c; }

template <class T>
std::string str(const T& v) {
    std::ostringstream os;
    os << v;
    return os.str();
}

inline void report_fail(const char* file, int line, const std::string& msg) {
    ++failures();
    std::printf("    FAIL %s:%d  %s\n", file, line, msg.c_str());
}

}  // namespace testing

#define TEST_CASE(name)                                                    \
    static void name();                                                    \
    static testing::Registrar reg_##name(#name, name);                     \
    static void name()

#define CHECK(cond)                                                        \
    do {                                                                   \
        ++testing::checks();                                               \
        if (!(cond))                                                       \
            testing::report_fail(__FILE__, __LINE__, "CHECK(" #cond ")");  \
    } while (0)

#define CHECK_EQ(a, b)                                                     \
    do {                                                                   \
        ++testing::checks();                                               \
        auto va = (a);                                                     \
        auto vb = (b);                                                     \
        if (!(va == vb))                                                   \
            testing::report_fail(__FILE__, __LINE__,                       \
                "CHECK_EQ(" #a ", " #b "): " + testing::str(va) +          \
                " != " + testing::str(vb));                                \
    } while (0)
