// sjf.h — алгоритми «найкоротша задача першою».
//
//  SJFScheduler  — SJF без витіснення: коли процесор звільняється, беремо
//                  процес з найменшим часом виконання. Хто почав — працює до кінця.
//  SRTFScheduler — SJF з витісненням (Shortest Remaining Time First):
//                  якщо з'явився процес, якому лишилось МЕНШЕ, ніж поточному,
//                  поточний повертається в чергу.
#pragma once

#include "scheduler.h"

class SJFScheduler : public Scheduler {
public:
    std::string name() const override { return "SJF"; }
    Process* pickNext(int time) override;
    std::vector<const Process*> readyOrder() const override;

protected:
    // Номер у черзі процесу з найменшим залишком часу.
    // При рівності — хто раніше прийшов, далі — менший PID.
    std::size_t shortestIndex() const;
};

class SRTFScheduler : public SJFScheduler {
public:
    std::string name() const override { return "SRTF"; }
    bool shouldPreempt(const Process* running, int time) const override;
};
