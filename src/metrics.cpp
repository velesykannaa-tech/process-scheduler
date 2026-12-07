// metrics.cpp — формули з docs/01_teoriya.md, розділ 5.
#include "metrics.h"

Metrics computeMetrics(const SimulationResult& r) {
    Metrics m;
    m.algorithm = r.algorithm;
    m.contextSwitches = r.contextSwitches;
    m.totalTime = r.totalTime;
    m.switchTime = r.switchTime;

    const double n = static_cast<double>(r.processes.size());
    if (n == 0 || r.totalTime == 0) return m;

    double sumW = 0, sumT = 0, sumR = 0;
    for (const Process& p : r.processes) {
        sumW += p.waiting();
        sumT += p.turnaround();
        sumR += p.response();
    }
    m.avgWaiting = sumW / n;
    m.avgTurnaround = sumT / n;
    m.avgResponse = sumR / n;
    m.cpuUtilization = 100.0 * r.busyTime / r.totalTime;
    m.throughput = n / r.totalTime;
    m.switchOverhead = 100.0 * r.switchTime / r.totalTime;
    return m;
}
