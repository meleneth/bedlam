#include "bedlam/audio.hpp"
#include "bedlam/sample_player.hpp"
#include "preview_audio.hpp"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool ok) {
    if (!ok) {
        throw std::runtime_error(std::string("SDL: ") + SDL_GetError());
    }
}

struct Sdl {
    Sdl() { check(SDL_Init(SDL_INIT_VIDEO)); }
    ~Sdl() { SDL_Quit(); }
    Sdl(const Sdl&) = delete;
    Sdl& operator=(const Sdl&) = delete;
};

struct ImGuiContextGuard {
    ImGuiContextGuard() { IMGUI_CHECKVERSION(); ImGui::CreateContext(); }
    ~ImGuiContextGuard() { ImGui::DestroyContext(); }
    ImGuiContextGuard(const ImGuiContextGuard&) = delete;
    ImGuiContextGuard& operator=(const ImGuiContextGuard&) = delete;
};

struct PlatformGuard {
    PlatformGuard(SDL_Window* window, SDL_Renderer* renderer) {
        if (!ImGui_ImplSDL3_InitForSDLRenderer(window, renderer)) {
            throw std::runtime_error("ImGui SDL3 initialization failed");
        }
    }
    ~PlatformGuard() { ImGui_ImplSDL3_Shutdown(); }
    PlatformGuard(const PlatformGuard&) = delete;
    PlatformGuard& operator=(const PlatformGuard&) = delete;
};

struct RendererGuard {
    explicit RendererGuard(SDL_Renderer* renderer) {
        if (!ImGui_ImplSDLRenderer3_Init(renderer)) {
            throw std::runtime_error("ImGui renderer initialization failed");
        }
    }
    ~RendererGuard() { ImGui_ImplSDLRenderer3_Shutdown(); }
    RendererGuard(const RendererGuard&) = delete;
    RendererGuard& operator=(const RendererGuard&) = delete;
};

std::string title(std::string_view id) {
    std::string result(id);
    std::replace(result.begin(), result.end(), '_', ' ');
    if (!result.empty() && result.front() >= 'a' && result.front() <= 'z') {
        result.front() = static_cast<char>(result.front() - 'a' + 'A');
    }
    return result;
}

const char* wave_name(bedlam::Wave wave) {
    switch (wave) {
        case bedlam::Wave::sine: return "Sine / FM";
        case bedlam::Wave::triangle: return "Triangle";
        case bedlam::Wave::saw: return "Saw";
        case bedlam::Wave::square: return "Square";
        case bedlam::Wave::white: return "White noise";
        case bedlam::Wave::pink: return "Smoothed noise";
    }
    return "Unknown";
}

constexpr ImU32 ink = IM_COL32(99, 219, 200, 255);
constexpr ImU32 accent = IM_COL32(253, 162, 91, 255);
constexpr ImU32 grid = IM_COL32(53, 65, 80, 255);
constexpr ImU32 panel = IM_COL32(18, 24, 34, 255);

void waveform(std::span<const float> samples, float height, float progress = 0.0F) {
    const auto pos = ImGui::GetCursorScreenPos();
    const auto width = std::max(1.0F, ImGui::GetContentRegionAvail().x);
    ImGui::Dummy(ImVec2(width, height));
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), panel, 5.0F);
    const float mid = pos.y + height * 0.5F;
    draw->AddLine(ImVec2(pos.x, mid), ImVec2(pos.x + width, mid), grid);
    for (int i = 1; i < 4; ++i) {
        const auto x = pos.x + width * static_cast<float>(i) / 4.0F;
        draw->AddLine(ImVec2(x, pos.y), ImVec2(x, pos.y + height), grid);
    }
    const auto columns = std::min(static_cast<std::size_t>(width), samples.size());
    if (columns != 0U) {
        for (std::size_t i = 0; i < columns; ++i) {
            const auto begin = samples.begin() + static_cast<std::ptrdiff_t>(i * samples.size() / columns);
            const auto end = samples.begin() + static_cast<std::ptrdiff_t>((i + 1U) * samples.size() / columns);
            const auto [lo, hi] = std::minmax_element(begin, end);
            const auto x = pos.x + width * static_cast<float>(i) / static_cast<float>(columns);
            const auto y1 = mid - *hi * height * 0.46F;
            const auto y2 = mid - *lo * height * 0.46F;
            draw->AddLine(ImVec2(x, y1), ImVec2(x, std::max(y1 + 1.0F, y2)), ink);
        }
    }
    if (progress > 0.0F && progress < 1.0F) {
        const auto x = pos.x + width * progress;
        draw->AddLine(ImVec2(x, pos.y), ImVec2(x, pos.y + height), accent, 2.0F);
    }
}

// Hann-window DFT centered on the strongest transient. 48k sample rate, 1024-point
// window; show the first 256 bins (0..12 kHz), normalized to dBFS-like amplitude.
std::array<float, 256> spectrum(std::span<const float> pcm) {
    constexpr std::size_t size = 1024;
    constexpr double tau = 2.0 * std::numbers::pi;
    std::array<double, size> window{};
    std::array<float, 256> bins{};
    if (pcm.empty()) {
        return bins;
    }
    const auto peak = std::max_element(pcm.begin(), pcm.end(), [](float a, float b) {
        return std::abs(a) < std::abs(b);
    });
    const auto center = static_cast<std::size_t>(peak - pcm.begin());
    const auto start = std::min(center > size / 2U ? center - size / 2U : 0U,
                                pcm.size() > size ? pcm.size() - size : 0U);
    for (std::size_t i = 0; i < size && start + i < pcm.size(); ++i) {
        const auto taper = 0.5 - 0.5 * std::cos(tau * static_cast<double>(i) /
                                                  static_cast<double>(size - 1U));
        window[i] = static_cast<double>(pcm[start + i]) * taper;
    }
    for (std::size_t k = 0; k < bins.size(); ++k) {
        double real = 0.0;
        double imag = 0.0;
        for (std::size_t i = 0; i < size; ++i) {
            const auto angle = tau * static_cast<double>(k * i) / static_cast<double>(size);
            real += window[i] * std::cos(angle);
            imag -= window[i] * std::sin(angle);
        }
        const auto amplitude = 4.0 * std::hypot(real, imag) / static_cast<double>(size);
        bins[k] = static_cast<float>(std::clamp(20.0 * std::log10(std::max(1e-6, amplitude)),
                                                -80.0, 0.0));
    }
    return bins;
}

class Gallery {
public:
    Gallery() {
        for (const auto& recipe : bedlam::catalog()) {
            previews_.push_back(bedlam::render(recipe));
            if (std::find(categories_.begin(), categories_.end(), recipe.category) == categories_.end()) {
                categories_.push_back(recipe.category);
            }
        }
        refresh(false);
        // Open the physical audio route before the first user interaction.
        attempt([&] { preview_.warmup(); });
    }

    void frame() {
        auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        const auto flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                           ImGuiWindowFlags_NoSavedSettings;
        ImGui::Begin("Bedlam", nullptr, flags);
        ImGui::TextColored(ImVec4(0.40F, 0.87F, 0.78F, 1.0F), "BEDLAM");
        ImGui::SameLine();
        ImGui::TextDisabled("Sound workbench");
        ImGui::SameLine();
        ImGui::Text("%zu sounds", bedlam::catalog().size());
        ImGui::Separator();
        mixer_panel();
        if (ImGui::BeginTable("workspace", 2, ImGuiTableFlags_Resizable |
                ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Library", ImGuiTableColumnFlags_WidthStretch, 0.38F);
            ImGui::TableSetupColumn("Inspector", ImGuiTableColumnFlags_WidthStretch, 0.62F);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            library();
            ImGui::TableNextColumn();
            inspector();
            ImGui::EndTable();
        }
        ImGui::End();
    }

private:
    const bedlam::Recipe& selected() const { return bedlam::catalog()[selection_]; }

    template<class Action> void attempt(Action action) {
        try {
            action();
            error_.clear();
        } catch (const std::exception& error) {
            error_ = error.what();
        }
    }

    void mixer_panel() {
        if (mix_) attempt([&] { mix_->update(); });
        if (!ImGui::CollapsingHeader("Polyphonic mixer")) return;
        if (!mix_) {
            if (ImGui::Button("Open mixer")) attempt([&] {
                std::vector<std::vector<std::uint8_t>> wavs;
                std::vector<bedlam::EmbeddedSample> entries;
                wavs.reserve(previews_.size());
                entries.reserve(previews_.size());
                for (std::size_t i = 0; i < previews_.size(); ++i) {
                    wavs.push_back(bedlam::encode_wav(previews_[i]));
                    entries.push_back({bedlam::catalog()[i].id, 0U, wavs.back()});
                }
                mix_ = std::make_unique<bedlam::SamplePlayer>(entries, 32U,
                    bedlam::AudioOutput::Device, mix_groups_);
            });
            return;
        }
        if (ImGui::Button("Player fire")) fire_mix("rail_impulse", "player", 0.18F, 20U);
        ImGui::SameLine();
        if (ImGui::Button("Enemy fire")) fire_mix("plasma_discharge", "enemy", 0.18F, 20U);
        ImGui::SameLine();
        if (ImGui::Button("Pickup")) fire_mix("crystal_pickup", "pickup", 0.35F, 60U);
        ImGui::SameLine();
        if (ImGui::Button("Warning")) fire_mix("incoming_warning", "warning", 0.40F, 100U);
        ImGui::SameLine();
        if (ImGui::Button("Burst (32 requests)")) {
            for (unsigned i = 0; i < 8U; ++i) {
                fire_mix("rail_impulse", "player", 0.18F, 20U);
                fire_mix("plasma_discharge", "enemy", 0.18F, 20U);
                fire_mix("crystal_pickup", "pickup", 0.35F, 60U);
                fire_mix("incoming_warning", "warning", 0.40F, 100U);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop mix")) mix_->stop_all();
        const auto stats = mix_->stats();
        ImGui::Text("Voices %zu/%zu | Played %llu | Dropped %llu | Stolen %llu",
                    stats.active, stats.capacity, static_cast<unsigned long long>(stats.played),
                    static_cast<unsigned long long>(stats.dropped), static_cast<unsigned long long>(stats.stolen));
        ImGui::ProgressBar(stats.output_peak, ImVec2(-1, 0), "Output peak");
        for (std::size_t i = 0; i < mix_groups_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            ImGui::SetNextItemWidth(120.0F);
            if (ImGui::SliderFloat(mix_groups_[i].name.data(), &mix_gains_[i], 0.0F, 1.0F))
                attempt([&] { mix_->set_group_gain(mix_groups_[i].name, mix_gains_[i]); });
            ImGui::PopID();
            if (i + 1U < mix_groups_.size()) ImGui::SameLine();
        }
        ImGui::Separator();
    }
    void fire_mix(std::string_view id, std::string_view group, float gain, unsigned priority) {
        preview_.stop();
        (void)mix_->play(id, mix_sequence_++, gain, priority, group);
    }

    void refresh(bool play) {
        preview_.stop();
        notice_.clear();
        error_.clear();
        auto recipe = selected();
        auto layers = std::vector<bedlam::Layer>(recipe.layers.begin(), recipe.layers.end());
        if (solo_ >= 0) {
            for (std::size_t i = 0; i < layers.size(); ++i) {
                if (i != static_cast<std::size_t>(solo_)) {
                    layers[i].gain = 0.0;
                }
            }
            recipe.layers = layers;
        }
        current_ = bedlam::render(recipe, static_cast<std::uint32_t>(variant_));
        metrics_ = bedlam::analyze(current_.samples);
        spectrum_ = spectrum(current_.samples);
        if (play) {
            attempt([&] { if (mix_) mix_->stop_all(); preview_.play(current_, volume_); });
        }
    }

    void choose(std::size_t index) {
        selection_ = index;
        variant_ = 0;
        solo_ = -1;
        refresh(autoplay_);
    }

    void library() {
        if (ImGui::BeginChild("library", ImVec2(0, 0), ImGuiChildFlags_None)) {
            ImGui::SetNextItemWidth(-1.0F);
            ImGui::InputTextWithHint("##search", "Find a sound...", search_.data(), search_.size());
            ImGui::SetNextItemWidth(-1.0F);
            const auto filter_name = category_ == 0U ? "All categories" :
                                     categories_[category_ - 1U].data();
            if (ImGui::BeginCombo("##category", filter_name)) {
                if (ImGui::Selectable("All categories", category_ == 0U)) { category_ = 0; }
                for (std::size_t i = 0; i < categories_.size(); ++i) {
                    if (ImGui::Selectable(categories_[i].data(), category_ == i + 1U)) {
                        category_ = i + 1U;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::Checkbox("Audition on selection", &autoplay_);
            ImGui::Separator();
            if (ImGui::BeginChild("sounds", ImVec2(0, 0), ImGuiChildFlags_None)) {
                const auto recipes = bedlam::catalog();
                std::size_t displayed = 0;
                for (std::size_t i = 0; i < recipes.size(); ++i) {
                    const auto& recipe = recipes[i];
                    const auto label = title(recipe.id);
                    if ((category_ != 0U && recipe.category != categories_[category_ - 1U]) ||
                        (recipe.id.find(search_.data()) == std::string_view::npos &&
                         label.find(search_.data()) == std::string::npos)) {
                        continue;
                    }
                    ++displayed;
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Selectable(label.c_str(), i == selection_, 0, ImVec2(0, 26))) {
                        choose(i);
                    }
                    ImGui::TextDisabled("%s | %u ms | %u variants", recipe.category.data(),
                                        recipe.duration_ms, recipe.variants);
                    waveform(previews_[i].samples, 32.0F);
                    if (ImGui::IsItemClicked()) { choose(i); }
                    ImGui::Spacing();
                    ImGui::PopID();
                }
                if (displayed == 0U) { ImGui::TextDisabled("No matching sounds."); }
            }
            ImGui::EndChild();
        }
        ImGui::EndChild();
    }

    void inspector() {
        if (ImGui::BeginChild("inspector", ImVec2(0, 0), ImGuiChildFlags_None)) {
            const auto& recipe = selected();
            const auto label = title(recipe.id);
            ImGui::TextColored(ImVec4(1.0F, 0.66F, 0.34F, 1.0F), "%s", label.c_str());
            ImGui::TextDisabled("%s / %u ms / seed %u", recipe.category.data(),
                                recipe.duration_ms, recipe.seed);
            if (ImGui::Button("Play / Replay", ImVec2(142, 34))) {
                attempt([&] { if (mix_) mix_->stop_all(); preview_.play(current_, volume_); });
            }
            ImGui::SameLine();
            if (ImGui::Button("Stop", ImVec2(72, 34))) { preview_.stop(); }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(140.0F);
            if (ImGui::SliderFloat("Volume", &volume_, 0.0F, 1.0F, "%.2f")) {
                attempt([&] { preview_.set_gain(volume_); });
            }
            if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive() &&
                ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
                attempt([&] { if (mix_) mix_->stop_all(); preview_.play(current_, volume_); });
            }
            ImGui::SetNextItemWidth(-1.0F);
            if (ImGui::SliderInt("##variant", &variant_, 0, static_cast<int>(recipe.variants - 1U),
                                 "Variant %d")) {
                refresh(autoplay_);
            }
            float progress = 0.0F;
            try {
                progress = preview_.progress();
            } catch (const std::exception& error) {
                error_ = error.what();
            }
            ImGui::Text("Waveform");
            waveform(current_.samples, 150.0F, progress);
            ImGui::TextDisabled("0 ms");
            ImGui::SameLine();
            ImGui::TextDisabled("%u ms", recipe.duration_ms);
            ImGui::Text("Peak %.3f   RMS %.3f   DC %.4f   %u Hz", metrics_.peak,
                        metrics_.rms, metrics_.dc, current_.sample_rate);
            ImGui::Text("Spectrum | transient window");
            ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4(0.40F, 0.87F, 0.78F, 1.0F));
            ImGui::PlotLines("##spectrum", spectrum_.data(), static_cast<int>(spectrum_.size()),
                                 0, "-80 to 0 dB", -80.0F, 0.0F, ImVec2(-1, 106));
            ImGui::PopStyleColor();
            ImGui::TextDisabled("0 Hz to ~12 kHz (linear frequency)");
            ImGui::Separator();
            ImGui::Text("Layers");
            ImGui::SameLine();
            if (ImGui::Button("All layers") && solo_ != -1) { solo_ = -1; refresh(autoplay_); }
            if (ImGui::BeginTable("layers", 5, ImGuiTableFlags_BordersInnerH |
                                  ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn("Source");
                ImGui::TableSetupColumn("Offset");
                ImGui::TableSetupColumn("Length");
                ImGui::TableSetupColumn("Pitch (Hz)");
                ImGui::TableSetupColumn("Gain");
                ImGui::TableHeadersRow();
                for (std::size_t i = 0; i < recipe.layers.size(); ++i) {
                    const auto& layer = recipe.layers[i];
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    if (ImGui::Selectable(wave_name(layer.wave), solo_ == static_cast<int>(i))) {
                        solo_ = solo_ == static_cast<int>(i) ? -1 : static_cast<int>(i);
                        refresh(autoplay_);
                    }
                    ImGui::TableNextColumn(); ImGui::Text("%u ms", layer.offset_ms);
                    ImGui::TableNextColumn(); ImGui::Text("%u ms", layer.duration_ms);
                    ImGui::TableNextColumn(); ImGui::Text("%.0f -> %.0f", layer.start_hz, layer.end_hz);
                    ImGui::TableNextColumn(); ImGui::Text("%.2f", layer.gain);
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::Separator();
            ImGui::SetNextItemWidth(-1.0F);
            ImGui::InputTextWithHint("##export", "Export directory", directory_.data(), directory_.size());
            if (ImGui::Button("Export preview WAV")) {
                attempt([&] {
                    const std::filesystem::path root(directory_.data());
                    std::filesystem::create_directories(root);
                    auto name = std::string(recipe.id) + "_" + std::to_string(variant_);
                    if (solo_ >= 0) { name += "_layer_" + std::to_string(solo_); }
                    const auto path = root / (name + ".wav");
                    bedlam::write_wav(path, current_);
                    notice_ = "Exported " + path.string();
                });
            }
            if (!error_.empty()) {
                ImGui::TextColored(ImVec4(1.0F, 0.35F, 0.35F, 1.0F), "%s", error_.c_str());
            } else if (!notice_.empty()) {
                ImGui::TextWrapped("%s", notice_.c_str());
            }
        }
        ImGui::EndChild();
    }

    std::vector<bedlam::Audio> previews_;
    std::vector<std::string_view> categories_;
    bedlam::preview::Player preview_;
    static constexpr std::array mix_groups_{bedlam::MixerGroup{"player", 8U, .72F, .28F},
        bedlam::MixerGroup{"enemy", 8U, 1.0F, .24F}, bedlam::MixerGroup{"pickup", 8U, 1.0F, .28F},
        bedlam::MixerGroup{"warning", 8U, 1.0F, .44F}};
    std::array<float, 4> mix_gains_{.72F, 1.0F, 1.0F, 1.0F};
    std::unique_ptr<bedlam::SamplePlayer> mix_;
    std::uint64_t mix_sequence_{};
    bedlam::Audio current_{};
    bedlam::Metrics metrics_{};
    std::array<float, 256> spectrum_{};
    std::array<char, 128> search_{};
    std::array<char, 256> directory_{"bedlam-exports"};
    std::size_t selection_ = 0;
    std::size_t category_ = 0;
    int variant_ = 0;
    int solo_ = -1;
    bool autoplay_ = true;
    float volume_ = 0.65F;
    std::string notice_;
    std::string error_;
};

void theme() {
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(14, 12);
    style.FramePadding = ImVec2(10, 6);
    style.ItemSpacing = ImVec2(8, 7);
    style.FrameRounding = 4;
    style.ChildRounding = 4;
    style.GrabRounding = 4;
    style.ScrollbarRounding = 5;
    style.FontSizeBase = 17.0F;
    auto* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.067F, 0.085F, 0.12F, 1);
    colors[ImGuiCol_ChildBg] = ImVec4(0.085F, 0.11F, 0.15F, 1);
    colors[ImGuiCol_FrameBg] = ImVec4(0.14F, 0.18F, 0.23F, 1);
    colors[ImGuiCol_Button] = ImVec4(0.14F, 0.34F, 0.34F, 1);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.21F, 0.48F, 0.45F, 1);
    colors[ImGuiCol_Header] = ImVec4(0.13F, 0.30F, 0.31F, 1);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.18F, 0.40F, 0.39F, 1);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.40F, 0.87F, 0.78F, 1);
}
} // namespace

int run_gallery() {
    const Sdl sdl;
    const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window{
        SDL_CreateWindow("BEDLAM - Sound workbench", 1360, 900,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY),
        SDL_DestroyWindow};
    check(window != nullptr);
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer{
        SDL_CreateRenderer(window.get(), nullptr), SDL_DestroyRenderer};
    check(renderer != nullptr);
    (void)SDL_SetWindowMinimumSize(window.get(), 900, 640);
    const bool vsync = SDL_SetRenderVSync(renderer.get(), 1);
    const ImGuiContextGuard imgui;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    theme();
    const PlatformGuard platform(window.get(), renderer.get());
    const RendererGuard graphics(renderer.get());
    Gallery gallery;
    bool done = false;
    while (!done) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                 event.window.windowID == SDL_GetWindowID(window.get()))) {
                done = true;
            }
        }
        if (done) { break; }
        if ((SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MINIMIZED) != 0U) {
            SDL_Delay(20);
            continue;
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        gallery.frame();
        if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            done = true;
        }
        ImGui::Render();
        const auto scale = ImGui::GetIO().DisplayFramebufferScale;
        check(SDL_SetRenderScale(renderer.get(), scale.x, scale.y));
        check(SDL_SetRenderDrawColor(renderer.get(), 18, 24, 34, 255));
        check(SDL_RenderClear(renderer.get()));
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
        check(SDL_RenderPresent(renderer.get()));
        if (!vsync) { SDL_Delay(12); }
    }
    return 0;
}
