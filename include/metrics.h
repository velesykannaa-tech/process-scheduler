// metrics.h — підсумкові показники ефективності алгоритму.
#pragma once

#include "simulator.h"

struct Metrics {
    std::string algorithm;
    double avgWaiting = 0;     // середній час очікування
    double avgTurnaround = 0;  // середній час обороту
    double avgResponse = 0;    // середній час відгуку
    double cpuUtilization = 0; // завантаження ЦП, у відсотках
    double throughput = 0;     // пропускна здатність, процесів за тік
    int contextSwitches = 0;   // кількість перемикань між процесами
    int totalTime = 0;         // загальний час роботи
    int switchTime = 0;        // тіки, витрачені на перемикання контексту
    double switchOverhead = 0; // частка часу на перемикання, у відсотках
};

// Порахувати метрики за результатом симуляції.
Metrics computeMetrics(const SimulationResult& r);
