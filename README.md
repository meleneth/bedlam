# bedlam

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
- Recipe `sdl3` (`release-3.4.0`) links `SDL3::SDL3` to `bedlam`.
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
