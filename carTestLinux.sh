#!/bin/sh
set -eu
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
target=${1:-Release}
case "$target" in Debug|Release) ;; *) echo "Usage: $0 [Debug|Release]" >&2; exit 2 ;; esac
if [ "$#" -gt 1 ]; then echo "Usage: $0 [Debug|Release]" >&2; exit 2; fi
executable="$script_dir/build/cmake-app-$target/DirectZobExe"
if [ ! -x "$executable" ]; then
    echo "Executable not found: $executable; build it first with buildLinux.sh $target." >&2
    exit 1
fi
cd "$script_dir"
exec "$executable" --scene ./resources/_carTest.dzs --width 960 --height 540
