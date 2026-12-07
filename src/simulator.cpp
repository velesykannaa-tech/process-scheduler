// simulator.cpp — реалізація покрокової (тік за тіком) симуляції.
#include "simulator.h"

#include <algorithm>
#include <stdexcept>

namespace {

// Зробити «кадр» поточного стану всіх процесів.
TickSnapshot makeSnapshot(int time, int cpuPid, int switchTarget,
                          const std::vector<Process>& procs, const Scheduler& s) {
    TickSnapshot snap{time, cpuPid, switchTarget, {}, {}};
    for (const Process* p : s.readyOrder()) snap.readyQueue.push_back(p->pid);
    for (const Process& p : procs) {
        snap.procs.push_back({p.pid, p.state, p.remaining, p.effectivePriority, p.queueLevel,
                              p.vruntime, p.ioDoneAt});
    }
    std::sort(snap.procs.begin(), snap.procs.end(),
              [](const ProcSnap& a, const ProcSnap& b) { return a.pid < b.pid; });
    return snap;
}

// Змінити стан процесу і записати це в журнал.
void changeState(Process& p, State to, int time, std::vector<StateEvent>& log) {
    log.push_back({time, p.pid, p.state, to});
    p.state = to;
}

// Додати один тік у діаграму Ганта: якщо попередній прямокутник належить
// тому самому процесу і закінчується саме зараз — просто подовжуємо його.
void addGanttTick(std::vector<GanttSlice>& gantt, int pid, int time) {
    if (!gantt.empty() && gantt.back().pid == pid && gantt.back().end == time) {
        gantt.back().end = time + 1;
    } else {
        gantt.push_back({pid, time, time + 1});
    }
}

}  // namespace

SimulationResult Simulator::run(std::vector<Process> processes,
                                Scheduler& scheduler) const {
    SimulationResult res;
    res.algorithm = scheduler.name();

    // Упорядковуємо за часом надходження (а при рівності — за PID),
    // щоб процеси, які прийшли одночасно, ставали в чергу в передбачуваному порядку.
    std::stable_sort(processes.begin(), processes.end(),
                     [](const Process& a, const Process& b) {
                         if (a.arrival != b.arrival) return a.arrival < b.arrival;
                         return a.pid < b.pid;
                     });
    for (Process& p : processes) {
        if (p.burst <= 0) throw std::invalid_argument("burst має бути > 0");
        p.reset();
    }
    scheduler.reset();

    // Поставити процес у чергу готових.
    auto makeReady = [&](Process& p, ReadyReason reason, int time) {
        changeState(p, State::Ready, time, res.events);
        p.readySince = time;
        scheduler.addReady(&p, reason, time);
    };

    const int n = static_cast<int>(processes.size());
    int finished = 0;
    int time = 0;
    Process* running = nullptr;
    int lastPid = -1;    // хто працював останнім (для підрахунку перемикань)
    int switchLeft = 0;  // скільки ще тіків триває поточне перемикання контексту
    if (switchCost_ < 0) throw std::invalid_argument("вартість перемикання має бути >= 0");

    while (finished < n) {
        if (time > maxTime_) {
            throw std::runtime_error("симуляція перевищила ліміт часу");
        }

        // 1. Нові процеси, що надійшли в цей момент: new -> ready.
        for (Process& p : processes) {
            if (p.state == State::New && p.arrival <= time) {
                makeReady(p, ReadyReason::Arrived, time);
            }
        }

        // 2. Процеси, у яких скінчилось I/O: waiting -> ready.
        for (Process& p : processes) {
            if (p.state == State::Waiting && p.ioDoneAt <= time) {
                makeReady(p, ReadyReason::IoFinished, time);
            }
        }

        // Дати алгоритму шанс щось оновити (наприклад, «старіння»).
        scheduler.onTick(time);

        // 3. Чи треба забрати процесор у поточного процесу?
        //    (Поки йде перемикання контексту, кроки 3-4 пропускаємо:
        //    процес уже обрано, процесор «завантажує» його стан.)
        if (switchLeft == 0 && running != nullptr) {
            const int q = scheduler.quantumFor(running);
            if (q > 0 && running->quantumUsed >= q) {
                // Квант вичерпано — у кінець черги (running -> ready).
                makeReady(*running, ReadyReason::QuantumExpired, time);
                running = nullptr;
            } else if (scheduler.shouldPreempt(running, time)) {
                // З'явився «кращий» процес — витіснення (running -> ready).
                makeReady(*running, ReadyReason::Preempted, time);
                running = nullptr;
            }
        }

        // 4. Процесор вільний — алгоритм вибирає, кого запустити.
        if (switchLeft == 0 && running == nullptr && scheduler.hasReady()) {
            running = scheduler.pickNext(time);
            changeState(*running, State::Running, time, res.events);
            running->quantumUsed = 0;
            if (lastPid != -1 && lastPid != running->pid) {
                ++res.contextSwitches;
                switchLeft = switchCost_;  // перемикання триває switchCost_ тіків
            }
            lastPid = running->pid;
        }

        // Кадр для анімації: що відбувається протягом цього тіку.
        if (record_) {
            const int cpu = switchLeft > 0 ? kSwitchPid : running ? running->pid : kIdlePid;
            res.snapshots.push_back(makeSnapshot(time, cpu, running ? running->pid : -1,
                                                 processes, scheduler));
        }

        // 4а. Тік перемикання контексту: процесор зайнятий, але корисної роботи немає.
        if (switchLeft > 0) {
            --switchLeft;
            ++res.switchTime;
            addGanttTick(res.gantt, kSwitchPid, time);
            ++time;
            continue;
        }

        // 5. Виконуємо один тік.
        if (running != nullptr) {
            // Час відгуку рахуємо до ПЕРШОГО тіку справжньої роботи процесу.
            if (running->startTime < 0) running->startTime = time;
            --running->remaining;
            ++running->executed;
            ++running->quantumUsed;
            ++res.busyTime;
            scheduler.onExecuted(running, time);  // напр., CFS оновлює віртуальний час
            addGanttTick(res.gantt, running->pid, time);
        } else {
            addGanttTick(res.gantt, kIdlePid, time);  // простій процесора
        }
        ++time;

        // 6. Що сталося з процесом після цього тіку?
        if (running != nullptr) {
            if (running->remaining == 0) {
                changeState(*running, State::Terminated, time, res.events);
                running->completionTime = time;
                ++finished;
                running = nullptr;
            } else if (running->hasIo() && !running->ioDone &&
                       running->executed == running->ioAt) {
                changeState(*running, State::Waiting, time, res.events);
                running->ioDone = true;
                running->ioDoneAt = time + running->ioDuration;
                running = nullptr;
            }
        }
    }

    res.totalTime = time;
    if (record_) res.snapshots.push_back(makeSnapshot(time, kIdlePid, -1, processes, scheduler));
    // Повертаємо процеси в порядку PID — так зручніше читати таблиці.
    std::sort(processes.begin(), processes.end(),
              [](const Process& a, const Process& b) { return a.pid < b.pid; });
    res.processes = std::move(processes);
    return res;
}
