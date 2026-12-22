#!/usr/bin/env bash
set -euo pipefail

# Keep the instrumented build separate from the usual GCC and standalone builds.
export CC=${CC:-clang} CXX=${CXX:-clang++}
seconds=${1:-600}
[[ $seconds =~ ^[1-9][0-9]*$ ]] || { echo "Expected a positive time limit in seconds" >&2; exit 2; }

out=build/fuzz
build="$out/build/Release"
bash ci/export-deps.sh
conan install . -of "$out" --build=missing -s compiler.cppstd=17 -s build_type=Release \
    -c tools.build:skip_test=True
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=generators/conan_toolchain.cmake -DSTYXE_FUZZING=ON -DSTYXE_BUILD_TESTS=OFF
cmake --build "$build" --target 9p-corpus 9p-fuzz-parser

mkdir -p "$out/corpus" "$out/failures"
for version in 9P2000 9P2000.u 9P2000.e 9P2000.L; do
    mkdir -p "$out/seeds/$version"
    "$build/bin/9p-corpus" "$out/seeds/$version" "$version"
done

"$build/bin/9p-fuzz-parser" -max_total_time="$seconds" -timeout=10 -max_len=8192 \
    -artifact_prefix="$out/failures/" -print_final_stats=1 "$out/corpus" "$out"/seeds/*
