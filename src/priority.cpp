// priority.cpp
#include "priority.h"

#include <algorithm>

#include <stdexcept>

PriorityScheduler::PriorityScheduler(bool preemptive, int agingInterval)
    : preemptive_(preemptive), agingInterval_(agingInterval) {
    if (agingInterval < 0) throw std::invalid_argument("інтервал старіння має бути >= 0");
}

std::string PriorityScheduler::name() const {
    std::string n = preemptive_ ? "Priority-P" : "Priority";
    if (agingInterval_ > 0) n += "+A" + std::to_string(agingInterval_);
    return n;
}

// Чи важливіший процес a за процес b.
// Порівнюємо effectivePriority — це пріоритет з урахуванням старіння.
static bool moreImportant(const Process* a, const Process* b) {
    if (a->effectivePriority != b->effectivePriority)
        return a->effectivePriority < b->effectivePriority;
    if (a->arrival != b->arrival) return a->arrival < b->arrival;
    return a->pid < b->pid;
}

std::size_t PriorityScheduler::bestIndex() const {
    std::size_t best = 0;
    for (std::size_t i = 1; i < ready_.size(); ++i) {
        if (moreImportant(ready_[i], ready_[best])) best = i;
    }
    return best;
}

Process* PriorityScheduler::pickNext(int /*time*/) {
    return takeAt(bestIndex());
}

bool PriorityScheduler::shouldPreempt(const Process* running, int /*time*/) const {
    if (!preemptive_) return false;
    for (const Process* p : ready_) {
        if (p->effectivePriority < running->effectivePriority) return true;  // строго важливіший
    }
    return false;
}

// Старіння: кожні agingInterval тіків, проведених у черзі, пріоритет +1 (число -1).
// Відлік ведемо від моменту, коли процес востаннє став у чергу (readySince).
void PriorityScheduler::onTick(int time) {
    if (agingInterval_ <= 0) return;
    for (Process* p : ready_) {
        const int waited = time - p->readySince;
        if (waited > 0 && waited % agingInterval_ == 0 && p->effectivePriority > 0) {
            --p->effectivePriority;
        }
    }
}

// Для анімації: черга в порядку, в якому алгоритм обиратиме процеси.
std::vector<const Process*> PriorityScheduler::readyOrder() const {
    std::vector<const Process*> v(ready_.begin(), ready_.end());
    std::stable_sort(v.begin(), v.end(), moreImportant);
    return v;
}
