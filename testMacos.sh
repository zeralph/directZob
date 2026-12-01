#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$script_dir"

if [ -d "$script_dir/build/gtest/lib/pkgconfig" ]; then
    export PKG_CONFIG_PATH="$script_dir/build/gtest/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
fi
if ! command -v pkg-config >/dev/null 2>&1 || ! pkg-config --atleast-version=1.10 gtest; then
    echo "Google Test >= 1.10 and pkg-config are required; see README.md." >&2
    exit 1
fi
gtest_lib_dir=$(pkg-config --variable=libdir gtest)
if [ ! -f "$gtest_lib_dir/libgtest.a" ]; then
    echo "Static Google Test library not found in $gtest_lib_dir; see README.md." >&2
    exit 1
fi

export SDKROOT="${SDKROOT:-$(xcrun --sdk macosx --show-sdk-path)}"
gyp DirectZob.gyp --depth=. --generator-output=./build/ --format=make \
    -Dbuild_tests=1 \
    "-Dgtest_include_dir=$(pkg-config --variable=includedir gtest)" \
    "-Dgtest_lib_dir=$gtest_lib_dir"
sed -i '' -e '1s|^#!/usr/bin/env python$|#!/usr/bin/env python3|' \
    ./build/gyp-mac-tool ./build/gyp-mac-tool-e
make -C ./build DirectZobEngine_unittests BUILDTYPE=Release -j 4
exec ./build/out/Release/DirectZobEngine_unittests "$@"
