#include "preview_audio.hpp"
#include "preview_timing.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace bedlam::preview {
namespace {
void check(bool ok) {
    if (!ok) throw std::runtime_error(std::string("SDL mixer preview: ") + SDL_GetError());
}
}
Player::~Player() {
    mixer_.reset();
    if (initialized_) { MIX_Quit(); SDL_QuitSubSystem(SDL_INIT_AUDIO); }
}
void Player::open() {
    if (track_) return;
    if (!initialized_) {
        check(SDL_InitSubSystem(SDL_INIT_AUDIO));
        if (!MIX_Init()) { SDL_QuitSubSystem(SDL_INIT_AUDIO); check(false); }
        initialized_ = true;
    }
    mixer_.reset(MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr));
    check(mixer_ != nullptr);
    track_ = MIX_CreateTrack(mixer_.get());
    check(track_ != nullptr);
    warm_ready_ = SDL_GetTicks() + cold_lead_ms;
    warm_until_ = warm_ready_ + idle_guard_ms;
}
void Player::warmup() { open(); }
void Player::play(const Audio& audio, float gain) {
    if (audio.samples.empty() || audio.sample_rate < 8000U || audio.sample_rate > 96000U ||
        audio.samples.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) /
        sizeof(float) - 96000U) throw std::invalid_argument("invalid audition buffer");
    open();
    const auto now = SDL_GetTicks();
    const auto lead_ms = lead_time(now, warm_ready_, warm_until_);
    if (lead_ms == cold_lead_ms) warm_ready_ = now + cold_lead_ms;
    const auto lead = static_cast<std::size_t>(audio.sample_rate) * lead_ms / 1000U;
    const auto tail = static_cast<std::size_t>(audio.sample_rate) * tail_ms / 1000U;
    std::vector<float> padded(lead + audio.samples.size() + tail, 0.0F);
    std::copy(audio.samples.begin(), audio.samples.end(), padded.begin() + static_cast<std::ptrdiff_t>(lead));
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, static_cast<int>(audio.sample_rate)};
    std::unique_ptr<MIX_Audio, decltype(&MIX_DestroyAudio)> source{
        MIX_LoadRawAudio(mixer_.get(), padded.data(), padded.size() * sizeof(float), &spec),
        MIX_DestroyAudio};
    check(source != nullptr);
    check(MIX_StopTrack(track_, 0));
    check(MIX_SetTrackAudio(track_, source.get()));
    check(MIX_SetTrackGain(track_, gain));
    check(MIX_PlayTrack(track_, 0));
    lead_frames_ = static_cast<std::int64_t>(lead);
    content_frames_ = static_cast<std::int64_t>(audio.samples.size());
    warm_until_ = now + lead_ms + tail_ms + idle_guard_ms +
        static_cast<std::uint64_t>(audio.samples.size()) * 1000U / audio.sample_rate;
}
void Player::stop() noexcept {
    if (track_) (void)MIX_StopTrack(track_, 0);
    content_frames_ = 0;
}
void Player::set_gain(float gain) {
    if (track_) check(MIX_SetTrackGain(track_, gain));
}
bool Player::pending() { return track_ && MIX_TrackPlaying(track_); }
float Player::progress() {
    if (content_frames_ <= 0) return 0.0F;
    if (!pending()) return 1.0F;
    const auto position = MIX_GetTrackPlaybackPosition(track_);
    return std::clamp(static_cast<float>(position - lead_frames_) /
                      static_cast<float>(content_frames_), 0.0F, 1.0F);
}
} // namespace bedlam::preview
