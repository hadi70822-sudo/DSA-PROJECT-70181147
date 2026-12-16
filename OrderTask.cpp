#include "OrderTask.h"
#include <iostream>

using namespace std;

string orderStatusToString(OrderStatus status) {
    switch (status) {
        case OrderStatus::Pending:    return "Pending";
        case OrderStatus::Processing: return "Processing";
        case OrderStatus::Assigned:   return "Assigned";
        case OrderStatus::InProgress: return "In Progress";
        case OrderStatus::Completed:  return "Completed";
        case OrderStatus::Failed:     return "Failed";
        case OrderStatus::Cancelled:  return "Cancelled";
    }
    return "Unknown";
}

string taskStatusToString(TaskStatus status) {
    switch (status) {
        case TaskStatus::Pending:    return "Pending";
        case TaskStatus::Assigned:   return "Assigned";
        case TaskStatus::InProgress: return "In Progress";
        case TaskStatus::Completed:  return "Completed";
        case TaskStatus::Failed:     return "Failed";
        case TaskStatus::Cancelled:  return "Cancelled";
    }
    return "Unknown";
}



Order::Order() {
    orderId = -1;
    lineCount = 0;
    priority = 0;
    arrivalSeq = 0;
    status = OrderStatus::Pending;
    assignedRobotId = -1;
}

Order::Order(int id, int priority) {
    orderId = (id > 0) ? id : -1;
    lineCount = 0;
    this->priority = (priority >= 0) ? priority : 0;
    arrivalSeq = 0;
    status = OrderStatus::Pending;
    assignedRobotId = -1;
}

bool Order::addLine(int productId, int qty) {
    if (productId <= 0 || qty <= 0) {
        return false;
    }
   
    for (int i = 0; i < lineCount; i++) {
        if (lines[i].productId == productId) {
            lines[i].quantity += qty;
            return true;
        }
    }
    if (lineCount >= MAX_LINES) {
        return false;
    }
    lines[lineCount] = {productId, qty, false, false};
    lineCount++;
    return true;
}

int Order::getId() const { return orderId; }
int Order::getPriority() const { return priority; }
long long Order::getArrivalSeq() const { return arrivalSeq; }
OrderStatus Order::getStatus() const { return status; }
int Order::getAssignedRobotId() const { return assignedRobotId; }
int Order::getLineCount() const { return lineCount; }

OrderLine Order::getLine(int idx) const {
    if (idx < 0 || idx >= lineCount) {
        return {-1, 0, false, false};
    }
    return lines[idx];
}

void Order::setArrivalSeq(long long seq) { arrivalSeq = seq; }
void Order::setStatus(OrderStatus newStatus) { status = newStatus; }
void Order::setAssignedRobotId(int robotId) { assignedRobotId = robotId; }

void Order::markLinePickedUp(int idx) {
    if (idx >= 0 && idx < lineCount) {
        lines[idx].pickedUp = true;
    }
}

void Order::markLineDelivered(int idx) {
    if (idx >= 0 && idx < lineCount) {
        lines[idx].delivered = true;
    }
}

bool Order::allPickedUp() const {
    if (lineCount <= 0) {
        return false;
    }
    for (int i = 0; i < lineCount; i++) {
        if (!lines[i].pickedUp) {
            return false;
        }
    }
    return true;
}

bool Order::allDelivered() const {
    if (lineCount <= 0) {
        return false;
    }
    for (int i = 0; i < lineCount; i++) {
        if (!lines[i].delivered) {
            return false;
        }
    }
    return true;
}

void Order::display() const {
    cout << "Order #" << orderId
         << " | Priority: " << priority << (priority > 0 ? " (Urgent)" : " (Normal)")
         << " | Status: " << orderStatusToString(status)
         << " | Robot: " << (assignedRobotId > 0 ? to_string(assignedRobotId) : "None") << endl;
    for (int i = 0; i < lineCount; i++) {
        cout << "  - Product ID " << lines[i].productId
             << " x " << lines[i].quantity
             << " [Picked: " << (lines[i].pickedUp ? "Yes" : "No")
             << ", Delivered: " << (lines[i].delivered ? "Yes" : "No") << "]" << endl;
    }
}

// --- Task ---

Task::Task() {
    taskId = -1;
    orderId = -1;
    productId = -1;
    quantity = 0;
    pickupPos = {-1, -1};
    deliveryPos = {-1, -1};
    assignedRobotId = -1;
    priority = 0;
    status = TaskStatus::Pending;
}

Task::Task(int taskId, int orderId, int productId, int quantity,
           Position pickupPos, Position deliveryPos, int priority) {
    this->taskId = taskId;
    this->orderId = orderId;
    this->productId = productId;
    this->quantity = quantity;
    this->pickupPos = pickupPos;
    this->deliveryPos = deliveryPos;
    this->assignedRobotId = -1;
    this->priority = priority;
    this->status = TaskStatus::Pending;
}

int Task::getTaskId() const { return taskId; }
int Task::getOrderId() const { return orderId; }
int Task::getProductId() const { return productId; }
int Task::getQuantity() const { return quantity; }
Position Task::getPickupPos() const { return pickupPos; }
Position Task::getDeliveryPos() const { return deliveryPos; }
int Task::getAssignedRobotId() const { return assignedRobotId; }
int Task::getPriority() const { return priority; }
TaskStatus Task::getStatus() const { return status; }

void Task::setAssignedRobotId(int robotId) { assignedRobotId = robotId; }
void Task::setStatus(TaskStatus newStatus) { status = newStatus; }

void Task::display() const {
    cout << "Task #" << taskId
         << " (Order #" << orderId << ")"
         << " | Product " << productId << " x " << quantity
         << " | Pickup: (" << pickupPos.row << "," << pickupPos.col << ")"
         << " -> Packing: (" << deliveryPos.row << "," << deliveryPos.col << ")"
         << " | Status: " << taskStatusToString(status)
         << " | Robot: " << (assignedRobotId > 0 ? to_string(assignedRobotId) : "None") << endl;
}

// --- OrderQueue ---

OrderQueue::OrderQueue() {
    frontIdx = 0;
    rearIdx = 0;
    count = 0;
}

bool OrderQueue::isEmpty() const { return count == 0; }
bool OrderQueue::isFull() const { return count == CAPACITY; }
int OrderQueue::size() const { return count; }

bool OrderQueue::enqueue(int orderId) {
    if (isFull()) {
        return false;
    }
    orderIds[rearIdx] = orderId;
    rearIdx = (rearIdx + 1) % CAPACITY;
    count++;
    return true;
}

bool OrderQueue::dequeue(int& outOrderId) {
    if (isEmpty()) {
        return false;
    }
    outOrderId = orderIds[frontIdx];
    frontIdx = (frontIdx + 1) % CAPACITY;
    count--;
    return true;
}

bool OrderQueue::peek(int& outOrderId) const {
    if (isEmpty()) {
        return false;
    }
    outOrderId = orderIds[frontIdx];
    return true;
}

bool OrderQueue::remove(int orderId) {
    if (isEmpty()) {
        return false;
    }
    bool removed = false;
    int temp[CAPACITY];
    int tempCount = 0;
    for (int i = 0; i < count; i++) {
        int val = orderIds[(frontIdx + i) % CAPACITY];
        if (!removed && val == orderId) {
            removed = true;
        } else {
            temp[tempCount++] = val;
        }
    }
    frontIdx = 0;
    rearIdx = tempCount % CAPACITY;
    count = tempCount;
    for (int i = 0; i < tempCount; i++) {
        orderIds[i] = temp[i];
    }
    return removed;
}



UrgentOrderHeap::UrgentOrderHeap() {
    count = 0;
}

bool UrgentOrderHeap::hasHigherPriority(const UrgentOrderEntry& a, const UrgentOrderEntry& b) const {
    if (a.priority != b.priority) {
        return a.priority > b.priority;
    }
    return a.arrivalSeq < b.arrivalSeq; 
}

void UrgentOrderHeap::siftUp(int idx) {
    while (idx > 0) {
        int parent = (idx - 1) / 2;
        if (hasHigherPriority(heap[idx], heap[parent])) {
            UrgentOrderEntry tmp = heap[idx];
            heap[idx] = heap[parent];
            heap[parent] = tmp;
            idx = parent;
        } else {
            break;
        }
    }
}

void UrgentOrderHeap::siftDown(int idx) {
    while (true) {
        int left = 2 * idx + 1;
        int right = 2 * idx + 2;
        int best = idx;

        if (left < count && hasHigherPriority(heap[left], heap[best])) {
            best = left;
        }
        if (right < count && hasHigherPriority(heap[right], heap[best])) {
            best = right;
        }
        if (best != idx) {
            UrgentOrderEntry tmp = heap[idx];
            heap[idx] = heap[best];
            heap[best] = tmp;
            idx = best;
        } else {
            break;
        }
    }
}

bool UrgentOrderHeap::isEmpty() const { return count == 0; }
bool UrgentOrderHeap::isFull() const { return count >= CAPACITY; }
int UrgentOrderHeap::size() const { return count; }

bool UrgentOrderHeap::push(int orderId, int priority, long long arrivalSeq) {
    if (isFull()) {
        return false;
    }
    heap[count] = {orderId, priority, arrivalSeq};
    siftUp(count);
    count++;
    return true;
}

bool UrgentOrderHeap::pop(UrgentOrderEntry& outEntry) {
    if (isEmpty()) {
        return false;
    }
    outEntry = heap[0];
    count--;
    if (count > 0) {
        heap[0] = heap[count];
        siftDown(0);
    }
    return true;
}

bool UrgentOrderHeap::peek(UrgentOrderEntry& outEntry) const {
    if (isEmpty()) {
        return false;
    }
    outEntry = heap[0];
    return true;
}

bool UrgentOrderHeap::remove(int orderId) {
    for (int i = 0; i < count; i++) {
        if (heap[i].orderId == orderId) {
            count--;
            if (i < count) {
                heap[i] = heap[count];
                siftUp(i);
                siftDown(i);
            }
            return true;
        }
    }
    return false;
}



TaskManager::TaskManager() {
    orderCount = 0;
    taskCount = 0;
    nextArrivalSeq = 1;
    nextTaskId = 1;
}

bool TaskManager::hasOrderId(int orderId) const {
    for (int i = 0; i < orderCount; i++) {
        if (orders[i].getId() == orderId) {
            return true;
        }
    }
    return false;
}
bool TaskManager::restoreOrder(const Order& order) {
    if (orderCount >= MAX_ORDERS || order.getId() <= 0 || hasOrderId(order.getId())) return false;
    if (order.getStatus() == OrderStatus::Pending) {
        bool queued = order.getPriority() > 0
            ? urgentHeap.push(order.getId(), order.getPriority(), order.getArrivalSeq())
            : normalQueue.enqueue(order.getId());
        if (!queued) return false;
    }
    orders[orderCount++] = order;
    continueNumbering(0, order.getArrivalSeq());
    return true;
}

bool TaskManager::restoreTask(const Task& task) {
    if (taskCount >= MAX_TASKS) return false;
    tasks[taskCount++] = task;
    continueNumbering(task.getTaskId(), 0);
    return true;
}

void TaskManager::continueNumbering(int lastTaskId, long long lastArrivalSeq) {
    if (lastTaskId >= nextTaskId) nextTaskId = lastTaskId + 1;
    if (lastArrivalSeq >= nextArrivalSeq) nextArrivalSeq = lastArrivalSeq + 1;
}

bool TaskManager::acceptOrder(const Order& order, Inventory& inv, const Warehouse& wh, ActivityLog* log) {
    if (order.getId() <= 0 || order.getLineCount() <= 0) {
        return false;
    }
    if (hasOrderId(order.getId())) {
        return false;
    }
    if (orderCount >= MAX_ORDERS || taskCount + order.getLineCount() > MAX_TASKS) {
        return false;
    }
    if (!wh.hasPacking()) {
        return false;
    }


    for (int i = 0; i < order.getLineCount(); i++) {
        OrderLine line = order.getLine(i);
        Product prod;
        if (!inv.getProductById(line.productId, prod)) {
            return false;
        }
        Position pPos = prod.getPosition();
        if (wh.getCell(pPos.row, pPos.col) != Warehouse::SHELF) {
            return false;
        }
        if (line.quantity <= 0 || prod.getAvailableQuantity() < line.quantity) {
            return false;
        }
    }

    for (int i = 0; i < order.getLineCount(); i++) {
        OrderLine line = order.getLine(i);
        if (!inv.reserveProduct(line.productId, line.quantity)) {
            for (int j = 0; j < i; j++) {
                OrderLine prev = order.getLine(j);
                inv.releaseProduct(prev.productId, prev.quantity);
            }
            return false;
        }
    }

    Order stored = order;
    stored.setArrivalSeq(nextArrivalSeq++);
    stored.setStatus(OrderStatus::Pending);

    if (stored.getPriority() > 0) {
        if (!urgentHeap.push(stored.getId(), stored.getPriority(), stored.getArrivalSeq())) {
            for (int i = 0; i < stored.getLineCount(); i++) {
                OrderLine line = stored.getLine(i);
                inv.releaseProduct(line.productId, line.quantity);
            }
            return false;
        }
    } else {
        if (!normalQueue.enqueue(stored.getId())) {
            for (int i = 0; i < stored.getLineCount(); i++) {
                OrderLine line = stored.getLine(i);
                inv.releaseProduct(line.productId, line.quantity);
            }
            return false;
        }
    }

    orders[orderCount] = stored;
    orderCount++;

    Position packingPos = wh.getPackingStation();
    for (int i = 0; i < stored.getLineCount(); i++) {
        OrderLine line = stored.getLine(i);
        Product prod;
        inv.getProductById(line.productId, prod);
        tasks[taskCount] = Task(nextTaskId++, stored.getId(), line.productId,
                                line.quantity, prod.getPosition(), packingPos, stored.getPriority());
        taskCount++;
    }

    if (log != nullptr) {
        log->addEntry(0, "Order #" + to_string(stored.getId()) + " accepted and stock reserved.");
    }
    return true;
}

bool TaskManager::cancelOrder(int orderId, Inventory& inv, ActivityLog* log) {
    Order* ord = findOrder(orderId);
    if (ord == nullptr) {
        return false;
    }
    OrderStatus st = ord->getStatus();
    if (st == OrderStatus::Completed || st == OrderStatus::Failed || st == OrderStatus::Cancelled) {
        return false;
    }

    if (ord->getPriority() > 0) {
        urgentHeap.remove(orderId);
    } else {
        normalQueue.remove(orderId);
    }

    for (int i = 0; i < ord->getLineCount(); i++) {
        OrderLine line = ord->getLine(i);
        if (!line.pickedUp) {
            inv.releaseProduct(line.productId, line.quantity);
        } else if (!line.delivered) {
            inv.returnPickedProduct(line.productId, line.quantity);
        }
        Task* t = findTask(orderId, line.productId);
        if (t != nullptr && t->getStatus() != TaskStatus::Completed) {
            t->setStatus(TaskStatus::Cancelled);
        }
    }

    ord->setStatus(OrderStatus::Cancelled);
    if (log != nullptr) {
        log->addEntry(0, "Order #" + to_string(orderId) + " cancelled; stock released/returned.");
    }
    return true;
}

bool TaskManager::failOrder(int orderId, Inventory& inv, const string& reason, ActivityLog* log) {
    Order* ord = findOrder(orderId);
    if (ord == nullptr) {
        return false;
    }
    OrderStatus st = ord->getStatus();
    if (st == OrderStatus::Completed || st == OrderStatus::Failed || st == OrderStatus::Cancelled) {
        return false;
    }

    if (ord->getPriority() > 0) {
        urgentHeap.remove(orderId);
    } else {
        normalQueue.remove(orderId);
    }

    for (int i = 0; i < ord->getLineCount(); i++) {
        OrderLine line = ord->getLine(i);
        if (!line.pickedUp) {
            inv.releaseProduct(line.productId, line.quantity);
        } else if (!line.delivered) {
            inv.returnPickedProduct(line.productId, line.quantity);
        }
        Task* t = findTask(orderId, line.productId);
        if (t != nullptr && t->getStatus() != TaskStatus::Completed) {
            t->setStatus(TaskStatus::Failed);
        }
    }

    ord->setStatus(OrderStatus::Failed);
    if (log != nullptr) {
        log->addEntry(0, "Order #" + to_string(orderId) + " failed: " + reason);
    }
    return true;
}

bool TaskManager::hasPendingOrders() const {
    return !urgentHeap.isEmpty() || !normalQueue.isEmpty();
}

bool TaskManager::popNextPendingOrder(int& outOrderId) {
    if (!urgentHeap.isEmpty()) {
        UrgentOrderEntry entry;
        urgentHeap.pop(entry);
        outOrderId = entry.orderId;
        return true;
    }
    if (!normalQueue.isEmpty()) {
        return normalQueue.dequeue(outOrderId);
    }
    return false;
}

Order* TaskManager::findOrder(int orderId) {
    for (int i = 0; i < orderCount; i++) {
        if (orders[i].getId() == orderId) {
            return &orders[i];
        }
    }
    return nullptr;
}

const Order* TaskManager::findOrderConst(int orderId) const {
    for (int i = 0; i < orderCount; i++) {
        if (orders[i].getId() == orderId) {
            return &orders[i];
        }
    }
    return nullptr;
}

Task* TaskManager::findTask(int orderId, int productId) {
    for (int i = 0; i < taskCount; i++) {
        if (tasks[i].getOrderId() == orderId && tasks[i].getProductId() == productId) {
            return &tasks[i];
        }
    }
    return nullptr;
}

int TaskManager::getOrderCount() const { return orderCount; }
int TaskManager::getTaskCount() const { return taskCount; }
const Order& TaskManager::getOrderAt(int idx) const { return orders[idx]; }
const Task& TaskManager::getTaskAt(int idx) const { return tasks[idx]; }

int TaskManager::copyOrdersToArray(Order outArray[], int maxLen) const {
    int n = (orderCount < maxLen) ? orderCount : maxLen;
    for (int i = 0; i < n; i++) {
        outArray[i] = orders[i];
    }
    return n;
}

void TaskManager::displayOrders() const {
    if (orderCount == 0) {
        cout << "No orders recorded." << endl;
        return;
    }
    for (int i = 0; i < orderCount; i++) {
        orders[i].display();
    }
}

void TaskManager::displayPendingTasks() const {
    int pending = 0;
    for (int i = 0; i < taskCount; i++) {
        TaskStatus st = tasks[i].getStatus();
        if (st == TaskStatus::Pending || st == TaskStatus::Assigned || st == TaskStatus::InProgress) {
            tasks[i].display();
            pending++;
        }
    }
    if (pending == 0) {
        cout << "No pending tasks." << endl;
    }
}
