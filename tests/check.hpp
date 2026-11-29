#pragma once
// Minimal test helpers: no external framework needed.
#include <iostream>
#include <string>

inline int g_failures = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond "\n"; \
            ++g_failures;                                                           \
        }                                                                           \
    } while (0)

#define CHECK_EQ(actual, expected)                                                  \
    do {                                                                            \
        const auto& a_ = (actual);                                                  \
        const auto& e_ = (expected);                                                \
        if (!(a_ == e_)) {                                                          \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK_EQ failed\n"       \
                      << "  actual:   " << a_ << "\n  expected: " << e_ << "\n";    \
            ++g_failures;                                                           \
        }                                                                           \
    } while (0)

inline int finish(const char* suite) {
    if (g_failures) {
        std::cerr << suite << ": " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << suite << ": all tests passed\n";
    return 0;
}
