#include "bedlam/sample_player.hpp"
#include <SDL3_mixer/SDL_mixer.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace bedlam {
namespace {
void check(bool ok) {
    if (!ok) throw std::runtime_error(std::string("Bedlam mixer: ") + SDL_GetError());
}
struct Context {
    explicit Context(AudioOutput output) : device(output == AudioOutput::Device) {
        if (device) check(SDL_InitSubSystem(SDL_INIT_AUDIO));
        if (!MIX_Init()) {
            if (device) SDL_QuitSubSystem(SDL_INIT_AUDIO);
            check(false);
        }
    }
    ~Context() { MIX_Quit(); if (device) SDL_QuitSubSystem(SDL_INIT_AUDIO); }
    bool device;
};
using Mixer = std::unique_ptr<MIX_Mixer, decltype(&MIX_DestroyMixer)>;
using Audio = std::unique_ptr<MIX_Audio, decltype(&MIX_DestroyAudio)>;
struct Sample {
    std::string id;
    std::uint32_t variant;
    Audio audio;
};
struct Voice {
    MIX_Track* track{};
    unsigned priority{};
    std::uint64_t serial{};
    float gain{};
    std::size_t group{};
};
struct Group {
    std::string name;
    std::size_t max_voices;
    float gain;
    float peak_budget;
    MIX_Group* native;
    float current_total{};
};
constexpr SDL_AudioSpec offline_spec{SDL_AUDIO_F32, 2, 48000};
float checked_gain(float gain) {
    if (!std::isfinite(gain) || gain < 0.0F || gain > 1.0F)
        throw std::invalid_argument("Bedlam gain must be in [0,1]");
    return gain;
}
struct Lock {
    explicit Lock(MIX_Mixer* value) : mixer(value) { MIX_LockMixer(mixer); }
    ~Lock() { MIX_UnlockMixer(mixer); }
    MIX_Mixer* mixer;
};
} // namespace

struct SamplePlayer::Impl {
    Context context;
    std::vector<Sample> samples;
    std::vector<Voice> voices;
    std::vector<Group> groups;
    float master = 1.0F;
    std::uint64_t played{}, dropped{}, stolen{};
    std::atomic<float> peak{}, output_peak{};
    // Destroy mixer (and its tracks/callback) before the state and audio.
    Mixer mixer{nullptr, MIX_DestroyMixer};
    AudioOutput output;

    static void SDLCALL limit(void* userdata, MIX_Mixer*, const SDL_AudioSpec*,
                              float* pcm, int count) {
        auto& self = *static_cast<Impl*>(userdata);
        float maximum = 0.0F;
        for (int i = 0; i < count; ++i) maximum = std::max(maximum, std::abs(pcm[i]));
        // Block peak limiter: preserve relative voice balance, never reject
        // playback just because other sounds are loud. No allocation or locks.
        constexpr float ceiling = 0.95F;
        const float scale = maximum > ceiling ? ceiling / maximum : 1.0F;
        for (int i = 0; i < count; ++i) pcm[i] *= scale;
        self.peak.store(maximum, std::memory_order_relaxed);
        self.output_peak.store(maximum * scale, std::memory_order_relaxed);
    }

    Impl(std::span<const EmbeddedSample> embedded, std::size_t count, AudioOutput mode,
         std::span<const MixerGroup> profiles)
        : context(mode), output(mode) {
        if (embedded.empty() || count == 0U || count > 128U)
            throw std::invalid_argument("invalid Bedlam sample/voice count");

        mixer.reset(mode == AudioOutput::Device
            ? MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr)
            : MIX_CreateMixer(&offline_spec));
        check(mixer != nullptr);
        check(MIX_SetPostMixCallback(mixer.get(), limit, this));
        const auto add_group = [&](const MixerGroup& profile) {
            if (profile.name.empty() || profile.max_voices == 0U || profile.max_voices > count ||
                std::any_of(groups.begin(), groups.end(), [&](const Group& g) { return g.name == profile.name; }))
                throw std::invalid_argument("invalid or duplicate Bedlam mixer group");
            const float gain = checked_gain(profile.gain);
            auto* native = MIX_CreateGroup(mixer.get());
            check(native != nullptr);
            groups.push_back({std::string(profile.name), profile.max_voices, gain,
                              checked_gain(profile.peak_budget), native});
        };
        if (profiles.empty()) add_group({"effects", count, 1.0F});
        else for (const auto& profile : profiles) add_group(profile);
        for (const auto& source : embedded) {
            auto* io = SDL_IOFromConstMem(source.wav.data(), source.wav.size());
            check(io != nullptr);
            Audio decoded{MIX_LoadAudio_IO(mixer.get(), io, true, true), MIX_DestroyAudio};
            check(decoded != nullptr);
            samples.push_back({std::string(source.id), source.variant, std::move(decoded)});
        }
        std::sort(samples.begin(), samples.end(), [](const Sample& a, const Sample& b) {
            return a.id == b.id ? a.variant < b.variant : a.id < b.id;
        });
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const auto expected = i == 0U || samples[i-1U].id != samples[i].id
                ? 0U : samples[i-1U].variant + 1U;
            if (samples[i].id.empty() || samples[i].variant != expected)
                throw std::invalid_argument("Bedlam variants must be unique and contiguous");
        }
        voices.resize(count);
        for (auto& voice : voices) {
            voice.track = MIX_CreateTrack(mixer.get());
            check(voice.track != nullptr);
        }
    }

    std::size_t group_index(std::string_view name) const {
        const auto it = std::find_if(groups.begin(), groups.end(),
            [&](const Group& group) { return group.name == name; });
        return static_cast<std::size_t>(it - groups.begin());
    }

    void refresh_headroom() {
        // SDL3_mixer 3.2.x clips intermediate float additions. Scale before
        // summation, not merely after it. All voices remain audible; no gain
        // budget is used to reject a request. Update when tracks start/end.
        for (auto& group : groups) group.current_total = 0.0F;
        for (const auto& voice : voices)
            if (MIX_TrackPlaying(voice.track))
                groups[voice.group].current_total += voice.gain * groups[voice.group].gain;
        float total = 0.0F;
        for (const auto& group : groups) total += std::min(group.current_total, group.peak_budget);
        for (const auto& voice : voices) {
            if (!MIX_TrackPlaying(voice.track)) continue;
            const auto& group = groups[voice.group];
            const float scale = group.current_total > group.peak_budget
                ? group.peak_budget / group.current_total : 1.0F;
            check(MIX_SetTrackGain(voice.track, voice.gain * group.gain * scale));
        }
        check(MIX_SetMixerGain(mixer.get(), master * (0.95F / std::max(0.95F, total))));
    }

    bool play(std::string_view id, std::uint64_t seed, float gain, unsigned priority, std::string_view name) {
        const auto index = group_index(name);
        if (!std::isfinite(gain) || gain <= 0.0F || index >= groups.size()) {
            ++dropped; return false;
        }
        const auto first = std::lower_bound(samples.begin(), samples.end(), id,
            [](const Sample& sample, std::string_view target) { return sample.id < target; });
        if (first == samples.end() || first->id != id) { ++dropped; return false; }
        const auto last = std::upper_bound(first, samples.end(), id,
            [](std::string_view target, const Sample& sample) { return target < sample.id; });
        const auto count = static_cast<std::uint64_t>(last - first);
        const auto& sample = *(first + static_cast<std::ptrdiff_t>(seed % count));
        Lock lock{mixer.get()};
        Voice* selected = nullptr;
        std::size_t group_active = 0;
        for (auto& voice : voices) {
            if (MIX_TrackPlaying(voice.track)) {
                if (voice.group == index) ++group_active;
            } else if (!selected) selected = &voice;
        }
        const bool group_full = group_active >= groups[index].max_voices;
        if (group_full) selected = nullptr;
        const bool steal = selected == nullptr;
        if (steal) {
            // Full groups compete only with themselves. At global capacity,
            // priority decides; ties replace the oldest voice.
            for (auto& voice : voices) {
                if (MIX_TrackPlaying(voice.track) && (!group_full || voice.group == index) &&
                    voice.priority <= priority &&
                    (!selected || voice.priority < selected->priority ||
                     (voice.priority == selected->priority && voice.serial < selected->serial)))
                    selected = &voice;
            }
        }
        if (!selected) { ++dropped; return false; }
        gain = std::min(gain, 1.0F);
        auto* track = selected->track;
        if (selected->serial != 0U) MIX_UntagTrack(track, groups[selected->group].name.c_str());
        selected->group = index;
        if (!MIX_StopTrack(track, 0) || !MIX_SetTrackGroup(track, groups[index].native) ||
            !MIX_TagTrack(track, groups[index].name.c_str()) ||
            !MIX_SetTrackAudio(track, sample.audio.get()) ||
            !MIX_SetTrackGain(track, gain * groups[index].gain) || !MIX_PlayTrack(track, 0)) {
            (void)MIX_StopTrack(track, 0);
            MIX_UntagTrack(track, groups[index].name.c_str());
            ++dropped; return false;
        }
        if (steal) ++stolen;
        selected->priority = priority;
        selected->serial = ++played;
        selected->gain = gain;
        refresh_headroom();
        return true;
    }
};

SamplePlayer::SamplePlayer(std::span<const EmbeddedSample> samples, std::size_t voices, AudioOutput output,
                           std::span<const MixerGroup> groups)
    : impl_(std::make_unique<Impl>(samples, voices, output, groups)) {}
SamplePlayer::~SamplePlayer() = default;
bool SamplePlayer::play(std::string_view id, std::uint64_t seed, float gain, unsigned priority, std::string_view group) {
    return impl_->play(id, seed, gain, priority, group);
}
void SamplePlayer::stop_all() noexcept {
    Lock lock{impl_->mixer.get()};
    for (auto& voice : impl_->voices) (void)MIX_StopTrack(voice.track, 0);
}
void SamplePlayer::set_master_gain(float gain) {
    Lock lock{impl_->mixer.get()};
    impl_->master = checked_gain(gain);
    impl_->refresh_headroom();
}
void SamplePlayer::set_group_gain(std::string_view name, float gain) {
    const auto index = impl_->group_index(name);
    if (index >= impl_->groups.size()) throw std::invalid_argument("unknown Bedlam mixer group");
    gain = checked_gain(gain);
    Lock lock{impl_->mixer.get()};
    impl_->groups[index].gain = gain;
    impl_->refresh_headroom();
}
void SamplePlayer::update() {
    Lock lock{impl_->mixer.get()};
    impl_->refresh_headroom();
}
MixerStats SamplePlayer::stats() const {
    Lock lock{impl_->mixer.get()};
    std::size_t active = 0;
    for (const auto& voice : impl_->voices) if (MIX_TrackPlaying(voice.track)) ++active;
    return {active, impl_->voices.size(), impl_->played, impl_->dropped, impl_->stolen,
            impl_->peak.load(std::memory_order_relaxed),
            impl_->output_peak.load(std::memory_order_relaxed)};
}
void SamplePlayer::generate(std::span<float> stereo) {
    if (impl_->output != AudioOutput::Offline || stereo.size() % 2U != 0U ||
        stereo.size_bytes() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::invalid_argument("invalid offline Bedlam output buffer");
    if (stereo.empty()) return;
    const auto bytes = static_cast<int>(stereo.size_bytes());
    update();
    check(MIX_Generate(impl_->mixer.get(), stereo.data(), bytes) >= 0);
}
} // namespace bedlam
