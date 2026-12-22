#include "bedlam/sample_player.hpp"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace bedlam {
namespace {
void check(bool ok) {
    if (!ok) { throw std::runtime_error(std::string("Bedlam samples: ") + SDL_GetError()); }
}
struct AudioContext {
    AudioContext() { check(SDL_InitSubSystem(SDL_INIT_AUDIO)); }
    ~AudioContext() { SDL_QuitSubSystem(SDL_INIT_AUDIO); }
    AudioContext(const AudioContext&) = delete;
    AudioContext& operator=(const AudioContext&) = delete;
};
struct Device {
    SDL_AudioDeviceID id{};
    ~Device() { if (id != 0U) { SDL_CloseAudioDevice(id); } }
};
using Stream = std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)>;
struct Sample {
    std::string id;
    std::uint32_t variant;
    std::vector<Uint8> pcm;
};
struct Voice {
    Stream stream{nullptr, SDL_DestroyAudioStream};
    std::uint64_t end{};
    unsigned priority{};
    float gain{};
};
constexpr SDL_AudioSpec input{SDL_AUDIO_S16LE, 1, 48000};
constexpr std::uint64_t cold_ms = 160;
constexpr std::uint64_t idle_ms = 1500;
constexpr std::uint64_t tail_ms = 40;
constexpr std::size_t bytes_per_ms = 96;
constexpr float mix_budget = 0.95F;
} // namespace

struct SamplePlayer::Impl {
    AudioContext context;
    Device device;
    std::vector<Sample> samples;
    std::vector<Voice> voices;
    std::uint64_t ready{};
    std::uint64_t warm_until{};
    std::vector<Uint8> zeros = std::vector<Uint8>(cold_ms * bytes_per_ms, 0U);

    Impl(std::span<const EmbeddedSample> embedded, std::size_t voice_count) {
        if (embedded.empty() || voice_count == 0U || voice_count > 32U) {
            throw std::invalid_argument("invalid Bedlam sample/voice count");
        }
        for (const auto& source : embedded) {
            SDL_AudioSpec spec{};
            Uint8* raw = nullptr;
            Uint32 length = 0;
            auto* io = SDL_IOFromConstMem(source.wav.data(), source.wav.size());
            check(io != nullptr);
            const bool loaded = SDL_LoadWAV_IO(io, true, &spec, &raw, &length);
            const std::unique_ptr<Uint8, decltype(&SDL_free)> data{raw, SDL_free};
            check(loaded);
            if (spec.format != input.format || spec.channels != input.channels ||
                spec.freq != input.freq || length == 0U || length % 2U != 0U ||
                length > static_cast<Uint32>(std::numeric_limits<int>::max())) {
                throw std::runtime_error("Bedlam requires baked mono 48 kHz PCM16 WAV");
            }
            samples.push_back({std::string(source.id), source.variant, {data.get(), data.get() + length}});
        }
        std::sort(samples.begin(), samples.end(), [](const Sample& a, const Sample& b) {
            return a.id == b.id ? a.variant < b.variant : a.id < b.id;
        });
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const auto expected = i == 0U || samples[i-1U].id != samples[i].id ?
                0U : samples[i-1U].variant + 1U;
            if (samples[i].id.empty() || samples[i].variant != expected) {
                throw std::invalid_argument("Bedlam sample variants must be unique and contiguous");
            }
        }
        device.id = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        check(device.id != 0U);
        voices.resize(voice_count);
        for (auto& voice : voices) {
            voice.stream.reset(SDL_CreateAudioStream(&input, nullptr));
            check(voice.stream != nullptr);
            check(SDL_BindAudioStream(device.id, voice.stream.get()));
        }
        // Warm physical output at startup before player interaction.
        check(SDL_PutAudioStreamData(voices.front().stream.get(), zeros.data(),
                                     static_cast<int>(zeros.size())));
        check(SDL_FlushAudioStream(voices.front().stream.get()));
        check(SDL_ResumeAudioDevice(device.id));
        ready = SDL_GetTicks() + cold_ms;
        warm_until = ready + idle_ms;
        voices.front().end = ready;
    }

    bool play(std::string_view id, std::uint64_t seed, float gain, unsigned priority) {
        if (!std::isfinite(gain) || gain <= 0.0F) { return false; }
        const auto first = std::lower_bound(samples.begin(), samples.end(), id,
            [](const Sample& sample, std::string_view target) { return sample.id < target; });
        if (first == samples.end() || first->id != id) { return false; }
        const auto last = std::upper_bound(first, samples.end(), id,
            [](std::string_view target, const Sample& sample) { return target < sample.id; });
        const auto count = static_cast<std::uint64_t>(last - first);
        const auto& sample = *(first + static_cast<std::ptrdiff_t>(seed % count));
        const auto now = SDL_GetTicks();
        gain = std::min(gain, mix_budget);
        // Reserve headroom for warning and player-damage cues.
        const float budget = priority >= 80U ? mix_budget : 0.55F;
        float used = 0.0F;
        for (auto& voice : voices) {
            if (voice.end <= now && SDL_GetAudioStreamQueued(voice.stream.get()) == 0 &&
                SDL_GetAudioStreamAvailable(voice.stream.get()) == 0) {
                voice.end = 0; voice.gain = 0.0F; voice.priority = 0;
            }
            used += voice.gain;
        }
        Voice* selected = nullptr;
        // Higher priority cues can preempt a lower-priority voice; otherwise
        // drop rather than queue stale gameplay audio or clip overlapping PCM.
        for (auto& voice : voices) {
            if (voice.end == 0U && used + gain <= budget) { selected = &voice; break; }
        }
        if (!selected) {
            for (auto& voice : voices) {
                if (voice.end != 0U && voice.priority < priority &&
                    used - voice.gain + gain <= budget &&
                    (!selected || voice.priority < selected->priority ||
                     (voice.priority == selected->priority && voice.end < selected->end))) {
                    selected = &voice;
                }
            }
        }
        if (!selected) { return false; }
        // If a high-priority request requires more headroom than one victim
        // provides, it is dropped; never stop unrelated multiple voices.
        if (now >= warm_until) { ready = now + cold_ms; }
        const auto lead = now < ready ? std::min(cold_ms, ready - now) : 8U;
        auto* stream = selected->stream.get();
        selected->end = 0; selected->gain = 0.0F; selected->priority = 0;
        if (!SDL_ClearAudioStream(stream) || !SDL_SetAudioStreamGain(stream, gain) ||
            !SDL_PutAudioStreamData(stream, zeros.data(), static_cast<int>(lead * bytes_per_ms)) ||
            !SDL_PutAudioStreamData(stream, sample.pcm.data(), static_cast<int>(sample.pcm.size())) ||
            !SDL_PutAudioStreamData(stream, zeros.data(), static_cast<int>(tail_ms * bytes_per_ms)) ||
            !SDL_FlushAudioStream(stream)) {
            (void)SDL_ClearAudioStream(stream);
            return false;
        }
        selected->priority = priority;
        selected->gain = gain;
        selected->end = now + lead + sample.pcm.size() / bytes_per_ms + tail_ms + 80U;
        warm_until = std::max(warm_until, selected->end + idle_ms);
        return true;
    }
};

SamplePlayer::SamplePlayer(std::span<const EmbeddedSample> samples, std::size_t voices)
    : impl_(std::make_unique<Impl>(samples, voices)) {}
SamplePlayer::~SamplePlayer() = default;
bool SamplePlayer::play(std::string_view id, std::uint64_t seed, float gain, unsigned priority) {
    return impl_->play(id, seed, gain, priority);
}
void SamplePlayer::stop_all() noexcept {
    for (auto& voice : impl_->voices) {
        (void)SDL_ClearAudioStream(voice.stream.get());
        voice.end = 0; voice.gain = 0.0F; voice.priority = 0;
    }
    impl_->warm_until = std::min(impl_->warm_until, SDL_GetTicks() + idle_ms);
}
} // namespace bedlam
