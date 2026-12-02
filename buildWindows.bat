@echo off
call "%~dp0scripts\build-cmake.bat" app %*
exit /b %errorlevel%
