#include "PositionStack.h"
#include <iostream>

using namespace std;

PositionStack::PositionStack() {
    topIdx = -1;
}

bool PositionStack::isEmpty() const {
    return topIdx < 0;
}

bool PositionStack::isFull() const {
    return topIdx >= MAX_HISTORY - 1;
}

int PositionStack::size() const {
    return topIdx + 1;
}

bool PositionStack::push(Position pos) {
    if (isFull()) {
        return false;
    }
    topIdx++;
    items[topIdx] = pos;
    return true;
}

bool PositionStack::pop(Position& outPos) {
    if (isEmpty()) {
        return false;
    }
    outPos = items[topIdx];
    topIdx--;
    return true;
}

bool PositionStack::peek(Position& outPos) const {
    if (isEmpty()) {
        return false;
    }
    outPos = items[topIdx];
    return true;
}

void PositionStack::clear() {
    topIdx = -1;
}

void PositionStack::display() const {
    if (isEmpty()) {
        cout << "Movement history is empty." << endl;
        return;
    }
    cout << "Movement history (" << size() << " positions): ";
    for (int i = 0; i <= topIdx; i++) {
        cout << "(" << items[i].row << "," << items[i].col << ")";
        if (i < topIdx) {
            cout << " -> ";
        }
    }
    cout << endl;
}
