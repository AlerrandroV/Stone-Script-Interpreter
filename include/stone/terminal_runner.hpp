#pragma once
#include "stone/runtime.hpp"

namespace stone {

// Runs a loaded script in the terminal until Esc, Ctrl+C or loc.Leave().
// Part of the command-line tool only; the Android app has its own loop.
int run_in_terminal(Runtime& rt);

} // namespace stone
