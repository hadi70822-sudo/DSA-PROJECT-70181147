#include <iostream>
#include <string>
#include <cstdlib>
#include <sstream>
#include "Inventory.h"
#include "Warehouse.h"
#include "Robot.h"
#include "Graph.h"
#include "OrderTask.h"
#include "ActivityLog.h"
#include "Simulation.h"
#include "SqliteDatabase.h"
#include "DbObservers.h"
#include "AppCore.h"
#include <vector>
#include <memory>

using namespace std;


string readText(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
        cout << "\nInput closed. Goodbye." << endl;
        exit(0);
    }
    if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
    return line;
}

int readInt(const string& prompt, int low, int high) {
    while (true) {
        string text = readText(prompt);
        bool digits = !text.empty() && text.size() <= 9;
        for (size_t i = 0; i < text.size(); i++) {
            if (text[i] < '0' || text[i] > '9') digits = false;
        }
        if (digits) {
            int value = atoi(text.c_str());
            if (value >= low && value <= high) return value;
        }
        cout << "Enter a whole number from " << low << " to " << high << "." << endl;
    }
}

enum class SortKey { ID, NAME, QUANTITY };

bool comesBefore(const Product& a, const Product& b, SortKey key) {
    if (key == SortKey::NAME) return a.getName() < b.getName();
    if (key == SortKey::QUANTITY) return a.getQuantity() < b.getQuantity();
    return a.getId() < b.getId();
}


void mergeSort(Product items[], Product temp[], int low, int high, SortKey key) {
    if (high - low < 2) return;
    int mid = (low + high) / 2;
    mergeSort(items, temp, low, mid, key);
    mergeSort(items, temp, mid, high, key);
    int i = low, j = mid;
    for (int k = low; k < high; k++) {
        if (j >= high || (i < mid && !comesBefore(items[j], items[i], key))) temp[k] = items[i++];
        else temp[k] = items[j++];
    }
    for (int k = low; k < high; k++) items[k] = temp[k];
}

int binarySearch(const Product items[], int count, int id) {
    int low = 0, high = count - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        if (items[mid].getId() == id) return mid;
        if (items[mid].getId() < id) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

void showProduct(const Product& p) {
    p.display();
    cout << "Available to order: " << p.getAvailableQuantity() << endl;
    cout << "------------------------" << endl;
}

void showProducts(const Inventory& inv, SortKey key) {
    Product items[Inventory::MAX_PRODUCTS], temp[Inventory::MAX_PRODUCTS];
    int n = inv.copyProductsToArray(items, Inventory::MAX_PRODUCTS);
    mergeSort(items, temp, 0, n, key);
    for (int i = 0; i < n; i++) showProduct(items[i]);
}

void searchProduct(const Inventory& inv) {
    int how = readInt("Search by (1 hash ID, 2 binary ID, 3 linear name): ", 1, 3);
    Product items[Inventory::MAX_PRODUCTS], temp[Inventory::MAX_PRODUCTS];
    int n = inv.copyProductsToArray(items, Inventory::MAX_PRODUCTS);
    if (how == 1) {
        Product found;
        if (inv.getProductById(readInt("Product ID: ", 1, 999999), found)) showProduct(found);
        else cout << "Not found." << endl;
        return;
    }
    int index = -1;
    if (how == 2) {
        mergeSort(items, temp, 0, n, SortKey::ID);
        index = binarySearch(items, n, readInt("Product ID: ", 1, 999999));
    } else {
        string name = readText("Exact name: ");
        for (int i = 0; i < n; i++) {
            if (items[i].getName() == name) { index = i; break; }
        }
    }
    if (index >= 0) showProduct(items[index]);
    else cout << "Not found." << endl;
}


class ConsoleView : public SimulationObserver {
    const Warehouse& warehouse;
    streambuf* screen;          
    string moves;
    bool paused;

public:
    ConsoleView(const Warehouse& wh, streambuf* console) : warehouse(wh), screen(console), paused(true) {}

    void onRobotMoved(int robotId, Position from, Position to) override {
        moves += "  Robot " + to_string(robotId) + ": (" + to_string(from.row) + "," + to_string(from.col) +
                 ") -> (" + to_string(to.row) + "," + to_string(to.col) + ")\n";
    }

    void onStepFinished(int step) override {
        streambuf* hidden = cout.rdbuf(screen);
        cout.clear();
        cout << "\n--- Step " << step << " ---\n" << moves;
        warehouse.display();
        if (paused && readText("Enter = next step, s = skip to the end: ") == "s") paused = false;
        moves.clear();
        cout.rdbuf(hidden);
    }
};

void showOrders(const TaskManager& tasks) {
    Order orders[TaskManager::MAX_ORDERS];
    int n = tasks.copyOrdersToArray(orders, TaskManager::MAX_ORDERS);
    for (int i = 1; i < n; i++) {
        Order current = orders[i];
        int j = i - 1;
        while (j >= 0 && orders[j].getPriority() < current.getPriority()) {
            orders[j + 1] = orders[j];
            j--;
        }
        orders[j + 1] = current;
    }
    if (n == 0) cout << "No orders yet." << endl;
    for (int i = 0; i < n; i++) orders[i].display();
}


void createOrder(SqliteDatabase* db, TaskManager& tasks, Inventory& inv, const Warehouse& wh, ActivityLog& log) {
    int id = readInt("Order ID: ", 1, 999999);
    if (tasks.getOrderCount() >= TaskManager::MAX_ORDERS) {
        cout << "Order list is full. Restart the program to clear old finished orders." << endl;
        return;
    }
    if (tasks.hasOrderId(id) || (db != nullptr && db->orderExists(id))) {
        cout << "Order rejected: duplicate order ID." << endl;
        return;
    }
    int priority = readInt("Priority (0 normal, 1-3 urgent): ", 0, 3);
    int lines = readInt("Number of products (1-10): ", 1, Order::MAX_LINES);
    Order order(id, priority);
    for (int i = 0; i < lines; i++) {
        int productId = readInt("  Product ID: ", 1, 999999);
        int qty = readInt("  Quantity: ", 1, 100000);
        order.addLine(productId, qty);
    }
    if (tasks.acceptOrder(order, inv, wh, &log)) cout << "Order accepted." << endl;
    else cout << "Order rejected: unknown product or not enough stock." << endl;
}


void showComparisons() {
    ostringstream all;
    streambuf* screen = cout.rdbuf(all.rdbuf());
    runPhase11Comparisons();
    cout.rdbuf(screen);
    istringstream lines(all.str());
    string line;
    while (getline(lines, line)) {
        bool noise = line.compare(0, 6, "Robot ") == 0 || line.compare(0, 6, "Shelf ") == 0 ||
                     line.compare(0, 10, "Collected ") == 0 || line.compare(0, 7, "Cannot ") == 0 ||
                     line.compare(0, 5, "Move ") == 0;
        if (!noise) cout << line << endl;
    }
}

int main() {
    Inventory inv;
    Warehouse wh;
    TaskManager tasks;
    ActivityLog log;

   
    wh.setPackingStation(5, 0);
    wh.placeObstacle(3, 3);

   
    SqliteDatabase sqliteDb;
    SqliteDatabase* db = nullptr;
    if (sqliteDb.open()) {
        db = &sqliteDb;
        cout << "Database ready: " << sqliteDb.filePath() << endl;
    } else {
        cout << "Could not open the database: " << sqliteDb.lastError() << "\nContinuing WITHOUT database." << endl;
    }

    
    vector<Product> saved;
    bool loaded = db != nullptr && db->loadProducts(saved) && !saved.empty();
    if (loaded) {
        for (size_t i = 0; i < saved.size(); i++) {
            if (!addShelfProduct(inv, wh, saved[i])) {
                cout << "Skipped saved product " << saved[i].getId() << " (cell in use or shelf unreachable)." << endl;
            }
        }
        cout << "Loaded " << inv.getCount() << " products from the database." << endl;
    } else {
        addShelfProduct(inv, wh, Product(101, "USB Cable", 25, 450.0, 2, 3));
        addShelfProduct(inv, wh, Product(102, "Mechanical Keyboard", 15, 3500.0, 1, 1));
        addShelfProduct(inv, wh, Product(103, "Wireless Mouse", 10, 1200.0, 4, 4));
        addShelfProduct(inv, wh, Product(104, "Headset", 8, 3200.0, 1, 4));
    }


    const int ROBOT_COUNT = 5;
    const Position starts[ROBOT_COUNT] = {{0, 0}, {0, 5}, {5, 5}, {0, 2}, {5, 2}};
    SimulationController sim(wh, inv, tasks, log);
    vector<unique_ptr<Robot>> robots;
    for (int i = 0; i < ROBOT_COUNT; i++) {
        Position at = starts[i];
        Position station = wh.getPackingStation();
        for (int cell = 0; !wh.isFree(at.row, at.col) && cell < Warehouse::ROWS * Warehouse::COLS; cell++) {
            int r = cell / Warehouse::COLS, c = cell % Warehouse::COLS;
            if (r != station.row || c != station.col) at = {r, c};
        }
        robots.push_back(unique_ptr<Robot>(new Robot(i + 1, at.row, at.col, 100)));
        if (robots.back()->deploy(wh)) sim.addRobot(robots.back().get());
    }
    restoreOrders(db, tasks, inv);
    syncAll(db, inv, tasks, robots);   

    cout << "\n=== Autonomous Warehouse Robot Simulation System ===" << endl;
    while (true) {
        cout << "\n 1 Display Warehouse    2 Add Product         3 Display Products\n"
                " 4 Restock Product      5 Create Order        6 Display Orders\n"
                " 7 Display Robots       8 Run Simulation      9 Pending Tasks\n"
                "10 Statistics          11 Search Product     12 Sort Products\n"
                "13 Exit                14 Cancel Order       15 Compare Algorithms\n"
                "16 Activity Log\n";
        int choice = readInt("Choice: ", 1, 16);
        if (choice == 13) break;

        if (choice == 1) {
            wh.display();
        } else if (choice == 2) {
            int id = readInt("Product ID: ", 1, 999999);
            string name = readText("Name: ");
            int qty = readInt("Quantity: ", 0, 100000);
            int price = readInt("Price (whole number): ", 0, 10000000);
            int row = readInt("Shelf row (0-5): ", 0, 5);
            int col = readInt("Shelf column (0-5): ", 0, 5);
            if (!name.empty() && addShelfProduct(inv, wh, Product(id, name, qty, price, row, col))) {
                cout << "Product added." << endl;
                syncAll(db, inv, tasks, robots);
            } else {
                cout << "Rejected: duplicate ID, empty name, cell in use, or a shelf would be unreachable." << endl;
            }
        } else if (choice == 3) {
            showProducts(inv, SortKey::ID);
        } else if (choice == 4) {
            int id = readInt("Product ID: ", 1, 999999);
            inv.restockProduct(id, readInt("Units to add: ", 1, 100000));
            syncAll(db, inv, tasks, robots);
        } else if (choice == 5) {
            createOrder(db, tasks, inv, wh, log);
            syncAll(db, inv, tasks, robots);
        } else if (choice == 6) {
            showOrders(tasks);
        } else if (choice == 7) {
            sim.displayRobots();
        } else if (choice == 8) {
            sim.setPathMode(readInt("Path algorithm (1 BFS, 2 Dijkstra): ", 1, 2) == 1 ? PathMode::BFS
                                                                                     : PathMode::DIJKSTRA);
            sim.setAllocationStrategy(readInt("Robot choice (1 nearest, 2 lowest workload): ", 1, 2) == 1
                                          ? AllocationStrategy::NearestRobotFirst
                                          : AllocationStrategy::LowestWorkloadFirst);
            int view = readInt("View (0 result only, 1 robot messages, 2 grid step by step): ", 0, 2);
            streambuf* screen = cout.rdbuf();
            if (view != 1) cout.rdbuf(nullptr);              
            ConsoleView console(wh, screen);
            MovementRecorder recorder;
            recorder.start(sim.getStats().simulationSteps);
            CompositeObserver observers(view == 2 ? static_cast<SimulationObserver*>(&console) : nullptr, &recorder);
            sim.setObserver(&observers);
            sim.runSimulation();
            sim.setObserver(nullptr);
            cout.rdbuf(screen);
            cout.clear();
            wh.display();
            sim.getStats().display();
            saveRun(db, recorder, sim.getStats());
            syncAll(db, inv, tasks, robots);
        } else if (choice == 9) {
            tasks.displayPendingTasks();
        } else if (choice == 10) {
            sim.getStats().display();
        } else if (choice == 11) {
            searchProduct(inv);
        } else if (choice == 12) {
            int key = readInt("Sort by (1 ID, 2 name, 3 quantity): ", 1, 3);
            showProducts(inv, key == 1 ? SortKey::ID : key == 2 ? SortKey::NAME : SortKey::QUANTITY);
        } else if (choice == 14) {
            bool ok = tasks.cancelOrder(readInt("Order ID: ", 1, 999999), inv, &log);
            cout << (ok ? "Order cancelled." : "That order cannot be cancelled.") << endl;
            syncAll(db, inv, tasks, robots);
        } else if (choice == 15) {
            showComparisons();
        } else if (choice == 16) {
            log.display();
        }
    }
    return 0;
}
