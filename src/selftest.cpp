// selftest.cpp
#include "selftest.h"

#include <cmath>
#include <string>
#include <vector>

#include "algorithms.h"
#include "metrics.h"
#include "report.h"
#include "simulator.h"

namespace {

// Діаграма Ганта рядком "P1:0-5 P2:5-8 ..." — для порівняння з очікуваною.
std::string ganttToString(const SimulationResult& r) {
    std::string s;
    for (const GanttSlice& g : r.gantt) {
        if (!s.empty()) s += ' ';
        const std::string who = g.pid == kSwitchPid ? std::string("CS")
                                : g.pid == kIdlePid   ? std::string("--")
                                                      : "P" + std::to_string(g.pid);
        s += who + ":" +
             std::to_string(g.start) + "-" + std::to_string(g.end);
    }
    return s;
}

struct Case {
    AlgoId id;
    std::string gantt;
    double waiting, turnaround, response;
    int switchCost = 0;  // вартість перемикання контексту для цього випадку
};

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

}  // namespace

bool runSelfTest(bool verbose, std::ostream& out) {
    // Приклад з конспекту: PID, arrival, burst, priority.
    const std::vector<Process> procs = {{1, 0, 5, 2}, {2, 1, 3, 1}, {3, 2, 8, 4}, {4, 3, 2, 3}};

    // Налаштування, з якими рахували вручну: RR q=2, MLFQ 2/4/inf, без старіння.
    const AlgoSettings settings;

    const std::vector<Case> cases = {
        {AlgoId::FCFS, "P1:0-5 P2:5-8 P3:8-16 P4:16-18", 5.75, 10.25, 5.75},
        {AlgoId::SJF, "P1:0-5 P4:5-7 P2:7-10 P3:10-18", 4.00, 8.50, 4.00},
        {AlgoId::SRTF, "P1:0-1 P2:1-4 P4:4-6 P1:6-10 P3:10-18", 3.50, 8.00, 2.25},
        {AlgoId::RR, "P1:0-2 P2:2-4 P3:4-6 P1:6-8 P4:8-10 P2:10-11 P3:11-13 P1:13-14 P3:14-18",
         7.25, 11.75, 2.00},
        {AlgoId::Priority, "P1:0-5 P2:5-8 P4:8-10 P3:10-18", 4.25, 8.75, 4.25},
        {AlgoId::PriorityP, "P1:0-1 P2:1-4 P1:4-8 P4:8-10 P3:10-18", 4.00, 8.50, 3.25},
        {AlgoId::MLFQ, "P1:0-2 P2:2-4 P3:4-6 P4:6-8 P1:8-11 P2:11-12 P3:12-18", 6.25, 10.75, 1.50},
        // CFS: розрахунок вручну — docs/07_cfs_peremykannia.md
        {AlgoId::CFS, "P1:0-2 P2:2-3 P3:3-4 P4:4-6 P2:6-8 P1:8-11 P3:11-18", 4.75, 9.25, 0.75},
        // FCFS, коли кожне перемикання коштує 1 тік
        {AlgoId::FCFS, "P1:0-5 CS:5-6 P2:6-9 CS:9-10 P3:10-18 CS:18-19 P4:19-21",
         7.25, 11.75, 7.25, 1},
    };

    bool allOk = true;
    std::vector<Metrics> all;
    std::vector<std::string> lines;

    for (const Case& c : cases) {
        auto sched = makeScheduler(c.id, settings);
        SimulationResult r = Simulator(c.switchCost).run(procs, *sched);
        if (c.switchCost > 0) r.algorithm += "+CS" + std::to_string(c.switchCost);
        Metrics m = computeMetrics(r);
        all.push_back(m);

        if (verbose) {
            out << "\n==================== " << r.algorithm << " ====================\n";
            printGantt(r, out);
            printProcessTable(r, out);
            printMetrics(m, out);
        }

        const bool ok = ganttToString(r) == c.gantt && near(m.avgWaiting, c.waiting) &&
                        near(m.avgTurnaround, c.turnaround) && near(m.avgResponse, c.response);
        allOk = allOk && ok;
        lines.push_back(r.algorithm + (ok ? ": OK" : ": ПОМИЛКА! Отримано " + ganttToString(r)));
    }

    out << "\nПорівняння на прикладі з конспекту:\n";
    printComparison(all, out);
    out << "\nПеревірка з ручним розрахунком:\n";
    for (const std::string& l : lines) out << "  " << l << "\n";
    out << (allOk ? "\nУСІ ПЕРЕВІРКИ ПРОЙДЕНО\n" : "\nЄ ПОМИЛКИ!\n");
    return allOk;
}
