// algorithms.cpp
#include "algorithms.h"

#include "cfs.h"
#include "fcfs.h"
#include "mlfq.h"
#include "priority.h"
#include "round_robin.h"
#include "sjf.h"

const std::vector<AlgoId>& allAlgorithms() {
    static const std::vector<AlgoId> all = {AlgoId::FCFS,     AlgoId::SJF,       AlgoId::SRTF,
                                            AlgoId::RR,       AlgoId::Priority,  AlgoId::PriorityP,
                                            AlgoId::MLFQ,     AlgoId::CFS};
    return all;
}

std::string algoDescription(AlgoId id) {
    switch (id) {
        case AlgoId::FCFS:      return "FCFS (хто перший прийшов)";
        case AlgoId::SJF:       return "SJF без витіснення";
        case AlgoId::SRTF:      return "SJF з витісненням (SRTF)";
        case AlgoId::RR:        return "Round Robin";
        case AlgoId::Priority:  return "Пріоритетний без витіснення";
        case AlgoId::PriorityP: return "Пріоритетний з витісненням";
        case AlgoId::MLFQ:      return "MLFQ (багаторівневі черги)";
        case AlgoId::CFS:       return "CFS (модель планувальника Linux)";
    }
    return "?";
}

std::unique_ptr<Scheduler> makeScheduler(AlgoId id, const AlgoSettings& s) {
    switch (id) {
        case AlgoId::FCFS:      return std::make_unique<FCFSScheduler>();
        case AlgoId::SJF:       return std::make_unique<SJFScheduler>();
        case AlgoId::SRTF:      return std::make_unique<SRTFScheduler>();
        case AlgoId::RR:        return std::make_unique<RoundRobinScheduler>(s.rrQuantum);
        case AlgoId::Priority:  return std::make_unique<PriorityScheduler>(false, s.agingInterval);
        case AlgoId::PriorityP: return std::make_unique<PriorityScheduler>(true, s.agingInterval);
        case AlgoId::MLFQ:      return std::make_unique<MLFQScheduler>(s.mlfqQuanta, s.mlfqBoost);
        case AlgoId::CFS:       return std::make_unique<CFSScheduler>(s.cfsLatency, s.cfsMinGranularity);
    }
    return nullptr;
}

std::string settingsToString(const AlgoSettings& s) {
    std::string mlfq;
    for (std::size_t i = 0; i < s.mlfqQuanta.size(); ++i) {
        if (i) mlfq += '/';
        mlfq += s.mlfqQuanta[i] == 0 ? "inf" : std::to_string(s.mlfqQuanta[i]);
    }
    return "RR: квант " + std::to_string(s.rrQuantum) + "; старіння: " +
           (s.agingInterval ? "кожні " + std::to_string(s.agingInterval) + " тіків" : "вимк.") +
           "; MLFQ: кванти " + mlfq + ", підйом: " +
           (s.mlfqBoost ? "кожні " + std::to_string(s.mlfqBoost) + " тіків" : "вимк.") +
           "; CFS: латентність " + std::to_string(s.cfsLatency) +
           ", мін. квант " + std::to_string(s.cfsMinGranularity) +
           "; перемикання: " + std::to_string(s.switchCost) + " тік.";
}
