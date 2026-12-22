# Embedded samples for games

Use a pinned Bedlam source checkout and the consumer's existing SDL3 (3.4+) and
Manyfold CMake targets:

```cmake
include("${bedlam_SOURCE_DIR}/cmake/BedlamMixer.cmake")
bedlam_require_mixer(AUTO) # AUTO, SOURCE, or SYSTEM
include("${bedlam_SOURCE_DIR}/cmake/BedlamSamples.cmake")
bedlam_embed_samples(TARGET my_game SAMPLES
  rail_impulse:2 plasma_discharge:2 incoming_warning:2)
```

Optionally pass `RECIPES /path/to/trusted/catalog.rb` to replace the included
catalog. A single catalog is supported per consumer build. Variants are
zero-based, and selections cook the first N variants, not all variants
indiscriminately.

The helper builds an independent native host cooker in the consumer's build
tree, renders WAVs, and passes the cooked bytes to Manyfold's existing
`manyfold_embed` function. It generates a private `bedlam_samples.hpp` index with
immutable spans of linked data. This is deliberately not an extension to the
Manyfold asset graph or a new pack format. Host Ruby and C++ are cooking
dependencies; only SDL3, SDL3_mixer and the sample player are linked into the game.

```cpp
#include "bedlam_samples.hpp"
bedlam::SamplePlayer audio(bedlam::embedded::samples);
audio.play("rail_impulse", simulation_tick, 0.16F, 20);
```

Construct from the executable composition root; catch device/decode errors and
allow gameplay to continue muted. SDL3_mixer predecodes embedded WAVs into
resident audio and mixes independent tracks on one retained device. Bedlam
defaults to 32 voices (configurable up to 128). The same sample may play on
multiple tracks. Track completion comes from SDL3_mixer, not wall-clock timers.

### Named mixer groups

Groups are defined by the consumer, not by the library's recipe category.
Each maps to an SDL3_mixer group and a tag on its active tracks. Define a
voice cap, initial volume, and aggregate linear gain ceiling:

```cpp
constexpr std::array groups{
    bedlam::MixerGroup{"player_weapons", 8, 0.72F, 0.28F},
    bedlam::MixerGroup{"enemy_weapons", 8, 1.0F, 0.24F},
    bedlam::MixerGroup{"pickups", 4, 1.0F, 0.28F},
    bedlam::MixerGroup{"warnings", 4, 1.0F, 0.44F}
};
bedlam::SamplePlayer audio(bedlam::embedded::samples, 32,
    bedlam::AudioOutput::Device, groups);
audio.play("rail_impulse", simulation_tick, 0.16F, 20, "player_weapons");
audio.set_group_gain("enemy_weapons", 0.8F);
audio.update(); // call each presentation frame to reclaim completed-track headroom
```

A full group can replace its own oldest lowest-priority track (if the new
priority is at least as high); it cannot take unused or active tracks from
another group just because its own cap is reached. At global capacity the
same priority policy applies across groups. Choose caps whose sum does not
exceed the pool when every group needs independently guaranteed capacity.
No gain-based request rejection: per-group and master gain are adjusted
before SDL3_mixer's saturating summation, with a final output peak guard.
This is conservative aggregate gain headroom, not a lookahead compressor.
Repeated weapons cannot consume arbitrary group volume or all tracks.

The library chooses variants with an explicit seed and never uses gameplay RNG.
The game owns event policy, cooldowns, and presentation clock. No blocking file
reads, offline synthesis, or Ruby occur during gameplay. `stats()` reports
active tracks, played/dropped/stolen counts and pre/post-guard peak.
`AudioOutput::Offline` plus `generate()` exercises the same backend without a
physical device; see `bedlam_mixer_contract`.

The initial implementation is for native Linux consumers with Manyfold's ELF
embedding. Cross-compiling invokes a separate host project, but actual
Android/other targets have not been verified. Streaming, spatial audio and
music are separate future requirements.
