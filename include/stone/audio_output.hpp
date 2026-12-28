#pragma once
#include "stone/runtime.hpp"

struct SDL_AudioStream;

namespace stone {

// Sends the game's sound to the system (SPEC 14.3), in the window and in the
// terminal. Does nothing in a build without SDL.
class AudioOutput {
public:
    explicit AudioOutput(Runtime& rt);
    ~AudioOutput();  // NOLINT(performance-trivially-destructible): closes the device where there is SDL
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Call after each step: the device opens once the game plays something.
    void update();

private:
    Runtime& rt_;
    SDL_AudioStream* stream_ = nullptr;
    bool tried_ = false;
};

} // namespace stone
