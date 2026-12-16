#include "Graph.h"
#include <iostream>
#include <climits>

using namespace std;

static const int DR[4] = {-1, 1, 0, 0};
static const int DC[4] = {0, 0, -1, 1};

// ---------- Path ----------
Path::Path() : length(0), totalCost(0), found(false) {}
int Path::getDistance() const { return found ? length - 1 : -1; }
int Path::getCost() const { return found ? totalCost : -1; }
void Path::display() const {
    if (!found) {
        cout << "No path found." << endl;
        return;
    }
    cout << "Path (distance = " << getDistance() << " steps): ";
    for (int i = 0; i < length; i++) {
        cout << (i ? " -> " : "") << "(" << steps[i].row << "," << steps[i].col << ")";
    }
    cout << endl;
}

// ---------- Circular queue ----------
PositionQueue::PositionQueue() : frontIdx(0), rearIdx(0), count(0) {}
bool PositionQueue::isEmpty() const { return count == 0; }
bool PositionQueue::isFull() const { return count == CAPACITY; }
int PositionQueue::size() const { return count; }
bool PositionQueue::enqueue(Position pos) {
    if (isFull()) return false;
    items[rearIdx] = pos;
    rearIdx = (rearIdx + 1) % CAPACITY;
    count++;
    return true;
}
bool PositionQueue::dequeue(Position& outPos) {
    if (isEmpty()) return false;
    outPos = items[frontIdx];
    frontIdx = (frontIdx + 1) % CAPACITY;
    count--;
    return true;
}

// ---------- Binary min-heap ----------
MinDistHeap::MinDistHeap() : count(0) {}
bool MinDistHeap::isEmpty() const { return count == 0; }
bool MinDistHeap::push(Position pos, int dist) {
    if (count == CAPACITY) return false;
    int i = count++;
    while (i > 0 && items[(i - 1) / 2].dist > dist) {   // move bigger parents down
        items[i] = items[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    items[i] = {pos, dist};
    return true;
}
bool MinDistHeap::pop(HeapItem& outItem) {
    if (count == 0) return false;
    outItem = items[0];
    HeapItem last = items[--count];
    int i = 0;
    while (2 * i + 1 < count) {                         // move smaller children up
        int child = 2 * i + 1;
        if (child + 1 < count && items[child + 1].dist < items[child].dist) child++;
        if (items[child].dist >= last.dist) break;
        items[i] = items[child];
        i = child;
    }
    items[i] = last;
    return true;
}

// ---------- Graph ----------
Graph::Graph() : built(false) {
    for (int r = 0; r < Warehouse::ROWS; r++) {
        for (int c = 0; c < Warehouse::COLS; c++) {
            activeVertex[r][c] = isShelfCell[r][c] = robotOccupied[r][c] = false;
            cellCost[r][c] = 0;
        }
    }
    for (int i = 0; i < MAX_VERTICES; i++) adjCount[i] = 0;
}
Graph::Graph(const Warehouse& wh) : Graph() { build(wh); }

int Graph::toIndex(int r, int c) const { return r * Warehouse::COLS + c; }
bool Graph::isInBounds(int r, int c) const {
    return r >= 0 && r < Warehouse::ROWS && c >= 0 && c < Warehouse::COLS;
}

// Takes a snapshot of the warehouse: vertices, edges and robot positions
void Graph::build(const Warehouse& wh) {
    for (int r = 0; r < Warehouse::ROWS; r++) {
        for (int c = 0; c < Warehouse::COLS; c++) {
            activeVertex[r][c] = wh.isWalkable(r, c);
            isShelfCell[r][c] = wh.getCell(r, c) == Warehouse::SHELF;
            robotOccupied[r][c] = wh.hasRobot(r, c);
            cellCost[r][c] = wh.getCellCost(r, c);
        }
    }
    for (int r = 0; r < Warehouse::ROWS; r++) {
        for (int c = 0; c < Warehouse::COLS; c++) {
            int v = toIndex(r, c);
            adjCount[v] = 0;
            if (!activeVertex[r][c]) continue;
            for (int d = 0; d < MAX_DEGREE; d++) {
                int nr = r + DR[d], nc = c + DC[d];
                if (isInBounds(nr, nc) && activeVertex[nr][nc]) adj[v][adjCount[v]++] = {nr, nc};
            }
        }
    }
    built = true;
}

int Graph::getVertexCount() const {
    int n = 0;
    for (int r = 0; r < Warehouse::ROWS; r++)
        for (int c = 0; c < Warehouse::COLS; c++)
            if (activeVertex[r][c]) n++;
    return n;
}
int Graph::getNeighborCount(Position pos) const {
    return isInBounds(pos.row, pos.col) ? adjCount[toIndex(pos.row, pos.col)] : 0;
}
int Graph::computePathCost(const Position steps[], int len) const {
    int cost = 0;
    for (int i = 1; i < len; i++) cost += cellCost[steps[i].row][steps[i].col];
    return cost;
}

// Shared by BFS and Dijkstra: walk the parents backwards, then reverse
static void rebuild(Path& path, const Position parent[][Warehouse::COLS], Position start, Position goal) {
    Position reversed[Path::MAX_STEPS];
    int n = 0;
    Position cur = goal;
    while (true) {
        reversed[n++] = cur;
        if (cur.row == start.row && cur.col == start.col) break;
        cur = parent[cur.row][cur.col];
    }
    for (int i = 0; i < n; i++) path.steps[i] = reversed[n - 1 - i];
    path.length = n;
    path.found = true;
}

Path Graph::findShortestPath(Position start, Position goal, bool avoidRobots) const {
    Path path;
    if (!built || !isInBounds(start.row, start.col) || !isInBounds(goal.row, goal.col) ||
        !activeVertex[start.row][start.col] || !activeVertex[goal.row][goal.col]) return path;

    bool visited[Warehouse::ROWS][Warehouse::COLS] = {};
    Position parent[Warehouse::ROWS][Warehouse::COLS];
    PositionQueue queue;
    visited[start.row][start.col] = true;
    queue.enqueue(start);

    Position cur;
    while (queue.dequeue(cur)) {
        if (cur.row == goal.row && cur.col == goal.col) {
            rebuild(path, parent, start, goal);
            path.totalCost = computePathCost(path.steps, path.length);
            return path;
        }
        int v = toIndex(cur.row, cur.col);
        for (int i = 0; i < adjCount[v]; i++) {
            Position n = adj[v][i];
            if (visited[n.row][n.col] || (avoidRobots && robotOccupied[n.row][n.col])) continue;
            visited[n.row][n.col] = true;
            parent[n.row][n.col] = cur;
            queue.enqueue(n);
        }
    }
    return path;
}

Path Graph::findDijkstraPath(Position start, Position goal, bool avoidRobots) const {
    Path path;
    if (!built || !isInBounds(start.row, start.col) || !isInBounds(goal.row, goal.col) ||
        !activeVertex[start.row][start.col] || !activeVertex[goal.row][goal.col]) return path;

    int dist[Warehouse::ROWS][Warehouse::COLS];
    Position parent[Warehouse::ROWS][Warehouse::COLS];
    for (int r = 0; r < Warehouse::ROWS; r++)
        for (int c = 0; c < Warehouse::COLS; c++) dist[r][c] = INT_MAX;
    MinDistHeap heap;
    dist[start.row][start.col] = 0;
    heap.push(start, 0);

    HeapItem item;
    while (heap.pop(item)) {
        Position cur = item.pos;
        if (item.dist > dist[cur.row][cur.col]) continue;     // outdated entry
        if (cur.row == goal.row && cur.col == goal.col) {
            rebuild(path, parent, start, goal);
            path.totalCost = item.dist;
            return path;
        }
        int v = toIndex(cur.row, cur.col);
        for (int i = 0; i < adjCount[v]; i++) {
            Position n = adj[v][i];
            if (avoidRobots && robotOccupied[n.row][n.col]) continue;
            int nd = item.dist + cellCost[n.row][n.col];
            if (nd < dist[n.row][n.col]) {
                dist[n.row][n.col] = nd;
                parent[n.row][n.col] = cur;
                heap.push(n, nd);
            }
        }
    }
    return path;
}

Path Graph::findPath(PathMode mode, Position start, Position goal, bool avoidRobots) const {
    return mode == PathMode::BFS ? findShortestPath(start, goal, avoidRobots)
                                 : findDijkstraPath(start, goal, avoidRobots);
}

// A shelf cannot be entered, so try all four neighbours and keep the best one
Path Graph::findShelfPath(PathMode mode, Position start, Position shelfPos, bool avoidRobots) const {
    Path best;
    if (!isInBounds(shelfPos.row, shelfPos.col) || !isShelfCell[shelfPos.row][shelfPos.col]) return best;
    for (int d = 0; d < MAX_DEGREE; d++) {
        Path p = findPath(mode, start, {shelfPos.row + DR[d], shelfPos.col + DC[d]}, avoidRobots);
        if (!p.found) continue;
        bool better = !best.found || (mode == PathMode::BFS ? p.getDistance() < best.getDistance()
                                                            : p.getCost() < best.getCost());
        if (better) best = p;
    }
    return best;
}
Path Graph::findPathToShelf(Position start, Position shelfPos, bool avoidRobots) const {
    return findShelfPath(PathMode::BFS, start, shelfPos, avoidRobots);
}
Path Graph::findDijkstraPathToShelf(Position start, Position shelfPos, bool avoidRobots) const {
    return findShelfPath(PathMode::DIJKSTRA, start, shelfPos, avoidRobots);
}
