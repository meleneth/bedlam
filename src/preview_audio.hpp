#pragma once
#include "bedlam/audio.hpp"
#include <SDL3_mixer/SDL_mixer.h>
#include <cstdint>
#include <memory>

namespace bedlam::preview {
// Inspector auditions one editable waveform; gameplay uses SamplePlayer's
// persistent, polyphonic tracks. Both are backed by SDL3_mixer.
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
    void open();
    bool initialized_ = false;
    std::int64_t lead_frames_{}, content_frames_{};
    std::uint64_t warm_ready_{}, warm_until_{};
    std::unique_ptr<MIX_Mixer, decltype(&MIX_DestroyMixer)> mixer_{nullptr, MIX_DestroyMixer};
    MIX_Track* track_{};
};
} // namespace bedlam::preview
