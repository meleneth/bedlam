#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace bedlam {
struct EmbeddedSample {
    std::string_view id;
    std::uint32_t variant;
    std::span<const unsigned char> wav;
};

struct MixerGroup {
    std::string_view name;
    std::size_t max_voices;
    float gain = 1.0F;
    float peak_budget = 1.0F; // aggregate gain ceiling, never a playback gate
};
enum class AudioOutput { Device, Offline };
struct MixerStats {
    std::size_t active{}, capacity{};
    std::uint64_t played{}, dropped{}, stolen{};
    float peak{}, output_peak{};
};

// SDL3_mixer owns decode, conversion, mixing and playback state.
// Call the control API from the owning game thread.
class SamplePlayer {
public:
    explicit SamplePlayer(std::span<const EmbeddedSample> samples, std::size_t voices = 32,
                          AudioOutput output = AudioOutput::Device,
                          std::span<const MixerGroup> groups = {});
    ~SamplePlayer();
    SamplePlayer(const SamplePlayer&) = delete;
    SamplePlayer& operator=(const SamplePlayer&) = delete;

    bool play(std::string_view id, std::uint64_t seed, float gain, unsigned priority,
              std::string_view group = "effects");
    void stop_all() noexcept;
    void set_master_gain(float gain);
    void set_group_gain(std::string_view group, float gain);
    void update(); // Reclaim mix headroom as tracks complete.
    [[nodiscard]] MixerStats stats() const;
    // Offline output only: interleaved stereo 48 kHz float PCM.
    void generate(std::span<float> stereo);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace bedlam
