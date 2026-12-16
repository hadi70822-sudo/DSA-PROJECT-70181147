#include <iostream>
#include <cassert>
#include <climits>
#include "Position.h"
#include "Product.h"
#include "Inventory.h"
#include "Warehouse.h"
#include "Robot.h"

using namespace std;

int main() {
    cout << "=== Running Phase 1 & 2 Assert Tests ===" << endl;

    // --- Phase 1: Product & Inventory Tests ---
    Product p1(101, "USB Cable", 25, 450.0, 2, 3);
    assert(p1.isValid());
    assert(p1.getId() == 101);
    assert(p1.getQuantity() == 25);

    Product pInvalid(-5, "", -10, -50.0, -1, 2);
    assert(!pInvalid.isValid());
    assert(pInvalid.getId() == -1);
    assert(pInvalid.getName() == "Unknown");
    assert(pInvalid.getQuantity() == 0);
    assert(pInvalid.getPrice() == 0.0);
    assert(pInvalid.getPosition().row == -1 && pInvalid.getPosition().col == -1);
    assert(!pInvalid.collectItems(1));
    assert(!pInvalid.restockItems(5));

    Inventory inv;
    assert(inv.addProduct(p1));
    assert(!inv.addProduct(pInvalid));

    Product pDup(101, "Duplicate", 5, 100.0, 1, 1);
    assert(!inv.addProduct(pDup));

    // Copy returned by getProductById must not mutate Inventory copy
    Product copyP1;
    assert(inv.getProductById(101, copyP1));
    assert(copyP1.collectItems(5));
    assert(copyP1.getQuantity() == 20);
    Product verifyP1;
    assert(inv.getProductById(101, verifyP1));
    assert(verifyP1.getQuantity() == 25);

    // Stock changes go through Inventory
    assert(inv.collectProduct(101, 5));
    assert(!inv.collectProduct(101, 0));
    assert(!inv.collectProduct(101, 25));
    assert(inv.restockProduct(101, 10));
    assert(!inv.restockProduct(101, INT_MAX));
    assert(inv.getProductById(101, verifyP1));
    assert(verifyP1.getQuantity() == 30);

    // --- Phase 1: Warehouse & Shelf Tests ---
    Warehouse wh;
    assert(wh.isValidPosition(0, 0));
    assert(!wh.isValidPosition(-1, 0));
    assert(!wh.isValidPosition(6, 0));

    assert(placeProductShelf(wh, inv, 101));
    assert(!placeProductShelf(wh, inv, 101)); // Duplicate shelf
    assert(!placeProductShelf(wh, inv, 999)); // Unregistered product
    assert(wh.getCell(2, 3) == Warehouse::SHELF);
    assert(!wh.isWalkable(2, 3));

    assert(wh.placeObstacle(3, 3));
    assert(!wh.removeShelf(3, 3));
    assert(!wh.removeObstacle(2, 3));
    assert(wh.setPackingStation(5, 0));
    assert(!wh.setPackingStation(0, 0));
    assert(wh.isWalkable(5, 0));

    // --- Phase 2: Robot Tests ---
    Robot r1(1, 0, 0, 100);
    Robot r2(2, 4, 0, 10);
    Robot rLow(3, 0, 5, 3);
    Robot rBadId(0, 1, 1, 100);
    Robot rBlocked(4, 2, 3, 50);
    Robot rNotDeployed(5, 4, 4, 100);

    assert(r1.isValid() && r1.getIsActive() && r1.getStatus() == "IDLE");
    assert(!rBadId.isValid() && !rBadId.getIsActive() && rBadId.getStatus() == "INACTIVE");
    assert(rLow.getIsActive() && rLow.getStatus() == "LOW_BATTERY");

    assert(r1.deploy(wh));
    assert(!r1.deploy(wh)); // Duplicate deployment
    assert(r2.deploy(wh));
    assert(rLow.deploy(wh));
    assert(!rBadId.deploy(wh));
    assert(!rBlocked.deploy(wh));

    // isWalkable ignores robots, while isFree checks robotAt
    assert(wh.hasRobot(0, 0));
    assert(wh.isWalkable(0, 0));
    assert(!wh.isFree(0, 0));

    // Movement & battery
    assert(r1.moveStep(wh, 'R')); // (0,0) -> (0,1), 95%
    assert(!wh.hasRobot(0, 0) && wh.hasRobot(0, 1));
    assert(r1.getBatteryLevel() == 95 && r1.getStatus() == "IDLE");

    assert(!r1.moveTo(wh, 3, 3)); // Non-adjacent
    assert(!rNotDeployed.moveStep(wh, 'U')); // Not deployed
    assert(!rLow.moveStep(wh, 'D')); // < 5% battery
    assert(rLow.getIsActive() && rLow.getStatus() == "LOW_BATTERY");
    assert(rLow.recharge(20));
    assert(rLow.getStatus() == "IDLE");
    assert(rLow.moveStep(wh, 'D')); // 18%

    // Stepping onto P recharges to 100% and leaves fixed layout 'P' intact
    assert(r2.moveStep(wh, 'D')); // (4,0) -> (5,0) packing station
    assert(wh.hasRobot(5, 0));
    assert(wh.getCell(5, 0) == Warehouse::PACKING);
    assert(r2.getBatteryLevel() == 100);
    assert(r2.moveStep(wh, 'R')); // (5,0) -> (5,1), 95%
    assert(!wh.hasRobot(5, 0));
    assert(wh.getCell(5, 0) == Warehouse::PACKING);

    // Deactivation removes robot from robotAt without disturbing fixed cells
    r1.deactivate(wh);
    assert(!r1.getIsActive() && !r1.getIsDeployed() && r1.getStatus() == "INACTIVE");
    assert(!wh.hasRobot(0, 1));
    assert(!r1.moveStep(wh, 'R'));
    rBlocked.deactivate(wh);
    assert(wh.getCell(2, 3) == Warehouse::SHELF);

    assert(r1.activate());
    assert(r1.deploy(wh));
    assert(r1.moveStep(wh, 'R')); // (0,1) -> (0,2)

    cout << "All Phase 1 & 2 tests passed!" << endl;
    return 0;
}
