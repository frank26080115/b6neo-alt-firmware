@echo off
setlocal
pushd "%~dp0" || exit /b 1

if not defined STM32CUBEIDE_DIR set "STM32CUBEIDE_DIR=C:\ST\STM32CubeIDE_1.14.1\STM32CubeIDE"
where /q arm-none-eabi-gcc.exe || call :find_tool gnu-tools-for-stm32 arm-none-eabi-gcc
where /q make.exe || call :find_tool make make

where /q arm-none-eabi-gcc.exe || (
    echo ARM GNU Toolchain is missing. Add its bin folder to PATH or set STM32CUBEIDE_DIR. >&2
    goto :failed
)
where /q make.exe || (
    echo GNU Make is missing. Add it to PATH or set STM32CUBEIDE_DIR. >&2
    goto :failed
)

make all
if errorlevel 1 goto :failed
echo Build complete.
popd
exit /b 0

:failed
popd
exit /b 1

:find_tool
for /d %%D in ("%STM32CUBEIDE_DIR%\plugins\com.st.stm32cube.ide.mcu.externaltools.%~1.*") do (
    if exist "%%~fD\tools\bin\%~2.exe" (
        set "PATH=%%~fD\tools\bin;%PATH%"
        exit /b 0
    )
)
exit /b 1
