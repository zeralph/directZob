#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
target=${1:-Release}
executable="$script_dir/build/out/$target/DirectZobExe"

case "$target" in
    Debug|Release)
        ;;
    *)
        echo "Usage: $0 [Debug|Release]" >&2
        exit 2
        ;;
esac

if [ ! -x "$executable" ]; then
    echo "Executable not found: $executable" >&2
    echo "Build it first with: $script_dir/buildMacos.sh $target" >&2
    exit 1
fi

echo "*** CAR TEST ***"
cd "$script_dir"
exec "$executable" --scene ./resources/_carTest.dzs --width 960 --height 540