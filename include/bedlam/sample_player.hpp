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

// SDL owns conversion and mixing. Fixed independent voices and decoded
// resident PCM; no synthesizer, shader, GUI, Ruby, or file I/O in the game.
class SamplePlayer {
public:
    explicit SamplePlayer(std::span<const EmbeddedSample> samples, std::size_t voices = 16);
    ~SamplePlayer();
    SamplePlayer(const SamplePlayer&) = delete;
    SamplePlayer& operator=(const SamplePlayer&) = delete;

    // False indicates unknown sample, exhausted voice budget or device error.
    // No callback into gameplay, no gameplay state or RNG is owned here.
    bool play(std::string_view id, std::uint64_t seed, float gain, unsigned priority);
    void stop_all() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace bedlam
