@echo off
setlocal
cd /d "%~dp0"

echo [1/2] Checking compiler...
where gcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: gcc was not found. Install MinGW-w64 and add its bin folder to PATH.
    pause
    exit /b 1
)
where g++ >nul 2>nul
if errorlevel 1 (
    echo ERROR: g++ was not found. Install MinGW-w64 and add its bin folder to PATH.
    pause
    exit /b 1
)

echo [2/2] Building SQLite...
if not exist sqlite3.o (
    gcc -O2 -c sqlite3.c -o sqlite3.o
    if errorlevel 1 goto failed
)

echo Building the 3D warehouse application...
set LIBS=Graph.cpp Inventory.cpp OrderTask.cpp PositionStack.cpp Product.cpp ProductHashTable.cpp Robot.cpp Simulation.cpp Warehouse.cpp SqliteDatabase.cpp
g++ -std=c++17 -O2 gui.cpp %LIBS% sqlite3.o -static -mwindows -lopengl32 -lgdi32 -o warehouse_gui.exe
if errorlevel 1 goto failed

echo BUILD SUCCESSFUL. Starting warehouse_gui.exe...
start "" warehouse_gui.exe
exit /b 0

:failed
echo.
echo BUILD FAILED. Read the compiler error above.
pause
exit /b 1
