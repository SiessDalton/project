@echo off
REM ============================================================
REM Flash both Internal Flash AND QSPI Flash in one step
REM Usage: flash_qspi.bat [hex_file]
REM ============================================================

set PROG=D:\app\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe
set LOADER=D:\app\STM32CubeProgrammer\bin\ExternalLoader\W25Q128_STM32H743.stldr
set HEX=%~1

if "%HEX%"=="" (
    set HEX=%~dp0SPI_LCD_480x320_3.50inch\SPI_LCD_480x320_3_50inch.hex
)

if not exist "%HEX%" (
    echo ERROR: Hex file not found: %HEX%
    echo Usage: flash_qspi.bat [path\to\file.hex]
    pause
    exit /b 1
)

echo.
echo ============================================================
echo  Flashing: %HEX%
echo  External Loader: %LOADER%
echo ============================================================
echo.

REM Flash entire hex file (internal + QSPI regions) with external loader
"%PROG%" -c port=SWD -el "%LOADER%" -w "%HEX%" -v -rst

if errorlevel 1 (
    echo.
    echo FLASH FAILED!
    pause
    exit /b 1
)

echo.
echo FLASH SUCCESS! Both internal flash and QSPI programmed.
echo.
pause
