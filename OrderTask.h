#ifndef ORDER_TASK_H
#define ORDER_TASK_H

#include <string>
#include "Position.h"
#include "Inventory.h"
#include "Warehouse.h"
#include "ActivityLog.h"

enum class OrderStatus {
    Pending,
    Processing,
    Assigned,
    InProgress,
    Completed,
    Failed,
    Cancelled
};

enum class TaskStatus {
    Pending,
    Assigned,
    InProgress,
    Completed,
    Failed,
    Cancelled
};

std::string orderStatusToString(OrderStatus status);
std::string taskStatusToString(TaskStatus status);

struct OrderLine {
    int productId;
    int quantity;
    bool pickedUp;
    bool delivered;
};

class Order {
public:
    static const int MAX_LINES = 10;

private:
    int orderId;
    OrderLine lines[MAX_LINES];
    int lineCount;
    int priority; // 0 = Normal, >= 1 = Urgent (higher value = higher priority)
    long long arrivalSeq;
    OrderStatus status;
    int assignedRobotId;

public:
    Order();
    Order(int id, int priority = 0);

    bool addLine(int productId, int qty);

    int getId() const;
    int getPriority() const;
    long long getArrivalSeq() const;
    OrderStatus getStatus() const;
    int getAssignedRobotId() const;
    int getLineCount() const;
    OrderLine getLine(int idx) const;

    void setArrivalSeq(long long seq);
    void setStatus(OrderStatus newStatus);
    void setAssignedRobotId(int robotId);
    void markLinePickedUp(int idx);
    void markLineDelivered(int idx);
    bool allPickedUp() const;
    bool allDelivered() const;

    void display() const;
};

class Task {
private:
    int taskId;
    int orderId;
    int productId;
    int quantity;
    Position pickupPos;
    Position deliveryPos;
    int assignedRobotId;
    int priority;
    TaskStatus status;

public:
    Task();
    Task(int taskId, int orderId, int productId, int quantity,
         Position pickupPos, Position deliveryPos, int priority);

    int getTaskId() const;
    int getOrderId() const;
    int getProductId() const;
    int getQuantity() const;
    Position getPickupPos() const;
    Position getDeliveryPos() const;
    int getAssignedRobotId() const;
    int getPriority() const;
    TaskStatus getStatus() const;

    void setAssignedRobotId(int robotId);
    void setStatus(TaskStatus newStatus);
    void display() const;
};

// Hand-built circular FIFO queue for normal orders
class OrderQueue {
private:
    static const int CAPACITY = 100;
    int orderIds[CAPACITY];
    int frontIdx;
    int rearIdx;
    int count;

public:
    OrderQueue();

    bool isEmpty() const;
    bool isFull() const;
    int size() const;

    bool enqueue(int orderId);
    bool dequeue(int& outOrderId);
    bool peek(int& outOrderId) const;
    bool remove(int orderId);
};

// Hand-built binary max-heap for urgent orders (equal priority keeps arrival order)
struct UrgentOrderEntry {
    int orderId;
    int priority;
    long long arrivalSeq;
};

class UrgentOrderHeap {
private:
    static const int CAPACITY = 100;
    UrgentOrderEntry heap[CAPACITY];
    int count;

    bool hasHigherPriority(const UrgentOrderEntry& a, const UrgentOrderEntry& b) const;
    void siftUp(int idx);
    void siftDown(int idx);

public:
    UrgentOrderHeap();

    bool isEmpty() const;
    bool isFull() const;
    int size() const;

    bool push(int orderId, int priority, long long arrivalSeq);
    bool pop(UrgentOrderEntry& outEntry);
    bool peek(UrgentOrderEntry& outEntry) const;
    bool remove(int orderId);
};

// Manages orders, tasks, stock reservation, normal queue, and urgent heap
class TaskManager {
public:
    static const int MAX_ORDERS = 100;
    static const int MAX_TASKS = 300;

private:
    Order orders[MAX_ORDERS];
    Task tasks[MAX_TASKS];
    int orderCount;
    int taskCount;
    OrderQueue normalQueue;
    UrgentOrderHeap urgentHeap;
    long long nextArrivalSeq;
    int nextTaskId;

public:
    TaskManager();

    bool hasOrderId(int orderId) const;
    bool acceptOrder(const Order& order, Inventory& inv, const Warehouse& wh, ActivityLog* log = nullptr);
    // Used when saved data is loaded again after a restart
    bool restoreOrder(const Order& order);
    bool restoreTask(const Task& task);
    void continueNumbering(int lastTaskId, long long lastArrivalSeq);

    bool cancelOrder(int orderId, Inventory& inv, ActivityLog* log = nullptr);
    bool failOrder(int orderId, Inventory& inv, const std::string& reason, ActivityLog* log = nullptr);

    bool hasPendingOrders() const;
    bool popNextPendingOrder(int& outOrderId);

    Order* findOrder(int orderId);
    const Order* findOrderConst(int orderId) const;
    Task* findTask(int orderId, int productId);

    int getOrderCount() const;
    int getTaskCount() const;
    const Order& getOrderAt(int idx) const;
    const Task& getTaskAt(int idx) const;
    int copyOrdersToArray(Order outArray[], int maxLen) const;

    void displayOrders() const;
    void displayPendingTasks() const;
};

#endif
