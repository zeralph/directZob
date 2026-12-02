#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mode=${1:?Missing build mode}
target=${2:-Release}

if [ "$#" -gt 2 ]; then
    echo "Usage: $0 app|editor|metal [Debug|Release|Clean]" >&2
    exit 2
fi

case "$mode" in
    app)    name=app;   build_target=DirectZobExe;    editor=OFF; metal=OFF ;;
    editor) name=editor; build_target=DirectZobEditor; editor=ON;  metal=OFF ;;
    metal)  name=metal; build_target=DirectZobExe;    editor=OFF; metal=ON ;;
    *) echo "Invalid build mode: $mode" >&2; exit 2 ;;
esac

case "$target" in
    Debug|Release) ;;
    Clean)
        for config in Debug Release; do
            build_dir="$script_dir/build/cmake-$name-$config"
            if [ -f "$build_dir/CMakeCache.txt" ]; then
                cmake --build "$build_dir" --config "$config" --target clean
            fi
        done
        echo "Cleaned configured $name build outputs."
        exit 0
        ;;
    *) echo "Usage: $0 app|editor|metal [Debug|Release|Clean]" >&2; exit 2 ;;
esac

build_dir="$script_dir/build/cmake-$name-$target"
cmake -S "$script_dir" -B "$build_dir" -G "Unix Makefiles" \
    "-DCMAKE_BUILD_TYPE=$target" \
    "-DDIRECTZOB_BUILD_EDITOR=$editor" \
    -DDIRECTZOB_BUILD_TESTS=OFF \
    "-DDIRECTZOB_MACOS_METAL=$metal"
cmake --build "$build_dir" --config "$target" --target "$build_target" --parallel 4
echo "Built $build_dir/$build_target"
