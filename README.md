# directZob
A full software 3D engine

Windows : [![Windows](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_windows_build?branchName=master)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=master) Linux : [![Build Status](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_linux_build?branchName=master)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=5&branchName=master) MacOs: [![Build Status](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_macos_build?branchName=master)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=3&branchName=master)

## Requirements

### CMake build (in progress)

CMake 3.18 or later and a C++17 compiler are required. The initial CMake
configuration uses the native libraries in `dependencies/`; it has been built
on macOS arm64, but Linux x86_64 and Windows x64 have not yet been validated.
FBX support is disabled in this configuration. Gyp and its existing scripts
remain available during the transition.

On macOS, with wxWidgets 3.2 and Google Test 1.10 or later installed:

```sh
cmake -S . -B build/cmake-release -DCMAKE_BUILD_TYPE=Release \
  -DDIRECTZOB_BUILD_TESTS=ON
cmake --build build/cmake-release --parallel
ctest --test-dir build/cmake-release --output-on-failure
```

If `wx-config` is not on `PATH`, add
`-DwxWidgets_CONFIG_EXECUTABLE=/path/to/wx-config` to the configure command.
For a nonstandard Google Test installation, use
`-DCMAKE_PREFIX_PATH=/path/to/gtest`; the local installation described below
can be selected with `-DCMAKE_PREFIX_PATH="$PWD/build/gtest"`.

The editor is enabled by default; set `-DDIRECTZOB_BUILD_EDITOR=OFF` to build
without wxWidgets. Tests are optional and default to off. From the repository
root, the resulting applications can be launched with:

```sh
./build/cmake-release/DirectZobExe --scene ./resources/_carTest.dzs --width 960 --height 540
./build/cmake-release/DirectZobEditor
```

CTest runs the tests from the repository root to locate their fixtures. The
FBX test is skipped when FBX support is disabled. The editor may depend on
the dynamic wxWidgets libraries from the installation used at build time.
The CMake-built applications have been visually checked on one macOS arm64
machine; equivalent checks are still needed on Linux and Windows.

### gyp build system

To build the engine solution, you will need to have gyp installed on your machine.
gyp can be found as packages for linux distributions, otherwise it can be installed with pip.

Make sure that you installed python v3, and pip, maybe through the official install :
https://pip.pypa.io/en/stable/installing/

For some reason, the gyp package in pip repository may not want to install. Installing the latest version can be done manually with the command :
pip install git+https://chromium.googlesource.com/external/gyp


### Windows

On windows, vs2017 or the "Build Tools for Visual Studio 2017 (version 15.0)" aka MsBuild, and the windows SDK are required to compile the project. Downloads are available here :
https://my.visualstudio.com/Downloads?q=Visual%20Studio%202017

### Linux

On linux, compilation is supported with gcc 7.5. The following additional packages are needed : libx11-dev, libxml2-dev

### macOS

From the repository directory, build and run the car test with:

```sh
./buildMacos.sh Release
./carTestMacos.sh
```

Use `Debug` instead of `Release` to build or run the debug configuration. The
executable is generated at `build/out/<configuration>/DirectZobExe`.
`./buildMacos.sh Clean` removes the generated `build` directory.

#### macOS unit tests

The tests require `pkg-config` and Google Test 1.10 or later with its static
library. For example, install them with `brew install pkgconf googletest`.
Then run:

```sh
./testMacos.sh
./testMacos.sh --gtest_filter=ZobObject.*
```

The script builds the Release test executable and runs it from the repository
root, so the existing scene and mesh fixtures can be found. Google Test options
are forwarded to the executable. The FBX test is skipped on macOS while FBX
support is disabled.

If Homebrew cannot install Google Test on your macOS version, build it locally:

```sh
mkdir -p build/gtest-source
curl -fL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz -o build/gtest-source/googletest.tar.gz
echo "6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5  build/gtest-source/googletest.tar.gz" | shasum -a 256 -c -
tar -xzf build/gtest-source/googletest.tar.gz -C build/gtest-source
cmake -S build/gtest-source/googletest-1.18.0 -B build/gtest-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_INSTALL_PREFIX="$PWD/build/gtest" -DBUILD_GMOCK=OFF
cmake --build build/gtest-build
cmake --install build/gtest-build
```

`testMacos.sh` detects this local installation automatically. Cleaning the build
directory removes it.

## Gyp documentation

VC++ compiler flags:
https://github.com/chromium/gyp/blob/master/pylib/gyp/MSVSSettings_test.py


