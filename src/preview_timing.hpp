#pragma once

#include <algorithm>
#include <cstdint>

namespace bedlam::preview {
inline constexpr std::uint32_t cold_lead_ms = 160;
inline constexpr std::uint32_t warm_lead_ms = 24;
inline constexpr std::uint32_t tail_ms = 60;
inline constexpr std::uint64_t idle_guard_ms = 1500;

// Device warm-up is conservative: an unfinished pre-roll or a formerly busy
// device that has gone idle is treated as cold again.
constexpr std::uint32_t lead_time(std::uint64_t now, std::uint64_t ready,
                                  std::uint64_t warm_until) {
    return now >= ready && now < warm_until ? warm_lead_ms : cold_lead_ms;
}

// SDL reports queued input bytes. Do not count transport silence as audio.
constexpr float content_progress(int queued_bytes, int sample_bytes, int tail_bytes) {
    if (sample_bytes <= 0) { return 0.0F; }
    const auto remaining = std::max(0, queued_bytes - tail_bytes);
    return std::clamp(1.0F - static_cast<float>(remaining) / static_cast<float>(sample_bytes),
                      0.0F, 1.0F);
}
} // namespace bedlam::preview
