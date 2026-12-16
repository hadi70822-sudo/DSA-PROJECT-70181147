#ifndef ROBOT_H
#define ROBOT_H

#include <string>
#include "Position.h"
#include "PositionStack.h"
#include "Warehouse.h"

// Scoped enum for robot operational states (Phase 6+)
enum class RobotStatus {
    Available,
    Assigned,
    Moving,
    Collecting,
    Returning,
    Charging,
    Completed,
    LowBattery,
    Inactive
};

// Represents an autonomous warehouse robot with position, status, battery, and history
class Robot {
public:
    static const int MOVE_BATTERY_COST = 5;
    static const int MAX_MOVES_FULL_BATTERY = 20;

private:
    int robotId;
    Position position;
    RobotStatus statusEnum;
    int batteryLevel;
    bool isActive;
    bool isDeployed;
    int workloadTasks;
    int totalMoves;
    int crossingDelay; // Extra ticks remaining when crossing a congested '~' cell
    PositionStack history;

    void syncStatus();

public:
    Robot();
    Robot(int robotId, int r, int c, int batteryLevel = 100);

    // Disable copying so two Robot objects can never share the same grid occupancy
    Robot(const Robot&) = delete;
    Robot& operator=(const Robot&) = delete;

    bool isValid() const;

    int getId() const;
    Position getPosition() const;
    std::string getStatus() const;      // Preserves "IDLE"/"LOW_BATTERY"/"INACTIVE" for Phase 1-2 compatibility
    std::string getStatusLabel() const; // Human-readable Phase 6 enum name
    RobotStatus getStatusEnum() const;
    int getBatteryLevel() const;
    bool getIsActive() const;
    bool getIsDeployed() const;
    int getWorkloadTasks() const;
    int getTotalMoves() const;
    int getCrossingDelay() const;
    const PositionStack& getHistory() const;

    void setStatus(RobotStatus newStatus);
    void incrementWorkloadTasks();
    bool tickCrossingDelay(); // Returns true if robot is still crossing '~' and must wait this tick

    bool activate();
    void deactivate(Warehouse& wh);
    bool recharge(int amount);

    bool deploy(Warehouse& wh);
    bool moveTo(Warehouse& wh, int newR, int newC);
    bool moveStep(Warehouse& wh, char direction);
    void display() const;
};

std::string robotStatusToString(RobotStatus status);

#endif
