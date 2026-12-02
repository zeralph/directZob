@echo off
setlocal
for %%I in ("%~dp0..") do set "root=%%~fI"
set "mode=%~1"
set "config=%~2"
if not defined config set "config=Release"
if not "%~3"=="" goto usage

if /I "%mode%"=="app" (
    set "build_target=DirectZobExe"
    set "editor=OFF"
) else if /I "%mode%"=="editor" (
    set "build_target=DirectZobEditor"
    set "editor=ON"
) else (
    goto usage
)

if /I "%config%"=="Clean" goto clean
if /I not "%config%"=="Debug" if /I not "%config%"=="Release" goto usage
if /I "%config%"=="Debug" set "config=Debug"
if /I "%config%"=="Release" set "config=Release"
set "build_dir=%root%\build\cmake-%mode%-%config%"

if defined wxWidgets_LIB_DIR (
    cmake -S "%root%" -B "%build_dir%" -G "Visual Studio 17 2022" -A x64 "-DDIRECTZOB_BUILD_EDITOR=%editor%" -DDIRECTZOB_BUILD_TESTS=OFF -DDIRECTZOB_MACOS_METAL=OFF "-DwxWidgets_LIB_DIR=%wxWidgets_LIB_DIR%"
) else (
    cmake -S "%root%" -B "%build_dir%" -G "Visual Studio 17 2022" -A x64 "-DDIRECTZOB_BUILD_EDITOR=%editor%" -DDIRECTZOB_BUILD_TESTS=OFF -DDIRECTZOB_MACOS_METAL=OFF
)
if errorlevel 1 exit /b 1
cmake --build "%build_dir%" --config "%config%" --target "%build_target%" --parallel 4
if errorlevel 1 exit /b 1
echo Built %build_dir%\%config%\%build_target%.exe
exit /b 0

:clean
for %%C in (Debug Release) do (
    if exist "%root%\build\cmake-%mode%-%%C\CMakeCache.txt" (
        cmake --build "%root%\build\cmake-%mode%-%%C" --config %%C --target clean
        if errorlevel 1 exit /b 1
    )
)
echo Cleaned configured %mode% build outputs.
exit /b 0

:usage
echo Usage: %~nx0 app^|editor [Debug^|Release^|Clean] 1>&2
exit /b 2
