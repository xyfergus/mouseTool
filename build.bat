@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
windres mouse-clicker.rc -O coff -o build/icon.o || exit /b 1
gcc -std=c11 -Wall -Wextra -Os -s -municode -mwindows mouse-clicker.c build/icon.o -o build/mouse-clicker.exe -lgdi32 || exit /b 1
echo Built build\mouse-clicker.exe
