#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include "Product.h"
#include "OrderTask.h"
#include "Robot.h"
#include "Simulation.h"

// Interface for saving data. SqliteDatabase (SqliteDatabase.h/.cpp) implements every function with SQLite.
class DatabaseManager {
public:
    virtual bool saveProduct(const Product& product) = 0;       // products and inventory
    virtual bool saveOrder(const Order& order) = 0;
    virtual bool saveTask(const Task& task) = 0;
    virtual bool saveRobot(const Robot& robot) = 0;
    virtual bool saveMovement(int step, int robotId, Position from, Position to) = 0;
    virtual bool saveSimulationRun(const SimulationStats& stats) = 0;
    virtual ~DatabaseManager() {}
};

#endif
