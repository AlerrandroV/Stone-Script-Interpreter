#pragma once
#include "stone/runtime.hpp"

namespace stone {

inline constexpr const char* kVersion = "0.1.0";

// Interactive console (`mindstone` without a file).
int run_console(const Runtime::Options& options);

} // namespace stone
