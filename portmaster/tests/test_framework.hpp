#pragma once

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace localtv_test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) {
        registry().push_back(TestCase{name, std::move(fn)});
    }
};

#define TEST_CASE(name)                                                         \
    static void test_fn_##name();                                               \
    static ::localtv_test::Registrar test_reg_##name(#name, &test_fn_##name);   \
    static void test_fn_##name()

#define EXPECT_TRUE(cond)                                                       \
    do {                                                                        \
        if (!(cond)) {                                                          \
            std::ostringstream oss;                                             \
            oss << __FILE__ << ":" << __LINE__ << " EXPECT_TRUE failed: " #cond;\
            throw std::runtime_error(oss.str());                                \
        }                                                                       \
    } while (0)

#define EXPECT_FALSE(cond) EXPECT_TRUE(!(cond))

#define EXPECT_EQ(actual, expected)                                             \
    do {                                                                        \
        const auto& _a = (actual);                                              \
        const auto& _e = (expected);                                            \
        if (!(_a == _e)) {                                                      \
            std::ostringstream oss;                                             \
            oss << __FILE__ << ":" << __LINE__ << " EXPECT_EQ failed: " #actual \
                << " != " #expected;                                            \
            throw std::runtime_error(oss.str());                                \
        }                                                                       \
    } while (0)

#define EXPECT_NEAR(actual, expected, eps)                                      \
    do {                                                                        \
        const double _a = static_cast<double>(actual);                          \
        const double _e = static_cast<double>(expected);                        \
        if (std::fabs(_a - _e) > (eps)) {                                       \
            std::ostringstream oss;                                             \
            oss << __FILE__ << ":" << __LINE__ << " EXPECT_NEAR failed: "       \
                << _a << " vs " << _e;                                          \
            throw std::runtime_error(oss.str());                                \
        }                                                                       \
    } while (0)

}  // namespace localtv_test
