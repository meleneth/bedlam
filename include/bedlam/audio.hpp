#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace bedlam {
enum class Wave { sine, triangle, saw, square, white, pink };

struct Layer {
    Wave wave;
    std::uint32_t offset_ms;
    std::uint32_t duration_ms;
    std::uint32_t attack_ms;
    std::uint32_t release_ms;
    double start_hz;
    double end_hz;
    double gain;
    double lowpass_hz;
    double drive;
    double fm_hz;
    double fm_index;
};

struct Recipe {
    std::string_view id;
    std::string_view category;
    std::uint32_t duration_ms;
    std::uint32_t variants;
    std::uint32_t seed;
    double variation;
    std::span<const Layer> layers;
};

struct Audio {
    std::uint32_t sample_rate;
    std::vector<float> samples;
};

struct Metrics {
    double peak;
    double rms;
    double dc;
};

// Offline, mono float PCM; no device, worker, or Ruby dependency.
Audio render(const Recipe& recipe, std::uint32_t variant = 0,
             std::uint32_t sample_rate = 48000);
Metrics analyze(std::span<const float> samples);
std::vector<std::uint8_t> encode_wav(const Audio& audio);
void write_wav(const std::filesystem::path& path, const Audio& audio);
std::span<const Recipe> catalog();
} // namespace bedlam
