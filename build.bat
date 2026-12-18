@echo off
rem build.bat         builds the widget demo and starts it
rem build.bat only    just builds it
rem build.bat test    builds and runs the tests
rem Needs CMake, Ninja and MinGW-w64 gcc on PATH (Qt's copy of MinGW is used if it is there).
setlocal
set "ROOT=%~dp0."
if exist "C:\Qt\Tools\mingw1310_64\bin\gcc.exe" set "PATH=C:\Qt\Tools\mingw1310_64\bin;%PATH%"
set "OUT=%ROOT%\build\release"
if exist "%OUT%\CMakeCache.txt" goto build
cmake -S "%ROOT%" -B "%OUT%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc
if errorlevel 1 exit /b 1
:build
if /i "%~1"=="test" goto test
cmake --build "%OUT%" --target imui_demo
if errorlevel 1 (
    echo If the demo is still open, close it and try again.
    exit /b 1
)
if /i not "%~1"=="only" start "" "%ROOT%\bin\imui_demo.exe"
exit /b 0
:test
cmake --build "%OUT%" --target t_imui
if errorlevel 1 exit /b 1
ctest --test-dir "%OUT%" --output-on-failure
exit /b %ERRORLEVEL%
