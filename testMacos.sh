#!/bin/sh
set -eu
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
build_dir="$script_dir/build/cmake-test-Release"
if [ -d "$script_dir/build/gtest" ]; then
    CMAKE_PREFIX_PATH="$script_dir/build/gtest${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}" \
    cmake -S "$script_dir" -B "$build_dir" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
        -DDIRECTZOB_BUILD_EDITOR=OFF -DDIRECTZOB_BUILD_TESTS=ON \
        -DDIRECTZOB_MACOS_METAL=OFF
else
    cmake -S "$script_dir" -B "$build_dir" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
        -DDIRECTZOB_BUILD_EDITOR=OFF -DDIRECTZOB_BUILD_TESTS=ON \
        -DDIRECTZOB_MACOS_METAL=OFF
fi
cmake --build "$build_dir" --config Release --target DirectZobEngine_unittests --parallel 4
cd "$script_dir"
exec "$build_dir/DirectZobEngine_unittests" "$@"
