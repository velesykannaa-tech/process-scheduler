// input.h — звідки беруться процеси: файл, ручний ввід, випадкова генерація.
#pragma once

#include <iostream>
#include <string>
#include <vector>

#include "process.h"

// ---------- Файл ----------
// Формат: один процес на рядок, числа через пробіл:
//     pid  arrival  burst  priority  [io_at  io_duration]
// Порожні рядки і рядки, що починаються з '#', пропускаються.
// Повертає true, якщо все гаразд; інакше в error — опис помилки з номером рядка.
bool loadProcesses(const std::string& path, std::vector<Process>& out, std::string& error);

// Те саме, але з уже відкритого потоку (графічний інтерфейс сам відкриває файли,
// бо шлях може містити українські літери).
bool parseProcesses(std::istream& in, std::vector<Process>& out, std::string& error);

// Зберегти процеси у файл того самого формату (щоб повторити експеримент).
bool saveProcesses(const std::string& path, const std::vector<Process>& procs);
void writeProcesses(std::ostream& out, const std::vector<Process>& procs);

// ---------- Перевірка ----------
// Перевіряє набір: унікальні PID, arrival >= 0, burst > 0, priority >= 0,
// коректне I/O. Повертає порожній рядок, якщо все добре, інакше — текст помилки.
std::string validateProcesses(const std::vector<Process>& procs);

// ---------- Випадкова генерація ----------
struct GeneratorParams {
    int count = 10;          // скільки процесів
    int maxGap = 4;          // проміжок між приходами: випадково від 0 до maxGap
    int burstMin = 1;        // мінімальний burst
    int burstMax = 10;       // максимальний burst
    int priorityMax = 5;     // пріоритет: випадково від 0 до priorityMax
    int ioPercent = 0;       // у скількох відсотках процесів буде I/O
    int ioMaxDuration = 5;   // тривалість I/O: від 1 до ioMaxDuration
    unsigned seed = 1;       // «зерно» генератора: те саме зерно = той самий набір
};

std::vector<Process> generateProcesses(const GeneratorParams& params);

// ---------- Допоміжне для консолі ----------
// Прочитати ціле число в межах [minV, maxV]; при помилці — перепитати.
int readInt(const std::string& prompt, int minV, int maxV,
            std::istream& in = std::cin, std::ostream& out = std::cout);

// Ручний ввід набору процесів з клавіатури.
std::vector<Process> readProcessesManually(std::istream& in = std::cin,
                                           std::ostream& out = std::cout);
