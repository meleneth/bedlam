#include "bedlam/audio.hpp"
#include "cues.hpp"

namespace bedlam {
std::span<const Recipe> catalog() {
    return generated::cues::recipes;
}
} // namespace bedlam
