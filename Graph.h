#ifndef GRAPH_H
#define GRAPH_H

#include "Position.h"
#include "Warehouse.h"

enum class PathMode {
    BFS,
    DIJKSTRA
};

// Stores a sequence of grid coordinates from start to goal
struct Path {
    static const int MAX_STEPS = Warehouse::ROWS * Warehouse::COLS;
    Position steps[MAX_STEPS];
    int length;
    int totalCost;
    bool found;

    Path();
    int getDistance() const;
    int getCost() const;
    void display() const;
};

// Hand-built circular queue of Position values (no STL containers)
class PositionQueue {
private:
    static const int CAPACITY = Warehouse::ROWS * Warehouse::COLS;
    Position items[CAPACITY];
    int frontIdx;
    int rearIdx;
    int count;

public:
    PositionQueue();

    bool isEmpty() const;
    bool isFull() const;
    int size() const;

    bool enqueue(Position pos);
    bool dequeue(Position& outPos);
};

// Hand-built binary min-heap for Dijkstra priority extraction
struct HeapItem {
    Position pos;
    int dist;
};

class MinDistHeap {
private:
    static const int CAPACITY = Warehouse::ROWS * Warehouse::COLS * 4;
    HeapItem items[CAPACITY];
    int count;

public:
    MinDistHeap();
    bool isEmpty() const;
    bool push(Position pos, int dist);
    bool pop(HeapItem& outItem);
};

// Models the 6x6 warehouse as a graph and supports both BFS and Dijkstra
class Graph {
public:
    static const int MAX_VERTICES = Warehouse::ROWS * Warehouse::COLS;
    static const int MAX_DEGREE = 4; // Up, Down, Left, Right

private:
    bool activeVertex[Warehouse::ROWS][Warehouse::COLS];
    bool isShelfCell[Warehouse::ROWS][Warehouse::COLS];
    bool robotOccupied[Warehouse::ROWS][Warehouse::COLS];
    int cellCost[Warehouse::ROWS][Warehouse::COLS];
    Position adj[MAX_VERTICES][MAX_DEGREE];
    int adjCount[MAX_VERTICES];
    bool built;

    int toIndex(int r, int c) const;
    bool isInBounds(int r, int c) const;
    int computePathCost(const Position steps[], int len) const;

public:
    Graph();
    explicit Graph(const Warehouse& wh);

    void build(const Warehouse& wh);

    int getVertexCount() const;
    int getNeighborCount(Position pos) const;

    // BFS shortest path (unweighted hops); ignores robots by default
    Path findShortestPath(Position start, Position goal, bool avoidRobots = false) const;

    // Dijkstra lowest-cost path (weights '~' = 3, '.' / 'P' = 1)
    Path findDijkstraPath(Position start, Position goal, bool avoidRobots = false) const;

    // Unified wrappers by PathMode
    Path findPath(PathMode mode, Position start, Position goal, bool avoidRobots = false) const;
    Path findPathToShelf(Position start, Position shelfPos, bool avoidRobots = false) const;
    Path findDijkstraPathToShelf(Position start, Position shelfPos, bool avoidRobots = false) const;
    Path findShelfPath(PathMode mode, Position start, Position shelfPos, bool avoidRobots = false) const;
};

#endif
