#!/usr/bin/env bash
set -euo pipefail

die() { printf '%s\n' "$*" >&2; exit 1; }

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
cd "$root"

[[ "$(git rev-parse --show-toplevel)" == "$root" ]] || die "Run inside the bedlam checkout."
[[ "$(git branch --show-current)" == main ]] || die "Bootstrap requires main."
[[ -z "$(git status --porcelain)" ]] || die "Commit or remove working tree changes first."
if [[ -f Feralfile ]]; then
  printf '%s\n' "Already bootstrapped."
  exit 0
fi
[[ "$(git ls-files)" == $'README.md\nbootstrap.sh' ]] ||
  die "Expected only the initial README and bootstrap script; refusing to merge into a developed project."

if [[ -n "${FERAL_HOME:-}" ]]; then
  FERAL_HOME="$(cd -- "$FERAL_HOME" && pwd -P)"
  [[ -f "$FERAL_HOME/Gemfile" && -f "$FERAL_HOME/exe/feral" ]] ||
    die "FERAL_HOME must point to a Feral source checkout."
  command -v bundle >/dev/null || die "Bundler is required."
  feral() (
    export BUNDLE_GEMFILE="$FERAL_HOME/Gemfile"
    bundle exec ruby -I"$FERAL_HOME/lib" "$FERAL_HOME/exe/feral" "$@"
  )
else
  command -v feral >/dev/null || die "Install Feral or set FERAL_HOME."
fi

# Preserve the checkout's configured identity even if it is repository-local.
export GIT_AUTHOR_NAME="${GIT_AUTHOR_NAME:-$(git config user.name)}"
export GIT_AUTHOR_EMAIL="${GIT_AUTHOR_EMAIL:-$(git config user.email)}"
export GIT_COMMITTER_NAME="${GIT_COMMITTER_NAME:-$GIT_AUTHOR_NAME}"
export GIT_COMMITTER_EMAIL="${GIT_COMMITTER_EMAIL:-$GIT_AUTHOR_EMAIL}"
[[ -n "$GIT_AUTHOR_NAME" && -n "$GIT_AUTHOR_EMAIL" ]] || die "Configure your Git identity first."

scratch="$(mktemp -d)"
generated="$scratch/bedlam"
merging=0
cleanup() {
  local status=$?
  if (( merging )); then
    git -C "$root" merge --abort || true
  fi
  rm -rf -- "$scratch"
  return "$status"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# Feral requires a nonexistent destination for new. All generator operations
# occur outside the project checkout and retain their own logical commits.
feral new bedlam --cpp --destination "$generated"
cd "$generated"

# Keep the portable core independent of SDL. Only the executable owns the
# initial platform dependency; the playback backend will be selected after
# benchmarking SDL3_mixer and miniaudio.
feral library bedlam_core
feral link bedlam bedlam_core

feral use sdl3 --target bedlam
feral use fmt
feral use catch2
feral use tracy --target bedlam_core

# Feral's generated Ruby example is a scaffold, not the Bedlam audio DSL.
feral codegen cues --target bedlam_core

feral use quality
feral use coverage
feral use clang-format
feral use clang-tidy
feral use docker
feral use gitlab
feral use deb
feral activate desktop

[[ -z "$(git status --porcelain)" ]] || die "Feral left uncommitted changes."

# Abort rather than overwrite any unexpected tracked files. README is the
# deliberate overlap: preserve the design text and append the generated
# development/capability section, including its machine-readable markers.
cd "$root"
[[ -z "$(git status --porcelain)" ]] || die "Checkout changed during generation."
git fetch --no-tags "$generated" HEAD
generated_head="$(git rev-parse FETCH_HEAD)"
merging=1
git merge --no-ff --no-commit --allow-unrelated-histories --no-overwrite-ignore -X ours "$generated_head"
git show HEAD:README.md > README.md
printf '\n' >> README.md
git show "$generated_head:README.md" | tail -n +3 >> README.md
git add -- README.md
git commit -m "Integrate Feral Bedlam foundation [skip ci]"
merging=0

printf '\n%s\n' "Bedlam foundation generated. Build and test locally using the generated Debian Docker environment or Feral's native desktop profile. The audio implementation is still pending. Nothing was pushed."
