@echo off
setlocal
pushd "%~dp0" || exit /b 1

if not defined KEIL_DIR set "KEIL_DIR=C:\Keil_v5"
if not exist "%KEIL_DIR%\ARM\ARMCLANG\bin\armclang.exe" (
    echo Arm Compiler 6 is missing. Set KEIL_DIR to the MDK installation. >&2
    goto :failed
)
where /q make.exe || (
    echo GNU Make is missing. Add the make.exe used by build.bat to PATH. >&2
    goto :failed
)

make TOOLCHAIN=keil "KEIL_DIR=%KEIL_DIR:\=/%" all %*
if errorlevel 1 goto :failed
popd
exit /b 0

:failed
popd
exit /b 1
