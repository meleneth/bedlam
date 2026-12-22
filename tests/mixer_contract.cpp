#include "bedlam/audio.hpp"
#include "bedlam/sample_player.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
float peak(std::span<const float> pcm) {
    float result = 0.0F;
    for (float value : pcm) result = std::max(result, std::abs(value));
    return result;
}
}
int main() {
    try {
        const auto wav = bedlam::encode_wav({48000U, std::vector<float>(48000U, .5F)});
        const std::array assets{bedlam::EmbeddedSample{"tone", 0U, wav}};
        bedlam::SamplePlayer player(assets, 32U, bedlam::AudioOutput::Offline);
        std::array<float, 1024> block{};
        require(player.play("tone", 0, .2F, 10U), "one voice");
        player.generate(block);
        const auto one = peak(block);
        require(one > .02F, "single voice silent");
        require(player.play("tone", 0, .2F, 10U), "second voice");
        player.generate(block);
        require(peak(block) > one * 1.8F, "same sound did not mix concurrently");
        for (unsigned i = 2; i < 32; ++i)
            require(player.play("tone", 0, .4F, 10U), "voice rejected before capacity");
        require(player.stats().active == 32U && player.stats().dropped == 0U, "32 voices");
        player.generate(block);
        require(peak(block) <= .951F && peak(block) > one, "headroom");
        require(!player.play("tone", 0, .2F, 9U), "low priority displaced urgent voice");
        require(player.play("tone", 0, .2F, 100U), "urgent voice did not steal");
        require(player.stats().stolen == 1U && player.stats().dropped == 1U, "voice counters");
        player.stop_all();
        player.generate(block);
        require(player.stats().active == 0U && peak(block) < .001F, "stop all");

        constexpr std::array groups{bedlam::MixerGroup{"player", 2U, 1.0F},
                                    bedlam::MixerGroup{"enemy", 2U, 1.0F},
                                    bedlam::MixerGroup{"pickup", 2U, 1.0F}};
        bedlam::SamplePlayer grouped(assets, 6U, bedlam::AudioOutput::Offline, groups);
        for (unsigned i = 0; i < 20; ++i)
            require(grouped.play("tone", 0, .3F, 10U, "player"), "player repeat");
        require(grouped.stats().active == 2U, "group cap");
        require(grouped.play("tone", 0, .3F, 10U, "enemy"), "enemy starved");
        require(grouped.play("tone", 0, .3F, 10U, "pickup"), "pickup starved");
        require(grouped.stats().active == 4U, "isolated groups");
        grouped.set_group_gain("player", 0.0F);
        grouped.set_group_gain("enemy", 0.0F);
        grouped.generate(block);
        const auto pickup = peak(block);
        require(pickup > .02F, "pickup muted by other group");
        grouped.set_group_gain("pickup", 0.0F);
        grouped.generate(block);
        require(peak(block) < .001F, "group mute");
        grouped.stop_all();
        require(grouped.play("tone", 0, .3F, 10U, "pickup"), "restart");
        std::vector<float> end(100000U);
        grouped.generate(end);
        require(grouped.stats().active == 0U, "completed track not reclaimed");
        std::cout << "PASS: 32 voices, overlapping PCM, headroom, priorities, groups, completion\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
