#include "bedlam/audio.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <stdexcept>

namespace bedlam {
namespace {
constexpr double tau = 2.0 * std::numbers::pi;
constexpr double ceiling = 0.95;

struct Random {
    std::uint32_t state;
    double next() {
        // xorshift32: fixed algorithm, no std::distribution implementation dependence.
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        return 2.0 * static_cast<double>(state) / 4294967295.0 - 1.0;
    }
};

std::size_t frames(std::uint32_t ms, std::uint32_t rate) {
    return static_cast<std::size_t>(static_cast<std::uint64_t>(ms) * rate / 1000U);
}

bool between(double value, double lo, double hi) {
    return std::isfinite(value) && value >= lo && value <= hi;
}

void validate(const Recipe& recipe, std::uint32_t variant, std::uint32_t rate) {
    if (rate < 8000U || rate > 96000U || recipe.duration_ms == 0U ||
        recipe.duration_ms > 10000U || recipe.variants == 0U || recipe.variants > 32U ||
        variant >= recipe.variants || !between(recipe.variation, 0.0, 0.25) ||
        recipe.layers.empty() || recipe.layers.size() > 32U) {
        throw std::invalid_argument("invalid render recipe or variant");
    }
    for (const auto& layer : recipe.layers) {
        if (layer.duration_ms == 0U || layer.offset_ms > recipe.duration_ms ||
            layer.duration_ms > recipe.duration_ms - layer.offset_ms ||
            layer.attack_ms == 0U || layer.release_ms == 0U ||
            layer.attack_ms >= layer.duration_ms ||
            layer.release_ms > layer.duration_ms - layer.attack_ms ||
            !between(layer.start_hz, 1.0, 20000.0) ||
            !between(layer.end_hz, 1.0, 20000.0) ||
            !between(layer.gain, 0.0, 2.0) ||
            !between(layer.lowpass_hz, 0.0, 20000.0) ||
            !between(layer.drive, 0.0, 10.0) ||
            !between(layer.fm_hz, 0.0, 20000.0) ||
            !between(layer.fm_index, 0.0, 10.0) ||
            (layer.fm_index != 0.0 && layer.wave != Wave::sine)) {
            throw std::invalid_argument("invalid audio layer");
        }
        switch (layer.wave) {
        case Wave::sine: case Wave::triangle: case Wave::saw: case Wave::square:
        case Wave::white: case Wave::pink: break;
        default: throw std::invalid_argument("invalid oscillator");
        }
    }
}

double polyblep(double phase, double step) {
    if (phase < step) {
        const auto x = phase / step;
        return x + x - x * x - 1.0;
    }
    if (phase > 1.0 - step) {
        const auto x = (phase - 1.0) / step;
        return x * x + x + x + 1.0;
    }
    return 0.0;
}

double oscillator(Wave wave, double phase, double step, double modulation,
                  Random& rng, double& pink) {
    switch (wave) {
    case Wave::sine: return std::sin(tau * phase + modulation);
    case Wave::triangle: return 1.0 - 4.0 * std::abs(phase - 0.5);
    case Wave::saw: return 2.0 * phase - 1.0 - polyblep(phase, step);
    case Wave::square:
        return (phase < 0.5 ? 1.0 : -1.0) + polyblep(phase, step) -
               polyblep(std::fmod(phase + 0.5, 1.0), step);
    case Wave::white: return rng.next();
    case Wave::pink:
        // Cheap smoothed noise approximation, not calibrated 1/f pink noise.
        pink = 0.93 * pink + 0.07 * rng.next();
        return pink * 3.0;
    }
    throw std::invalid_argument("invalid oscillator");
}

void append16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xffU));
    out.push_back(static_cast<std::uint8_t>(value >> 8U));
}

void append32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    append16(out, static_cast<std::uint16_t>(value & 0xffffU));
    append16(out, static_cast<std::uint16_t>(value >> 16U));
}

void tag(std::vector<std::uint8_t>& out, std::string_view text) {
    for (const auto ch : text) {
        out.push_back(static_cast<std::uint8_t>(ch));
    }
}
} // namespace

Audio render(const Recipe& recipe, std::uint32_t variant, std::uint32_t sample_rate) {
    validate(recipe, variant, sample_rate);
    Audio audio{sample_rate, std::vector<float>(frames(recipe.duration_ms, sample_rate))};
    const double rate = static_cast<double>(sample_rate);
    // Independent streams prevent a change to one layer from perturbing all following layers.
    std::uint32_t layer_index = 0;
    for (const auto& layer : recipe.layers) {
        ++layer_index;
        auto seed = recipe.seed ^ (variant * 0x9e3779b9U) ^ (layer_index * 0x85ebca6bU);
        Random random{seed == 0U ? 1U : seed};
        const double pitch = 1.0 + (variant == 0U ? 0.0 : random.next() * recipe.variation);
        const double gain = layer.gain *
                            (1.0 + (variant == 0U ? 0.0 : random.next() * recipe.variation));
        const auto offset = frames(layer.offset_ms, sample_rate);
        const auto count = frames(layer.duration_ms, sample_rate);
        const auto attack = frames(layer.attack_ms, sample_rate);
        const auto release = frames(layer.release_ms, sample_rate);
        double phase = 0.0;
        double filter = 0.0;
        double pink = 0.0;
        const double cutoff = std::min(layer.lowpass_hz, rate * 0.45);
        const double alpha = 1.0 - std::exp(-tau * cutoff / rate);
        for (std::size_t i = 0; i < count; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(count - 1U);
            const double hz = std::min(layer.start_hz *
                std::pow(layer.end_hz / layer.start_hz, t) * pitch, rate * 0.45);
            const double step = hz / rate;
            const double mod = layer.fm_index * std::sin(tau * layer.fm_hz *
                static_cast<double>(i) / rate);
            double sample = oscillator(layer.wave, phase, step, mod, random, pink);
            phase = std::fmod(phase + step, 1.0);
            if (cutoff > 0.0) {
                filter += alpha * (sample - filter);
                sample = filter;
            }
            if (layer.drive > 0.0) {
                sample = std::tanh(sample * (1.0 + layer.drive));
            }
            const double fade_in = std::min(1.0, static_cast<double>(i) /
                static_cast<double>(attack));
            const double fade_out = std::min(1.0, static_cast<double>(count - 1U - i) /
                static_cast<double>(release));
            audio.samples[offset + i] += static_cast<float>(sample * gain * fade_in * fade_out);
        }
    }
    // Peak protection only: preserve intentional relative loudness unless the sum exceeds ceiling.
    const auto peak = analyze(audio.samples).peak;
    if (peak > ceiling) {
        const auto scale = static_cast<float>(ceiling / peak);
        for (auto& sample : audio.samples) {
            sample *= scale;
        }
    }
    return audio;
}

Metrics analyze(std::span<const float> samples) {
    if (samples.empty()) {
        return {};
    }
    double peak = 0.0;
    double sum = 0.0;
    double squares = 0.0;
    for (const auto sample : samples) {
        if (!std::isfinite(sample)) {
            throw std::invalid_argument("non-finite PCM sample");
        }
        const auto value = static_cast<double>(sample);
        peak = std::max(peak, std::abs(value));
        sum += value;
        squares += value * value;
    }
    const auto count = static_cast<double>(samples.size());
    return {peak, std::sqrt(squares / count), sum / count};
}

std::vector<std::uint8_t> encode_wav(const Audio& audio) {
    if (audio.sample_rate < 8000U || audio.sample_rate > 96000U ||
        audio.samples.size() > (0xffffffffU - 36U) / 2U) {
        throw std::invalid_argument("unsupported PCM format or size");
    }
    const auto size = static_cast<std::uint32_t>(audio.samples.size() * 2U);
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(size) + 44U);
    tag(out, "RIFF"); append32(out, 36U + size); tag(out, "WAVE");
    tag(out, "fmt "); append32(out, 16U); append16(out, 1U); append16(out, 1U);
    append32(out, audio.sample_rate); append32(out, audio.sample_rate * 2U);
    append16(out, 2U); append16(out, 16U);
    tag(out, "data"); append32(out, size);
    for (const float sample : audio.samples) {
        if (!std::isfinite(sample)) {
            throw std::invalid_argument("non-finite PCM sample");
        }
        const auto quantized = static_cast<std::int16_t>(
            std::lround(std::clamp(static_cast<double>(sample), -1.0, 1.0) * 32767.0));
        append16(out, static_cast<std::uint16_t>(quantized));
    }
    return out;
}

void write_wav(const std::filesystem::path& path, const Audio& audio) {
    const auto bytes = encode_wav(audio);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    file.flush();
    if (!file) {
        throw std::runtime_error("cannot write WAV: " + path.string());
    }
}
} // namespace bedlam
