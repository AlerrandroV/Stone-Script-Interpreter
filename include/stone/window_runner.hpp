#pragma once
#include <string>

#include "stone/runtime.hpp"

namespace stone {

// The window runtime (SDL3): the game grid drawn with a bitmap font, read
// from the keyboard, the mouse, touch screens and gamepads. Built only with
// MINDSTONE_WINDOW (MINDSTONE_HAVE_WINDOW is then defined).
struct WindowOptions {
    long frames = -1;        // >= 0: stop after this many frames, as fast as possible (tests)
    std::string screenshot;  // with frames: save the last frame here as a BMP
};

// True if this build has the window runtime.
bool window_runtime_built();

// Runs a loaded script in a window until it is closed, Esc, the gamepad's
// home button or loc.Leave(). Returns -1 without running anything if no
// window can be opened (no display); `error` then says why.
int run_in_window(Runtime& rt, const WindowOptions& opts, std::string& error);

} // namespace stone
