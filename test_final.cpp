// Tests for the bugs that were fixed, plus a random test of the whole simulation
#include <iostream>
#include <cassert>
#include <climits>
#include <cstdlib>
#include "Simulation.h"

using namespace std;

int main() {
    streambuf* screen = cout.rdbuf(nullptr);

    Inventory inv;
    assert(inv.addProduct(Product(1, "A", 5, 1, 2, 3)));
    assert(!inv.addProduct(Product(2, "B", 5, 1, 2, 3)));      // shelf already used
    assert(!inv.addProduct(Product(3, "C", 5, 1, 99, 99)));    // outside warehouse

    Warehouse w;
    Robot a(1, 0, 0), twin(1, 1, 1);
    assert(a.deploy(w) && !twin.deploy(w));                    // duplicate robot ID
    assert(a.recharge(INT_MAX) && a.getBatteryLevel() == 100); // no overflow

    int received = 0, completed = 0;
    srand(5);
    for (int trial = 0; trial < 500; trial++) {
        Inventory stock;
        Warehouse wh;
        wh.setPackingStation(5, 0);
        wh.placeObstacle(3, 3);
        const int shelf[3][2] = {{2, 3}, {1, 1}, {4, 4}};
        for (int i = 0; i < 3; i++) {
            stock.addProduct(Product(101 + i, "P", 100, 1, shelf[i][0], shelf[i][1]));
            placeProductShelf(wh, stock, 101 + i);
        }
        TaskManager tm;
        ActivityLog log;
        SimulationController sim(wh, stock, tm, log);
        Robot r1(1, 0, 0), r2(2, 0, 5), r3(3, 5, 2);
        Robot* all[3] = {&r1, &r2, &r3};
        for (int i = 0; i <= trial % 3; i++) {
            all[i]->deploy(wh);
            sim.addRobot(all[i]);
        }
        int want[3] = {0, 0, 0};
        for (int o = 1; o <= 6; o++) {
            Order order(o, rand() % 4);
            int k = rand() % 3;
            order.addLine(101 + k, 2);
            if (tm.acceptOrder(order, stock, wh, &log)) want[k] += 2;
        }
        if (trial % 2) {
            sim.runSimulation();
        } else {
            for (int t = 0; t < 400; t++) {
                sim.stepOnce();
                assert(sim.verifySafety());                    // no two robots on one cell
            }
            sim.runSimulation();
        }
        SimulationStats s = sim.getStats();
        received += s.ordersReceived;
        completed += s.ordersCompleted;
        // stock must match delivered orders, and nothing may stay reserved
        for (int o = 1; o <= 6; o++) {
            Order* order = tm.findOrder(o);
            if (order->getStatus() != OrderStatus::Completed) {
                want[order->getLine(0).productId - 101] -= 2;
            }
        }
        for (int k = 0; k < 3; k++) {
            Product p;
            stock.getProductById(101 + k, p);
            assert(p.getQuantity() == 100 - want[k] && p.getReservedQuantity() == 0);
        }
    }

    assert(completed * 100 >= received * 99);                  // traffic locks must stay rare

    // One robot, equal priority: orders must be served in arrival order
    Inventory stock;
    Warehouse wh;
    wh.setPackingStation(5, 0);
    stock.addProduct(Product(101, "P", 100, 1, 2, 3));
    placeProductShelf(wh, stock, 101);
    TaskManager tm;
    ActivityLog log;
    SimulationController sim(wh, stock, tm, log);
    Robot r(1, 0, 0);
    r.deploy(wh);
    sim.addRobot(&r);
    for (int o = 1; o <= 3; o++) {
        Order order(o, 0);
        order.addLine(101, 1);
        tm.acceptOrder(order, stock, wh, &log);
    }
    for (int t = 0; t < 400; t++) {
        sim.stepOnce();
        assert(tm.findOrder(3)->getStatus() != OrderStatus::Completed ||
               tm.findOrder(2)->getStatus() == OrderStatus::Completed);
    }
    assert(tm.findOrder(3)->getStatus() == OrderStatus::Completed);

    cout.rdbuf(screen);
    cout.clear();
    cout << "All final tests passed. Random runs completed " << completed << " of " << received
         << " orders." << endl;
    return 0;
}
