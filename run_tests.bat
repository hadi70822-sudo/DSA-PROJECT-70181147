@echo off
cd /d "%~dp0"
set LIBS=Graph.cpp Inventory.cpp OrderTask.cpp PositionStack.cpp Product.cpp ProductHashTable.cpp Robot.cpp Simulation.cpp Warehouse.cpp
g++ -std=c++17 test_all.cpp %LIBS% -o test_all.exe
if errorlevel 1 (echo BUILD FAILED) else (test_all.exe)
g++ -std=c++17 test_final.cpp %LIBS% -o test_final.exe
if errorlevel 1 (echo BUILD FAILED) else (test_final.exe)
g++ -std=c++17 test_phase1_2.cpp %LIBS% -o test_phase1_2.exe
if errorlevel 1 (echo BUILD FAILED) else (test_phase1_2.exe)
g++ -std=c++17 test_phase3.cpp %LIBS% -o test_phase3.exe
if errorlevel 1 (echo BUILD FAILED) else (test_phase3.exe)
pause
