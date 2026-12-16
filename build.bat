@echo off
cd /d "%~dp0"
set LIBS=Graph.cpp Inventory.cpp OrderTask.cpp PositionStack.cpp Product.cpp ProductHashTable.cpp Robot.cpp Simulation.cpp Warehouse.cpp SqliteDatabase.cpp
rem SQLite is C code, so it is compiled with gcc, only once
if not exist sqlite3.o (
    echo Compiling SQLite, first time only, please wait...
    gcc -O2 -c sqlite3.c -o sqlite3.o
)
if not exist sqlite3.o goto failed
rem -static: main.exe then runs on a PC that does not have MinGW
g++ -std=c++17 main.cpp %LIBS% sqlite3.o -static -o main.exe
if errorlevel 1 goto failed
main.exe
goto done
:failed
echo BUILD FAILED
:done
pause
