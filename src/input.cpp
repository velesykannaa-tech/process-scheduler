// input.cpp
#include "input.h"

#include <fstream>
#include <limits>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>

bool loadProcesses(const std::string& path, std::vector<Process>& out, std::string& error) {
    std::ifstream f(path);
    if (!f) {
        error = "не вдалося відкрити файл \"" + path + "\"";
        return false;
    }
    return parseProcesses(f, out, error);
}

bool parseProcesses(std::istream& f, std::vector<Process>& out, std::string& error) {
    std::vector<Process> procs;
    std::string line;
    int lineNo = 0;
    while (std::getline(f, line)) {
        ++lineNo;
        // Прибираємо коментар (усе після '#') і перевіряємо, чи рядок не порожній.
        const auto hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        std::istringstream ss(line);
        std::vector<long long> nums;
        std::string token;
        bool bad = false;
        while (ss >> token) {
            try {
                std::size_t used = 0;
                long long v = std::stoll(token, &used);
                if (used != token.size()) bad = true;
                nums.push_back(v);
            } catch (...) {
                bad = true;
            }
        }
        if (nums.empty() && !bad) continue;  // порожній рядок або коментар
        if (bad || (nums.size() != 4 && nums.size() != 6)) {
            error = "рядок " + std::to_string(lineNo) +
                    ": очікується 4 або 6 цілих чисел (pid arrival burst priority [io_at io_duration])";
            return false;
        }
        Process p(static_cast<int>(nums[0]), static_cast<int>(nums[1]),
                  static_cast<int>(nums[2]), static_cast<int>(nums[3]));
        if (nums.size() == 6) {
            p.ioAt = static_cast<int>(nums[4]);
            p.ioDuration = static_cast<int>(nums[5]);
        }
        procs.push_back(p);
    }
    if (procs.empty()) {
        error = "у файлі немає жодного процесу";
        return false;
    }
    error = validateProcesses(procs);
    if (!error.empty()) return false;
    out = std::move(procs);
    return true;
}

bool saveProcesses(const std::string& path, const std::vector<Process>& procs) {
    std::ofstream f(path);
    if (!f) return false;
    writeProcesses(f, procs);
    return static_cast<bool>(f);
}

void writeProcesses(std::ostream& f, const std::vector<Process>& procs) {
    f << "# pid arrival burst priority [io_at io_duration]\n";
    for (const Process& p : procs) {
        f << p.pid << ' ' << p.arrival << ' ' << p.burst << ' ' << p.priority;
        if (p.hasIo()) f << ' ' << p.ioAt << ' ' << p.ioDuration;
        f << '\n';
    }
}

std::string validateProcesses(const std::vector<Process>& procs) {
    if (procs.empty()) return "немає жодного процесу";
    std::set<int> pids;
    for (const Process& p : procs) {
        const std::string who = "процес P" + std::to_string(p.pid) + ": ";
        if (p.pid < 0) return who + "PID не може бути від'ємним";
        if (!pids.insert(p.pid).second) return who + "PID повторюється";
        if (p.arrival < 0) return who + "час надходження має бути >= 0";
        if (p.burst <= 0) return who + "час виконання (burst) має бути > 0";
        if (p.priority < 0) return who + "пріоритет має бути >= 0";
        const bool ioGiven = p.ioAt != -1 || p.ioDuration != 0;
        if (ioGiven && !p.hasIo())
            return who + "I/O задано некоректно (треба 0 < io_at < burst і io_duration > 0)";
    }
    return "";
}

std::vector<Process> generateProcesses(const GeneratorParams& g) {
    if (g.count <= 0 || g.burstMin <= 0 || g.burstMax < g.burstMin || g.maxGap < 0 ||
        g.priorityMax < 0 || g.ioPercent < 0 || g.ioPercent > 100 || g.ioMaxDuration < 1)
        throw std::invalid_argument("некоректні параметри генератора");

    std::mt19937 rng(g.seed);  // той самий seed — той самий набір процесів
    std::uniform_int_distribution<int> gap(0, g.maxGap);
    std::uniform_int_distribution<int> burst(g.burstMin, g.burstMax);
    std::uniform_int_distribution<int> prio(0, g.priorityMax);
    std::uniform_int_distribution<int> percent(1, 100);
    std::uniform_int_distribution<int> ioLen(1, g.ioMaxDuration);

    std::vector<Process> procs;
    int arrival = 0;
    for (int i = 0; i < g.count; ++i) {
        if (i > 0) arrival += gap(rng);
        Process p(i + 1, arrival, burst(rng), prio(rng));
        // I/O можливе лише якщо burst >= 2 (треба попрацювати і до, і після I/O).
        if (p.burst >= 2 && percent(rng) <= g.ioPercent) {
            p.ioAt = std::uniform_int_distribution<int>(1, p.burst - 1)(rng);
            p.ioDuration = ioLen(rng);
        }
        procs.push_back(p);
    }
    return procs;
}

int readInt(const std::string& prompt, int minV, int maxV, std::istream& in,
            std::ostream& out) {
    while (true) {
        out << prompt;
        std::string line;
        if (!std::getline(in, line)) throw std::runtime_error("ввід завершено");
        // Прибрати службову позначку UTF-8 (BOM), яку інколи додає консоль.
        if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        std::istringstream ss(line);
        long long v;
        std::string rest;
        if (ss >> v && !(ss >> rest) && v >= minV && v <= maxV) return static_cast<int>(v);
        out << "  Потрібне ціле число від " << minV << " до " << maxV << ". Спробуйте ще раз.\n";
    }
}

std::vector<Process> readProcessesManually(std::istream& in, std::ostream& out) {
    const int n = readInt("Скільки процесів? (1-100): ", 1, 100, in, out);
    const bool withIo =
        readInt("Задавати введення-виведення (I/O)? (0 - ні, 1 - так): ", 0, 1, in, out) == 1;
    std::vector<Process> procs;
    for (int i = 1; i <= n; ++i) {
        out << "\nПроцес P" << i << ":\n";
        Process p;
        p.pid = i;
        p.arrival = readInt("  час надходження (arrival, >= 0): ", 0, 1000000, in, out);
        p.burst = readInt("  час виконання (burst, > 0): ", 1, 1000000, in, out);
        p.priority = readInt("  пріоритет (0 - найважливіший): ", 0, 1000, in, out);
        if (withIo && p.burst >= 2 &&
            readInt("  чи є I/O? (0 - ні, 1 - так): ", 0, 1, in, out) == 1) {
            p.ioAt = readInt("  після скількох тіків роботи починається I/O: ", 1,
                             p.burst - 1, in, out);
            p.ioDuration = readInt("  тривалість I/O: ", 1, 1000000, in, out);
        }
        procs.push_back(p);
    }
    return procs;
}
