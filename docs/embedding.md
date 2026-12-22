# Embedded samples for games

Use a pinned Bedlam source checkout and the consumer's existing SDL3 and
Manyfold CMake targets:

```cmake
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
dependencies; only SDL3 and the sample player are linked into the game.

```cpp
#include "bedlam_samples.hpp"
bedlam::SamplePlayer audio(bedlam::embedded::samples);
audio.play("rail_impulse", simulation_tick, 0.16F, 20);
```

Construct from the executable composition root; catch device/decode errors and
allow gameplay to continue muted. SDL performs sample conversion and mixing
on one retained device, with 16 bounded reusable voices by default. Priority
80+ has reserved gain headroom for urgent cues. A lower-priority voice can
be replaced when necessary; other requests drop instead of building a backlog.
The library chooses variants with an explicit seed and never uses gameplay RNG.
The game owns event policy, cooldowns, and presentation clock. No blocking file
reads, offline synthesis, or Ruby occur during gameplay.

The initial implementation is for native Linux consumers with Manyfold's ELF
embedding. Cross-compiling invokes a separate host project, but actual
Android/other targets have not been verified. SDL3_mixer/miniaudio comparison
is still open for more advanced routing, streaming and DSP needs.
