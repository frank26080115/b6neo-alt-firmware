@echo off
setlocal
pushd "%~dp0.." || exit /b 1

where /q clang-format.exe || (
    echo clang-format.exe was not found on PATH. >&2
    popd
    exit /b 1
)

call :format src && call :format inc
set "result=%errorlevel%"
popd
exit /b %result%

:format
for /r "%~1" %%F in (*.c *.h) do (
    if /i not "%%F"=="%CD%\src\data\splash.c" if /i not "%%F"=="%CD%\src\data\game_sprites.c" if exist "%%F" (
        echo Formatting "%%F"
        clang-format.exe --style=file -i "%%F" || exit /b 1
    )
)
exit /b 0
