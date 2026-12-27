#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace pndx::test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> fn) {
        registry().push_back({name, std::move(fn)});
    }
};

inline int runAll(const std::string& suiteName) {
    int passed = 0;
    int failed = 0;
    std::cout << "=== Suite: " << suiteName << " (" << registry().size() << " tests) ===\n";
    for (const auto& tc : registry()) {
        try {
            tc.fn();
            ++passed;
            std::cout << "  [PASS] " << tc.name << "\n";
        } catch (const std::exception& ex) {
            ++failed;
            std::cerr << "  [FAIL] " << tc.name << " -> " << ex.what() << "\n";
        }
    }
    std::cout << "Resultat: " << passed << " passe(s), " << failed << " echec(s)\n";
    return failed == 0 ? 0 : 1;
}

} // namespace pndx::test

#define PNDX_CONCAT_IMPL(a, b) a##b
#define PNDX_CONCAT(a, b) PNDX_CONCAT_IMPL(a, b)

#define PNDX_TEST(name)                                                               \
    static void PNDX_CONCAT(pndx_test_fn_, __LINE__)();                               \
    static ::pndx::test::Registrar PNDX_CONCAT(pndx_test_reg_, __LINE__)(             \
        #name, PNDX_CONCAT(pndx_test_fn_, __LINE__));                                 \
    static void PNDX_CONCAT(pndx_test_fn_, __LINE__)()

#define PNDX_EXPECT_TRUE(cond)                                                        \
    do {                                                                              \
        if (!(cond)) {                                                                \
            std::ostringstream oss_;                                                  \
            oss_ << "Assertion echouee (" << __FILE__ << ":" << __LINE__ << "): "     \
                 << #cond;                                                            \
            throw std::runtime_error(oss_.str());                                     \
        }                                                                             \
    } while (0)

#define PNDX_EXPECT_EQ(a, b)                                                          \
    do {                                                                              \
        const auto& va_ = (a);                                                        \
        const auto& vb_ = (b);                                                        \
        if (!(va_ == vb_)) {                                                          \
            std::ostringstream oss_;                                                  \
            oss_ << "Egalite echouee (" << __FILE__ << ":" << __LINE__ << "): "       \
                 << #a << " != " << #b;                                               \
            throw std::runtime_error(oss_.str());                                     \
        }                                                                             \
    } while (0)
