# Bedlam

**Controlled chaos.**

A declarative game-audio authoring toolkit, offline asset cooker, reusable C++20 runtime and interactive sound-design gallery. Author audio once, reuse it across games, and let deterministic tooling do the rendering.

## Status

The Feral foundation is in place. The initial offline synthesis slice compiles trusted Ruby recipes to C++ tables, renders deterministic mono PCM and PCM16 WAV, exposes 14 original layered sound recipes and an SDL3 + Dear ImGui sound workbench, and includes headless compiler and DSP tests. A 32-voice SDL3_mixer sample playback adapter and Manyfold executable-embedding helper are also available for games. The full adaptive cue scheduler and asset-pack residency integration remain future work.

## Bootstrap (maintainers only)

From a fresh clone of the initial repository, with Feral installed and a configured Git identity:

```sh
git clone https://github.com/meleneth/bedlam.git
cd bedlam
bash bootstrap.sh
```

The script requires a clean main branch. It generates the native C++ project in a temporary repository, retains Feral's logical commits, and merges the foundation into the current checkout while preserving this README. It does not push or run CI. An existing Feral source checkout can be selected with `FERAL_HOME`; otherwise the installed `feral` command is used.

The bootstrap creates a `bedlam` starter executable, a portable `bedlam_core` static library, an illustrative Ruby cue codegen pipeline, SDL3 linkage for the executable, fmt, Catch2, optional Tracy, strict diagnostics, sanitizer/coverage/lint profiles, Debian Docker tooling, GitLab CI configuration and Debian packaging.

## Build and test after bootstrap

Native CMake files are authoritative. With the generated foundation committed, fresh clones do **not** require Feral, Cast, DAST or a bootstrap run.

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
./build/native/bedlam
```

Host Ruby is needed for the generated content pipeline. CMake may acquire pinned native dependencies on the first build. The generated development documentation below describes installed capabilities and native toolchain prerequisites.

Optional Feral lifecycle:

```sh
feral activate desktop
feral build
feral test
feral run
```

## Sound workbench

Run it like a normal desktop application. The default executable opens the
SDL3 + Dear ImGui gallery; no arguments are necessary.

```sh
feral build
feral run
```

Or with the native build above, run `./build/native/bedlam`. The gallery
includes searchable/category-filtered sound cards with real waveform thumbnails,
click-to-audition, variant selection, volume, replay/stop, queue progress,
a transient spectrum, peak/RMS/DC, layer soloing and WAV export to a chosen
directory. Space replays and Escape closes. The export is the current preview
(full sound or selected layer), with the authored PCM gain rather than the
audition volume. The spectrum is a 1024-sample Hann-window DFT centered near the
strongest sample. The preview device is opened and primed once, retained across selections,
and re-primed after idle with a transport-only 160 ms cold / 24 ms warm lead
and 60 ms tail; these guards never alter cooked WAVs. Queue progress excludes
these guards and is approximate, not a hardware latency measurement. If a device cannot be opened, the inspector and export still work.

Dear ImGui v1.92.6 is a pinned gallery-only dependency. SDL_Renderer3 is used
for this tool-oriented UI, not the ecosystem's game graphics. Set both
`-DBEDLAM_BUILD_AUDITION=OFF -DBEDLAM_BUILD_GALLERY=OFF` for a device/UI-free
CLI build. The gallery is desktop-first; browser and Android UI support is
not verified.

## Headless audio tooling

```sh
./build/native/bedlam list
./build/native/bedlam inspect plasma_discharge
./build/native/bedlam play plasma_discharge 3
./build/native/bedlam render shield_fracture /tmp/shield.wav 2
./build/native/bedlam render-all build/audio-gallery
```

All variants are zero-indexed. `render-all` writes every authored variation in category directories. `list`, `inspect` and rendering do not initialize SDL or open an audio device. Configure with `-DBEDLAM_BUILD_AUDITION=OFF -DBEDLAM_BUILD_GALLERY=OFF` to omit SDL entirely from the CLI build. The static core target is `bedlam::bedlam`.

Current synthesis supports sine/FM, triangle, saw, square, white and smoothed-noise (approximate pink) oscillators; exponential pitch curves, linear attack/release, per-layer lowpass, saturation, timed layering and seeded pitch/gain variation. Saw and square have polyBLEP edge correction; complex FM/triangle aliasing and high-quality filters remain limitations. Peak protection scales summed PCM only when it exceeds 0.95. Floating-point samples are deterministic within a compatible build, not claimed bit-identical across architectures or libm implementations. WAV export is little-endian mono signed PCM16 at 48 kHz by default.

Edit `content/cues.rb` and rebuild. The trusted Ruby compiler (`tools/generate_cues.rb`) checks ranges, names, timing, waves and layer counts, then emits immutable C++ recipe tables. No Ruby or audio device is used to render at runtime. The `play` command auditions one waveform through SDL3_mixer; the gallery also exercises the shared polyphonic game sample player.

See [backend evaluation plan](docs/backend-evaluation.md) for remaining comparative tests.

## Embedded game audio

See [embedded sample integration](docs/embedding.md). Games can fetch a pinned
Bedlam source checkout without configuring its standalone application, cook
selected recipe variants on the build host, use Manyfold to embed each WAV, and
link only the bounded SDL sample player. The executable never evaluates Ruby
or needs the synthesis code, gallery, or external sound files.

## Architecture and ownership

- **Ruby authoring gem / CLI:** trusted declarative recipes, validation, lowering into versioned data or generated code, offline compilation, asset provenance and diagnostics.
- **Portable C++ core:** cue scheduling, parameter binding, deterministic variation, routing policy, bounded voice/concurrency decisions and headless testability.
- **DSP and rendering:** synthesize and manipulate samples offline; optionally compile continuous instruments to native code for real-time use. Evaluate Faust rather than reinventing sophisticated DSP.
- **Playback adapter:** SDL3_mixer 3.2.4, SDL 3.4+, one retained device, independent tracks, named groups/tags, per-group volume and voice caps. Bedlam supplies game policies, not another sound mixer.
- **Gallery:** native audition and design workbench; eventually `bedlam_gallery`. Waveforms, spectrograms, layer isolation, parameter editing, seeded variations, A/B audition, polyphony/positioning fixtures, export and recipe inspection.
- **Manyfold:** optional asset-cooking and retrieval integration. Bedlam owns audio semantics; Manyfold owns asset identity, cooking coordination, bundle storage and retrieval. Bedlam must also work without Manyfold. Do not invent a competing general-purpose asset pack format.
- **Fryer:** peer presentation library; both may respond to the same semantic gameplay event. Neither owns simulation. Feral provisions the native project but never becomes a fresh-clone build dependency.

## Authoring goals

Support imported samples alongside procedural sound: oscillators, noise, envelopes, pitch sweeps, filters, FM/additive synthesis, saturation, reverb/delay, sample layering, seeded variations and hierarchical reusable recipes. Prefer baked assets for short fixed sounds; reserve live synthesis for continuously responsive sources such as engines, charging weapons and ambience.

Separate a sound asset from a cue. Cues should support sequence/parallel groups, weighted variations, cooldowns, priorities, bounded polyphony, voice stealing, loops, fades, mixer groups, ducking, parameter binding and positional emitters. Music stems and bar-aligned transitions are later milestones, not initial requirements.

Proposed authoring shape (illustrative, not implemented):

```ruby
sound :plasma_discharge do
  duration 280.ms
  layer :body do
    oscillator :sawtooth
    pitch from: 1800.hz, to: 140.hz
    envelope attack: 2.ms, decay: 160.ms
  end
  variants count: 8, seed: 42
end

cue :plasma_fire do
  bus :weapons
  play :plasma_discharge
end
```

## Asset policy

Keep original/imported samples and editable recipes separately versioned, with license and provenance metadata. Use WAV/FLAC where lossless source is appropriate, resident decoded PCM for low-latency short cues, and evaluate Ogg Vorbis/Opus for distribution and streaming. Cooked assets must not depend on their packaging location.

Manyfold currently supports embedded assets and plans external asset bundles. Audio should help define that contract, not require it before simple playback works: immutable embedded spans, externally backed spans with retained owners, seekable streams, prefetch and explicit residency/lifetime policies. Resident, on-demand and streamed assets are separate policies. No blocking filesystem access on the audio callback.

## Quality and portability

- Stable semantic event IDs, explicit seeds and deterministic offline renders within documented compatible environments.
- Audio RNG and playback state must never affect authoritative game simulation or replay fingerprints.
- Headless fixtures, WAV rendering and structured pass/fail tests; verify frame counts, finite samples, peak levels, loop boundaries, routing, ordering, variation and bounded polyphony.
- No allocation, blocking I/O or unbounded work on the realtime callback path.
- A missing or disconnected device must not stop gameplay, and voice/resource ownership must be explicit.
- Linux is the first validated runtime target; Windows AMD64, Android, WASM and eventually macOS are intended targets, not verified support claims. WASM requires explicit browser audio activation and suspend/resume tests.
- GitLab CI only. Do not add or trigger GitHub Actions.

## Milestones

1. Bootstrap the native skeleton, verify build and tests.
2. Verify the pinned SDL3_mixer backend on target hardware and with offline, memory-backed samples. Streaming and Faust evaluation remain future work.
3. Initial sound recipe compilation, validation, offline renderer and standalone CMake target (`bedlam::bedlam`) implemented. Cue IR, scheduler and gameplay playback still pending.
4. Build a substantial audition gallery with original synthesized and imported sound families plus objective diagnostics.
5. Integrate Manyfold's asset interface and live instruments; first gameplay integration in Null Velocity, replacing duplicate audio code where warranted.
6. Cross-game adoption in Vectorburn, Hyperverse and Fairlanes; Fryer synchronization fixtures.
7. External pack/streaming integration, adaptive music and optional MIDI workbench controls.

The Ruby gem, CLI, native runtime, cooker and gallery remain in this repository until a concrete reason to split them emerges.

## Development

CMake 3.24+, C++20 compiler, Git.

Run from the project root:

~~~sh
feral configure
feral build
feral test
feral run
~~~

Feral actions require a clean Git working tree. Generators commit each logical change; status and explain are read-only exceptions.

## Installed capabilities

<!-- feral:capabilities:start -->
<!-- feral:entry:6c6962726172793a6265646c616d5f636f7265 -->
- Static library `bedlam_core`; implementation in `src/bedlam_core/`. Link with `feral link TARGET bedlam_core`.
<!-- feral:entry:6c696e6b3a6265646c616d3a6265646c616d5f636f7265 -->
- `bedlam` privately links `bedlam_core`.
<!-- feral:entry:7573653a73646c333a6265646c616d -->
- Recipe `sdl3` (`release-3.4.12`) links `SDL3::SDL3` to `bedlam`.
<!-- feral:entry:7573653a666d743a6265646c616d -->
- Recipe `fmt` (`12.1.0`) links `fmt::fmt` to `bedlam`.
<!-- feral:entry:636174636832 -->
- Catch2 v3.5.2; run `feral test` or CTest. Tests live in `tests/`.
<!-- feral:entry:74726163793a6265646c616d5f636f7265 -->
- Tracy v0.13.1 for `bedlam_core`; include `feral/profile.hpp`, activate `desktop-tracy`, then run and attach the profiler.
<!-- feral:entry:636f646567656e3a637565733a6265646c616d5f636f7265 -->
- Edit `content/cues.rb`; `tools/generate_cues.rb` generates a build-directory header for `bedlam_core`.
<!-- feral:entry:7175616c697479 -->
- Strict compiler warnings, clang-tidy and isolated sanitizer profiles (`desktop-asan`, `desktop-ubsan`, `desktop-tsan`, `desktop-lint`).
<!-- feral:entry:6d6f64756c653a636f766572616765 -->
- Run `feral coverage` for native GCC/gcovr HTML and Cobertura reports in the desktop-coverage build.
<!-- feral:entry:6d6f64756c653a636c616e672d666f726d6174 -->
- Run `feral format` to rewrite first-party sources or `feral format-check` to verify them.
<!-- feral:entry:6d6f64756c653a636c616e672d74696479 -->
- Run `feral lint` for compilation-database-based first-party analysis.
<!-- feral:entry:646f636b6572 -->
- Build and test in Docker with `docker build -t project .`.
<!-- feral:entry:6769746c6162 -->
- GitLab CI runs debug, release, sanitizer and clang-tidy jobs. No GitHub Actions.
<!-- feral:entry:646562 -->
- Edit and commit `packaging/debian/metadata.cmake`, then run `feral package` (native Release). Packages appear in `build/desktop/release/packages/`. Requires CPack, dpkg and dpkg-dev.
<!-- feral:capabilities:end -->

### Polyphonic playback

The gallery's **Polyphonic mixer** panel uses the same sample player as games.
Open it, trigger overlapping player/enemy fire, pickups and warnings (or use
Burst), and adjust independent group faders. Active voices, played/dropped/stolen
requests and output peak are displayed. The waveform inspector remains a solo
audition of the currently edited variant.

See [embedded playback and named mixer groups](docs/embedding.md). The source
configuration builds SDL3_mixer 3.2.4 with built-in WAV support only; no extra
codec packages or runtime asset files are required.
