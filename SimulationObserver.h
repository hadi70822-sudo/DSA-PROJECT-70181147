#ifndef SIMULATION_OBSERVER_H
#define SIMULATION_OBSERVER_H

#include "Position.h"

class SimulationObserver {
public:
    virtual void onRobotMoved(int /*robotId*/, Position /*from*/, Position /*to*/) {}
    virtual void onStepFinished(int /*step*/) {}
    virtual ~SimulationObserver() {}
};

#endif
