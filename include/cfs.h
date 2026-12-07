// cfs.h — спрощена модель CFS (Completely Fair Scheduler, «цілком справедливий
// планувальник»), який з 2007 року використовується в ядрі Linux.
//
// Головна ідея: кожен процес має «віртуальний час» vruntime — скільки він уже
// «з'їв» процесора з урахуванням своєї ваги (важливості). Процесор завжди
// отримує той, у кого vruntime НАЙМЕНШИЙ, тобто кого найбільше «обділили».
// Так процеси з однаковою вагою отримують процесор порівну, а важливіші —
// пропорційно більше.
//
//   * Вага процесу: weight = 1024 / 1.25^priority. Пріоритет 0 → вага 1024;
//     кожен наступний рівень → приблизно на 20 % менша вага (≈ на 10 % менше
//     процесора). Так само влаштовано в Linux («nice»), де ваги взято з таблиці.
//   * За кожен відпрацьований тік: vruntime += 1024 / weight. Важливий процес
//     «старіє» повільніше, тому частіше опиняється першим.
//   * Квант не фіксований: за targetLatency тіків кожен готовий процес має
//     хоча б раз попрацювати, тож квант = targetLatency * weight / сумарна_вага
//     (але не менше minGranularity).
//   * Новий процес отримує vruntime = мінімальному серед наявних (min_vruntime),
//     щоб не «захопив» процесор надовго. Процес після I/O — те саме, але з бонусом
//     у targetLatency/2 (у Linux так заохочують інтерактивні процеси).
//   * Процес, що щойно прийшов чи прокинувся після I/O, витісняє поточного,
//     якщо його vruntime менший більш ніж на wakeupGranularity.
#pragma once

#include <vector>

#include "scheduler.h"

class CFSScheduler : public Scheduler {
public:
    explicit CFSScheduler(int targetLatency = 8, int minGranularity = 1,
                          double wakeupGranularity = 1.0);

    std::string name() const override { return "CFS"; }
    void addReady(Process* p, ReadyReason reason, int time) override;
    Process* pickNext(int time) override;
    bool shouldPreempt(const Process* running, int time) const override;
    int quantumFor(const Process* p) const override;
    void onExecuted(Process* p, int time) override;
    void reset() override;
    std::vector<const Process*> readyOrder() const override;

    // Вага процесу за його пріоритетом (відкрито — знадобиться для графіків).
    static double weightOf(const Process* p);

private:
    int targetLatency_;
    int minGranularity_;
    double wakeupGranularity_;
    double minVruntime_ = 0;         // min_vruntime: не спадає з часом
    std::vector<Process*> woken_;    // хто став готовим на цьому тіку
};
