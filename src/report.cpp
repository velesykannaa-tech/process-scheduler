// report.cpp
#include "report.h"

#include <algorithm>
#include <iomanip>
#include <string>

namespace {

std::string label(int pid) {
    if (pid == kSwitchPid) return "CS";
    if (pid == kIdlePid) return "--";
    return "P" + std::to_string(pid);
}

}  // namespace

void printGantt(const SimulationResult& r, std::ostream& out) {
    if (r.gantt.empty()) return;

    // Масштаб: скільки символів відводимо на один тік. Якщо загальний час
    // великий, зменшуємо масштаб, щоб діаграма вміщалась у рядок (~100 символів).
    double scale = 2.0;
    if (r.totalTime * scale > 100) scale = 100.0 / r.totalTime;

    std::string bar;    // верхній рядок з назвами процесів
    std::string times;  // нижній рядок з моментами часу
    for (const GanttSlice& g : r.gantt) {
        const std::string name = label(g.pid);
        int width = static_cast<int>((g.end - g.start) * scale + 0.5);
        width = std::max<int>(width, static_cast<int>(name.size()) + 2);

        // Позначка часу початку відрізка — під вертикальною рискою.
        const std::size_t pos = bar.size();
        if (times.size() < pos) times.append(pos - times.size(), ' ');
        if (times.size() == pos) times += std::to_string(g.start);

        // Назва процесу по центру відрізка.
        const int left = (width - static_cast<int>(name.size())) / 2;
        bar += "|" + std::string(left, ' ') + name +
               std::string(width - left - name.size(), ' ');
    }
    const std::size_t pos = bar.size();
    bar += "|";
    if (times.size() < pos) times.append(pos - times.size(), ' ');
    times += std::to_string(r.gantt.back().end);

    out << "  " << bar << "\n  " << times << "\n";
    out << "  (-- процесор простоював; CS — перемикання контексту)\n";
}

void printProcessTable(const SimulationResult& r, std::ostream& out) {
    const char* line =
        "  +-----+---------+-------+----------+------------+------------+---------+----------+\n";
    out << line
        << "  | PID | Arrival | Burst | Priority | Completion | Turnaround | Waiting | Response |\n"
        << line;
    for (const Process& p : r.processes) {
        out << "  |" << std::setw(4) << p.pid << " |" << std::setw(8) << p.arrival
            << " |" << std::setw(6) << p.burst << " |" << std::setw(9) << p.priority
            << " |" << std::setw(11) << p.completionTime << " |" << std::setw(11)
            << p.turnaround() << " |" << std::setw(8) << p.waiting() << " |"
            << std::setw(9) << p.response() << " |\n";
    }
    out << line;
}

void printMetrics(const Metrics& m, std::ostream& out) {
    out << std::fixed << std::setprecision(2)
        << "  Середній час очікування (waiting)  : " << m.avgWaiting << "\n"
        << "  Середній час обороту (turnaround)  : " << m.avgTurnaround << "\n"
        << "  Середній час відгуку (response)    : " << m.avgResponse << "\n"
        << "  Завантаження ЦП                    : " << m.cpuUtilization << " %\n"
        << "  Пропускна здатність                : " << std::setprecision(3)
        << m.throughput << " процесів/тік\n"
        << "  Перемикань контексту               : " << m.contextSwitches << "\n"
        << "  Загальний час                      : " << m.totalTime << "\n";
    if (m.switchTime > 0) {
        out << std::setprecision(2)
            << "  Час на перемикання контексту       : " << m.switchTime << " тіків ("
            << m.switchOverhead << " %)\n";
    }
    out << std::defaultfloat;
}

void printComparison(const std::vector<Metrics>& all, std::ostream& out) {
    out << "  +----------------+---------+------------+----------+---------+------------+----------+\n"
        << "  | Algorithm      | Waiting | Turnaround | Response | CPU, %  | Throughput | Switches |\n"
        << "  +----------------+---------+------------+----------+---------+------------+----------+\n";
    out << std::fixed;
    for (const Metrics& m : all) {
        out << "  | " << std::left << std::setw(14) << m.algorithm << std::right << " |"
            << std::setprecision(2) << std::setw(8) << m.avgWaiting << " |"
            << std::setw(11) << m.avgTurnaround << " |" << std::setw(9) << m.avgResponse
            << " |" << std::setw(8) << m.cpuUtilization << " |" << std::setprecision(3)
            << std::setw(11) << m.throughput << " |" << std::setw(9) << m.contextSwitches
            << " |\n";
    }
    out << "  +----------------+---------+------------+----------+---------+------------+----------+\n";
    out << std::defaultfloat;
}
