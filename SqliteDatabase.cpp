#ifdef _WIN32
#include <direct.h>   // _wmkdir
#include <wchar.h>    // _wgetenv
#endif
#include <cstdlib>
#include "sqlite3.h"
#include "SqliteDatabase.h"

using namespace std;

static sqlite3* C(void* p) { return static_cast<sqlite3*>(p); }

// Tables are created automatically on the first run
static const char* SCHEMA =
    "CREATE TABLE IF NOT EXISTS products (id INTEGER PRIMARY KEY, name TEXT NOT NULL, quantity INTEGER NOT NULL,"
    " reserved INTEGER NOT NULL DEFAULT 0, price REAL NOT NULL, shelf_row INTEGER NOT NULL, shelf_col INTEGER NOT NULL);"
    "CREATE TABLE IF NOT EXISTS robots (id INTEGER PRIMARY KEY, row_pos INTEGER, col_pos INTEGER, battery INTEGER,"
    " status TEXT, workload INTEGER, total_moves INTEGER);"
    "CREATE TABLE IF NOT EXISTS orders (id INTEGER PRIMARY KEY, priority INTEGER, status TEXT, robot_id INTEGER,"
    " arrival_seq INTEGER NOT NULL DEFAULT 0);"
    "CREATE TABLE IF NOT EXISTS order_lines (order_id INTEGER, line_no INTEGER, product_id INTEGER, quantity INTEGER,"
    " picked_up INTEGER, delivered INTEGER, PRIMARY KEY (order_id, line_no));"
    "CREATE TABLE IF NOT EXISTS tasks (id INTEGER PRIMARY KEY, order_id INTEGER, product_id INTEGER, quantity INTEGER,"
    " pickup_row INTEGER, pickup_col INTEGER, delivery_row INTEGER, delivery_col INTEGER, robot_id INTEGER,"
    " priority INTEGER, status TEXT);"
    "CREATE TABLE IF NOT EXISTS simulation_runs (id INTEGER PRIMARY KEY AUTOINCREMENT,"
    " ran_at TEXT DEFAULT CURRENT_TIMESTAMP, orders_received INTEGER, orders_completed INTEGER,"
    " orders_failed INTEGER, orders_cancelled INTEGER, total_moves INTEGER, total_route_distance INTEGER,"
    " steps INTEGER, waits INTEGER, blocked_moves INTEGER, reroutes INTEGER);"
    "CREATE TABLE IF NOT EXISTS movements (id INTEGER PRIMARY KEY AUTOINCREMENT, run_id INTEGER, step INTEGER,"
    " robot_id INTEGER, from_row INTEGER, from_col INTEGER, to_row INTEGER, to_col INTEGER);";

SqliteDatabase::SqliteDatabase() : conn(nullptr), runId(0) {}

SqliteDatabase::~SqliteDatabase() {
    if (conn != nullptr) sqlite3_close(C(conn));
}

bool SqliteDatabase::open() {
    if (conn != nullptr) { sqlite3_close(C(conn)); conn = nullptr; }
    sqlite3* handle = nullptr;
    int result;
#ifdef _WIN32
    // Each Windows user gets a private folder: %APPDATA%\WarehouseSim
    // Wide characters are used so that non-English user names also work
    const wchar_t* appData = _wgetenv(L"APPDATA");
    wstring file = L"warehouse.db";
    if (appData != nullptr) {
        wstring folder = wstring(appData) + L"\\WarehouseSim";
        _wmkdir(folder.c_str());   // fails harmlessly if the folder already exists
        file = folder + L"\\warehouse.db";
    }
    path = appData != nullptr ? "%APPDATA%\\WarehouseSim\\warehouse.db" : "warehouse.db";
    result = sqlite3_open16(file.c_str(), &handle);
#else
    path = "warehouse.db";
    result = sqlite3_open(path.c_str(), &handle);
#endif
    if (result != SQLITE_OK) {
        lastErr = handle != nullptr ? sqlite3_errmsg(handle) : "out of memory";
        sqlite3_close(handle);
        return false;
    }
    sqlite3_busy_timeout(handle, 3000);
    conn = handle;
    if (!exec(SCHEMA)) {
        sqlite3_close(handle);
        conn = nullptr;
        return false;
    }
    // A database made by the previous version has no arrival_seq column yet
    sqlite3_exec(handle, "ALTER TABLE orders ADD COLUMN arrival_seq INTEGER NOT NULL DEFAULT 0",
                 nullptr, nullptr, nullptr);   // fails harmlessly if it exists
    return true;
}

bool SqliteDatabase::isConnected() const { return conn != nullptr; }
string SqliteDatabase::filePath() const { return path; }
string SqliteDatabase::lastError() const { return lastErr; }

// Doubles every single quote, so that names like O'Neil are stored safely
string SqliteDatabase::esc(const string& text) const {
    string out;
    for (char ch : text) {
        out += ch;
        if (ch == '\'') out += ch;
    }
    return out;
}

bool SqliteDatabase::exec(const string& sql) {
    if (conn == nullptr) { lastErr = "Database is not open"; return false; }
    if (sqlite3_exec(C(conn), sql.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        lastErr = sqlite3_errmsg(C(conn));
        return false;
    }
    return true;
}

bool SqliteDatabase::begin()    { return exec("BEGIN"); }
bool SqliteDatabase::commit()   { return exec("COMMIT"); }
bool SqliteDatabase::rollback() { return exec("ROLLBACK"); }

bool SqliteDatabase::loadProducts(vector<Product>& out) {
    out.clear();
    if (conn == nullptr) { lastErr = "Database is not open"; return false; }
    sqlite3_stmt* query = nullptr;
    if (sqlite3_prepare_v2(C(conn), "SELECT id, name, quantity, price, shelf_row, shelf_col FROM products ORDER BY id",
                           -1, &query, nullptr) != SQLITE_OK) {
        lastErr = sqlite3_errmsg(C(conn));
        return false;
    }
    int step;
    while ((step = sqlite3_step(query)) == SQLITE_ROW) {
        const unsigned char* name = sqlite3_column_text(query, 1);
        out.push_back(Product(sqlite3_column_int(query, 0), name ? reinterpret_cast<const char*>(name) : "",
                              sqlite3_column_int(query, 2), sqlite3_column_double(query, 3),
                              sqlite3_column_int(query, 4), sqlite3_column_int(query, 5)));
    }
    if (step != SQLITE_DONE) lastErr = sqlite3_errmsg(C(conn));
    sqlite3_finalize(query);
    return step == SQLITE_DONE;
}

// Runs a SELECT and returns every row as integers, except text columns listed by the caller
static bool readRows(sqlite3* db, const string& sql, vector<vector<string>>& rows, string& error) {
    rows.clear();
    sqlite3_stmt* query = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &query, nullptr) != SQLITE_OK) {
        error = sqlite3_errmsg(db);
        return false;
    }
    int step;
    while ((step = sqlite3_step(query)) == SQLITE_ROW) {
        vector<string> row;
        for (int i = 0; i < sqlite3_column_count(query); i++) {
            const unsigned char* value = sqlite3_column_text(query, i);
            row.push_back(value ? reinterpret_cast<const char*>(value) : "0");
        }
        rows.push_back(row);
    }
    if (step != SQLITE_DONE) error = sqlite3_errmsg(db);
    sqlite3_finalize(query);
    return step == SQLITE_DONE;
}

bool SqliteDatabase::orderExists(int id) {
    vector<vector<string>> rows;
    return conn != nullptr && readRows(C(conn), "SELECT id FROM orders WHERE id = " + to_string(id), rows, lastErr)
           && !rows.empty();
}

bool SqliteDatabase::loadOrders(int maxFinished, vector<Order>& orders, vector<Task>& tasks,
                                int& lastTaskId, long long& lastArrivalSeq) {
    orders.clear();
    tasks.clear();
    lastTaskId = 0;
    lastArrivalSeq = 0;
    if (conn == nullptr) { lastErr = "Database is not open"; return false; }

    vector<vector<string>> rows;
    if (!readRows(C(conn), "SELECT (SELECT COALESCE(MAX(id), 0) FROM tasks), "
                           "(SELECT COALESCE(MAX(arrival_seq), 0) FROM orders)", rows, lastErr)) return false;
    lastTaskId = atoi(rows[0][0].c_str());
    lastArrivalSeq = atoll(rows[0][1].c_str());

    const string finished = "('Completed', 'Failed', 'Cancelled')";
    if (!readRows(C(conn), "SELECT id, priority, status, robot_id, arrival_seq FROM orders WHERE status NOT IN " +
                  finished + " OR id IN (SELECT id FROM orders WHERE status IN " + finished +
                  " ORDER BY arrival_seq DESC LIMIT " + to_string(maxFinished) + ") ORDER BY arrival_seq, id",
                  rows, lastErr)) return false;

    for (const vector<string>& row : rows) {
        int id = atoi(row[0].c_str());
        Order order(id, atoi(row[1].c_str()));
        vector<vector<string>> lines;
        if (!readRows(C(conn), "SELECT product_id, quantity, picked_up, delivered FROM order_lines WHERE order_id = " +
                      to_string(id) + " ORDER BY line_no", lines, lastErr)) return false;
        for (const vector<string>& line : lines) {
            order.addLine(atoi(line[0].c_str()), atoi(line[1].c_str()));
            if (line[2] == "1") order.markLinePickedUp(order.getLineCount() - 1);
            if (line[3] == "1") order.markLineDelivered(order.getLineCount() - 1);
        }
        OrderStatus status = row[2] == orderStatusToString(OrderStatus::Completed) ? OrderStatus::Completed
                           : row[2] == orderStatusToString(OrderStatus::Failed)    ? OrderStatus::Failed
                           : row[2] == orderStatusToString(OrderStatus::Cancelled) ? OrderStatus::Cancelled
                                                                                   : OrderStatus::Pending;
        order.setStatus(status);
        int robot = atoi(row[3].c_str());
        if (robot > 0) order.setAssignedRobotId(robot);
        order.setArrivalSeq(atoll(row[4].c_str()));
        orders.push_back(order);

        vector<vector<string>> saved;
        if (!readRows(C(conn), "SELECT id, product_id, quantity, pickup_row, pickup_col, delivery_row, delivery_col, "
                      "robot_id, priority, status FROM tasks WHERE order_id = " + to_string(id) + " ORDER BY id",
                      saved, lastErr)) return false;
        for (const vector<string>& t : saved) {
            auto num = [&t](int i) { return atoi(t[i].c_str()); };
            Task task(num(0), id, num(1), num(2), {num(3), num(4)}, {num(5), num(6)}, num(8));
            if (num(7) > 0) task.setAssignedRobotId(num(7));
            const TaskStatus all[] = {TaskStatus::Pending, TaskStatus::Assigned, TaskStatus::InProgress,
                                      TaskStatus::Completed, TaskStatus::Failed, TaskStatus::Cancelled};
            for (TaskStatus s : all) {
                if (t[9] == taskStatusToString(s)) task.setStatus(s);
            }
            tasks.push_back(task);
        }
    }
    return true;
}

bool SqliteDatabase::saveProduct(const Product& p) {
    return exec("INSERT INTO products (id, name, quantity, reserved, price, shelf_row, shelf_col) VALUES (" +
                to_string(p.getId()) + ", '" + esc(p.getName()) + "', " + to_string(p.getQuantity()) + ", " +
                to_string(p.getReservedQuantity()) + ", " + to_string(p.getPrice()) + ", " +
                to_string(p.getPosition().row) + ", " + to_string(p.getPosition().col) + ") "
                "ON CONFLICT(id) DO UPDATE SET name = excluded.name, quantity = excluded.quantity, "
                "reserved = excluded.reserved, price = excluded.price, "
                "shelf_row = excluded.shelf_row, shelf_col = excluded.shelf_col");
}

bool SqliteDatabase::saveOrder(const Order& o) {
    string robot = o.getAssignedRobotId() > 0 ? to_string(o.getAssignedRobotId()) : "NULL";
    if (!exec("INSERT INTO orders (id, priority, status, robot_id, arrival_seq) VALUES (" + to_string(o.getId()) + ", " +
              to_string(o.getPriority()) + ", '" + esc(orderStatusToString(o.getStatus())) + "', " + robot + ", " +
              to_string(o.getArrivalSeq()) + ") "
              "ON CONFLICT(id) DO UPDATE SET priority = excluded.priority, status = excluded.status, "
              "robot_id = excluded.robot_id, arrival_seq = excluded.arrival_seq")) return false;
    // Lines of an older order with the same ID (orders are not reloaded after a restart) are replaced
    if (!exec("DELETE FROM order_lines WHERE order_id = " + to_string(o.getId()))) return false;
    for (int i = 0; i < o.getLineCount(); i++) {
        OrderLine line = o.getLine(i);
        if (!exec("INSERT INTO order_lines (order_id, line_no, product_id, quantity, picked_up, delivered) VALUES (" +
                  to_string(o.getId()) + ", " + to_string(i) + ", " + to_string(line.productId) + ", " +
                  to_string(line.quantity) + ", " + (line.pickedUp ? "1" : "0") + ", " +
                  (line.delivered ? "1" : "0") + ")")) return false;
    }
    return true;
}

bool SqliteDatabase::saveTask(const Task& t) {
    string robot = t.getAssignedRobotId() > 0 ? to_string(t.getAssignedRobotId()) : "NULL";
    return exec("INSERT INTO tasks (id, order_id, product_id, quantity, pickup_row, pickup_col, "
                "delivery_row, delivery_col, robot_id, priority, status) VALUES (" +
                to_string(t.getTaskId()) + ", " + to_string(t.getOrderId()) + ", " + to_string(t.getProductId()) +
                ", " + to_string(t.getQuantity()) + ", " + to_string(t.getPickupPos().row) + ", " +
                to_string(t.getPickupPos().col) + ", " + to_string(t.getDeliveryPos().row) + ", " +
                to_string(t.getDeliveryPos().col) + ", " + robot + ", " + to_string(t.getPriority()) + ", '" +
                esc(taskStatusToString(t.getStatus())) + "') "
                "ON CONFLICT(id) DO UPDATE SET order_id = excluded.order_id, product_id = excluded.product_id, "
                "quantity = excluded.quantity, pickup_row = excluded.pickup_row, pickup_col = excluded.pickup_col, "
                "delivery_row = excluded.delivery_row, delivery_col = excluded.delivery_col, "
                "robot_id = excluded.robot_id, priority = excluded.priority, status = excluded.status");
}

bool SqliteDatabase::saveRobot(const Robot& r) {
    return exec("INSERT INTO robots (id, row_pos, col_pos, battery, status, workload, total_moves) VALUES (" +
                to_string(r.getId()) + ", " + to_string(r.getPosition().row) + ", " +
                to_string(r.getPosition().col) + ", " + to_string(r.getBatteryLevel()) + ", '" +
                esc(r.getStatusLabel()) + "', " + to_string(r.getWorkloadTasks()) + ", " +
                to_string(r.getTotalMoves()) + ") "
                "ON CONFLICT(id) DO UPDATE SET row_pos = excluded.row_pos, col_pos = excluded.col_pos, "
                "battery = excluded.battery, status = excluded.status, workload = excluded.workload, "
                "total_moves = excluded.total_moves");
}

bool SqliteDatabase::saveMovement(int step, int robotId, Position from, Position to) {
    if (runId == 0) { lastErr = "No simulation run saved yet (call saveSimulationRun first)"; return false; }
    return exec("INSERT INTO movements (run_id, step, robot_id, from_row, from_col, to_row, to_col) VALUES (" +
                to_string(runId) + ", " + to_string(step) + ", " + to_string(robotId) + ", " +
                to_string(from.row) + ", " + to_string(from.col) + ", " + to_string(to.row) + ", " +
                to_string(to.col) + ")");
}

bool SqliteDatabase::saveSimulationRun(const SimulationStats& s) {
    if (!exec("INSERT INTO simulation_runs (orders_received, orders_completed, orders_failed, orders_cancelled, "
              "total_moves, total_route_distance, steps, waits, blocked_moves, reroutes) VALUES (" +
              to_string(s.ordersReceived) + ", " + to_string(s.ordersCompleted) + ", " + to_string(s.ordersFailed) +
              ", " + to_string(s.ordersCancelled) + ", " + to_string(s.totalMoves) + ", " +
              to_string(s.totalRouteDistance) + ", " + to_string(s.simulationSteps) + ", " +
              to_string(s.waitCount) + ", " + to_string(s.blockedMoveCount) + ", " +
              to_string(s.rerouteCount) + ")")) return false;
    runId = static_cast<int>(sqlite3_last_insert_rowid(C(conn)));
    return true;
}
