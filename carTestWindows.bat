@echo off
setlocal
set "config=%~1"
if not defined config set "config=Release"
if not "%~2"=="" goto usage
if /I not "%config%"=="Debug" if /I not "%config%"=="Release" goto usage
if /I "%config%"=="Debug" set "config=Debug"
if /I "%config%"=="Release" set "config=Release"
set "exe=%~dp0build\cmake-app-%config%\%config%\DirectZobExe.exe"
if not exist "%exe%" (
    echo Executable not found: %exe% 1>&2
    echo Build it first with buildWindows.bat %config%. 1>&2
    exit /b 1
)
pushd "%~dp0"
if errorlevel 1 exit /b 1
"%exe%" --scene .\resources\_carTest.dzs --width 960 --height 540
set "result=%errorlevel%"
popd
exit /b %result%

:usage
echo Usage: %~nx0 [Debug^|Release] 1>&2
exit /b 2
