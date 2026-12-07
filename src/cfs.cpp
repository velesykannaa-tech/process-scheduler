// cfs.cpp
#include "cfs.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

CFSScheduler::CFSScheduler(int targetLatency, int minGranularity, double wakeupGranularity)
    : targetLatency_(targetLatency),
      minGranularity_(minGranularity),
      wakeupGranularity_(wakeupGranularity) {
    if (targetLatency < 1 || minGranularity < 1 || wakeupGranularity < 0)
        throw std::invalid_argument("CFS: некоректні параметри");
}

double CFSScheduler::weightOf(const Process* p) {
    // Пріоритети вище 39 обрізаємо — у Linux діапазон nice теж обмежений (40 рівнів).
    const int level = std::min(p->priority, 39);
    return 1024.0 / std::pow(1.25, level);
}

void CFSScheduler::addReady(Process* p, ReadyReason reason, int /*time*/) {
    if (reason == ReadyReason::Arrived) {
        // Новачок стає «в кінець» за віртуальним часом.
        p->vruntime = std::max(p->vruntime, minVruntime_);
        woken_.push_back(p);
    } else if (reason == ReadyReason::IoFinished) {
        // Після I/O — невеликий бонус, але не більший за половину targetLatency.
        p->vruntime = std::max(p->vruntime, minVruntime_ - targetLatency_ / 2.0);
        woken_.push_back(p);
    }
    ready_.push_back(p);
}

// Чи має процес a «перевагу» над b: менший vruntime; при рівності — хто раніше
// прийшов, далі — менший PID.
static bool before(const Process* a, const Process* b) {
    if (a->vruntime != b->vruntime) return a->vruntime < b->vruntime;
    if (a->arrival != b->arrival) return a->arrival < b->arrival;
    return a->pid < b->pid;
}

Process* CFSScheduler::pickNext(int /*time*/) {
    woken_.clear();
    std::size_t best = 0;
    for (std::size_t i = 1; i < ready_.size(); ++i)
        if (before(ready_[i], ready_[best])) best = i;
    return takeAt(best);
}

bool CFSScheduler::shouldPreempt(const Process* running, int /*time*/) const {
    // Витіснення лише в момент «пробудження» (прихід або кінець I/O), як у Linux.
    for (const Process* p : woken_) {
        if (p->vruntime + wakeupGranularity_ < running->vruntime) return true;
    }
    return false;
}

int CFSScheduler::quantumFor(const Process* p) const {
    // Сумарна вага всіх, хто претендує на процесор: поточний + черга.
    double total = weightOf(p);
    for (const Process* q : ready_) total += weightOf(q);
    const long slice = std::lround(targetLatency_ * weightOf(p) / total);
    return static_cast<int>(std::max<long>(minGranularity_, slice));
}

void CFSScheduler::onExecuted(Process* p, int /*time*/) {
    woken_.clear();  // рішення про витіснення на цьому тіку вже прийнято
    p->vruntime += 1024.0 / weightOf(p);

    // min_vruntime = найменший vruntime серед поточного і черги; ніколи не зменшується.
    double m = p->vruntime;
    for (const Process* q : ready_) m = std::min(m, q->vruntime);
    minVruntime_ = std::max(minVruntime_, m);
}

void CFSScheduler::reset() {
    ready_.clear();
    woken_.clear();
    minVruntime_ = 0;
}

// Для анімації: черга в порядку, в якому алгоритм обиратиме процеси.
std::vector<const Process*> CFSScheduler::readyOrder() const {
    std::vector<const Process*> v(ready_.begin(), ready_.end());
    std::stable_sort(v.begin(), v.end(), before);
    return v;
}
