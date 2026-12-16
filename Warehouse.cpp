#include "Warehouse.h"
#include <iostream>

using namespace std;

Warehouse::Warehouse() {
    hasPackingStation = false;
    packingStationPos.row = -1;
    packingStationPos.col = -1;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            grid[r][c] = EMPTY;
            robotAt[r][c] = 0;
        }
    }
}

bool Warehouse::isValidSymbol(char symbol) const {
    return symbol == EMPTY || symbol == CONGESTED || symbol == SHELF ||
           symbol == OBSTACLE || symbol == PACKING;
}

bool Warehouse::placeSymbol(int r, int c, char symbol) {
    if (!isValidSymbol(symbol) || !isValidPosition(r, c) || !isEmpty(r, c) || robotAt[r][c]) {
        return false;
    }
    grid[r][c] = symbol;
    return true;
}

bool Warehouse::isValidPosition(int r, int c) const {
    return r >= 0 && r < ROWS && c >= 0 && c < COLS;
}

bool Warehouse::isEmpty(int r, int c) const {
    if (!isValidPosition(r, c)) {
        return false;
    }
    return grid[r][c] == EMPTY;
}

bool Warehouse::placeShelf(int r, int c) {
    return placeSymbol(r, c, SHELF);
}

bool Warehouse::removeShelf(int r, int c) {
    if (!isValidPosition(r, c) || grid[r][c] != SHELF) {
        return false;
    }
    grid[r][c] = EMPTY;
    return true;
}

bool Warehouse::placeObstacle(int r, int c) {
    return placeSymbol(r, c, OBSTACLE);
}

bool Warehouse::removeObstacle(int r, int c) {
    if (!isValidPosition(r, c) || grid[r][c] != OBSTACLE) {
        return false;
    }
    grid[r][c] = EMPTY;
    return true;
}

bool Warehouse::placeCongested(int r, int c) {
    return placeSymbol(r, c, CONGESTED);
}

bool Warehouse::removeCongested(int r, int c) {
    if (!isValidPosition(r, c) || grid[r][c] != CONGESTED) {
        return false;
    }
    grid[r][c] = EMPTY;
    return true;
}

bool Warehouse::setPackingStation(int r, int c) {
    if (hasPackingStation) {
        return false;
    }
    if (placeSymbol(r, c, PACKING)) {
        hasPackingStation = true;
        packingStationPos.row = r;
        packingStationPos.col = c;
        return true;
    }
    return false;
}

bool Warehouse::isWalkable(int r, int c) const {
    if (!isValidPosition(r, c)) {
        return false;
    }
    return grid[r][c] == EMPTY || grid[r][c] == PACKING || grid[r][c] == CONGESTED;
}

bool Warehouse::isFree(int r, int c) const {
    return isWalkable(r, c) && !robotAt[r][c];
}

bool Warehouse::hasRobot(int r, int c) const {
    if (!isValidPosition(r, c)) {
        return false;
    }
    return robotAt[r][c] != 0;
}

int Warehouse::getRobotId(int r, int c) const {
    return isValidPosition(r, c) ? robotAt[r][c] : 0;
}

bool Warehouse::placeRobotAt(int id, int r, int c) {
    if (id <= 0 || !isFree(r, c)) {
        return false;
    }
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < COLS; j++) {
            if (robotAt[i][j] == id) {
                return false;   // this ID is already on the floor
            }
        }
    }
    robotAt[r][c] = id;
    return true;
}

bool Warehouse::removeRobotAt(int r, int c) {
    if (!isValidPosition(r, c) || !robotAt[r][c]) {
        return false;
    }
    robotAt[r][c] = 0;
    return true;
}

bool Warehouse::moveRobotAt(int oldR, int oldC, int newR, int newC) {
    if (!isValidPosition(oldR, oldC) || !robotAt[oldR][oldC]) {
        return false;
    }
    if (!isFree(newR, newC)) {
        return false;
    }
    robotAt[newR][newC] = robotAt[oldR][oldC];
    robotAt[oldR][oldC] = 0;
    return true;
}

int Warehouse::getCellCost(int r, int c) const {
    if (!isWalkable(r, c)) {
        return -1;
    }
    if (grid[r][c] == CONGESTED) {
        return 3;
    }
    return 1;
}

char Warehouse::getCell(int r, int c) const {
    if (!isValidPosition(r, c)) {
        return OBSTACLE;
    }
    return grid[r][c];
}

bool Warehouse::hasPacking() const {
    return hasPackingStation;
}

Position Warehouse::getPackingStation() const {
    return packingStationPos;
}

void Warehouse::display() const {
    cout << endl;
    cout << "Warehouse Layout (. = path, ~ = congested, S = shelf, # = obstacle, P = packing, number = robot ID):" << endl;
    cout << "  ";
    for (int c = 0; c < COLS; c++) {
        cout << c << " ";
    }
    cout << endl;
    for (int r = 0; r < ROWS; r++) {
        cout << r << " ";
        for (int c = 0; c < COLS; c++) {
            if (robotAt[r][c]) {
                cout << robotAt[r][c] << " ";
            } else {
                cout << grid[r][c] << " ";
            }
        }
        cout << endl;
    }
}

bool placeProductShelf(Warehouse& wh, const Inventory& inv, int productId) {
    if (productId <= 0) {
        cout << "Cannot place shelf: invalid Product ID (" << productId << ")." << endl;
        return false;
    }

    Product registeredProduct;
    if (!inv.getProductById(productId, registeredProduct)) {
        cout << "Cannot place shelf: Product ID " << productId
             << " is not registered in inventory." << endl;
        return false;
    }

    Position pos = registeredProduct.getPosition();
    if (!wh.placeShelf(pos.row, pos.col)) {
        if (!wh.isValidPosition(pos.row, pos.col)) {
            cout << "Cannot place shelf for '" << registeredProduct.getName() << "': position ("
                 << pos.row << ", " << pos.col << ") is outside warehouse boundaries." << endl;
        } else if (wh.getCell(pos.row, pos.col) == Warehouse::SHELF) {
            cout << "Cannot place shelf for '" << registeredProduct.getName()
                 << "': shelf already exists at (" << pos.row << ", " << pos.col << ")." << endl;
        } else {
            cout << "Cannot place shelf for '" << registeredProduct.getName() << "': cell ("
                 << pos.row << ", " << pos.col << ") is already occupied." << endl;
        }
        return false;
    }

    cout << "Shelf 'S' placed for registered product '" << registeredProduct.getName()
         << "' (ID: " << registeredProduct.getId() << ") at ("
         << pos.row << ", " << pos.col << ")." << endl;
    return true;
}
