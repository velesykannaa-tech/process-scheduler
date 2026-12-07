// priority.h — пріоритетне планування.
//
// Запускаємо процес з найважливішим пріоритетом (МЕНШЕ число = важливіший).
//   preemptive = false — без витіснення: хто почав, працює до кінця;
//   preemptive = true  — з витісненням: прийшов важливіший — поточний іде в чергу.
//
// Проблема: низькопріоритетний процес може чекати вічно, якщо весь час
// приходять важливіші. Це «голодування» (starvation).
// Ліки — «старіння» (aging): кожні agingInterval тіків очікування в черзі
// пріоритет процесу покращується на 1 (число зменшується), аж до 0.
// agingInterval = 0 — старіння вимкнене.
#pragma once

#include "scheduler.h"

class PriorityScheduler : public Scheduler {
public:
    explicit PriorityScheduler(bool preemptive = false, int agingInterval = 0);

    std::string name() const override;
    Process* pickNext(int time) override;
    bool shouldPreempt(const Process* running, int time) const override;
    void onTick(int time) override;
    std::vector<const Process*> readyOrder() const override;

private:
    bool preemptive_;
    int agingInterval_;

    std::size_t bestIndex() const;
};
