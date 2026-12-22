#include "bedlam/audio.hpp"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Bedlam compiled catalog links into the portable core") {
    const auto entries = bedlam::catalog();
    REQUIRE_FALSE(entries.empty());
    const auto audio = bedlam::render(entries.front());
    REQUIRE_FALSE(audio.samples.empty());
    REQUIRE(bedlam::analyze(audio.samples).peak > 0.0);
}
