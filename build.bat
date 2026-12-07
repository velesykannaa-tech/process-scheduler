@echo off
rem Build script. Run: double-click or type build.bat in the console.
rem Builds two programs from the same core:
rem   scheduler.exe      - console version (menu, command line, experiments)
rem   scheduler_gui.exe  - graphical version (animation, comparison)
cd /d "%~dp0"

set CORE=src\process.cpp src\scheduler.cpp src\simulator.cpp src\metrics.cpp src\report.cpp ^
 src\fcfs.cpp src\sjf.cpp src\round_robin.cpp src\priority.cpp src\mlfq.cpp src\cfs.cpp ^
 src\algorithms.cpp src\input.cpp src\csv_export.cpp src\selftest.cpp

g++ -std=c++17 -Wall -Wextra -O2 -Iinclude %CORE% src\main.cpp -o scheduler.exe
if errorlevel 1 goto fail

windres -i src\gui\app.rc -o src\gui\app_res.o
if errorlevel 1 goto fail
g++ -std=c++17 -Wall -Wextra -O2 -municode -mwindows -Iinclude -Isrc\gui %CORE% ^
 src\gui\gui_common.cpp src\gui\ui.cpp src\gui\form_dialog.cpp src\gui\views.cpp src\gui\gui_main.cpp ^
 src\gui\app_res.o -o scheduler_gui.exe -lgdiplus -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lole32 ^
 -static-libgcc -static-libstdc++
if errorlevel 1 goto fail

echo OK: scheduler.exe, scheduler_gui.exe
pause
exit /b 0

:fail
echo BUILD FAILED
pause
exit /b 1
