// simulator.h — «двигун» симуляції.
//
// Симулятор рухає час по одному тіку (0, 1, 2, ...). На кожному тіку він:
//   1) приймає нові процеси, що прийшли саме зараз (new -> ready);
//   2) повертає в чергу ті, у кого скінчилось I/O (waiting -> ready);
//   3) питає алгоритм, чи не треба витіснити поточний процес;
//   4) якщо процесор вільний — питає алгоритм, кого запустити (ready -> running);
//   5) виконує один тік роботи поточного процесу (або тік перемикання контексту);
//   6) перевіряє, чи процес завершився (-> terminated) або пішов на I/O (-> waiting).
// Усе, що відбулося, записується в результат: діаграму Ганта і журнал подій.
#pragma once

#include <string>
#include <vector>

#include "process.h"
#include "scheduler.h"

// Особливі значення pid у діаграмі Ганта.
constexpr int kIdlePid = -1;    // процесор простоює
constexpr int kSwitchPid = -2;  // процесор зайнятий перемиканням контексту

// Один «прямокутник» діаграми Ганта: процес pid працював з start до end.
// pid = kIdlePid — простій, pid = kSwitchPid — перемикання контексту.
struct GanttSlice {
    int pid;
    int start;
    int end;
};

// Подія зміни стану процесу (для покрокового журналу).
struct StateEvent {
    int time;
    int pid;
    State from;
    State to;
};

// Стан одного процесу в певний момент (для анімації в графічному інтерфейсі).
struct ProcSnap {
    int pid;
    State state;
    int remaining;          // скільки ще лишилось виконувати
    int effectivePriority;  // пріоритет з урахуванням старіння
    int queueLevel;         // поверх MLFQ
    double vruntime;        // віртуальний час CFS
    int ioDoneAt;           // коли закінчиться I/O (для стану waiting)
};

// «Кадр» симуляції: що відбувається протягом тіку time.
struct TickSnapshot {
    int time;
    int cpuPid;                   // хто на процесорі: pid, kIdlePid або kSwitchPid
    int switchTarget;             // під час перемикання — на кого перемикаємось
    std::vector<int> readyQueue;  // черга готових у порядку алгоритму
    std::vector<ProcSnap> procs;  // стан усіх процесів (у порядку PID)
};

// Усе, що ми дізнались після одного запуску симуляції.
struct SimulationResult {
    std::string algorithm;              // назва алгоритму
    std::vector<Process> processes;     // процеси з заповненими часами
    std::vector<GanttSlice> gantt;      // діаграма Ганта
    std::vector<StateEvent> events;     // журнал змін станів
    int totalTime = 0;                  // момент завершення останнього процесу
    int busyTime = 0;                   // скільки тіків процесор був зайнятий
    int contextSwitches = 0;            // скільки разів перемикались між процесами
    int switchTime = 0;                 // скільки тіків пішло на самі перемикання
    std::vector<TickSnapshot> snapshots;  // кадри для анімації (якщо ввімкнено запис)
};

class Simulator {
public:
    // switchCost — вартість перемикання контексту в тіках: скільки часу процесор
    // витрачає на збереження стану одного процесу і завантаження іншого.
    // 0 — ідеалізована модель (перемикання миттєве).
    // maxTime — захист від нескінченного циклу (наприклад, через помилку в алгоритмі).
    explicit Simulator(int switchCost = 0, int maxTime = 1000000)
        : switchCost_(switchCost), maxTime_(maxTime) {}

    // Прогнати набір процесів через заданий алгоритм.
    // Набір передається КОПІЄЮ, тож оригінал не змінюється і його можна
    // використати для інших алгоритмів.
    SimulationResult run(std::vector<Process> processes, Scheduler& scheduler) const;

    // Записувати «кадри» на кожному тіку (потрібно лише для анімації,
    // тому за замовчуванням вимкнено — економимо пам'ять в експериментах).
    void setRecordSnapshots(bool on) { record_ = on; }

private:
    bool record_ = false;
    int switchCost_;
    int maxTime_;
};
