# directZob

A software 3D engine and wxWidgets editor.

## CMake build

The CMake build targets macOS arm64, Linux x86_64 and Windows x64. It has been
built and launched on macOS arm64; the Linux and Windows instructions below
still need validation. FBX support is disabled: FBX meshes are not loaded and
the FBX unit test is skipped.

Run the commands below from the repository root unless stated otherwise. The
repository contains the native ReactPhysics3D, Gainput, Optick, PhysFS and
tinygltf libraries used by CMake. Their architecture and ABI must match the
target compiler and platform.

### Common requirements and options

- CMake 3.18 or later and a C++17 compiler.
- wxWidgets 3.2 or later, including its `core`, `base`, `xrc` and `richtext`
  components, to build the editor.
- Google Test 1.10 or later to build the optional tests.

The editor is enabled by default. Configure with
`-DDIRECTZOB_BUILD_EDITOR=OFF` to build the engine and application without
wxWidgets. Tests are disabled by default; enable them with
`-DDIRECTZOB_BUILD_TESTS=ON`.

The examples build Release. For a single-configuration generator such as Unix
Makefiles, use a separate build directory and set `-DCMAKE_BUILD_TYPE=Debug`
to build Debug. For Visual Studio, select `--config Debug` in both the build
and CTest commands and provide matching Debug dependencies. Debug has not yet
been validated on these platforms; on Windows, the current CMake configuration
links the bundled Release ReactPhysics3D library even for Debug.

CTest runs the test executable from the repository root so it can find the
fixtures. For detailed output, run
`cmake -E chdir <build-directory> ctest -V`; with Visual Studio also pass
`-C Release` or `-C Debug`.

### macOS arm64

Install Xcode or the Xcode Command Line Tools, CMake, wxWidgets and Google Test.
For example, if Homebrew supports your macOS version:

```sh
xcode-select --install
brew install cmake wxwidgets googletest
```

Configure, build and test:

```sh
cmake -S . -B build/cmake-release -DCMAKE_BUILD_TYPE=Release \
  -DDIRECTZOB_BUILD_TESTS=ON
cmake --build build/cmake-release --parallel
cmake -E chdir build/cmake-release ctest --output-on-failure
```

If `wx-config` is not on `PATH`, add
`-DwxWidgets_CONFIG_EXECUTABLE=/path/to/wx-config` to the configure command.
If Google Test is installed outside CMake's search paths, add
`-DCMAKE_PREFIX_PATH=/path/to/gtest`. For example, an installation under
`build/gtest` can be selected with `-DCMAKE_PREFIX_PATH="$PWD/build/gtest"`.
CMake defaults to a macOS 15.0 deployment target; it can be overridden with
`-DCMAKE_OSX_DEPLOYMENT_TARGET=<version>`, subject to dependency compatibility.

If Google Test is unavailable as a package, an alternative is to build it
locally (requires Git):

```sh
git clone --branch v1.18.0 --depth 1 https://github.com/google/googletest.git build/googletest-source
cmake -S build/googletest-source -B build/googletest-build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_INSTALL_PREFIX="$PWD/build/gtest" -DBUILD_GMOCK=OFF
cmake --build build/googletest-build --parallel
cmake --install build/googletest-build
```

Then configure directZob with `-DCMAKE_PREFIX_PATH="$PWD/build/gtest"`.

Launch the applications from the repository root:

```sh
./build/cmake-release/DirectZobExe --scene ./resources/_carTest.dzs --width 960 --height 540
./build/cmake-release/DirectZobEditor
```

The editor may depend on dynamic wxWidgets libraries at the location used
during the build. On the tested Mac, 14 tests passed and the FBX test was
skipped; the car scene and editor were displayed.

### Linux x86_64

Install a C++ toolchain, CMake, X11, libxml2, zlib, wxWidgets and Google Test
development packages. For example, on a Debian/Ubuntu release that provides
wxWidgets 3.2:

```sh
sudo apt update
sudo apt install build-essential cmake libx11-dev libxml2-dev zlib1g-dev \
  libwxgtk3.2-dev libgtest-dev
```

The application requires a graphical session with an X11 display; on Wayland,
an XWayland display may be used. Configure, build and test:

```sh
cmake -S . -B build/cmake-release -DCMAKE_BUILD_TYPE=Release \
  -DDIRECTZOB_BUILD_TESTS=ON
cmake --build build/cmake-release --parallel
cmake -E chdir build/cmake-release ctest --output-on-failure
```

If needed, specify `-DwxWidgets_CONFIG_EXECUTABLE=/path/to/wx-config` and/or
`-DCMAKE_PREFIX_PATH=/path/to/gtest` when configuring. If your distribution's
Google Test package does not provide usable libraries, build and install them
using the [Google Test build instructions](https://github.com/google/googletest/blob/main/googletest/README.md)
and point `CMAKE_PREFIX_PATH` to the installation.

Launch from the repository root:

```sh
./build/cmake-release/DirectZobExe --scene ./resources/_carTest.dzs --width 960 --height 540
./build/cmake-release/DirectZobEditor
```

### Windows x64

Install Visual Studio 2022 or its Build Tools with **Desktop development with
C++**, the Windows SDK and CMake. Use an x64 MSVC toolchain; the bundled Windows
libraries are not configured for MinGW or ARM64.

Install or build wxWidgets 3.2 or later for x64 with the same MSVC toolset and
runtime as the application. For example, with the complete wxWidgets 3.2.6
source distribution, open an **x64 Native Tools Command Prompt for VS 2022**
and build its Release static libraries:

```bat
cd /d C:\wxWidgets-3.2.6\build\msw
nmake /f makefile.vc BUILD=release TARGET_CPU=X64
```

This example expects the wxWidgets sources at `C:\wxWidgets-3.2.6` and the
resulting libraries under `lib\vc_x64_lib`. Adjust the paths below for your
installation. Alternatively, use compatible prebuilt wxWidgets libraries.

Install Google Test for x64 MSVC. For example, in PowerShell from the directZob
repository root, build a local Release installation:

```powershell
git clone --branch v1.18.0 --depth 1 https://github.com/google/googletest.git build/gtest-source
cmake -S build/gtest-source -B build/gtest-build -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_INSTALL_PREFIX="$PWD/build/gtest" -DBUILD_GMOCK=OFF -Dgtest_force_shared_crt=ON
cmake --build build/gtest-build --config Release --parallel
cmake --install build/gtest-build --config Release
```

Configure directZob from PowerShell, using your wxWidgets and Google Test
paths. The example uses Visual Studio 2022 and the local Google Test install:

```powershell
cmake -S . -B build/cmake-release -G "Visual Studio 17 2022" -A x64 `
  -DDIRECTZOB_BUILD_TESTS=ON `
  -DwxWidgets_ROOT_DIR=C:/wxWidgets-3.2.6 `
  -DwxWidgets_LIB_DIR=C:/wxWidgets-3.2.6/lib/vc_x64_lib `
  -DCMAKE_PREFIX_PATH="$PWD/build/gtest"
cmake --build build/cmake-release --config Release --parallel
cmake -E chdir build/cmake-release ctest -C Release --output-on-failure
```

Launch from the repository root:

```powershell
.\build\cmake-release\Release\DirectZobExe.exe --scene .\resources\_carTest.dzs --width 960 --height 540
.\build\cmake-release\Release\DirectZobEditor.exe
```

CMake copies the bundled Gainput, Optick and PhysFS DLLs next to each built
executable. If wxWidgets or Google Test uses DLLs, their runtime DLLs must
also be available to Windows, for example on `PATH`. Use a matching Release
or Debug build of each dependency.
