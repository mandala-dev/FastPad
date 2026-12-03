#!/usr/bin/env bash
# Package the configured Linux build together with the Windows release's Cppcheck engine.
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "${1:-"$repo/build/linux"}" && pwd)
revision=a436ca35ed1887bee789765122b65ed2d7a7e045
source_dir="$build/review-engine-source"
if [[ ! -d "$source_dir" ]]; then
    git clone --quiet --depth 1 --branch 2.22.0 https://github.com/cppcheck-opensource/cppcheck.git "$source_dir"
fi
if [[ $(git -C "$source_dir" rev-parse HEAD) != "$revision" ]] || [[ -n $(git -C "$source_dir" status --porcelain) ]]; then
    echo "Expected a clean checkout of Cppcheck $revision in $source_dir" >&2
    exit 1
fi
cmake -S "$source_dir" -B "$build/review-engine" -G Ninja -DCMAKE_BUILD_TYPE=Release -DUSE_MATCHCOMPILER=OFF -DDISABLE_DMAKE=ON
cmake --build "$build/review-engine" --target cppcheck --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
stage=$(mktemp -d "$build/package.XXXXXX")
trap 'rm -rf -- "$stage"' EXIT
prefix="$stage/RevPad"
cmake --install "$build" --prefix "$prefix"
engine="$prefix/libexec/revpad/cppcheck"
install -Dm755 "$build/review-engine/bin/cppcheck" "$engine/cppcheck"
install -Dm644 "$source_dir/cfg/std.cfg" "$engine/cfg/std.cfg"
install -m644 "$source_dir/COPYING" "$engine/"
{
    echo "Cppcheck 2.22.0 — https://github.com/cppcheck-opensource/cppcheck/tree/$revision"
    for library in simplecpp tinyxml2 picojson; do
        echo "$library"
        cat "$source_dir/externals/$library/LICENSE"
    done
} > "$engine/NOTICES.txt"
install -Dm644 "$repo/LICENSE" "$prefix/share/doc/revpad/LICENSE"
"$engine/cppcheck" --version
tar -czf "$stage/RevPad-Linux.tar.gz" -C "$stage" RevPad
mv "$stage/RevPad-Linux.tar.gz" "$build/RevPad-Linux.tar.gz"
