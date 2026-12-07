// round_robin.h — Round Robin («карусель»).
//
// Кожен процес по черзі отримує квант часу q. Не встиг завершитись —
// стає в кінець черги, а процесор отримує наступний.
#pragma once

#include "scheduler.h"

class RoundRobinScheduler : public Scheduler {
public:
    explicit RoundRobinScheduler(int quantum);

    std::string name() const override;
    Process* pickNext(int time) override;
    int quantumFor(const Process* p) const override;

private:
    int quantum_;
};
