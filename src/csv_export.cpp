// csv_export.cpp
#include "csv_export.h"

#include <fstream>
#include <iomanip>

namespace {

// Чи файл існує і не порожній (тоді при дописуванні заголовок не потрібен).
bool hasContent(const std::string& path) {
    std::ifstream f(path, std::ios::ate);
    return f && f.tellg() > 0;
}

}  // namespace

// ---------- Запис у потік (використовують і консоль, і графічний інтерфейс) ----------

void writeMetricsCsv(std::ostream& f, const std::string& dataset,
                     const std::vector<Metrics>& all, bool header) {
    if (header) {
        f << "dataset,algorithm,avg_waiting,avg_turnaround,avg_response,"
             "cpu_utilization,throughput,context_switches,total_time,switch_time\n";
    }
    f << std::fixed;
    for (const Metrics& m : all) {
        f << dataset << ',' << m.algorithm << ',' << std::setprecision(4) << m.avgWaiting
          << ',' << m.avgTurnaround << ',' << m.avgResponse << ',' << m.cpuUtilization
          << ',' << std::setprecision(6) << m.throughput << ',' << m.contextSwitches << ','
          << m.totalTime << ',' << m.switchTime << '\n';
    }
    f << std::defaultfloat;
}

void writeProcessesCsv(std::ostream& f, const std::vector<SimulationResult>& results) {
    f << "algorithm,pid,arrival,burst,priority,start,completion,turnaround,waiting,response\n";
    for (const SimulationResult& r : results) {
        for (const Process& p : r.processes) {
            f << r.algorithm << ',' << p.pid << ',' << p.arrival << ',' << p.burst << ','
              << p.priority << ',' << p.startTime << ',' << p.completionTime << ','
              << p.turnaround() << ',' << p.waiting() << ',' << p.response() << '\n';
        }
    }
}

void writeGanttCsv(std::ostream& f, const std::vector<SimulationResult>& results) {
    f << "algorithm,pid,start,end\n";  // pid = -1 — простій, -2 — перемикання контексту
    for (const SimulationResult& r : results) {
        for (const GanttSlice& g : r.gantt) {
            f << r.algorithm << ',' << g.pid << ',' << g.start << ',' << g.end << '\n';
        }
    }
}

// ---------- Запис у файл за шляхом ----------

bool exportMetricsCsv(const std::string& path, const std::string& dataset,
                      const std::vector<Metrics>& all, bool append) {
    const bool header = !(append && hasContent(path));
    std::ofstream f(path, append ? std::ios::app : std::ios::trunc);
    if (!f) return false;
    writeMetricsCsv(f, dataset, all, header);
    return static_cast<bool>(f);
}

bool exportProcessesCsv(const std::string& path, const std::vector<SimulationResult>& results) {
    std::ofstream f(path);
    if (!f) return false;
    writeProcessesCsv(f, results);
    return static_cast<bool>(f);
}

bool exportGanttCsv(const std::string& path, const std::vector<SimulationResult>& results) {
    std::ofstream f(path);
    if (!f) return false;
    writeGanttCsv(f, results);
    return static_cast<bool>(f);
}
