// mlfq.cpp
#include "mlfq.h"

#include <stdexcept>

MLFQScheduler::MLFQScheduler(std::vector<int> quanta, int boostInterval)
    : quanta_(std::move(quanta)), boostInterval_(boostInterval) {
    if (quanta_.empty()) throw std::invalid_argument("MLFQ: потрібен хоча б один рівень");
    for (std::size_t i = 0; i < quanta_.size(); ++i) {
        // Квант 0 («без обмеження») дозволений лише на останньому поверсі.
        if (quanta_[i] < 0 || (quanta_[i] == 0 && i + 1 != quanta_.size()))
            throw std::invalid_argument("MLFQ: некоректний квант");
    }
    if (boostInterval_ < 0) throw std::invalid_argument("MLFQ: інтервал boost має бути >= 0");
    queues_.resize(quanta_.size());
}

std::string MLFQScheduler::name() const {
    return "MLFQ(" + std::to_string(quanta_.size()) + ")";
}

void MLFQScheduler::addReady(Process* p, ReadyReason reason, int /*time*/) {
    const int last = static_cast<int>(queues_.size()) - 1;
    switch (reason) {
        case ReadyReason::Arrived:
            p->queueLevel = 0;  // правило 3: новий — на верхній поверх
            break;
        case ReadyReason::QuantumExpired:
            if (p->queueLevel < last) ++p->queueLevel;  // правило 4: спуск нижче
            break;
        case ReadyReason::Preempted:
        case ReadyReason::IoFinished:
            break;  // лишається на своєму поверсі
    }
    queues_[p->queueLevel].push_back(p);
}

Process* MLFQScheduler::pickNext(int /*time*/) {
    for (auto& q : queues_) {  // правило 1: з найвищого непорожнього поверху
        if (!q.empty()) {
            Process* p = q.front();
            q.pop_front();
            return p;
        }
    }
    return nullptr;  // сюди не потрапляємо: симулятор спершу перевіряє hasReady()
}

bool MLFQScheduler::hasReady() const {
    for (const auto& q : queues_)
        if (!q.empty()) return true;
    return false;
}

bool MLFQScheduler::shouldPreempt(const Process* running, int /*time*/) const {
    // Є хтось на вищому поверсі, ніж поточний процес?
    for (int level = 0; level < running->queueLevel; ++level) {
        if (!queues_[level].empty()) return true;
    }
    return false;
}

int MLFQScheduler::quantumFor(const Process* p) const {
    return quanta_[p->queueLevel];
}

void MLFQScheduler::onTick(int time) {
    // Правило 5: періодичний «підйом» усіх процесів з черг на поверх 0.
    if (boostInterval_ <= 0 || time == 0 || time % boostInterval_ != 0) return;
    for (std::size_t level = 1; level < queues_.size(); ++level) {
        for (Process* p : queues_[level]) {
            p->queueLevel = 0;
            queues_[0].push_back(p);
        }
        queues_[level].clear();
    }
}

std::vector<const Process*> MLFQScheduler::readyOrder() const {
    std::vector<const Process*> all;  // спершу верхній поверх, потім нижчі
    for (const auto& q : queues_) all.insert(all.end(), q.begin(), q.end());
    return all;
}

void MLFQScheduler::reset() {
    for (auto& q : queues_) q.clear();
}
