@echo off
REM build.bat - one-click build for subway.exe
REM Requires: GCC (MinGW-w64) in PATH

echo === Compiling Subway Surfers clone ===

REM Clean old objects
if exist src\*.o del /Q src\*.o

REM Compile all .c files
for %%f in (src\*.c) do (
    echo Compiling %%f
    gcc -Iinclude -Iraylib\include -Wall -Wextra -std=c11 -O2 -c "%%f" -o "%%~pf\%%~nf.o"
    if errorlevel 1 (
        echo COMPILE FAILED: %%f
        exit /b 1
    )
)

REM Link
echo Linking...
gcc src\*.o -o subway.exe -Lraylib\lib -lraylib -lopengl32 -lgdi32 -lwinmm
if errorlevel 1 (
    echo LINK FAILED
    exit /b 1
)

REM Copy DLL next to exe
if not exist raylib.dll copy raylib\lib\raylib.dll raylib.dll >nul

echo === DONE! Run: subway.exe ===
