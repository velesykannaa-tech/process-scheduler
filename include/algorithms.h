// algorithms.h — «каталог» усіх алгоритмів і їхні налаштування.
// Щоб додати новий алгоритм у меню і в порівняння, досить дописати його тут.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "scheduler.h"

struct AlgoSettings {
    int rrQuantum = 2;                     // квант Round Robin
    int agingInterval = 0;                 // старіння для пріоритетного (0 — вимкнено)
    std::vector<int> mlfqQuanta{2, 4, 0};  // кванти поверхів MLFQ (0 — без кванта)
    int mlfqBoost = 0;                     // підйом у MLFQ кожні N тіків (0 — вимкнено)
    int cfsLatency = 8;                    // CFS: за скільки тіків кожен має попрацювати
    int cfsMinGranularity = 1;             // CFS: мінімальний квант, тіків
    int switchCost = 0;                    // вартість перемикання контексту, тіків
};

// Номери алгоритмів у меню.
enum class AlgoId { FCFS, SJF, SRTF, RR, Priority, PriorityP, MLFQ, CFS };

// Усі алгоритми в порядку меню.
const std::vector<AlgoId>& allAlgorithms();

// Опис для меню, наприклад "SJF з витісненням (SRTF)".
std::string algoDescription(AlgoId id);

// Створити планувальник за номером і налаштуваннями.
std::unique_ptr<Scheduler> makeScheduler(AlgoId id, const AlgoSettings& s);

// Текстовий опис налаштувань, напр. "RR q=2, старіння: вимк., MLFQ: 2/4/inf".
std::string settingsToString(const AlgoSettings& s);
