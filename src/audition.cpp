#include "bedlam/audio.hpp"

#include <SDL3/SDL.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace {
struct AudioContext {
    AudioContext() {
        if (!SDL_Init(SDL_INIT_AUDIO)) {
            throw std::runtime_error(std::string("SDL audio: ") + SDL_GetError());
        }
    }
    ~AudioContext() { SDL_Quit(); }
    AudioContext(const AudioContext&) = delete;
    AudioContext& operator=(const AudioContext&) = delete;
};

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error(std::string("SDL audition: ") + SDL_GetError());
    }
}
} // namespace

// Deliberately a single buffered stream; not Bedlam's future gameplay mixer.
void audition(const bedlam::Audio& audio) {
    const AudioContext context;
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 1;
    spec.freq = static_cast<int>(audio.sample_rate);
    const std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream{
        SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr),
        SDL_DestroyAudioStream};
    check(stream != nullptr);
    check(SDL_PutAudioStreamData(stream.get(), audio.samples.data(),
                                 static_cast<int>(audio.samples.size() * sizeof(float))));
    check(SDL_FlushAudioStream(stream.get()));
    check(SDL_ResumeAudioStreamDevice(stream.get()));
    const auto deadline = SDL_GetTicks() +
        static_cast<Uint64>(audio.samples.size()) * 1000U / audio.sample_rate + 3000U;
    while (true) {
        const auto queued = SDL_GetAudioStreamQueued(stream.get());
        check(queued >= 0);
        if (queued == 0) {
            break;
        }
        if (SDL_GetTicks() >= deadline) {
            throw std::runtime_error("SDL audition timed out");
        }
        SDL_Delay(10U);
    }
    // Allow the device's final hardware buffer to drain (best effort).
    SDL_Delay(200U);
}
