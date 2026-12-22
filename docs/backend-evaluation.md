# Backend verification roadmap

SDL3_mixer 3.2.4 is selected for playback; the offline recipe renderer remains
independent of it. The native audition and shared game runtime use SDL3_mixer.
The no-device mixer contract covers simultaneous tracks, priority and groups;
physical-device and platform verification remain outstanding.

Deferred evaluation:
- SDL3_mixer: verify the pinned stable release on real hardware, measure group
  and offline mix performance, and exercise streaming semantics.
- miniaudio: reconsider only if an actual SDL3_mixer limitation warrants it.
- Faust is a separate synthesis compiler evaluation, not a competing mixer.
  Generate one equivalent FM instrument as C++, confirm library licensing,
  host-only toolchain and native/wasm build options, compare output spectra,
  cost and parameter semantics to the initial Bedlam primitives.

For the selected mixer implement the same isolated fixture using Bedlam's rendered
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
Do not add another backend without demonstrated need. A playback backend
must not expose its device or mixer types through the core recipe API.
