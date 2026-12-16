#ifndef WAREHOUSE_H
#define WAREHOUSE_H

#include "Position.h"
#include "Inventory.h"

class Robot; // Forward declaration for friend access

// Manages the 6x6 warehouse fixed layout and separate robot occupancy tracking
class Warehouse {
public:
    static const int ROWS = 6;
    static const int COLS = 6;

    static const char EMPTY = '.';
    static const char CONGESTED = '~';
    static const char SHELF = 'S';
    static const char OBSTACLE = '#';
    static const char PACKING = 'P';
    static const char ROBOT = 'R';

private:
    char grid[ROWS][COLS];
    int robotAt[ROWS][COLS];   // robot ID on each cell, 0 = none
    bool hasPackingStation;
    Position packingStationPos;

    bool isValidSymbol(char symbol) const;
    bool placeSymbol(int r, int c, char symbol);

    // Only Robot (friend class) may modify robot occupancy directly
    friend class Robot;
    bool placeRobotAt(int id, int r, int c);
    bool removeRobotAt(int r, int c);
    bool moveRobotAt(int oldR, int oldC, int newR, int newC);

public:
    Warehouse();

    bool isValidPosition(int r, int c) const;
    bool isEmpty(int r, int c) const;

    bool placeShelf(int r, int c);
    bool removeShelf(int r, int c);
    bool placeObstacle(int r, int c);
    bool removeObstacle(int r, int c);
    bool placeCongested(int r, int c);
    bool removeCongested(int r, int c);
    bool setPackingStation(int r, int c);

    // isWalkable checks only the fixed layout (ignores robots); isFree also checks robotAt
    bool isWalkable(int r, int c) const;
    bool isFree(int r, int c) const;
    bool hasRobot(int r, int c) const;
    int getRobotId(int r, int c) const;

    int getCellCost(int r, int c) const;
    char getCell(int r, int c) const;
    bool hasPacking() const;
    Position getPackingStation() const;
    void display() const;
};

// Connects a registered Inventory product record to its shelf cell on the Warehouse grid
bool placeProductShelf(Warehouse& wh, const Inventory& inv, int productId);

#endif
