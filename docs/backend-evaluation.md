# Backend evaluation gate

The offline renderer and native SDL3 single-stream audition are deliberately
independent of the gameplay mixer. Neither an SDL3_mixer nor a miniaudio
integration has yet been selected or benchmarked.

Candidates:
- SDL3_mixer: use SDL 3.4+ (not the 3.2.6 minimum currently accepted by the Feral
  SDL recipe), pin an actual stable release, verify its memory/IOStream loading,
  track groups, offline mixer and stream semantics.
- miniaudio: pin immutable release, verify decoder/source ownership, resource
  jobs, custom VFS, node graph, no-device rendering and platform linkage.
- Faust is a separate synthesis compiler evaluation, not a competing mixer.
  Generate one equivalent FM instrument as C++, confirm library licensing,
  host-only toolchain and native/wasm build options, compare output spectra,
  cost and parameter semantics to the initial Bedlam primitives.

For each mixer implement the same isolated fixture using Bedlam's rendered
PCM, not separate content:
1. Open no-device mixer and load one in-memory sample with retained backing.
2. Render 1, 16, 64 and 128 overlapping voices at 48 kHz into fixed blocks.
   Capture peak/RMS, elapsed CPU time and any drop/overflow counters.
3. Test sample rate conversion, source lifetimes, stop, fade and loop boundaries.
4. Verify streaming from a seekable bounded reader without synchronous
   filesystem work on the realtime audio callback.
5. Open a real Linux playback device, test disconnection/error handling and
   verify mute does not affect simulated events.
6. Compare CMake dependency acquisition and host/target separation, then
   exercise Windows, Android and browser fixtures. Browser requires interaction
   before playback and explicit suspension/resumption handling.

Record pass/fail by fixture, pin tested versions, and record measurement context.
Do not select a backend purely on the size of a feature list. A playback backend
must not expose its device or mixer types through the core recipe API.
