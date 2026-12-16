# Autonomous Warehouse Robot Simulation System

## Group Members

| Name | Roll Number |
|---|---|
| Umar Abdullah | 70181291 |
| Muhammad Hadi | 70181147 |
| Junaid Aamer | 70181015 |

## Demo Video

A demo video can be added to this repository as `demo.mp4`. The uploaded project ZIP does not currently contain this video. After adding the video, keep the filename `demo.mp4` or update this section with its actual filename.

The demo video should show the main project features:

- The 6 x 6 warehouse grid, five simulated robots, shelves, an obstacle, and the packing station.
- Creating normal and urgent orders.
- Stock reservation when an order is accepted.
- The priority system for urgent and normal orders.
- Cancelling a pending order and releasing its reserved stock.
- Robots moving to product shelves and then to the packing station.
- Choosing BFS or Dijkstra for pathfinding.
- Restocking products and adding a new product shelf.
- Saving and loading supported data through SQLite.

## 1. Project Overview

The Autonomous Warehouse Robot Simulation System is a C++17 project. It represents a small warehouse where products are stored on shelves and simulated robots move around to collect products and take them to a packing station.

The project has two ways to run:

- **3D GUI version:** A Windows desktop application that shows the warehouse through an isometric 3D view.
- **Console version:** A text-based application that runs in Command Prompt.

The 3D view is a software simulation. It is not a physical robot controller or a first-person video game.

## 2. Main Features

- A warehouse represented by a 6 x 6 grid.
- Five simulated robots with starting positions and battery values.
- Product records containing IDs, names, quantities, prices, and shelf positions.
- Normal and urgent customer orders.
- Automatic stock reservation for accepted orders.
- A circular queue for normal orders.
- A binary max-heap for urgent orders. Higher-priority urgent orders are handled first.
- Order cancellation for pending orders, with reserved stock released.
- Robot movement to product shelves and the packing station.
- BFS and Dijkstra pathfinding options.
- Product restocking and the option to add a product at a valid warehouse cell.
- Reachability checks when placing a new product shelf.
- Activity and simulation statistics.
- SQLite data storage when the database can be opened.

## 3. Technologies and Requirements

- C++17
- Windows 10 or Windows 11
- MinGW-w64 with `gcc` and `g++`
- OpenGL and Windows graphics libraries
- SQLite source files included in the project: `sqlite3.c` and `sqlite3.h`

Add the MinGW-w64 `bin` folder to the Windows PATH. This allows Command Prompt to find `gcc` and `g++`.

You do not need to install SQLite separately. The build scripts compile the SQLite source file included in the project.

## 4. Project Folder Structure

Keep the project files together in the `WareHouse_3D_Fixed` folder. The main files include:

| File | Purpose |
|---|---|
| `gui.cpp` | Windows GUI and OpenGL 3D warehouse view. |
| `main.cpp` | Console version of the application. |
| `build_gui.bat` | Builds and starts the 3D GUI version. |
| `build.bat` | Builds and starts the console version. |
| `run_tests.bat` | Builds and runs the included test programs. |
| `Graph.cpp`, `Graph.h` | Warehouse graph, BFS, and Dijkstra pathfinding. |
| `Warehouse.cpp`, `Warehouse.h` | Warehouse grid and cell management. |
| `Robot.cpp`, `Robot.h` | Robot information and movement. |
| `Simulation.cpp`, `Simulation.h` | Simulation, robot tasks, order processing, and statistics. |
| `Product.cpp`, `Product.h` | Product information. |
| `Inventory.cpp`, `Inventory.h` | Product inventory management. |
| `ProductHashTable.cpp`, `ProductHashTable.h` | Hash table used to find products by ID. |
| `OrderTask.cpp`, `OrderTask.h` | Orders, tasks, normal-order queue, and urgent-order heap. |
| `PositionStack.cpp`, `PositionStack.h` | Stack used to store robot position history. |
| `ActivityLog.h` | Linked-list activity log. |
| `SqliteDatabase.cpp`, `SqliteDatabase.h` | SQLite database operations. |
| `sqlite3.c`, `sqlite3.h` | Included SQLite implementation and header. |
| `AppCore.h`, `DatabaseManager.h`, `DbObservers.h`, `SimulationObserver.h` | Shared application, database, and observer support. |
| `Position.h` | Warehouse position data type. |
| `test_all.cpp`, `test_final.cpp`, `test_phase1_2.cpp`, `test_phase3.cpp` | Test and demonstration programs. |

## 5. How to Build and Run the 3D GUI

1. Download or extract the project ZIP file.
2. Open the `WareHouse_3D_Fixed` folder.
3. Make sure MinGW-w64 is installed and `gcc` and `g++` are available in Command Prompt.
4. Double-click `build_gui.bat`.

You can also open Command Prompt inside the `WareHouse_3D_Fixed` folder and run:

```bat
build_gui.bat
```

The script compiles SQLite if its object file is not already present, builds `warehouse_gui.exe`, and starts the application. If the build fails, read the error shown in the Command Prompt.

## 6. How to Build and Run the Console Version

1. Open the `WareHouse_3D_Fixed` folder.
2. Double-click `build.bat`.

Or run this command in Command Prompt inside the folder:

```bat
build.bat
```

The script builds `main.exe` and starts the console application.

## 7. GUI Controls

- Use the mouse wheel over the 3D view to zoom.
- Use the left and right arrow keys to rotate the view. Click the 3D view first so it has focus.
- Use the controls on the left side of the window to select a product, set its quantity and priority, create an order, choose a pathfinding algorithm, and run the robots.
- Use the order list to select a pending order for cancellation.
- Use the product fields to enter a product name and a row and column, then add the product.

## 8. Data Structures and Algorithms

The project uses the following data structures and algorithms:

| Data structure or algorithm | How it is used |
|---|---|
| 2D Array / Grid | Represents the warehouse cells. |
| Graph with Adjacency List | Represents walkable warehouse locations and their connections. |
| Circular Queue | Stores normal orders in first-in, first-out order. |
| Binary Max-Heap | Stores urgent orders according to priority. |
| Binary Min-Heap | Helps Dijkstra's algorithm select the next lowest-distance position. |
| Hash Table | Finds products using their product IDs. |
| Stack | Stores a robot's position history. |
| Linked List | Stores simulation activity messages. |
| BFS | Finds a path with the fewest steps when each step is treated equally. |
| Dijkstra's Algorithm | Finds a path with the lowest total movement cost when cells have different costs. |
| Merge Sort | Sorts products in the console application. |
| Binary Search | Searches for a product by ID in the sorted product list. |
| Linear Search | Searches for a product by name. |

## 9. Database and Saved Data

The project uses SQLite for supported data storage. On Windows, the database is normally stored at:

```text
%APPDATA%\WarehouseSim\warehouse.db
```

`%APPDATA%` refers to the current Windows user's application-data folder. The application creates the `WarehouseSim` folder when needed.

The application can still start if the database cannot be opened, but changes will not be saved for the next run. Database persistence therefore depends on SQLite opening successfully.

## 10. Run the Test Programs

To build and run the included test programs:

1. Open the `WareHouse_3D_Fixed` folder.
2. Double-click `run_tests.bat`.

Or run:

```bat
run_tests.bat
```

The script builds and runs the included C++ test programs for the simulation components. It does not build or visually test the 3D GUI, and it does not test SQLite persistence. Build the GUI separately and check database saving and loading in the application.

## 11. Important Notes

- Run the build scripts from the project folder or double-click them there.
- Keep the source files and batch files together; the build scripts use files from the same folder.
- The GUI and console applications are separate ways to use the simulation.
- The project simulates robots in software. It does not connect to real warehouse robots or hardware.
- The demo video is not included in the supplied ZIP. Add `demo.mp4` to the repository if you want this README to link to a demo file.
