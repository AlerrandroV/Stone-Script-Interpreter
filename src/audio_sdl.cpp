#include "stone/audio_output.hpp"

#ifdef MINDSTONE_HAVE_WINDOW
#include <SDL3/SDL.h>

#include <algorithm>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif
#endif

namespace stone {

#ifdef MINDSTONE_HAVE_WINDOW

namespace {

void SDLCALL fill(void* mixer, SDL_AudioStream* stream, int needed, int) {
    std::int16_t piece[2 * 256];
    while (needed > 0) {
        static_cast<Mixer*>(mixer)->mix(piece, 256);
        SDL_PutAudioStreamData(stream, piece, sizeof(piece));
        needed -= static_cast<int>(sizeof(piece));
    }
}

// ALSA complains on stderr when there is no sound card, right over the game
// in the terminal.
class Hush {
public:
#ifdef _WIN32
    Hush() = default;
#else
    Hush() : saved_(::dup(2)) {
        const int none = ::open("/dev/null", O_WRONLY);
        if (saved_ >= 0 && none >= 0) ::dup2(none, 2);
        if (none >= 0) ::close(none);
    }
    ~Hush() {
        if (saved_ < 0) return;
        ::dup2(saved_, 2);
        ::close(saved_);
    }

private:
    int saved_;
#endif
};

} // namespace

AudioOutput::AudioOutput(Runtime& rt) : rt_(rt) { rt_.set_audio_output(Runtime::AudioOutput::Waiting); }

AudioOutput::~AudioOutput() {
    if (stream_) {
        SDL_DestroyAudioStream(stream_);  // waits for fill()
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    rt_.set_audio_output(Runtime::AudioOutput::None);
}

void AudioOutput::update() {
    if (tried_ || !rt_.mixer().used()) return;
    tried_ = true;
    const Hush hush;
    // In the terminal, Ctrl+C and `kill` keep their usual effect.
    if (!SDL_WasInit(SDL_INIT_VIDEO)) SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, Mixer::kRate};
        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, fill, &rt_.mixer());
        if (stream_ && SDL_ResumeAudioStreamDevice(stream_)) {
            rt_.set_audio_output(Runtime::AudioOutput::On);
            return;
        }
        if (stream_) SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    rt_.set_audio_output(Runtime::AudioOutput::None);  // the game goes on, silent
}

#else

AudioOutput::AudioOutput(Runtime& rt) : rt_(rt) {}
AudioOutput::~AudioOutput() = default;
void AudioOutput::update() {
    (void)rt_;
    (void)stream_;
    (void)tried_;
}

#endif

} // namespace stone
