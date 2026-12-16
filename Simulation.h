#ifndef SIMULATION_H
#define SIMULATION_H

#include <string>
#include "Inventory.h"
#include "Warehouse.h"
#include "Robot.h"
#include "Graph.h"
#include "OrderTask.h"
#include "ActivityLog.h"
#include "SimulationObserver.h"

enum class AllocationStrategy {
    NearestRobotFirst,
    LowestWorkloadFirst
};

struct RobotWorkload {
    int robotId;
    int tasksCompleted;
    int movesMade;
};

struct SimulationStats {
    static const int MAX_TRACKED_ROBOTS = 20;

    int ordersReceived;
    int ordersCompleted;
    int ordersFailed;
    int ordersCancelled;

    int totalRobots;
    int availableRobots;

    int totalTasks;
    int completedTasks;

    int totalMoves;
    int totalRouteDistance;
    int simulationSteps;

    int waitCount;
    int blockedMoveCount;
    int rerouteCount;

    RobotWorkload workloads[MAX_TRACKED_ROBOTS];
    int workloadCount;

    SimulationStats();
    void display() const;
};

enum class JobPhase {
    None,
    PreChargeAtP,
    GoToShelf,
    ReturnToP,
    StepOffP
};

struct RobotJob {
    int activeOrderId;
    int targetLineIdx;
    Position targetGoal;   // Walkable goal cell (adjacent to shelf, or 'P', or free cell)
    Position targetShelf;  // Shelf coordinate if GoToShelf
    JobPhase phase;
    Path currentPath;
    int pathStepIdx;
    int waitTicks;
    int sidestepCooldown;
    long long startedAt;   // lower = older job = gets the right of way

    RobotJob();
    void reset();
};

class SimulationController {
public:
    static const int MAX_ROBOTS = 20;
    static const int DEFAULT_STEP_LIMIT = 5000;
    static const int WAIT_BEFORE_REROUTE = 2;

private:
    Warehouse& wh;
    Inventory& inv;
    TaskManager& tm;
    ActivityLog& log;

    Robot* robots[MAX_ROBOTS];
    RobotJob jobs[MAX_ROBOTS];
    int robotCount;

    PathMode pathMode;
    AllocationStrategy allocStrategy;
    int stepLimit;
    int currentStep;
    long long nextJobNumber = 1;

    int totalMoves;
    int totalRouteDistance;
    int waitCount;
    int blockedMoveCount;
    int rerouteCount;
    int swapAttemptsPrevented;

    Graph graph;
    SimulationObserver* observer = nullptr;

    void notifyMove(const Robot& robot, Position from);

    int findRobotIndexById(int robotId) const;
    int findRobotIndexAt(Position pos) const;
    bool findNearestFreeNonPackingCell(Position from, Position& outCell) const;
    bool findBestShelfRoute(Position from, Position shelfPos, bool avoidRobots, Path& outPath) const;

    bool checkOrderFeasibleFromPacking(const Order& ord) const;
    bool planNextLegForOrder(int rIdx, Order* ord);
    int selectRobotForOrder(const Order& ord, Position& outFirstGoal) const;

    void assignPendingOrders();
    void handleArrivals();
    void moveRobotsOneTick();
    void ensureCanReachPacking(int rIdx);
    bool makeRoom(Position blocked, Position avoid, const bool locked[], bool lockedNow[]);
    void releaseRobotFromPacking(int rIdx);

public:
    SimulationController(Warehouse& warehouse, Inventory& inventory,
                         TaskManager& taskManager, ActivityLog& activityLog);

    void setPathMode(PathMode mode);
    void setAllocationStrategy(AllocationStrategy strategy);
    void setStepLimit(int limit);

    bool addRobot(Robot* robot);
    int getRobotCount() const;

    bool verifySafety() const;
    void stepOnce();
    void setObserver(SimulationObserver* newObserver);   // nullptr = nobody is watching
    Path getCurrentRoute(int robotId) const;             // planned route, for drawing it
    void runSimulation();

    SimulationStats getStats() const;
    int getSwapAttemptsPrevented() const;
    void displayRobots() const;
};

// Phase 11 controlled comparison experiments (all labeled as simulated results)
void runPhase11Comparisons();

#endif
