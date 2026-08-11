@echo off
REM ============================================================
REM TouchGFX Simulator Build Script
REM Uses TouchGFX bundled 32-bit MinGW toolchain and Ruby
REM ============================================================

setlocal

set TOUCHGFX_ENV=d:\TouchGFX\4.25.0\env
set TOUCHGFX_SDK=%~dp0..\Middlewares\ST\touchgfx
set MAKE=%TOUCHGFX_ENV%\MinGW\msys\1.0\bin\make.exe
set RUBY=%TOUCHGFX_ENV%\MinGW\msys\1.0\Ruby30-x64\bin\ruby.exe
set GPP=%TOUCHGFX_ENV%\MinGW\bin\g++.exe
set IMAGECONVERT=%TOUCHGFX_SDK%\framework\tools\imageconvert\build\win\imageconvert.out
set TEXTCONVERT=%TOUCHGFX_SDK%\framework\tools\textconvert\main.rb
set VIDEOCONVERT=%TOUCHGFX_SDK%\framework\tools\videoconvert\videoconvert.rb
set FONTCONVERT=%TOUCHGFX_SDK%\framework\tools\fontconvert\build\win\fontconvert.out

cd /d "%~dp0"

if "%1"=="clean" (
    echo === Cleaning build ===
    "%MAKE%" -f generated/simulator/gcc/Makefile clean
    echo === Clean done ===
    goto :end
)

echo === Generating image assets ===
"%IMAGECONVERT%" -r assets\images -w generated\images

echo === Fixing wildcards in texts.xml ===
call "%~dp0fix_wildcards.bat"

echo === Generating text/font assets ===
"%RUBY%" "%TEXTCONVERT%" assets\texts\texts.xml "%FONTCONVERT%" generated\fonts generated\texts assets\fonts .

echo === Generating video assets ===
"%RUBY%" "%VIDEOCONVERT%" . assets\videos generated\videos

echo === Compiling simulator ===
"%MAKE%" -f generated/simulator/gcc/Makefile build_executable c_compiler="%GPP%" cpp_compiler="%GPP%" linker="%GPP%"

if %ERRORLEVEL% EQU 0 (
    echo.
    echo === BUILD SUCCESSFUL ===
    echo Run: build\bin\simulator.exe
) else (
    echo.
    echo === BUILD FAILED ===
)

:end
endlocal
pause
