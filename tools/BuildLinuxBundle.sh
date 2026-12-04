#!/usr/bin/env bash
# Package the configured Linux build together with the Windows release's Cppcheck engine.
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "${1:-"$repo/build/linux"}" && pwd)
cmake --build "$build" --target revpad
stage=$(mktemp -d "$build/package.XXXXXX")
trap 'rm -rf -- "$stage"' EXIT
prefix="$stage/RevPad"
cmake --install "$build" --prefix "$prefix"
engine="$prefix/libexec/revpad/cppcheck"
install -Dm644 "$repo/LICENSE" "$prefix/share/doc/revpad/LICENSE"
"$engine/cppcheck" --version
tar -czf "$stage/RevPad-Linux.tar.gz" -C "$stage" RevPad
mv "$stage/RevPad-Linux.tar.gz" "$build/RevPad-Linux.tar.gz"
