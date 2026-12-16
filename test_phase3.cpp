#include <iostream>
#include <cassert>
#include <cstdlib>
#include "Position.h"
#include "Product.h"
#include "Inventory.h"
#include "Warehouse.h"
#include "Robot.h"
#include "Graph.h"

using namespace std;

static void assertValidPath(const Warehouse& wh, const Path& p, Position expectedStart, Position expectedGoal) {
    assert(p.found);
    assert(p.length >= 1);
    assert(p.steps[0].row == expectedStart.row && p.steps[0].col == expectedStart.col);
    assert(p.steps[p.length - 1].row == expectedGoal.row && p.steps[p.length - 1].col == expectedGoal.col);
    for (int i = 0; i < p.length; i++) {
        assert(wh.isWalkable(p.steps[i].row, p.steps[i].col));
        if (i > 0) {
            int dr = abs(p.steps[i].row - p.steps[i - 1].row);
            int dc = abs(p.steps[i].col - p.steps[i - 1].col);
            assert(dr + dc == 1);
        }
    }
}

int main() {
    cout << "=== Running Phase 3 (Graph & BFS) Assert Tests ===" << endl;

    // 1. Hand-built PositionQueue tests (including wrap-around and full/empty bounds)
    PositionQueue q;
    Position out;
    assert(q.isEmpty());
    assert(!q.isFull());
    assert(!q.dequeue(out));

    for (int i = 0; i < 36; i++) {
        assert(q.enqueue({i / 6, i % 6}));
    }
    assert(q.isFull());
    assert(!q.enqueue({0, 0})); // Queue full
    assert(q.size() == 36);

    for (int i = 0; i < 10; i++) {
        assert(q.dequeue(out));
        assert(out.row == i / 6 && out.col == i % 6);
    }
    // Enqueue 10 more to verify circular wrap-around
    for (int i = 0; i < 10; i++) {
        assert(q.enqueue({5, i}));
    }
    assert(q.isFull());
    assert(q.size() == 36);

    // 2. Unbuilt graph fails safely
    Graph emptyGraph;
    Path badPath = emptyGraph.findShortestPath({0, 0}, {0, 1});
    assert(!badPath.found && badPath.getDistance() == -1);

    // 3. Build warehouse layout for BFS tests
    Inventory inv;
    Product p1(101, "USB Cable", 20, 450.0, 2, 3);
    Product p2(102, "Keyboard", 15, 3500.0, 1, 1);
    Product pBoxed(103, "Boxed Item", 5, 500.0, 5, 5);
    assert(inv.addProduct(p1));
    assert(inv.addProduct(p2));
    assert(inv.addProduct(pBoxed));

    Warehouse wh;
    assert(placeProductShelf(wh, inv, 101)); // Shelf at (2, 3)
    assert(placeProductShelf(wh, inv, 102)); // Shelf at (1, 1)
    assert(placeProductShelf(wh, inv, 103)); // Shelf at (5, 5)
    assert(wh.placeObstacle(3, 3));
    assert(wh.setPackingStation(5, 0));

    // Box in (5, 5) shelf completely with obstacles at (4, 5) and (5, 4)
    assert(wh.placeObstacle(4, 5));
    assert(wh.placeObstacle(5, 4));

    Graph g(wh);
    // 36 cells - 3 shelves - 3 obstacles = 30 walkable vertices
    assert(g.getVertexCount() == 30);
    // Corner (0, 0) has 2 neighbors: (1, 0) and (0, 1)
    assert(g.getNeighborCount({0, 0}) == 2);

    // 4. Start equals goal
    Path same = g.findShortestPath({0, 0}, {0, 0});
    assertValidPath(wh, same, {0, 0}, {0, 0});
    assert(same.length == 1 && same.getDistance() == 0);

    // 5. Shortest path to packing station (0,0) -> (5,0) = 5 steps
    Path toPacking = g.findShortestPath({0, 0}, {5, 0});
    assertValidPath(wh, toPacking, {0, 0}, {5, 0});
    assert(toPacking.getDistance() == 5);

    // 6. Failure cases: invalid coords, shelf/obstacle start or goal, no route
    assert(!g.findShortestPath({-1, 0}, {0, 0}).found);
    assert(!g.findShortestPath({0, 0}, {6, 0}).found);
    assert(!g.findShortestPath({2, 3}, {0, 0}).found); // Shelf start
    assert(!g.findShortestPath({0, 0}, {3, 3}).found); // Obstacle goal

    // Create unreachable pocket at (4, 4) vs blocked cell? Let's block (0, 5) via (0, 4) & (1, 5)
    Warehouse whBlocked;
    assert(whBlocked.placeObstacle(0, 4));
    assert(whBlocked.placeObstacle(1, 5));
    Graph gBlocked(whBlocked);
    Path unreachable = gBlocked.findShortestPath({0, 0}, {0, 5});
    assert(!unreachable.found && unreachable.getDistance() == -1);

    // 7. Shelf pathfinding tests
    // From (0, 0) to shelf (2, 3): closest adjacent cell is (1, 3) or (2, 2), both distance 4
    Path toShelf = g.findPathToShelf({0, 0}, {2, 3});
    assert(toShelf.found);
    assert(toShelf.getDistance() == 4);
    Position endCell = toShelf.steps[toShelf.length - 1];
    assert(abs(endCell.row - 2) + abs(endCell.col - 3) == 1);
    assert(wh.isWalkable(endCell.row, endCell.col));

    // Already adjacent to shelf (1, 1) from (0, 1): distance 0
    Path alreadyNext = g.findPathToShelf({0, 1}, {1, 1});
    assert(alreadyNext.found && alreadyNext.length == 1 && alreadyNext.getDistance() == 0);

    // Boxed-in shelf at (5, 5): no reachable adjacent cell
    assert(!g.findPathToShelf({0, 0}, {5, 5}).found);

    // Non-shelf cell passed to findPathToShelf
    assert(!g.findPathToShelf({0, 0}, {0, 2}).found);
    assert(!g.findPathToShelf({0, 0}, {3, 3}).found);
    assert(!g.findPathToShelf({0, 0}, {-1, 0}).found);

    // 8. Robot avoidance tests (ignore robots by default vs avoid occupied cells on reroute)
    Robot r1(1, 0, 0, 100);
    Robot r2(2, 0, 1, 100);
    Robot r3(3, 1, 3, 100);
    assert(r1.deploy(wh));
    assert(r2.deploy(wh));
    assert(r3.deploy(wh));

    g.build(wh); // Refresh robot occupancy in graph

    // Default (avoidRobots = false): ignores robot at (0, 1), shortest path (0,0)->(0,1)->(0,2) = 2
    Path ignoreRobots = g.findShortestPath({0, 0}, {0, 2});
    assertValidPath(wh, ignoreRobots, {0, 0}, {0, 2});
    assert(ignoreRobots.getDistance() == 2);

    // Rerouting (avoidRobots = true): allows own start (0,0), avoids (0,1), routes via (1,0)->(2,0)->(2,1)->(2,2)->(1,2)->(0,2) = 6
    Path avoidRobotsPath = g.findShortestPath({0, 0}, {0, 2}, true);
    assertValidPath(wh, avoidRobotsPath, {0, 0}, {0, 2});
    for (int i = 1; i < avoidRobotsPath.length; i++) {
        assert(!wh.hasRobot(avoidRobotsPath.steps[i].row, avoidRobotsPath.steps[i].col));
    }
    assert(avoidRobotsPath.getDistance() == 6);

    // Goal occupied by another robot fails when avoidRobots = true
    assert(!g.findShortestPath({0, 0}, {0, 1}, true).found);
    // Start == goal on own robot cell still succeeds when avoidRobots = true
    assert(g.findShortestPath({0, 0}, {0, 0}, true).found);

    // Shelf path with avoidRobots = true avoids robot at (1, 3) and chooses another neighbor of (2, 3)
    Path shelfAvoid = g.findPathToShelf({0, 0}, {2, 3}, true);
    assert(shelfAvoid.found);
    Position shelfStop = shelfAvoid.steps[shelfAvoid.length - 1];
    assert(!wh.hasRobot(shelfStop.row, shelfStop.col));

    cout << "All Phase 3 tests passed!" << endl;
    return 0;
}
