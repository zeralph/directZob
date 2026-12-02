@echo off
call "%~dp0scripts\build-cmake.bat" editor %*
exit /b %errorlevel%
