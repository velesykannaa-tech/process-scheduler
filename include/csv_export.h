// csv_export.h — збереження результатів у CSV (таблиця, яку відкриває
// Excel / Python). Роздільник — кома, дробова частина — крапка.
#pragma once

#include <ostream>
#include <string>
#include <vector>

#include "metrics.h"
#include "simulator.h"

// Підсумкові метрики алгоритмів. dataset — назва набору даних
// (наприклад, назва файлу), щоб потім розрізняти експерименти.
// append = true — дописати в кінець існуючого файлу (заголовок не повторюється).
bool exportMetricsCsv(const std::string& path, const std::string& dataset,
                      const std::vector<Metrics>& all, bool append = false);

// Детальні результати по кожному процесу для кожного алгоритму.
bool exportProcessesCsv(const std::string& path, const std::vector<SimulationResult>& results);

// Діаграми Ганта (відрізки) для кожного алгоритму — для малювання в Python.
bool exportGanttCsv(const std::string& path, const std::vector<SimulationResult>& results);

// Ті самі таблиці, але в уже відкритий потік (для графічного інтерфейсу).
void writeMetricsCsv(std::ostream& out, const std::string& dataset,
                     const std::vector<Metrics>& all, bool header = true);
void writeProcessesCsv(std::ostream& out, const std::vector<SimulationResult>& results);
void writeGanttCsv(std::ostream& out, const std::vector<SimulationResult>& results);
