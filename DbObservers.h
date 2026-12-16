#ifndef DB_OBSERVERS_H
#define DB_OBSERVERS_H

#include <vector>
#include "SimulationObserver.h"

// The simulation accepts only ONE observer, so this class forwards each event to two of them.
// Either pointer may be nullptr.
class CompositeObserver : public SimulationObserver {
    SimulationObserver* first;
    SimulationObserver* second;
public:
    CompositeObserver(SimulationObserver* a, SimulationObserver* b) : first(a), second(b) {}
    void onRobotMoved(int robotId, Position from, Position to) override {
        if (first) first->onRobotMoved(robotId, from, to);
        if (second) second->onRobotMoved(robotId, from, to);
    }
    void onStepFinished(int step) override {
        if (first) first->onStepFinished(step);
        if (second) second->onStepFinished(step);
    }
};

struct MovementRecord {
    int step;
    int robotId;
    Position from;
    Position to;
};

// Keeps every move in memory during a run, so the database is written once at the end.
class MovementRecorder : public SimulationObserver {
    int lastFinishedStep = 0;
public:
    std::vector<MovementRecord> records;

    void start(int currentStep) { records.clear(); lastFinishedStep = currentStep; }
    void onRobotMoved(int robotId, Position from, Position to) override {
        records.push_back({lastFinishedStep + 1, robotId, from, to});   // the step being executed
    }
    void onStepFinished(int step) override { lastFinishedStep = step; }
};

#endif
