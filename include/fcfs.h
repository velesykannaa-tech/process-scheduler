// fcfs.h — FCFS (First Come, First Served): «хто перший прийшов, того
// першим і обслуговують». Без витіснення.
#pragma once

#include "scheduler.h"

class FCFSScheduler : public Scheduler {
public:
    std::string name() const override { return "FCFS"; }

    // Черга готових уже впорядкована за часом приходу (симулятор ставить
    // процеси в кінець черги в тому порядку, в якому вони приходять),
    // тому просто беремо першого.
    Process* pickNext(int time) override;
};
