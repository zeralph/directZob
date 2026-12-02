@echo off
setlocal
if not "%~2"=="" (
    echo Usage: %~nx0 [Debug^|Release] 1>&2
    exit /b 2
)
set "config=%~1"
if not defined config set "config=Release"
if /I not "%config%"=="Debug" if /I not "%config%"=="Release" (
    echo Usage: %~nx0 [Debug^|Release] 1>&2
    exit /b 2
)
if /I "%config%"=="Debug" set "config=Debug"
if /I "%config%"=="Release" set "config=Release"
call "%~dp0buildWindows.bat" "%config%"
if errorlevel 1 exit /b 1
pushd "%~dp0"
if errorlevel 1 exit /b 1
"%~dp0build\cmake-app-%config%\%config%\DirectZobExe.exe" --scene .\resources\carTest.dzs --bench
set "result=%errorlevel%"
popd
exit /b %result%
