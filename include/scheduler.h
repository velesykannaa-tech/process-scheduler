// scheduler.h — базовий клас для всіх алгоритмів планування.
//
// Ідея: симулятор (Simulator) сам «крутить годинник», переводить процеси
// між станами й малює діаграму Ганта. А алгоритм (нащадок Scheduler)
// відповідає лише на кілька запитань:
//   1) «Ось процес став готовим — куди його поставити в черзі?»   addReady()
//   2) «Процесор вільний — кого запускати?»                      pickNext()
//   3) «Чи треба зараз відібрати процесор у поточного процесу?»  shouldPreempt()
//   4) «Який квант часу дати цьому процесу?»                     quantumFor()
// Завдяки цьому кожен новий алгоритм — це маленький клас на 20-50 рядків.
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "process.h"

// Чому процес потрапив у чергу готових.
// MLFQ, наприклад, по-різному обробляє «прийшов» і «використав весь квант».
enum class ReadyReason {
    Arrived,         // щойно надійшов у систему
    IoFinished,      // повернувся після введення-виведення
    Preempted,       // його витіснив важливіший / коротший процес
    QuantumExpired   // скінчився його квант часу (RR, MLFQ)
};

class Scheduler {
public:
    virtual ~Scheduler() = default;

    // Назва алгоритму для таблиць і графіків, наприклад "FCFS" або "RR(q=2)".
    virtual std::string name() const = 0;

    // Поставити процес у чергу готових. За замовчуванням — у кінець черги.
    virtual void addReady(Process* p, ReadyReason reason, int time);

    // Вибрати й ВИЙНЯТИ з черги процес, який зараз отримає процесор.
    // Викликається лише коли hasReady() == true.
    virtual Process* pickNext(int time) = 0;

    // Чи є хтось у черзі готових.
    virtual bool hasReady() const { return !ready_.empty(); }

    // Чи треба витіснити поточний процес (для алгоритмів з витісненням).
    // За замовчуванням — ні (FCFS, SJF, пріоритетний без витіснення).
    virtual bool shouldPreempt(const Process* running, int time) const;

    // Квант часу для процесу. 0 означає «без обмеження» — процес працює,
    // поки не завершиться, не піде на I/O або його не витіснять.
    virtual int quantumFor(const Process* p) const;

    // Викликається на початку кожного тіку — тут можна реалізувати
    // «старіння» (aging) у пріоритетному планувальнику.
    virtual void onTick(int time);

    // Викликається після кожного тіку, який процес p відпрацював на процесорі.
    // CFS тут збільшує «віртуальний час» процесу.
    virtual void onExecuted(Process* p, int time);

    // Черга готових у тому порядку, в якому її бачить алгоритм (для анімації).
    virtual std::vector<const Process*> readyOrder() const;

    // Очистити чергу перед новим запуском симуляції.
    virtual void reset() { ready_.clear(); }

protected:
    // Черга готових процесів. Зберігаємо вказівники на процеси,
    // а самі процеси лежать у симуляторі.
    std::deque<Process*> ready_;

    // Допоміжне: вийняти з черги елемент з номером index.
    Process* takeAt(std::size_t index);
};
