#pragma once

#include "bedlam/audio.hpp"

#include <SDL3/SDL_audio.h>

#include <cstdint>
#include <memory>

namespace bedlam::preview {
// Preview transport only, not Bedlam's future gameplay mixer. A single device
// and stream are retained across samples so replay does not reopen hardware.
class Player {
public:
    Player() = default;
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    void warmup();
    void play(const Audio& audio, float gain);
    void stop() noexcept;
    void set_gain(float gain);
    float progress();
    bool pending();

private:
    void open(std::uint32_t rate);
    void silence(std::uint32_t milliseconds);
    int queued();
    void reset() noexcept;

    bool initialized_ = false;
    std::uint32_t rate_ = 0;
    int sample_bytes_ = 0;
    int tail_bytes_ = 0;
    std::uint64_t warm_ready_ = 0;
    std::uint64_t warm_until_ = 0;
    std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream_{
        nullptr, SDL_DestroyAudioStream};
};
} // namespace bedlam::preview
