#include "preview_audio.hpp"

#include <SDL3/SDL_timer.h>

#include <stdexcept>

void audition(const bedlam::Audio& audio) {
    bedlam::preview::Player player;
    player.play(audio, 0.65F);
    const auto deadline = SDL_GetTicks() +
        static_cast<Uint64>(audio.samples.size()) * 1000U / audio.sample_rate + 3000U;
    while (player.pending()) {
        if (SDL_GetTicks() >= deadline) {
            throw std::runtime_error("SDL audition timed out");
        }
        SDL_Delay(10U);
    }
    // Device buffers may still contain audio even when the input stream is empty.
    SDL_Delay(200U);
}
