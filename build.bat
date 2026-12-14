@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [-] Failed to initialize MSVC x64 environment
    exit /b 1
)
if not exist "%~dp0build" mkdir "%~dp0build"
cl /nologo /std:c++20 /O2 /W4 /EHsc /LD "%~dp0src\version_main.cpp" /Fe:"%~dp0build\version.dll" /Fo:"%~dp0build\version_main.obj" user32.lib /link /DEF:"%~dp0src\version_proxy.def"
if errorlevel 1 exit /b 1
echo [+] Built: %~dp0build\version.dll
