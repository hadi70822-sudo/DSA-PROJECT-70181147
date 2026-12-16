#ifndef SQLITE_DATABASE_H
#define SQLITE_DATABASE_H

#include <string>
#include <vector>
#include "DatabaseManager.h"

// SQLite implementation of DatabaseManager. The data is kept in one file on this PC:
// no server and no password. The handle is void* so that this header does not need sqlite3.h.
class SqliteDatabase : public DatabaseManager {
private:
    void* conn;
    std::string path;        // database file that was opened
    int runId;               // id of the latest simulation_runs row; saveMovement() uses it
    std::string lastErr;

    std::string esc(const std::string& text) const;
    bool exec(const std::string& sql);

public:
    SqliteDatabase();
    ~SqliteDatabase();
    SqliteDatabase(const SqliteDatabase&) = delete;
    SqliteDatabase& operator=(const SqliteDatabase&) = delete;

    bool open();             // opens (or creates) the database file and its tables
    bool isConnected() const;
    std::string filePath() const;
    std::string lastError() const;

    bool begin();
    bool commit();
    bool rollback();

    bool loadProducts(std::vector<Product>& out);
    // All unfinished orders plus the latest 'maxFinished' finished ones, oldest first, with their tasks
    bool loadOrders(int maxFinished, std::vector<Order>& orders, std::vector<Task>& tasks,
                    int& lastTaskId, long long& lastArrivalSeq);
    bool orderExists(int id);   // also true for old orders that were not loaded

    bool saveProduct(const Product& product) override;
    bool saveOrder(const Order& order) override;
    bool saveTask(const Task& task) override;
    bool saveRobot(const Robot& robot) override;
    bool saveMovement(int step, int robotId, Position from, Position to) override;
    bool saveSimulationRun(const SimulationStats& stats) override;   // also sets the run id
};

#endif
