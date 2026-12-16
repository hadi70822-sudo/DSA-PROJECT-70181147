#include "Robot.h"
#include <iostream>
#include <cstdlib>

using namespace std;

string robotStatusToString(RobotStatus status) {
    switch (status) {
        case RobotStatus::Available:  return "Available";
        case RobotStatus::Assigned:   return "Assigned";
        case RobotStatus::Moving:     return "Moving";
        case RobotStatus::Collecting: return "Collecting";
        case RobotStatus::Returning:  return "Returning";
        case RobotStatus::Charging:   return "Charging";
        case RobotStatus::Completed:  return "Completed";
        case RobotStatus::LowBattery: return "LOW_BATTERY";
        case RobotStatus::Inactive:   return "INACTIVE";
    }
    return "INACTIVE";
}

void Robot::syncStatus() {
    if (!isValid() || !isActive) {
        statusEnum = RobotStatus::Inactive;
    } else if (batteryLevel < MOVE_BATTERY_COST) {
        statusEnum = RobotStatus::LowBattery;
    } else {
        statusEnum = RobotStatus::Available;
    }
}

Robot::Robot() {
    robotId = -1;
    position.row = -1;
    position.col = -1;
    statusEnum = RobotStatus::Inactive;
    batteryLevel = 0;
    isActive = false;
    isDeployed = false;
    workloadTasks = 0;
    totalMoves = 0;
    crossingDelay = 0;
}

Robot::Robot(int robotId, int r, int c, int batteryLevel) {
    isDeployed = false;
    workloadTasks = 0;
    totalMoves = 0;
    crossingDelay = 0;

    if (robotId > 0) {
        this->robotId = robotId;
    } else {
        cout << "Invalid robot ID (" << robotId << ")! Must be positive. Setting ID to -1." << endl;
        this->robotId = -1;
    }

    if (r >= 0 && c >= 0) {
        this->position.row = r;
        this->position.col = c;
    } else {
        cout << "Invalid negative robot coordinates (" << r << ", " << c
             << ")! Setting position to (-1, -1)." << endl;
        this->position.row = -1;
        this->position.col = -1;
    }

    if (batteryLevel < 0) {
        cout << "Invalid battery level (" << batteryLevel << ")! Setting to 0%." << endl;
        this->batteryLevel = 0;
    } else if (batteryLevel > 100) {
        cout << "Battery level (" << batteryLevel << ") exceeds 100%! Clamping to 100%." << endl;
        this->batteryLevel = 100;
    } else {
        this->batteryLevel = batteryLevel;
    }

    if (this->robotId <= 0) {
        this->isActive = false;
        this->statusEnum = RobotStatus::Inactive;
    } else if (this->batteryLevel == 0) {
        this->isActive = false;
        this->statusEnum = RobotStatus::LowBattery;
    } else {
        this->isActive = true;
        syncStatus();
    }
}

bool Robot::isValid() const {
    return robotId > 0;
}

int Robot::getId() const {
    return robotId;
}

Position Robot::getPosition() const {
    return position;
}

string Robot::getStatus() const {
    if (statusEnum == RobotStatus::Available) {
        return "IDLE";
    }
    return robotStatusToString(statusEnum);
}

string Robot::getStatusLabel() const {
    return robotStatusToString(statusEnum);
}

RobotStatus Robot::getStatusEnum() const {
    return statusEnum;
}

int Robot::getBatteryLevel() const {
    return batteryLevel;
}

bool Robot::getIsActive() const {
    return isActive;
}

bool Robot::getIsDeployed() const {
    return isDeployed;
}

int Robot::getWorkloadTasks() const {
    return workloadTasks;
}

int Robot::getTotalMoves() const {
    return totalMoves;
}

int Robot::getCrossingDelay() const {
    return crossingDelay;
}

const PositionStack& Robot::getHistory() const {
    return history;
}

void Robot::setStatus(RobotStatus newStatus) {
    statusEnum = newStatus;
}

void Robot::incrementWorkloadTasks() {
    workloadTasks++;
}

bool Robot::tickCrossingDelay() {
    if (crossingDelay > 0) {
        crossingDelay--;
        return true;
    }
    return false;
}

bool Robot::activate() {
    if (!isValid()) {
        cout << "Cannot activate: robot has an invalid ID." << endl;
        return false;
    }
    if (batteryLevel == 0) {
        cout << "Cannot activate Robot " << robotId << ": battery is 0%. Please recharge first." << endl;
        return false;
    }
    isActive = true;
    syncStatus();
    return true;
}

void Robot::deactivate(Warehouse& wh) {
    if (isDeployed) {
        wh.removeRobotAt(position.row, position.col);
        isDeployed = false;
    }
    crossingDelay = 0;
    isActive = false;
    statusEnum = RobotStatus::Inactive;
}

bool Robot::recharge(int amount) {
    if (!isValid()) {
        cout << "Cannot recharge: robot has an invalid ID." << endl;
        return false;
    }
    if (amount <= 0) {
        cout << "Invalid recharge amount for Robot " << robotId << "." << endl;
        return false;
    }
    if (amount >= 100 - batteryLevel) {
        batteryLevel = 100;
    } else {
        batteryLevel += amount;
    }

    if (statusEnum == RobotStatus::LowBattery) {
        isActive = true;
    }
    syncStatus();

    cout << "Robot " << robotId << " recharged. Battery: " << batteryLevel
         << "% (Status: " << getStatus() << ")" << endl;
    return true;
}

bool Robot::deploy(Warehouse& wh) {
    if (!isValid()) {
        cout << "Cannot deploy robot: invalid robot ID." << endl;
        return false;
    }
    if (isDeployed) {
        cout << "Cannot deploy Robot " << robotId << ": already deployed at ("
             << position.row << ", " << position.col << ")." << endl;
        return false;
    }
    if (!isActive) {
        cout << "Cannot deploy Robot " << robotId << ": robot is inactive (" << getStatus() << ")." << endl;
        return false;
    }
    if (!wh.placeRobotAt(robotId, position.row, position.col)) {
        cout << "Cannot deploy Robot " << robotId << " at (" << position.row
             << ", " << position.col << "): position is invalid or not free." << endl;
        return false;
    }
    isDeployed = true;
    crossingDelay = 0;
    history.clear();
    history.push(position);
    if (wh.getCell(position.row, position.col) == Warehouse::PACKING) {
        batteryLevel = 100;
    }
    syncStatus();
    cout << "Robot " << robotId << " deployed at (" << position.row
         << ", " << position.col << "). Status: " << getStatus() << endl;
    return true;
}

bool Robot::moveTo(Warehouse& wh, int newR, int newC) {
    if (!isValid()) {
        cout << "Cannot move: robot has an invalid ID." << endl;
        return false;
    }
    if (!isActive) {
        cout << "Cannot move Robot " << robotId << ": robot is inactive (" << getStatus() << ")." << endl;
        return false;
    }
    if (!isDeployed) {
        cout << "Cannot move Robot " << robotId << ": robot is not deployed on the warehouse." << endl;
        return false;
    }
    if (batteryLevel < MOVE_BATTERY_COST) {
        statusEnum = RobotStatus::LowBattery;
        cout << "Cannot move Robot " << robotId << ": battery too low ("
             << batteryLevel << "%). Needs at least " << MOVE_BATTERY_COST << "%." << endl;
        return false;
    }

    int rowDiff = abs(newR - position.row);
    int colDiff = abs(newC - position.col);
    if (rowDiff + colDiff != 1) {
        cout << "Invalid move for Robot " << robotId << ": must move 1 cell (up/down/left/right)." << endl;
        return false;
    }

    statusEnum = RobotStatus::Moving;
    if (!wh.moveRobotAt(position.row, position.col, newR, newC)) {
        syncStatus();
        cout << "Move blocked for Robot " << robotId << " to (" << newR << ", " << newC
             << "): cell is out of bounds or not free." << endl;
        return false;
    }

    position.row = newR;
    position.col = newC;
    batteryLevel -= MOVE_BATTERY_COST;
    totalMoves++;
    history.push(position);

    // Congested '~' cells cost 3 ticks total to cross (2 extra delay ticks after entering)
    if (wh.getCell(newR, newC) == Warehouse::CONGESTED) {
        crossingDelay = 2;
    }

    // Stepping onto the packing station recharges the robot to 100%
    if (wh.getCell(newR, newC) == Warehouse::PACKING) {
        batteryLevel = 100;
        isActive = true;
        statusEnum = RobotStatus::Available;
    } else if (batteryLevel == 0) {
        isActive = false;
        statusEnum = RobotStatus::LowBattery;
    } else {
        syncStatus();
    }

    cout << "Robot " << robotId << " moved to (" << position.row << ", " << position.col
         << "). Battery: " << batteryLevel << "% (Status: " << getStatus() << ")" << endl;
    return true;
}

bool Robot::moveStep(Warehouse& wh, char direction) {
    int nextR = position.row;
    int nextC = position.col;

    if (direction == 'U' || direction == 'u') {
        nextR--;
    } else if (direction == 'D' || direction == 'd') {
        nextR++;
    } else if (direction == 'L' || direction == 'l') {
        nextC--;
    } else if (direction == 'R' || direction == 'r') {
        nextC++;
    } else {
        cout << "Invalid direction '" << direction << "' for Robot " << robotId
             << ". Use U, D, L, or R." << endl;
        return false;
    }

    return moveTo(wh, nextR, nextC);
}

void Robot::display() const {
    cout << "Robot ID: " << robotId << endl;
    cout << "Robot Position: (" << position.row << ", " << position.col << ")" << endl;
    cout << "Robot Status: " << getStatusLabel() << endl;
    cout << "Battery Level: " << batteryLevel << "%" << endl;
    cout << "Active: " << (isActive ? "Yes" : "No") << endl;
    cout << "Deployed: " << (isDeployed ? "Yes" : "No") << endl;
    cout << "Workload (Tasks: " << workloadTasks << ", Moves: " << totalMoves << ")" << endl;
}
