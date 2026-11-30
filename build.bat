@echo off
rem Build GfxLimiter.asi with Visual Studio / Build Tools (x64 Release).
rem Run from an "x64 Native Tools Command Prompt for VS".
setlocal
cmake -S "%~dp0" -B "%~dp0build-msvc" -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build "%~dp0build-msvc" --config Release || exit /b 1
cmake --install "%~dp0build-msvc" --config Release --prefix "%~dp0release\GTAV" || exit /b 1
echo.
echo Done. Copy the contents of release\GTAV into your GTA V folder.
