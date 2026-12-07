// report.h — вивід результатів у консоль: діаграма Ганта і таблиці.
#pragma once

#include <iostream>
#include <vector>

#include "metrics.h"
#include "simulator.h"

// Діаграма Ганта, наприклад:
//   | P1        | P2    | P3                | P4  |
//   0           5       8                   16    18
void printGantt(const SimulationResult& r, std::ostream& out = std::cout);

// Таблиця по кожному процесу: прихід, burst, завершення, TAT, очікування, відгук.
void printProcessTable(const SimulationResult& r, std::ostream& out = std::cout);

// Підсумкові метрики одного алгоритму.
void printMetrics(const Metrics& m, std::ostream& out = std::cout);

// Порівняльна таблиця кількох алгоритмів.
void printComparison(const std::vector<Metrics>& all, std::ostream& out = std::cout);
