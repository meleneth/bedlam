#include "preview_audio.hpp"
#include "preview_timing.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace bedlam::preview {
namespace {
// A cold physical output may ramp or wake asynchronously. The short guard on
// warm plays also protects the first transient across conversion-buffer resets.

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error(std::string("SDL preview: ") + SDL_GetError());
    }
}

int silence_bytes(std::uint32_t rate, std::uint32_t milliseconds) {
    return static_cast<int>(static_cast<std::uint64_t>(rate) * milliseconds / 1000U *
                            sizeof(float));
}
} // namespace

Player::~Player() {
    reset();
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

void Player::reset() noexcept {
    stream_.reset();
    rate_ = 0;
    sample_bytes_ = 0;
    tail_bytes_ = 0;
    warm_ready_ = 0;
    warm_until_ = 0;
}

void Player::open(std::uint32_t rate) {
    if (rate < 8000U || rate > 96000U) {
        throw std::invalid_argument("unsupported audition sample rate");
    }
    if (stream_ && rate_ == rate) {
        return;
    }
    reset();
    if (!initialized_) {
        check(SDL_InitSubSystem(SDL_INIT_AUDIO));
        initialized_ = true;
    }
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 1;
    spec.freq = static_cast<int>(rate);
    stream_.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                            nullptr, nullptr));
    try {
        check(stream_ != nullptr);
        rate_ = rate;
        check(SDL_ResumeAudioStreamDevice(stream_.get()));
    } catch (...) {
        reset();
        throw;
    }
}

void Player::silence(std::uint32_t milliseconds) {
    const auto bytes = silence_bytes(rate_, milliseconds);
    const std::vector<float> zeros(static_cast<std::size_t>(bytes) / sizeof(float), 0.0F);
    check(SDL_PutAudioStreamData(stream_.get(), zeros.data(), bytes));
}

void Player::warmup() {
    try {
        open(48000U);
        silence(cold_lead_ms);
        check(SDL_FlushAudioStream(stream_.get()));
        // If Play arrives before the pre-roll drains, it must use a cold lead.
        warm_ready_ = SDL_GetTicks() + cold_lead_ms;
        warm_until_ = warm_ready_ + idle_guard_ms;
    } catch (...) {
        reset();
        throw;
    }
}

void Player::play(const Audio& audio, float gain) {
    if (audio.samples.empty() ||
        audio.samples.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) /
                                   sizeof(float) - 96000U) {
        throw std::invalid_argument("invalid audition buffer size");
    }
    try {
        open(audio.sample_rate);
        const auto now = SDL_GetTicks();
        const auto lead_ms = lead_time(now, warm_ready_, warm_until_);
        if (lead_ms == cold_lead_ms) { warm_ready_ = now + cold_lead_ms; }
        check(SDL_ClearAudioStream(stream_.get()));
        check(SDL_SetAudioStreamGain(stream_.get(), gain));
        sample_bytes_ = static_cast<int>(audio.samples.size() * sizeof(float));
        tail_bytes_ = silence_bytes(rate_, tail_ms);
        // These guards belong to the transport, never the PCM waveform or export.
        silence(lead_ms);
        check(SDL_PutAudioStreamData(stream_.get(), audio.samples.data(), sample_bytes_));
        silence(tail_ms);
        check(SDL_FlushAudioStream(stream_.get()));
        warm_until_ = now + lead_ms + tail_ms + idle_guard_ms +
                      static_cast<std::uint64_t>(audio.samples.size()) * 1000U / rate_;
    } catch (...) {
        reset();
        throw;
    }
}

void Player::stop() noexcept {
    sample_bytes_ = 0;
    tail_bytes_ = 0;
    if (stream_) {
        if (!SDL_ClearAudioStream(stream_.get())) {
            reset();
        } else {
            warm_until_ = std::min(warm_until_, SDL_GetTicks() + idle_guard_ms);
        }
    }
}

void Player::set_gain(float gain) {
    if (stream_) {
        check(SDL_SetAudioStreamGain(stream_.get(), gain));
    }
}

int Player::queued() {
    if (!stream_) { return 0; }
    const auto remaining = SDL_GetAudioStreamQueued(stream_.get());
    if (remaining < 0) {
        const std::string error = SDL_GetError();
        reset();
        throw std::runtime_error("SDL preview queue: " + error);
    }
    return remaining;
}

bool Player::pending() { return queued() > 0; }

float Player::progress() {
    if (sample_bytes_ <= 0) { return 0.0F; }
    const auto remaining = queued();
    return content_progress(remaining, sample_bytes_, tail_bytes_);
}
} // namespace bedlam::preview
