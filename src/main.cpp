#include "bedlam/audio.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

#ifdef BEDLAM_GALLERY
int run_gallery();
#endif

#ifdef BEDLAM_AUDITION
void audition(const bedlam::Audio& audio);
#endif

namespace {
void usage() {
    std::cout << "Bedlam | Controlled chaos\n"
                 "  bedlam [gallery] (default desktop workbench)\n"
                 "  bedlam list\n"
                 "  bedlam inspect SOUND [VARIANT]\n"
                 "  bedlam render SOUND OUTPUT.wav [VARIANT]\n"
                 "  bedlam render-all DIRECTORY\n"
                 "  bedlam play SOUND [VARIANT] (requires audition support)\n";
}

const bedlam::Recipe& find(std::string_view id) {
    const auto recipes = bedlam::catalog();
    const auto it = std::find_if(recipes.begin(), recipes.end(),
                                 [id](const auto& recipe) { return recipe.id == id; });
    if (it == recipes.end()) {
        throw std::invalid_argument("unknown sound: " + std::string(id));
    }
    return *it;
}

std::uint32_t parse_variant(std::string_view text) {
    std::uint32_t value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        throw std::invalid_argument("variant must be an unsigned integer");
    }
    return value;
}

void describe(const bedlam::Recipe& recipe, const bedlam::Audio& audio) {
    const auto metrics = bedlam::analyze(audio.samples);
    std::cout << recipe.category << '/' << recipe.id << ": " << audio.samples.size()
              << " frames @ " << audio.sample_rate << " Hz, " << recipe.layers.size()
              << " layers, " << recipe.variants << " variants, peak=" << metrics.peak
              << ", rms=" << metrics.rms << ", dc=" << metrics.dc << '\n';
}

int run(std::span<char*> args) {
    if (args.size() == 1U) {
#ifdef BEDLAM_GALLERY
        return run_gallery();
#else
        usage();
        return 0;
#endif
    }
    const std::string_view command{args[1]};
    if ((command == "--help" || command == "-h") && args.size() == 2U) {
        usage();
        return 0;
    }
    if (command == "gallery" && args.size() == 2U) {
#ifdef BEDLAM_GALLERY
        return run_gallery();
#else
        throw std::runtime_error("this build has BEDLAM_BUILD_GALLERY=OFF");
#endif
    }
    if (command == "list" && args.size() == 2U) {
        for (const auto& recipe : bedlam::catalog()) {
            std::cout << recipe.category << " / " << recipe.id << " (" << recipe.duration_ms
                      << " ms, " << recipe.variants << " variants)\n";
        }
        return 0;
    }
    if (command == "render-all" && args.size() == 3U) {
        const std::filesystem::path root{args[2]};
        for (const auto& recipe : bedlam::catalog()) {
            const auto directory = root / recipe.category;
            std::filesystem::create_directories(directory);
            for (std::uint32_t variant = 0; variant < recipe.variants; ++variant) {
                const auto path = directory /
                    (std::string(recipe.id) + "_" + std::to_string(variant) + ".wav");
                bedlam::write_wav(path, bedlam::render(recipe, variant));
            }
            std::cout << "Rendered " << recipe.category << '/' << recipe.id << '\n';
        }
        return 0;
    }
    if ((command == "inspect" || command == "play") &&
        (args.size() == 3U || args.size() == 4U)) {
        const auto& recipe = find(args[2]);
        const auto variant = args.size() == 4U ? parse_variant(args[3]) : 0U;
        const auto audio = bedlam::render(recipe, variant);
        describe(recipe, audio);
        if (command == "play") {
#ifdef BEDLAM_AUDITION
            audition(audio);
#else
            throw std::runtime_error("this build has BEDLAM_BUILD_AUDITION=OFF");
#endif
        }
        return 0;
    }
    if (command == "render" && (args.size() == 4U || args.size() == 5U)) {
        const auto& recipe = find(args[2]);
        const auto variant = args.size() == 5U ? parse_variant(args[4]) : 0U;
        const auto audio = bedlam::render(recipe, variant);
        bedlam::write_wav(args[3], audio);
        describe(recipe, audio);
        return 0;
    }
    usage();
    return 2;
}
} // namespace

int main(int argc, char** argv) {
    try {
        return run(std::span<char*>{argv, static_cast<std::size_t>(argc)});
    } catch (const std::exception& error) {
        std::cerr << "bedlam: " << error.what() << '\n';
        return 1;
    }
}
