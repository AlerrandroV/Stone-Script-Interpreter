#pragma once
// Minimal test helpers: no external framework needed.
#include <filesystem>
#include <iostream>
#include <random>
#include <string>

inline int g_failures = 0;

// A new empty folder under the system's temporary folder (works on Windows too).
inline std::filesystem::path make_temp_dir(const std::string& prefix) {
    static std::mt19937 rng{std::random_device{}()};
    const auto base = std::filesystem::temp_directory_path();
    for (;;) {
        auto dir = base / (prefix + "-" + std::to_string(rng()));
        std::error_code ec;
        if (std::filesystem::create_directory(dir, ec)) return dir;
        if (ec) throw std::filesystem::filesystem_error("cannot create a temporary folder", dir, ec);
    }
}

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
