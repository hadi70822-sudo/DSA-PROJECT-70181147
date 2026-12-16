// All 21 test cases from the project specification, plus Phase 13.
#include <iostream>
#include <cstdlib>
#include <string>
#include "Simulation.h"
#include "DatabaseManager.h"

using namespace std;

static int failures = 0;
static streambuf* screen = nullptr;

static void report(int number, const string& name, const string& expected, bool ok) {
    streambuf* hidden = cout.rdbuf(screen);
    cout.clear();
    cout << (ok ? "PASS " : "FAIL ") << number << ". " << name << " | expected: " << expected << endl;
    cout.rdbuf(hidden);
    if (!ok) failures++;
}

struct Recorder : SimulationObserver {
    int moves = 0, bad = 0, steps = 0;
    void onRobotMoved(int, Position a, Position b) override {
        moves++;
        if (abs(a.row - b.row) + abs(a.col - b.col) != 1) bad++;
    }
    void onStepFinished(int) override { steps++; }
};

// Stands in for MySQL: only counts what would be saved
struct FakeDatabase : DatabaseManager {
    int saved = 0;
    bool saveProduct(const Product&) override { saved++; return true; }
    bool saveOrder(const Order&) override { saved++; return true; }
    bool saveTask(const Task&) override { saved++; return true; }
    bool saveRobot(const Robot&) override { saved++; return true; }
    bool saveMovement(int, int, Position, Position) override { saved++; return true; }
    bool saveSimulationRun(const SimulationStats&) override { saved++; return true; }
};

int main() {
    screen = cout.rdbuf(nullptr);   // hide program messages

    Product p(101, "USB Cable", 25, 450.0, 2, 3);
    report(1, "Product creation", "ID 101, quantity 25", p.getId() == 101 && p.getQuantity() == 25);
    report(2, "Product collection", "25 - 5 = 20", p.collectItems(5) && p.getQuantity() == 20);
    report(3, "Product restocking", "20 + 10 = 30", p.restockItems(10) && p.getQuantity() == 30);
    report(4, "Invalid stock requests", "rejected, stock stays 30",
           !p.collectItems(0) && !p.collectItems(31) && !p.restockItems(-1) && p.getQuantity() == 30);

    Warehouse wh;
    report(5, "Boundary checking", "(6,0) and (0,-1) invalid",
           !wh.isValidPosition(6, 0) && !wh.isValidPosition(0, -1) && wh.isValidPosition(5, 5));

    Inventory inv;
    inv.addProduct(Product(101, "USB Cable", 25, 450.0, 2, 3));
    inv.addProduct(Product(102, "Keyboard", 15, 3500.0, 1, 1));
    bool placed = placeProductShelf(wh, inv, 101) && placeProductShelf(wh, inv, 102);
    report(6, "Shelf placement", "placed once, second time rejected",
           placed && !placeProductShelf(wh, inv, 101) && !wh.isWalkable(2, 3));
    wh.setPackingStation(5, 0);
    wh.placeObstacle(3, 3);

    Robot r1(1, 0, 0, 100), r2(2, 0, 5, 100);
    report(7, "Robot initialization", "both deployed, battery 100",
           r1.deploy(wh) && r2.deploy(wh) && r1.getBatteryLevel() == 100);

    Warehouse open;
    Robot mover(3, 0, 0, 100);
    mover.deploy(open);
    report(8, "Robot movement", "one step right, battery 95",
           mover.moveStep(open, 'R') && mover.getPosition().col == 1 && mover.getBatteryLevel() == 95);

    Graph graph(wh);
    report(9, "BFS shortest path", "(0,0) to P is 5 steps",
           graph.findShortestPath({0, 0}, {5, 0}).getDistance() == 5);

    Warehouse closed;
    closed.placeObstacle(0, 1);
    closed.placeObstacle(1, 0);
    report(10, "Unreachable destination", "no path",
           !Graph(closed).findShortestPath({0, 0}, {5, 5}).found);
    report(11, "Obstacle avoidance", "path to (3,4) never uses (3,3)",
           graph.findShortestPath({3, 2}, {3, 4}).getDistance() == 4);

    TaskManager tm;
    ActivityLog log;
    SimulationController sim(wh, inv, tm, log);
    Recorder recorder;
    sim.setObserver(&recorder);
    sim.addRobot(&r1);
    sim.addRobot(&r2);

    Order first(1, 0);
    first.addLine(101, 2);
    first.addLine(102, 1);
    bool created = tm.acceptOrder(first, inv, wh, &log);
    Order second(2, 2);
    second.addLine(101, 1);
    tm.acceptOrder(second, inv, wh, &log);
    report(15, "Order creation", "accepted; duplicate and empty rejected",
           created && !tm.acceptOrder(first, inv, wh, &log) && !tm.acceptOrder(Order(9, 0), inv, wh, &log));
    Order tooMuch(3, 0);
    tooMuch.addLine(102, 999);
    report(16, "Insufficient inventory", "order rejected", !tm.acceptOrder(tooMuch, inv, wh, &log));

    bool safe = true;
    sim.stepOnce();
    report(14, "Task assignment", "both orders have a robot",
           tm.findOrder(1)->getAssignedRobotId() > 0 && tm.findOrder(2)->getAssignedRobotId() > 0);
    for (int i = 0; i < 60; i++) {
        sim.stepOnce();
        if (!sim.verifySafety()) safe = false;
    }
    sim.runSimulation();
    SimulationStats stats = sim.getStats();
    Product usb, keyboard;
    inv.getProductById(101, usb);
    inv.getProductById(102, keyboard);

    report(12, "Multiple robot movement", "both robots moved", r1.getTotalMoves() > 0 && r2.getTotalMoves() > 0);
    report(13, "Collision prevention", "never two robots on a cell", safe);
    report(17, "Multiple-product order", "both lines delivered", tm.findOrder(1)->allDelivered());
    report(18, "Packing station delivery", "order 2 delivered", tm.findOrder(2)->allDelivered());
    report(19, "Inventory update", "USB 22, keyboard 14, nothing reserved",
           usb.getQuantity() == 22 && keyboard.getQuantity() == 14 && usb.getReservedQuantity() == 0);
    report(20, "Order completion", "both Completed",
           tm.findOrder(1)->getStatus() == OrderStatus::Completed &&
           tm.findOrder(2)->getStatus() == OrderStatus::Completed);
    report(21, "Performance statistics", "2 received, 2 completed, 3 tasks",
           stats.ordersReceived == 2 && stats.ordersCompleted == 2 && stats.totalTasks == 3 &&
           stats.completedTasks == 3);

    report(22, "GUI hook (Phase 13)", "every move reported, one cell each",
           recorder.moves == stats.totalMoves && recorder.bad == 0 && recorder.steps == stats.simulationSteps);
    FakeDatabase db;
    DatabaseManager& database = db;
    database.saveProduct(usb);
    database.saveOrder(*tm.findOrder(1));
    database.saveRobot(r1);
    report(23, "Database interface (Phase 13)", "can be implemented by another class", db.saved == 3);

    cout.rdbuf(screen);
    cout.clear();
    cout << (failures == 0 ? "All test cases passed." : "Some test cases FAILED.") << endl;
    return failures == 0 ? 0 : 1;
}
