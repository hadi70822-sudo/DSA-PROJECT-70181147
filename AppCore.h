#ifndef APP_CORE_H
#define APP_CORE_H
// Shared by the console program (main.cpp) and the 3D program (gui.cpp)
#include <iostream>
#include <vector>
#include <memory>
#include "Inventory.h"
#include "Warehouse.h"
#include "Graph.h"
#include "Simulation.h"
#include "SqliteDatabase.h"
#include "DbObservers.h"
using namespace std;

// A new shelf is accepted only if every shelf stays reachable from the packing station
bool addShelfProduct(Inventory& inv, Warehouse& wh, const Product& product) {
    Position at = product.getPosition();
    if (!product.isValid() || inv.hasProductId(product.getId()) || wh.hasRobot(at.row, at.col) ||
        !wh.placeShelf(at.row, at.col)) {
        return false;
    }
    Graph graph(wh);
    bool reachable = graph.findPathToShelf(wh.getPackingStation(), at).found;
    Product items[Inventory::MAX_PRODUCTS];
    int n = inv.copyProductsToArray(items, Inventory::MAX_PRODUCTS);
    for (int i = 0; i < n; i++) {
        if (!graph.findPathToShelf(wh.getPackingStation(), items[i].getPosition()).found) reachable = false;
    }
    if (reachable && inv.addProduct(product)) return true;
    wh.removeShelf(at.row, at.col);
    return false;
}

// ---------- Database (optional: the program also runs without it) ----------
// Saves everything that can change: products, orders with their lines, tasks and robots.
// All writes are one transaction: either everything is saved or nothing.
bool syncAll(SqliteDatabase* db, const Inventory& inv, const TaskManager& tasks, const vector<unique_ptr<Robot>>& robots) {
    if (db == nullptr) return true;
    bool ok = db->begin();
    Product items[Inventory::MAX_PRODUCTS];
    int n = inv.copyProductsToArray(items, Inventory::MAX_PRODUCTS);
    for (int i = 0; ok && i < n; i++) ok = db->saveProduct(items[i]);
    for (int i = 0; ok && i < tasks.getOrderCount(); i++) ok = db->saveOrder(tasks.getOrderAt(i));
    for (int i = 0; ok && i < tasks.getTaskCount(); i++) ok = db->saveTask(tasks.getTaskAt(i));
    for (size_t i = 0; ok && i < robots.size(); i++) ok = db->saveRobot(*robots[i]);
    if (ok) ok = db->commit();
    if (!ok) {
        string error = db->lastError();
        db->rollback();
        cout << "Database save failed: " << error << endl;
    }
    return ok;
}

// Saves one simulation run (statistics) and every robot move of that run
bool saveRun(SqliteDatabase* db, const MovementRecorder& recorder, const SimulationStats& stats) {
    if (db == nullptr) return true;
    bool ok = db->begin() && db->saveSimulationRun(stats);
    for (size_t i = 0; ok && i < recorder.records.size(); i++) {
        const MovementRecord& m = recorder.records[i];
        ok = db->saveMovement(m.step, m.robotId, m.from, m.to);
    }
    if (ok) ok = db->commit();
    if (!ok) {
        string error = db->lastError();
        db->rollback();
        cout << "Database save of the run failed: " << error << endl;
    }
    return ok;
}

// Brings saved orders back. Pending orders reserve their stock again and return to the queue.
void restoreOrders(SqliteDatabase* db, TaskManager& tasks, Inventory& inv) {
    if (db == nullptr) return;
    vector<Order> orders;
    vector<Task> savedTasks;
    int lastTaskId = 0;
    long long lastSeq = 0;
    if (!db->loadOrders(TaskManager::MAX_ORDERS / 2, orders, savedTasks, lastTaskId, lastSeq)) {
        cout << "Could not load saved orders: " << db->lastError() << endl;
        return;
    }
    for (Order& order : orders) {
        int reserved = 0;
        if (order.getStatus() == OrderStatus::Pending) {
            while (reserved < order.getLineCount() &&
                   inv.reserveProduct(order.getLine(reserved).productId, order.getLine(reserved).quantity)) reserved++;
            if (reserved < order.getLineCount()) {   // stock no longer available
                for (int i = 0; i < reserved; i++) {
                    inv.releaseProduct(order.getLine(i).productId, order.getLine(i).quantity);
                }
                order.setStatus(OrderStatus::Cancelled);
                cout << "Saved order " << order.getId() << " was cancelled: not enough stock." << endl;
            }
        }
        if (!tasks.restoreOrder(order)) {
            cout << "Could not restore order " << order.getId() << "." << endl;
            continue;
        }
        for (const Task& task : savedTasks) {
            if (task.getOrderId() == order.getId()) tasks.restoreTask(task);
        }
    }
    tasks.continueNumbering(lastTaskId, lastSeq);
    if (!orders.empty()) cout << "Loaded " << tasks.getOrderCount() << " saved orders." << endl;
}

#endif
