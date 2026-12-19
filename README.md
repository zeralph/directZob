Macos Editor : [![Macos Editor](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_macos_Editor-Build?branchName=cmake_transition)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=cmake_transition)

Linux Editor : [![Linux Editor](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_linux_Editor-Build?branchName=cmake_transition)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=cmake_transition)

Windows Editor : [![Windows Editor](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_windows_Editor-Build?branchName=cmake_transition)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=cmake_transition)

Macos : [![Macos](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_macos_Build?branchName=cmake_transition)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=cmake_transition)

Linux : [![Linux](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_linux_Build?branchName=cmake_transition)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=cmake_transition)

Windows : [![Windows](https://dev.azure.com/zeralph/DirectZob/_apis/build/status/azure_windows_Build?branchName=cmake_transition)](https://dev.azure.com/zeralph/DirectZob/_build/latest?definitionId=6&branchName=cmake_transition)


# directZob

A software 3D engine and wxWidgets editor.

## CMake build

The CMake build targets macOS arm64, Linux x86_64 and Windows x64. It has been
built and launched on macOS arm64. A Linux build and application launch have
been reported successful, as has the test suite. Current validation focuses on
macOS and Linux; Windows is not being validated. FBX support is disabled: FBX
meshes are not loaded and the FBX unit test is skipped.

Run the commands below from the repository root unless stated otherwise. The
repository contains the native ReactPhysics3D, Gainput, Optick, PhysFS and
tinygltf libraries used by CMake. Their architecture and ABI must match the
target compiler and platform.

### Common requirements and options

- CMake 3.18 or later and a C++17 compiler.
- wxWidgets 3.2 or later, including its `core`, `base`, `xrc`, `richtext`, `html` and `xml`
  components, to build the editor.
- Google Test 1.10 or later to build the optional tests.

The editor is enabled by default. Configure with
`-DDIRECTZOB_BUILD_EDITOR=OFF` to build the engine and application without
wxWidgets. Tests are disabled by default; enable them with
`-DDIRECTZOB_BUILD_TESTS=ON`.
On macOS, `-DDIRECTZOB_MACOS_METAL=ON` selects MiniFB's Metal presentation
backend instead of Cocoa. The engine's rendering remains CPU-based.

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

### Build and car scene scripts

The scripts can be run from any working directory. They accept `Release`
(the default), `Debug`, or `Clean`; `Clean` runs CMake's clean target only for
the corresponding app, editor, or Metal build, in both configurations. It
does not delete the build directories or other local dependencies.

```sh
# macOS
./buildMacos.sh Release
./buildEditorMacos.sh Release
./carTestMacos.sh Release
./buildMacosMetal.sh Release
./carTestMacos.sh Release Metal
./testMacos.sh

# Linux
./buildLinux.sh Release
./buildEditorLinux.sh Release
./carTestLinux.sh Release
```

For the editor, ensure `wx-config` is on `PATH` or set `WX_CONFIG` to its
absolute path. `testMacos.sh` forwards its arguments to Google Test and uses
`build/gtest` if present.

```bat
rem Windows, with Visual Studio 2022 and x64 C++ tools installed
buildWindows.bat Release
buildEditorWindows.bat Release
carTestWindows.bat Release
```

On Windows, set `wxWidgets_ROOT_DIR` to the wxWidgets installation if it is not
discovered automatically; set `wxWidgets_LIB_DIR` as well if its libraries
are not in the usual location. The scripts use the Visual Studio 2022 x64
generator. Build artifacts go under `build/cmake-app-<configuration>`,
`build/cmake-editor-<configuration>`, or `build/cmake-metal-<configuration>`;
Windows executables are additionally inside the configuration subdirectory.
The car scripts launch the same `_carTest.dzs` scene at 960x540.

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

When both the editor and tests are enabled, CTest also runs the wxWidgets
Play/Pause/Stop integration test. It needs a graphical display; on headless
Linux, run CTest under `xvfb-run -a`.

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
during the build. On the tested Mac, 42 tests passed and the FBX test was
skipped; the car scene and editor were displayed.

### Linux x86_64

These steps target a 64-bit x86 Linux system using Debian or Ubuntu packages.
The build, application launch and test suite have been reported successful on
Linux. Use a graphical session with an X11 display to run the application and
editor; an XWayland display may also work.

1. Install Git, the C++ toolchain, CMake and the development dependencies.
   The package names below apply to Debian/Ubuntu releases that provide
   wxWidgets 3.2:

```sh
sudo apt update
sudo apt install git build-essential cmake libx11-dev libxml2-dev zlib1g-dev \
  libwxgtk3.2-dev libgtest-dev
```

   Check that the architecture is `x86_64`, CMake is at least 3.18 and
   wxWidgets is at least 3.2:

```sh
uname -m
cmake --version
wx-config --version
```

2. Obtain the project and enter its root directory. For a fresh clone of the
   CMake transition branch:

```sh
git clone --branch cmake_transition https://github.com/zeralph/directZob.git
cd directZob
```

   If you already have the repository, enter its root and switch to the branch
   containing the CMake files instead. All the remaining commands assume this
   root as the current directory.

3. Create a separate build directory and configure a Release build with the
   editor and unit tests enabled:

```sh
mkdir -p build/cmake-release
cmake -S . -B build/cmake-release -DCMAKE_BUILD_TYPE=Release \
  -DDIRECTZOB_BUILD_EDITOR=ON -DDIRECTZOB_BUILD_TESTS=ON
```

   `-S .` selects the project root and `-B build/cmake-release` selects the
   build directory. CMake also creates the build directory if it is missing.
   The bundled native libraries must be compatible with the Linux x86_64
   compiler and ABI in use. With GCC on Linux, CMake enables GNU C++17
   extensions required by the bundled Optick headers.

   If CMake cannot find wxWidgets, append
   `-DwxWidgets_CONFIG_EXECUTABLE=/path/to/wx-config`. If it cannot find
   Google Test, append `-DCMAKE_PREFIX_PATH=/path/to/gtest`. If your
   distribution's Google Test package does not provide usable libraries,
   build and install them using the
   [Google Test build instructions](https://github.com/google/googletest/blob/main/googletest/README.md)
   and point `CMAKE_PREFIX_PATH` to the installation.

4. Compile the engine, application, editor and tests:

```sh
cmake --build build/cmake-release --parallel
```

   Run the same command after changing source files to rebuild. To limit
   parallel jobs, replace `--parallel` with, for example, `--parallel 4`.

5. Run the tests:

```sh
cmake -E chdir build/cmake-release ctest --output-on-failure
```

   CTest runs the test executable from the repository root to locate its
   fixtures. The FBX test is skipped because FBX support is disabled.

6. Launch the car scene and the wxWidgets editor from the repository root:

```sh
./build/cmake-release/DirectZobExe --scene ./resources/_carTest.dzs --width 960 --height 540
./build/cmake-release/DirectZobEditor
```

To build only the engine and application without the editor or tests, configure
a separate directory with `-DDIRECTZOB_BUILD_EDITOR=OFF` and
`-DDIRECTZOB_BUILD_TESTS=OFF`, then build that directory as above.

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

## Azure Pipelines

The CMake pipelines are configured to run on every push to `cmake_transition`,
without batching pushes. Pull request triggers are disabled. Azure DevOps
trigger settings must not override the YAML configuration.

| Platform | Engine pipeline | wxWidgets editor pipeline |
| --- | --- | --- |
| Linux | [`azure_build_linux.yml`](azure_build_linux.yml) | [`azure_build_linux_editor.yml`](azure_build_linux_editor.yml) |
| macOS | [`azure_build_macos.yml`](azure_build_macos.yml) | [`azure_build_macos_editor.yml`](azure_build_macos_editor.yml) |
| Windows | [`azure_build_windows.yml`](azure_build_windows.yml) | [`azure-pipelines.yml`](azure-pipelines.yml), used by `azure_windows_Editor-Build` |

The Linux and macOS engine pipelines also build the application, run Google
Tests and publish their results. Windows builds the engine only; its tests are
outside the current validation scope. The editor pipelines build the editor and
its engine dependencies without running tests. The former C# editor pipeline
has been replaced by the Windows wxWidgets editor pipeline.

The [Linux editor](https://dev.azure.com/zeralph/DirectZob/_build?definitionId=9)
and [macOS editor](https://dev.azure.com/zeralph/DirectZob/_build?definitionId=10)
pipeline definitions point to their respective YAML files. Their builds still
need validation on Azure.

The macOS pipelines require a self-hosted Apple Silicon agent in an Azure
DevOps pool named `directzob-macos-arm64`. Create and authorize this pool for
the pipeline, then register an ARM64 macOS agent as described in the
[Azure agent documentation](https://learn.microsoft.com/en-us/azure/devops/pipelines/agents/osx-agent).
Install the Xcode Command Line Tools and the Homebrew `cmake`, `wxwidgets` and
`googletest` packages for the agent user before running both pipelines. The
jobs check their prerequisites but do not install them on the agent. Until an
agent is available, validate macOS locally. Only run trusted code on a
self-hosted agent.
