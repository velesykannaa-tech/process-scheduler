// round_robin.cpp
#include "round_robin.h"

#include <stdexcept>

RoundRobinScheduler::RoundRobinScheduler(int quantum) : quantum_(quantum) {
    if (quantum <= 0) throw std::invalid_argument("квант має бути > 0");
}

std::string RoundRobinScheduler::name() const {
    return "RR(q=" + std::to_string(quantum_) + ")";
}

// Черга працює як звичайна черга: беремо першого.
// Те, що процес з вичерпаним квантом іде в кінець, робить симулятор:
// він викликає addReady(..., QuantumExpired), а та ставить процес у кінець.
Process* RoundRobinScheduler::pickNext(int /*time*/) {
    return takeAt(0);
}

int RoundRobinScheduler::quantumFor(const Process* /*p*/) const {
    return quantum_;
}
