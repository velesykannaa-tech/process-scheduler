// scheduler.cpp — поведінка базового планувальника «за замовчуванням».
#include "scheduler.h"

void Scheduler::addReady(Process* p, ReadyReason /*reason*/, int /*time*/) {
    ready_.push_back(p);
}

bool Scheduler::shouldPreempt(const Process* /*running*/, int /*time*/) const {
    return false;
}

int Scheduler::quantumFor(const Process* /*p*/) const {
    return 0;
}

void Scheduler::onTick(int /*time*/) {}

void Scheduler::onExecuted(Process* /*p*/, int /*time*/) {}

std::vector<const Process*> Scheduler::readyOrder() const {
    return std::vector<const Process*>(ready_.begin(), ready_.end());
}

Process* Scheduler::takeAt(std::size_t index) {
    Process* p = ready_[index];
    ready_.erase(ready_.begin() + static_cast<std::ptrdiff_t>(index));
    return p;
}
