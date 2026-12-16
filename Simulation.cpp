#include "Simulation.h"
#include <iostream>
#include <climits>

using namespace std;


SimulationStats::SimulationStats() {
    ordersReceived = 0;
    ordersCompleted = 0;
    ordersFailed = 0;
    ordersCancelled = 0;
    totalRobots = 0;
    availableRobots = 0;
    totalTasks = 0;
    completedTasks = 0;
    totalMoves = 0;
    totalRouteDistance = 0;
    simulationSteps = 0;
    waitCount = 0;
    blockedMoveCount = 0;
    rerouteCount = 0;
    workloadCount = 0;
}

void SimulationStats::display() const {
    cout << "=== Simulation Statistics ===" << endl;
    cout << "Orders   -> Received: " << ordersReceived
         << ", Completed: " << ordersCompleted
         << ", Failed: " << ordersFailed
         << ", Cancelled: " << ordersCancelled << endl;
    cout << "Robots   -> Total: " << totalRobots
         << ", Available: " << availableRobots << endl;
    cout << "Tasks    -> Total: " << totalTasks
         << ", Completed: " << completedTasks << endl;
    cout << "Movement -> Moves: " << totalMoves
         << ", Route Distance: " << totalRouteDistance
         << ", Simulation Steps: " << simulationSteps << endl;
    cout << "Traffic  -> Waits: " << waitCount
         << ", Blocked Moves: " << blockedMoveCount
         << ", Reroutes: " << rerouteCount << endl;
    cout << "Workload per Robot:" << endl;
    for (int i = 0; i < workloadCount; i++) {
        cout << "  Robot #" << workloads[i].robotId
             << ": Tasks = " << workloads[i].tasksCompleted
             << ", Moves = " << workloads[i].movesMade << endl;
    }
}


RobotJob::RobotJob() {
    reset();
}

void RobotJob::reset() {
    activeOrderId = -1;
    targetLineIdx = -1;
    targetGoal = {-1, -1};
    targetShelf = {-1, -1};
    phase = JobPhase::None;
    currentPath = Path();
    pathStepIdx = 0;
    waitTicks = 0;
    sidestepCooldown = 0;
    startedAt = 0;
}



SimulationController::SimulationController(Warehouse& warehouse, Inventory& inventory,
                                           TaskManager& taskManager, ActivityLog& activityLog)
    : wh(warehouse), inv(inventory), tm(taskManager), log(activityLog) {
    robotCount = 0;
    for (int i = 0; i < MAX_ROBOTS; i++) {
        robots[i] = nullptr;
    }
    pathMode = PathMode::BFS;
    allocStrategy = AllocationStrategy::NearestRobotFirst;
    stepLimit = DEFAULT_STEP_LIMIT;
    currentStep = 0;
    totalMoves = 0;
    totalRouteDistance = 0;
    waitCount = 0;
    blockedMoveCount = 0;
    rerouteCount = 0;
    swapAttemptsPrevented = 0;
    graph.build(wh);
}

void SimulationController::setPathMode(PathMode mode) { pathMode = mode; }
void SimulationController::setAllocationStrategy(AllocationStrategy strategy) { allocStrategy = strategy; }
void SimulationController::setStepLimit(int limit) { if (limit > 0) stepLimit = limit; }

bool SimulationController::addRobot(Robot* robot) {
    if (robot == nullptr || !robot->isValid() || robotCount >= MAX_ROBOTS) {
        return false;
    }
    for (int i = 0; i < robotCount; i++) {
        if (robots[i]->getId() == robot->getId()) {
            return false;
        }
    }
    robots[robotCount] = robot;
    jobs[robotCount].reset();
    robotCount++;
    return true;
}

int SimulationController::getRobotCount() const { return robotCount; }
void SimulationController::setObserver(SimulationObserver* newObserver) { observer = newObserver; }

Path SimulationController::getCurrentRoute(int robotId) const {
    int i = findRobotIndexById(robotId);
    return i < 0 ? Path() : jobs[i].currentPath;
}

void SimulationController::notifyMove(const Robot& robot, Position from) {
    if (observer != nullptr) {
        observer->onRobotMoved(robot.getId(), from, robot.getPosition());
    }
}
int SimulationController::getSwapAttemptsPrevented() const { return swapAttemptsPrevented; }

int SimulationController::findRobotIndexById(int robotId) const {
    for (int i = 0; i < robotCount; i++) {
        if (robots[i]->getId() == robotId) {
            return i;
        }
    }
    return -1;
}

int SimulationController::findRobotIndexAt(Position pos) const {
    for (int i = 0; i < robotCount; i++) {
        if (robots[i]->getIsDeployed()) {
            Position p = robots[i]->getPosition();
            if (p.row == pos.row && p.col == pos.col) {
                return i;
            }
        }
    }
    return -1;
}

bool SimulationController::verifySafety() const {
    for (int i = 0; i < robotCount; i++) {
        if (!robots[i]->getIsDeployed()) {
            continue;
        }
        Position pi = robots[i]->getPosition();
        if (!wh.isWalkable(pi.row, pi.col) || !wh.hasRobot(pi.row, pi.col)) {
            return false;
        }
        for (int j = i + 1; j < robotCount; j++) {
            if (!robots[j]->getIsDeployed()) {
                continue;
            }
            Position pj = robots[j]->getPosition();
            if (pi.row == pj.row && pi.col == pj.col) {
                return false;
            }
        }
    }
    return true;
}

bool SimulationController::findBestShelfRoute(Position from, Position shelfPos,
                                              bool avoidRobots, Path& outPath) const {
    outPath = graph.findShelfPath(pathMode, from, shelfPos, avoidRobots);
    return outPath.found;
}

bool SimulationController::findNearestFreeNonPackingCell(Position from, Position& outCell) const {
    Position packing = wh.getPackingStation();
    Path best;
    for (int r = 0; r < Warehouse::ROWS; r++) {
        for (int c = 0; c < Warehouse::COLS; c++) {
            if (r == packing.row && c == packing.col) {
                continue;
            }
            if (!wh.isFree(r, c)) {
                continue;
            }
            Path p = graph.findPath(pathMode, from, {r, c}, true);
            if (p.found && (!best.found || p.getDistance() < best.getDistance())) {
                best = p;
                outCell = {r, c};
            }
        }
    }
    return best.found;
}

bool SimulationController::checkOrderFeasibleFromPacking(const Order& ord) const {
    if (!wh.hasPacking()) {
        return false;
    }
    Position packing = wh.getPackingStation();
    for (int i = 0; i < ord.getLineCount(); i++) {
        OrderLine line = ord.getLine(i);
        Product prod;
        if (!inv.getProductById(line.productId, prod)) {
            return false;
        }
        Path toShelf = graph.findShelfPath(pathMode, packing, prod.getPosition(), false);
        if (!toShelf.found) {
            return false;
        }
        Position adjCell = toShelf.steps[toShelf.length - 1];
        Path backToP = graph.findPath(pathMode, adjCell, packing, false);
        if (!backToP.found) {
            return false;
        }
        int roundTripMoves = toShelf.getDistance() + backToP.getDistance();
        if (roundTripMoves > Robot::MAX_MOVES_FULL_BATTERY) {
            return false; // Impossible to fit even one pickup + return in 20 moves
        }
    }
    return true;
}

int SimulationController::selectRobotForOrder(const Order& ord, Position& outFirstGoal) const {
    if (ord.getLineCount() <= 0) {
        return -1;
    }
    int bestIdx = -1;
    int bestDist = INT_MAX;
    int bestWorkload = INT_MAX;
    Position bestGoal = {-1, -1};

    for (int r = 0; r < robotCount; r++) {
        Robot* rob = robots[r];
        if (!rob->isValid() || !rob->getIsActive() || !rob->getIsDeployed()) {
            continue;
        }
        if (jobs[r].phase != JobPhase::None || rob->getStatusEnum() != RobotStatus::Available) {
            continue;
        }

        // Find nearest shelf among the order's lines from this robot
        int minShelfDist = INT_MAX;
        Position chosenGoal = {-1, -1};
        for (int i = 0; i < ord.getLineCount(); i++) {
            Product prod;
            if (!inv.getProductById(ord.getLine(i).productId, prod)) {
                continue;
            }
            Path p;
            if (findBestShelfRoute(rob->getPosition(), prod.getPosition(), false, p)) {
                if (p.getDistance() < minShelfDist) {
                    minShelfDist = p.getDistance();
                    chosenGoal = p.steps[p.length - 1];
                }
            }
        }
        if (minShelfDist == INT_MAX) {
            continue;
        }

        // Ensure robot can at least reach 'P' on current battery if it needs charging
        Position packing = wh.getPackingStation();
        Path toP = graph.findPath(pathMode, rob->getPosition(), packing, false);
        if (!toP.found || toP.getDistance() * Robot::MOVE_BATTERY_COST > rob->getBatteryLevel()) {
            continue;
        }

        int wl = rob->getWorkloadTasks();
        bool better = false;
        if (bestIdx == -1) {
            better = true;
        } else if (allocStrategy == AllocationStrategy::NearestRobotFirst) {
            better = (minShelfDist < bestDist) ||
                     (minShelfDist == bestDist && wl < bestWorkload);
        } else {
            better = (wl < bestWorkload) ||
                     (wl == bestWorkload && minShelfDist < bestDist);
        }

        if (better) {
            bestIdx = r;
            bestDist = minShelfDist;
            bestWorkload = wl;
            bestGoal = chosenGoal;
        }
    }

    outFirstGoal = bestGoal;
    return bestIdx;
}

bool SimulationController::planNextLegForOrder(int rIdx, Order* ord) {
    ensureCanReachPacking(rIdx);
    Robot* rob = robots[rIdx];
    RobotJob& job = jobs[rIdx];
    Position curr = rob->getPosition();
    Position packing = wh.getPackingStation();

    int bestLine = -1;
    Path bestPathToShelf;
    Path bestPathBackToP;
    int bestMoves = INT_MAX;

    for (int i = 0; i < ord->getLineCount(); i++) {
        OrderLine line = ord->getLine(i);
        if (line.pickedUp) {
            continue;
        }
        Product prod;
        if (!inv.getProductById(line.productId, prod)) {
            continue;
        }
        Path pToShelf;
        if (!findBestShelfRoute(curr, prod.getPosition(), false, pToShelf)) {
            continue;
        }
        Position adjCell = pToShelf.steps[pToShelf.length - 1];
        Path pBack = graph.findPath(pathMode, adjCell, packing, false);
        if (!pBack.found) {
            continue;
        }
        if (pToShelf.getDistance() < bestMoves) {
            bestMoves = pToShelf.getDistance();
            bestLine = i;
            bestPathToShelf = pToShelf;
            bestPathBackToP = pBack;
        }
    }

    if (bestLine == -1) {
        // Either all lines are picked up, or remaining lines became unreachable
        if (ord->allPickedUp()) {
            Path pHome = graph.findPath(pathMode, curr, packing, false);
            if (!pHome.found) {
                return false;
            }
            job.phase = JobPhase::ReturnToP;
            job.targetLineIdx = -1;
            job.targetGoal = packing;
            job.targetShelf = {-1, -1};
            job.currentPath = pHome;
            job.pathStepIdx = (pHome.length > 1) ? 1 : 0;
            job.waitTicks = 0;
            rob->setStatus(RobotStatus::Returning);
            return true;
        }
        return false;
    }

    int neededBattery = (bestPathToShelf.getDistance() + bestPathBackToP.getDistance()) *
                        Robot::MOVE_BATTERY_COST;

    if (rob->getBatteryLevel() >= neededBattery) {
        Product prod;
        inv.getProductById(ord->getLine(bestLine).productId, prod);
        job.phase = JobPhase::GoToShelf;
        job.targetLineIdx = bestLine;
        job.targetShelf = prod.getPosition();
        job.targetGoal = bestPathToShelf.steps[bestPathToShelf.length - 1];
        job.currentPath = bestPathToShelf;
        job.pathStepIdx = (bestPathToShelf.length > 1) ? 1 : 0;
        job.waitTicks = 0;
        rob->setStatus(RobotStatus::Assigned);

        Task* t = tm.findTask(ord->getId(), prod.getId());
        if (t != nullptr) {
            t->setAssignedRobotId(rob->getId());
            t->setStatus(TaskStatus::InProgress);
        }
        totalRouteDistance += bestPathToShelf.getDistance();
        return true;
    }

    Path pToCharge = graph.findPath(pathMode, curr, packing, false);
    if (!pToCharge.found || pToCharge.getDistance() * Robot::MOVE_BATTERY_COST > rob->getBatteryLevel()) {
        return false;
    }

    bool carryingAny = false;
    for (int i = 0; i < ord->getLineCount(); i++) {
        if (ord->getLine(i).pickedUp && !ord->getLine(i).delivered) {
            carryingAny = true;
            break;
        }
    }

    job.phase = carryingAny ? JobPhase::ReturnToP : JobPhase::PreChargeAtP;
    job.targetLineIdx = -1;
    job.targetShelf = {-1, -1};
    job.targetGoal = packing;
    job.currentPath = pToCharge;
    job.pathStepIdx = (pToCharge.length > 1) ? 1 : 0;
    job.waitTicks = 0;
    rob->setStatus(carryingAny ? RobotStatus::Returning : RobotStatus::Charging);
    totalRouteDistance += pToCharge.getDistance();
    log.addEntry(currentStep, "Robot #" + to_string(rob->getId()) +
                 " heading to P (" + (carryingAny ? "multi-trip delivery/charge" : "pre-charge") + ").");
    return true;
}

void SimulationController::releaseRobotFromPacking(int rIdx) {
    Robot* rob = robots[rIdx];
    Position packing = wh.getPackingStation();
    Position pos = rob->getPosition();
    if (pos.row == packing.row && pos.col == packing.col) {
        Position freeCell;
        if (findNearestFreeNonPackingCell(pos, freeCell)) {
            Path offPath = graph.findPath(pathMode, pos, freeCell, true);
            if (offPath.found && offPath.length > 1) {
                jobs[rIdx].reset();
                jobs[rIdx].phase = JobPhase::StepOffP;
                jobs[rIdx].targetGoal = freeCell;
                jobs[rIdx].currentPath = offPath;
                jobs[rIdx].pathStepIdx = 1;
                rob->setStatus(RobotStatus::Moving);
                return;
            }
        }
    }
    jobs[rIdx].reset();
    rob->setStatus(RobotStatus::Available);
}

void SimulationController::assignPendingOrders() {
 
    int deferredIds[TaskManager::MAX_ORDERS];
    int deferredCount = 0;

    while (tm.hasPendingOrders()) {
        int orderId = -1;
        tm.popNextPendingOrder(orderId);
        Order* ord = tm.findOrder(orderId);
        if (ord == nullptr || ord->getStatus() != OrderStatus::Pending) {
            continue;
        }

        ord->setStatus(OrderStatus::Processing);

        if (!checkOrderFeasibleFromPacking(*ord)) {
            tm.failOrder(orderId, inv, "Unreachable shelf or trip exceeds 20-move battery limit", &log);
            continue;
        }

        Position firstGoal;
        int rIdx = selectRobotForOrder(*ord, firstGoal);
        if (rIdx == -1) {
            ord->setStatus(OrderStatus::Pending);
            deferredIds[deferredCount++] = orderId;
            continue;
        }

        ord->setStatus(OrderStatus::Assigned);
        ord->setAssignedRobotId(robots[rIdx]->getId());
        jobs[rIdx].reset();
        jobs[rIdx].activeOrderId = orderId;
        jobs[rIdx].startedAt = nextJobNumber++;

        if (!planNextLegForOrder(rIdx, ord)) {
            tm.failOrder(orderId, inv, "Unable to plan safe battery route", &log);
            jobs[rIdx].reset();
            robots[rIdx]->setStatus(RobotStatus::Available);
            continue;
        }

        log.addEntry(currentStep, "Assigned Order #" + to_string(orderId) +
                     " to Robot #" + to_string(robots[rIdx]->getId()) + ".");
    }

    
    int activeDeployedRobots = 0;
    for (int i = 0; i < robotCount; i++) {
        if (robots[i]->isValid() && robots[i]->getIsActive() && robots[i]->getIsDeployed()) {
            activeDeployedRobots++;
        }
    }

    for (int i = 0; i < deferredCount; i++) {
        if (activeDeployedRobots == 0) {
            tm.failOrder(deferredIds[i], inv, "No active deployed robot available", &log);
        } else {
            
        }
    }
}

void SimulationController::handleArrivals() {
    Position packing = wh.getPackingStation();

    for (int i = 0; i < robotCount; i++) {
        Robot* rob = robots[i];
        RobotJob& job = jobs[i];
        if (job.phase == JobPhase::None) {
            continue;
        }

        Position pos = rob->getPosition();
        if (job.phase == JobPhase::StepOffP && (pos.row != packing.row || pos.col != packing.col)) {
            job.reset();
            rob->setStatus(RobotStatus::Available);
            continue;
        }
        if (pos.row != job.targetGoal.row || pos.col != job.targetGoal.col) {
            continue;
        }

        if (job.phase == JobPhase::StepOffP) {
            job.reset();
            rob->setStatus(RobotStatus::Available);
            continue;
        }

        Order* ord = tm.findOrder(job.activeOrderId);
        if (ord == nullptr || ord->getStatus() == OrderStatus::Cancelled ||
            ord->getStatus() == OrderStatus::Failed) {
            releaseRobotFromPacking(i);
            continue;
        }

        if (job.phase == JobPhase::PreChargeAtP) {
            log.addEntry(currentStep, "Robot #" + to_string(rob->getId()) +
                         " charged to 100% at P for Order #" + to_string(ord->getId()) + ".");
            if (!planNextLegForOrder(i, ord)) {
                tm.failOrder(ord->getId(), inv, "Failed planning after recharge", &log);
                releaseRobotFromPacking(i);
            }
        } else if (job.phase == JobPhase::GoToShelf) {
            int lineIdx = job.targetLineIdx;
            OrderLine line = ord->getLine(lineIdx);
            rob->setStatus(RobotStatus::Collecting);
            ord->setStatus(OrderStatus::InProgress);

            if (!inv.pickupReservedProduct(line.productId, line.quantity)) {
                tm.failOrder(ord->getId(), inv, "Stock pickup failed", &log);
                releaseRobotFromPacking(i);
                continue;
            }
            ord->markLinePickedUp(lineIdx);
            rob->incrementWorkloadTasks();
            log.addEntry(currentStep, "Robot #" + to_string(rob->getId()) +
                         " picked up Product " + to_string(line.productId) +
                         " x" + to_string(line.quantity) + " for Order #" + to_string(ord->getId()) + ".");

            if (!planNextLegForOrder(i, ord)) {
                tm.failOrder(ord->getId(), inv, "Failed planning return/next trip", &log);
                releaseRobotFromPacking(i);
            }
        } else if (job.phase == JobPhase::ReturnToP) {
            if (pos.row == packing.row && pos.col == packing.col) {
                for (int k = 0; k < ord->getLineCount(); k++) {
                    OrderLine line = ord->getLine(k);
                    if (line.pickedUp && !line.delivered) {
                        ord->markLineDelivered(k);
                        Task* t = tm.findTask(ord->getId(), line.productId);
                        if (t != nullptr) {
                            t->setStatus(TaskStatus::Completed);
                        }
                    }
                }

                if (ord->allDelivered()) {
                    ord->setStatus(OrderStatus::Completed);
                    rob->setStatus(RobotStatus::Completed);
                    log.addEntry(currentStep, "Order #" + to_string(ord->getId()) +
                                 " Completed at P by Robot #" + to_string(rob->getId()) + ".");
                    releaseRobotFromPacking(i);
                } else {
                    log.addEntry(currentStep, "Robot #" + to_string(rob->getId()) +
                                 " delivered partial trip at P; continuing Order #" + to_string(ord->getId()) + ".");
                    if (!planNextLegForOrder(i, ord)) {
                        tm.failOrder(ord->getId(), inv, "Failed planning continuation trip", &log);
                        releaseRobotFromPacking(i);
                    }
                }
            }
        }
    }
}


void SimulationController::ensureCanReachPacking(int rIdx) {
    Robot* rob = robots[rIdx];
    if (!rob->getIsDeployed()) return;
    Path home = graph.findPath(pathMode, rob->getPosition(), wh.getPackingStation(), false);
    if (!home.found) return;
    int needed = home.getDistance() * Robot::MOVE_BATTERY_COST;
    if (needed > 100) needed = 100;
    if (rob->getBatteryLevel() < needed) {
        rob->recharge(needed - rob->getBatteryLevel());
        log.addEntry(currentStep, "Robot #" + to_string(rob->getId()) + " got an emergency battery top-up.");
    }

    if (!rob->getIsActive() && rob->getBatteryLevel() > 0) rob->activate();
}


bool SimulationController::makeRoom(Position blocked, Position avoid, const bool locked[], bool lockedNow[]) {
    const int CELLS = Warehouse::ROWS * Warehouse::COLS;
    const int dRow[4] = {-1, 1, 0, 0};
    const int dCol[4] = {0, 0, -1, 1};
    int parent[CELLS];
    int queue[CELLS];
    for (int i = 0; i < CELLS; i++) parent[i] = -2;  

    int start = blocked.row * Warehouse::COLS + blocked.col;
    int first = findRobotIndexAt(blocked);
    if (first < 0 || locked[first]) return false;

    int head = 0, tail = 0, freeCell = -1;
    queue[tail++] = start;
    parent[start] = -1;
    while (head < tail && freeCell < 0) {
        int cell = queue[head++];
        for (int d = 0; d < 4 && freeCell < 0; d++) {
            int r = cell / Warehouse::COLS + dRow[d];
            int col = cell % Warehouse::COLS + dCol[d];
            if (!wh.isWalkable(r, col) || (r == avoid.row && col == avoid.col)) continue;
            int next = r * Warehouse::COLS + col;
            if (parent[next] != -2) continue;
            int other = findRobotIndexAt({r, col});
            if (other >= 0 && locked[other]) continue;
            parent[next] = cell;
            if (other < 0) freeCell = next;
            else queue[tail++] = next;
        }
    }
    if (freeCell < 0) return false;

    for (int to = freeCell; parent[to] >= 0; to = parent[to]) {
        int from = parent[to];
        Position fromPos = {from / Warehouse::COLS, from % Warehouse::COLS};
        int idx = findRobotIndexAt(fromPos);
        ensureCanReachPacking(idx);
        if (!robots[idx]->moveTo(wh, to / Warehouse::COLS, to % Warehouse::COLS)) return false;
        totalMoves++;
        notifyMove(*robots[idx], fromPos);
        jobs[idx].currentPath = Path();   
        lockedNow[idx] = true;
        rerouteCount++;
        log.addEntry(currentStep, "Robot #" + to_string(robots[idx]->getId()) + " moved aside to give way.");
    }
    return true;
}


void SimulationController::moveRobotsOneTick() {
    bool locked[MAX_ROBOTS] = {false};  
    int order[MAX_ROBOTS];
    int active = 0;
    for (int i = 0; i < robotCount; i++) {
        if (jobs[i].phase == JobPhase::None) continue;
        int k = active++;
        while (k > 0) {
            const RobotJob& a = jobs[i];
            const RobotJob& b = jobs[order[k - 1]];
            bool aLast = a.phase == JobPhase::StepOffP, bLast = b.phase == JobPhase::StepOffP;
            bool before = aLast != bLast ? bLast : a.startedAt < b.startedAt;
            if (!before) break;
            order[k] = order[k - 1];
            k--;
        }
        order[k] = i;
    }

    for (int n = 0; n < active; n++) {
        int i = order[n];
        if (locked[i]) continue;
        locked[i] = true;
        Robot* rob = robots[i];
        RobotJob& job = jobs[i];
        if (rob->tickCrossingDelay()) continue;   

        Position curr = rob->getPosition();
        if (curr.row == job.targetGoal.row && curr.col == job.targetGoal.col) continue;
        if (!job.currentPath.found || job.pathStepIdx >= job.currentPath.length) {
            job.currentPath = graph.findPath(pathMode, curr, job.targetGoal, false);
            job.pathStepIdx = 1;
        }
        if (!job.currentPath.found || job.pathStepIdx >= job.currentPath.length) {
            waitCount++;
            continue;
        }

        Position next = job.currentPath.steps[job.pathStepIdx];
        if (!wh.isFree(next.row, next.col)) {
            blockedMoveCount++;
            if (!makeRoom(next, curr, locked, locked)) {
                waitCount++;
                
                if (++job.waitTicks > 6) {
                    job.startedAt = nextJobNumber++;
                    job.waitTicks = 0;
                }
                continue;
            }
        }

        ensureCanReachPacking(i);
        if (rob->moveTo(wh, next.row, next.col)) {
            RobotStatus status = RobotStatus::Moving;
            if (job.phase == JobPhase::ReturnToP) status = RobotStatus::Returning;
            else if (job.phase == JobPhase::PreChargeAtP) status = RobotStatus::Charging;
            rob->setStatus(status);
            totalMoves++;
            notifyMove(*rob, curr);
            job.pathStepIdx++;
            job.waitTicks = 0;
        } else {
            blockedMoveCount++;
            waitCount++;
        }
    }
}

void SimulationController::stepOnce() {
    currentStep++;
    graph.build(wh);

    for (int i = 0; i < robotCount; i++) {
        if (jobs[i].phase == JobPhase::None) ensureCanReachPacking(i);
    }

  
    Position packing = wh.getPackingStation();
    for (int i = 0; i < robotCount; i++) {
        if (jobs[i].phase == JobPhase::None && robots[i]->getIsDeployed()) {
            Position p = robots[i]->getPosition();
            if (p.row == packing.row && p.col == packing.col) {
                releaseRobotFromPacking(i);
            }
        }
    }

    handleArrivals();

    
    bool hasFreeRobot = false;
    for (int i = 0; i < robotCount; i++) {
        if (robots[i]->isValid() && robots[i]->getIsActive() && robots[i]->getIsDeployed() &&
            jobs[i].phase == JobPhase::None && robots[i]->getStatusEnum() == RobotStatus::Available) {
            hasFreeRobot = true;
            break;
        }
    }
    if (hasFreeRobot) {
        
        int deferIds[TaskManager::MAX_ORDERS];
        int deferPriority[TaskManager::MAX_ORDERS];
        int deferCount = 0;

        while (tm.hasPendingOrders()) {
            bool robotFree = false;
            for (int r = 0; r < robotCount; r++) {
                if (jobs[r].phase == JobPhase::None && robots[r]->getStatusEnum() == RobotStatus::Available) {
                    robotFree = true;
                }
            }
            if (!robotFree) {
                break;   // leave the order in its queue, so priority and arrival order are kept
            }
            int orderId = -1;
            tm.popNextPendingOrder(orderId);
            Order* ord = tm.findOrder(orderId);
            if (ord == nullptr || ord->getStatus() != OrderStatus::Pending) {
                continue;
            }

            ord->setStatus(OrderStatus::Processing);
            if (!checkOrderFeasibleFromPacking(*ord)) {
                tm.failOrder(orderId, inv, "Unreachable shelf or trip exceeds 20-move battery limit", &log);
                continue;
            }

            Position firstGoal;
            int rIdx = selectRobotForOrder(*ord, firstGoal);
            if (rIdx == -1) {
                ord->setStatus(OrderStatus::Pending);
                deferIds[deferCount] = orderId;
                deferPriority[deferCount] = ord->getPriority();
                deferCount++;
               
                bool anyLeft = false;
                for (int r = 0; r < robotCount; r++) {
                    if (jobs[r].phase == JobPhase::None && robots[r]->getStatusEnum() == RobotStatus::Available) {
                        anyLeft = true;
                        break;
                    }
                }
                if (!anyLeft) {
                    break;
                }
                continue;
            }

            ord->setStatus(OrderStatus::Assigned);
            ord->setAssignedRobotId(robots[rIdx]->getId());
            jobs[rIdx].reset();
            jobs[rIdx].activeOrderId = orderId;
            jobs[rIdx].startedAt = nextJobNumber++;

            if (!planNextLegForOrder(rIdx, ord)) {
                tm.failOrder(orderId, inv, "Unable to plan safe battery route", &log);
                jobs[rIdx].reset();
                robots[rIdx]->setStatus(RobotStatus::Available);
                continue;
            }
            log.addEntry(currentStep, "Assigned Order #" + to_string(orderId) +
                         " to Robot #" + to_string(robots[rIdx]->getId()) + ".");
        }

        
        for (int i = 0; i < deferCount; i++) {
            Order* ord = tm.findOrder(deferIds[i]);
            if (ord != nullptr) {
                
                (void)deferPriority[i];
            }
        }
    }

    moveRobotsOneTick();
    handleArrivals();
    if (observer != nullptr) {
        observer->onStepFinished(currentStep);
    }
}

void SimulationController::runSimulation() {
    int idleTicksWithPending = 0;
    const int lastStep = currentStep + stepLimit;   
    graph.build(wh);

    while (currentStep < lastStep) {
        
        bool anyJobActive = false;
        for (int i = 0; i < robotCount; i++) {
            if (jobs[i].phase != JobPhase::None) {
                anyJobActive = true;
                break;
            }
        }

        
        bool anyPendingOrder = tm.hasPendingOrders();
        if (!anyPendingOrder) {
            for (int i = 0; i < tm.getOrderCount(); i++) {
                if (tm.getOrderAt(i).getStatus() == OrderStatus::Pending) {
                    anyPendingOrder = true;
                    break;
                }
            }
        }

        if (!anyJobActive && !anyPendingOrder) {
            break;
        }

  
        if (!tm.hasPendingOrders() && anyPendingOrder) {
            for (int i = 0; i < tm.getOrderCount(); i++) {
                int oid = tm.getOrderAt(i).getId();
                Order* ord = tm.findOrder(oid);
                if (ord != nullptr && ord->getStatus() == OrderStatus::Pending) {
                    if (!checkOrderFeasibleFromPacking(*ord)) {
                        tm.failOrder(oid, inv, "Unreachable shelf or exceeds 20-move battery limit", &log);
                        continue;
                    }
                    Position fg;
                    int rIdx = selectRobotForOrder(*ord, fg);
                    if (rIdx != -1) {
                        ord->setStatus(OrderStatus::Assigned);
                        ord->setAssignedRobotId(robots[rIdx]->getId());
                        jobs[rIdx].reset();
                        jobs[rIdx].activeOrderId = oid;
                        jobs[rIdx].startedAt = nextJobNumber++;
                        if (!planNextLegForOrder(rIdx, ord)) {
                            tm.failOrder(oid, inv, "Unable to plan safe battery route", &log);
                            jobs[rIdx].reset();
                            robots[rIdx]->setStatus(RobotStatus::Available);
                        }
                    }
                }
            }
        }

        int beforeMoves = totalMoves;
        stepOnce();
        if (totalMoves == beforeMoves && !anyJobActive) {
            idleTicksWithPending++;
            if (idleTicksWithPending >= 3) {
                // Fail remaining unservable pending orders (e.g., no valid deployed robot)
                for (int i = 0; i < tm.getOrderCount(); i++) {
                    int oid = tm.getOrderAt(i).getId();
                    if (tm.getOrderAt(i).getStatus() == OrderStatus::Pending) {
                        tm.failOrder(oid, inv, "No free/eligible robot available", &log);
                    }
                }
                break;
            }
        } else {
            idleTicksWithPending = 0;
        }
    }

    // Step limit reached: fail any incomplete in-progress/pending orders and release/return stock
    if (currentStep >= lastStep) {
        for (int i = 0; i < tm.getOrderCount(); i++) {
            OrderStatus st = tm.getOrderAt(i).getStatus();
            if (st == OrderStatus::Pending || st == OrderStatus::Processing ||
                st == OrderStatus::Assigned || st == OrderStatus::InProgress) {
                tm.failOrder(tm.getOrderAt(i).getId(), inv, "Simulation step limit reached", &log);
            }
        }
        for (int r = 0; r < robotCount; r++) {
            jobs[r].reset();
            if (robots[r]->isValid() && robots[r]->getIsActive()) {
                robots[r]->setStatus(RobotStatus::Available);
            }
        }
    }
}

SimulationStats SimulationController::getStats() const {
    SimulationStats s;
    s.ordersReceived = tm.getOrderCount();
    for (int i = 0; i < tm.getOrderCount(); i++) {
        OrderStatus st = tm.getOrderAt(i).getStatus();
        if (st == OrderStatus::Completed) s.ordersCompleted++;
        else if (st == OrderStatus::Failed) s.ordersFailed++;
        else if (st == OrderStatus::Cancelled) s.ordersCancelled++;
    }

    s.totalRobots = robotCount;
    for (int i = 0; i < robotCount; i++) {
        if (robots[i]->isValid() && robots[i]->getIsActive() &&
            robots[i]->getIsDeployed() && jobs[i].phase == JobPhase::None) {
            s.availableRobots++;
        }
        if (s.workloadCount < SimulationStats::MAX_TRACKED_ROBOTS) {
            s.workloads[s.workloadCount].robotId = robots[i]->getId();
            s.workloads[s.workloadCount].tasksCompleted = robots[i]->getWorkloadTasks();
            s.workloads[s.workloadCount].movesMade = robots[i]->getTotalMoves();
            s.workloadCount++;
        }
    }

    s.totalTasks = tm.getTaskCount();
    for (int i = 0; i < tm.getTaskCount(); i++) {
        if (tm.getTaskAt(i).getStatus() == TaskStatus::Completed) {
            s.completedTasks++;
        }
    }

    s.totalMoves = totalMoves;
    s.totalRouteDistance = totalRouteDistance;
    s.simulationSteps = currentStep;
    s.waitCount = waitCount;
    s.blockedMoveCount = blockedMoveCount;
    s.rerouteCount = rerouteCount;
    return s;
}

void SimulationController::displayRobots() const {
    if (robotCount == 0) {
        cout << "No robots registered in simulation." << endl;
        return;
    }
    for (int i = 0; i < robotCount; i++) {
        robots[i]->display();
        if (i < robotCount - 1) {
            cout << "------------------------" << endl;
        }
    }
}

// --- Phase 11 Controlled Comparisons ---

static SimulationStats runScenario(int numRobots, PathMode mode, AllocationStrategy strat, bool congestedLayout) {
    Inventory inv;
    inv.addProduct(Product(101, "USB Cable", 50, 450.0, 2, 3));
    inv.addProduct(Product(102, "Keyboard", 50, 3500.0, 1, 1));
    inv.addProduct(Product(103, "Mouse", 50, 1200.0, 4, 4));

    Warehouse wh;
    placeProductShelf(wh, inv, 101);
    placeProductShelf(wh, inv, 102);
    placeProductShelf(wh, inv, 103);
    wh.placeObstacle(3, 3);
    wh.setPackingStation(5, 0);

    if (congestedLayout) {
        wh.placeCongested(0, 1);
        wh.placeCongested(1, 2);
        wh.placeCongested(2, 2);
        wh.placeCongested(3, 0);
        wh.placeCongested(4, 1);
    }

    TaskManager tm;
    ActivityLog log;

    Order o1(1, 1);
    o1.addLine(101, 2);
    o1.addLine(102, 1);
    tm.acceptOrder(o1, inv, wh, &log);

    Order o2(2, 0);
    o2.addLine(103, 3);
    tm.acceptOrder(o2, inv, wh, &log);

    Order o3(3, 2);
    o3.addLine(101, 1);
    o3.addLine(103, 1);
    tm.acceptOrder(o3, inv, wh, &log);

    SimulationController sim(wh, inv, tm, log);
    sim.setPathMode(mode);
    sim.setAllocationStrategy(strat);

    Robot r1(1, 0, 0, 100);
    Robot r2(2, 0, 5, 100);
    Robot r3(3, 5, 2, 100);
    if (numRobots >= 1) { r1.deploy(wh); sim.addRobot(&r1); }
    if (numRobots >= 2) { r2.deploy(wh); sim.addRobot(&r2); }
    if (numRobots >= 3) { r3.deploy(wh); sim.addRobot(&r3); }

    sim.runSimulation();
    return sim.getStats();
}

void runPhase11Comparisons() {
    cout << "\n=== Phase 11 Controlled Comparisons (Simulated Results) ===" << endl;

    cout << "\n1) Simulated Comparison by Robot Count (BFS, NearestRobotFirst, Open Layout):" << endl;
    for (int rc = 1; rc <= 3; rc++) {
        SimulationStats s = runScenario(rc, PathMode::BFS, AllocationStrategy::NearestRobotFirst, false);
        cout << "  Robots=" << rc << " -> Completed=" << s.ordersCompleted << "/" << s.ordersReceived
             << ", Steps=" << s.simulationSteps << ", Moves=" << s.totalMoves
             << ", Waits=" << s.waitCount << ", Reroutes=" << s.rerouteCount << endl;
    }

    cout << "\n2) Simulated Comparison: BFS vs Dijkstra (2 Robots, Congested Layout):" << endl;
    SimulationStats sBfs = runScenario(2, PathMode::BFS, AllocationStrategy::NearestRobotFirst, true);
    SimulationStats sDij = runScenario(2, PathMode::DIJKSTRA, AllocationStrategy::NearestRobotFirst, true);
    cout << "  BFS      -> Completed=" << sBfs.ordersCompleted << ", Steps=" << sBfs.simulationSteps
         << ", Moves=" << sBfs.totalMoves << endl;
    cout << "  Dijkstra -> Completed=" << sDij.ordersCompleted << ", Steps=" << sDij.simulationSteps
         << ", Moves=" << sDij.totalMoves << endl;

    cout << "\n3) Simulated Comparison: Allocation Strategies (2 Robots, BFS, Open Layout):" << endl;
    SimulationStats sNear = runScenario(2, PathMode::BFS, AllocationStrategy::NearestRobotFirst, false);
    SimulationStats sWork = runScenario(2, PathMode::BFS, AllocationStrategy::LowestWorkloadFirst, false);
    cout << "  NearestRobotFirst   -> Steps=" << sNear.simulationSteps << ", Moves=" << sNear.totalMoves << endl;
    cout << "  LowestWorkloadFirst -> Steps=" << sWork.simulationSteps << ", Moves=" << sWork.totalMoves << endl;

    cout << "\n4) Simulated Comparison: Open vs Congested Layout (2 Robots, Dijkstra):" << endl;
    SimulationStats sOpen = runScenario(2, PathMode::DIJKSTRA, AllocationStrategy::NearestRobotFirst, false);
    SimulationStats sCong = runScenario(2, PathMode::DIJKSTRA, AllocationStrategy::NearestRobotFirst, true);
    cout << "  Open Layout      -> Steps=" << sOpen.simulationSteps << ", Moves=" << sOpen.totalMoves << endl;
    cout << "  Congested Layout -> Steps=" << sCong.simulationSteps << ", Moves=" << sCong.totalMoves << endl;
}
