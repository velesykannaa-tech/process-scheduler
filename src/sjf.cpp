// sjf.cpp
#include "sjf.h"

#include <algorithm>

// Чи «коротший» процес a за процес b.
static bool shorter(const Process* a, const Process* b) {
    if (a->remaining != b->remaining) return a->remaining < b->remaining;
    if (a->arrival != b->arrival) return a->arrival < b->arrival;
    return a->pid < b->pid;
}

std::size_t SJFScheduler::shortestIndex() const {
    std::size_t best = 0;
    for (std::size_t i = 1; i < ready_.size(); ++i) {
        if (shorter(ready_[i], ready_[best])) best = i;
    }
    return best;
}

Process* SJFScheduler::pickNext(int /*time*/) {
    return takeAt(shortestIndex());
}

bool SRTFScheduler::shouldPreempt(const Process* running, int /*time*/) const {
    // Витісняємо лише якщо в черзі є процес зі СТРОГО меншим залишком.
    // При рівності поточний працює далі — так менше зайвих перемикань.
    for (const Process* p : ready_) {
        if (p->remaining < running->remaining) return true;
    }
    return false;
}

// Для анімації: черга в порядку, в якому алгоритм обиратиме процеси.
std::vector<const Process*> SJFScheduler::readyOrder() const {
    std::vector<const Process*> v(ready_.begin(), ready_.end());
    std::stable_sort(v.begin(), v.end(), shorter);
    return v;
}
