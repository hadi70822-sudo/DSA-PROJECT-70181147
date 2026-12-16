#ifndef POSITION_STACK_H
#define POSITION_STACK_H

#include "Position.h"

// Hand-built stack for tracking a robot's movement history
class PositionStack {
private:
    static const int MAX_HISTORY = 512;
    Position items[MAX_HISTORY];
    int topIdx;

public:
    PositionStack();

    bool isEmpty() const;
    bool isFull() const;
    int size() const;

    bool push(Position pos);
    bool pop(Position& outPos);
    bool peek(Position& outPos) const;
    void clear();
    void display() const;
};

#endif
