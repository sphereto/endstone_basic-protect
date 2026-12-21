/// @file test_framework.h
/// A tiny test runner so the project needs no extra dependency.
///
/// Use TEST(name) to declare a test, CHECK(cond) and CHECK_EQ(a, b) for assertions (CHECK_EQ prints both values),
/// and CHECK_THROWS(expr) when an exception is the expected behavior. Run one test: `<tests exe> <part of name>`.
/// If you need fixtures, parameterized tests, mocks or better failure output, switch to doctest or Catch2 instead
/// of growing this file.

#pragma once

#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace testing {

struct Case {
    std::string name;
    std::function<void()> run;
};

inline std::vector<Case> &registry()
{
    static std::vector<Case> cases;
    return cases;
}

inline int &failures()
{
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(std::string name, std::function<void()> run)
    {
        registry().push_back({std::move(name), std::move(run)});
    }
};

template <typename T>
void print(std::ostream &os, const T &value)
{
    if constexpr (requires { os << value; }) {
        os << value;
    }
    else {
        os << "<not printable>";
    }
}

template <typename A, typename B>
void checkEqual(const A &a, const B &b, const char *expr_a, const char *expr_b, const char *file, int line)
{
    if (a == b) {
        return;
    }
    std::cerr << file << ":" << line << " CHECK_EQ failed: " << expr_a << " == " << expr_b << "\n  left:  ";
    print(std::cerr, a);
    std::cerr << "\n  right: ";
    print(std::cerr, b);
    std::cerr << "\n";
    ++failures();
}

} // namespace testing

#define TEST(name)                                           \
    static void name();                                      \
    static testing::Registrar name##_registrar(#name, name); \
    static void name()

#define CHECK(condition)                                                                   \
    do {                                                                                   \
        if (!(condition)) {                                                                \
            std::cerr << __FILE__ << ":" << __LINE__ << " CHECK failed: " #condition "\n"; \
            ++testing::failures();                                                         \
        }                                                                                  \
    } while (0)

#define CHECK_EQ(a, b) testing::checkEqual((a), (b), #a, #b, __FILE__, __LINE__)

#define CHECK_THROWS(expression)                                                                                     \
    do {                                                                                                             \
        bool threw_ = false;                                                                                         \
        try {                                                                                                        \
            (void)(expression);                                                                                      \
        }                                                                                                            \
        catch (...) {                                                                                                \
            threw_ = true;                                                                                           \
        }                                                                                                            \
        if (!threw_) {                                                                                               \
            std::cerr << __FILE__ << ":" << __LINE__ << " CHECK_THROWS failed: no exception from " #expression "\n"; \
            ++testing::failures();                                                                                   \
        }                                                                                                            \
    } while (0)
