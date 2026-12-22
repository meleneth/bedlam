#include "bedlam/audio.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
void require(bool pass, std::string_view message) {
    if (!pass) {
        throw std::runtime_error(std::string(message));
    }
}
template<class F> void rejects(F action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected invalid_argument");
}
}

int main() {
    try {
        constexpr std::array layers{bedlam::Layer{bedlam::Wave::sine, 0, 100, 5, 10,
                                                 440, 440, 0.6, 0, 0, 0, 0}};
        const bedlam::Recipe sine{"test", "fixture", 100, 2, 42, 0.1, layers};
        const auto audio = bedlam::render(sine);
        require(audio.samples.size() == 4800U, "incorrect frame count");
        require(audio.samples.front() == 0.0F && audio.samples.back() == 0.0F, "edge fades");
        const auto stats = bedlam::analyze(audio.samples);
        require(stats.peak > 0.59 && stats.peak < 0.61, "unexpected peak");
        require(stats.rms > 0.30 && stats.rms < 0.45, "unexpected RMS");
        require(std::abs(stats.dc) < 0.01, "unexpected DC");
        std::size_t crossings = 0;
        for (std::size_t i = 1; i < audio.samples.size(); ++i) {
            if (audio.samples[i-1] <= 0.0F && audio.samples[i] > 0.0F) {
                ++crossings;
            }
        }
        require(crossings >= 43U && crossings <= 45U, "unexpected tone frequency");
        require(bedlam::render(sine, 0, 44100).samples.size() == 4410U, "44.1k rate");
        require(bedlam::render(sine, 0, 8000).samples.size() == 800U, "8k rate");
        const auto bytes = bedlam::encode_wav(audio);
        require(bytes.size() == 9644U, "incorrect WAV length");
        require(bytes[0] == 'R' && bytes[8] == 'W' && bytes[36] == 'd', "WAV tags");
        require(bytes[22] == 1U && bytes[34] == 16U, "WAV channels/depth");
        require(bytes[24] == 0x80U && bytes[25] == 0xbbU, "WAV rate");
        const auto extrema = bedlam::encode_wav({48000, {-1.0F, 0.0F, 1.0F}});
        require(extrema.size() == 50U && extrema[44] == 0x01U && extrema[45] == 0x80U &&
                extrema[46] == 0x00U && extrema[47] == 0x00U &&
                extrema[48] == 0xffU && extrema[49] == 0x7fU, "signed little-endian PCM");
        rejects([&] { (void)bedlam::render(sine, 2); });
        rejects([&] { (void)bedlam::render(sine, 0, 0); });
        rejects([] { (void)bedlam::encode_wav({48000, {std::numeric_limits<float>::quiet_NaN()}}); });
        auto invalid = sine;
        invalid.duration_ms = 10;
        rejects([&] { (void)bedlam::render(invalid); });
        require(bedlam::catalog().size() >= 14U, "catalog incomplete");
        std::size_t checked = 0;
        for (const auto& recipe : bedlam::catalog()) {
            const auto base = bedlam::render(recipe);
            require(bedlam::analyze(base.samples).peak > 0.01, "silent sound");
            for (std::uint32_t variant = 0; variant < recipe.variants; ++variant) {
                const auto first = bedlam::render(recipe, variant);
                const auto second = bedlam::render(recipe, variant);
                require(first.samples == second.samples, "unstable render");
                require(first.samples.size() == recipe.duration_ms * 48U, "catalog frames");
                require(bedlam::analyze(first.samples).peak <= 0.950001, "clipping");
                if (variant != 0U) {
                    require(first.samples != base.samples, "identical variant");
                }
                ++checked;
            }
        }
        std::cout << "PASS: PCM, frequency, WAV, validation and " << checked << " catalog variants\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
