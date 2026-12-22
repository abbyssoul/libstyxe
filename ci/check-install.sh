#!/usr/bin/env bash
# Build both README consumers outside the source and installation trees.
set -euo pipefail
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
./configure --help >/dev/null
if ./configure --unknown-option 2>/dev/null; then exit 1; fi
./configure --enable-profile --disable-profile --enable-pkgconfig --disable-pkgconfig
if grep -Eq '^(profile =|PKG_CONFIG = ON)' Makefile; then exit 1; fi
./configure --enable-pkgconfig --prefix="$work/stage"
make install CONAN_FLAGS="-g PkgConfigDeps ${CONAN_FLAGS:-}"
mv "$work/stage" "$work/moved"
deps="$PWD/build/Release/generators"
export PKG_CONFIG_PATH="$work/moved/lib/pkgconfig:$deps"
version=$(conan inspect . --format=json | python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])')
test "$(pkg-config --modversion libstyxe)" = "$version"
# shellcheck disable=SC2046
c++ -std=c++17 test_package/example.cpp $(pkg-config --cflags --libs --static libstyxe) -o "$work/check-version"
"$work/check-version" "$version"
# shellcheck disable=SC2016
sed -n '/^```cpp$/,/^```$/p' README.md | sed '1d;$d' > "$work/example.cpp"
# shellcheck disable=SC2016
sed -n '/^```cmake$/,/^```$/p' README.md | sed '1d;$d' > "$work/CMakeLists.txt"
cd "$work"
# shellcheck disable=SC2046
c++ -std=c++17 example.cpp $(pkg-config --cflags --libs --static libstyxe) -o example
./example
cmake -S . -B consumer -DCMAKE_PREFIX_PATH="$work/moved;$deps" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=14
cmake --build consumer
./consumer/example
