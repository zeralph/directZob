#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
target=${1:-Release}

case "$target" in
   Debug|Release)
       ;;
   Clean)
       rm -rf "$script_dir/build"
       echo "Cleaned build dir"
       exit 0
       ;;
   *)
       echo "Usage: $0 [Debug|Release|Clean]" >&2
       exit 2
       ;;
esac

export SDKROOT="${SDKROOT:-$(xcrun --sdk macosx --show-sdk-path)}"

cd "$script_dir"
echo "Building target $target"
gyp DirectZob.gyp --depth=. --generator-output=./build/ --format=make
sed -i '' -e '1s|^#!/usr/bin/env python$|#!/usr/bin/env python3|' \
    ./build/gyp-mac-tool ./build/gyp-mac-tool-e
make -C ./build DirectZobExe BUILDTYPE="$target" -j 4
echo "Built ./build/out/$target/DirectZobExe"