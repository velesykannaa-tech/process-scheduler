// mlfq.h — MLFQ (Multi-Level Feedback Queue), багаторівнева черга зі зворотним зв'язком.
//
// Є кілька черг-«поверхів». Поверх 0 — найважливіший, з найменшим квантом.
// Правила:
//   1. Процесор завжди отримує процес з НАЙВИЩОГО непорожнього поверху.
//      Якщо на вищому поверсі з'явився процес — поточний з нижчого витісняється.
//   2. На одному поверсі — Round Robin з квантом цього поверху.
//   3. Новий процес стає на поверх 0.
//   4. Використав увесь квант — спускається на поверх нижче («мабуть, довгий»).
//      Віддав процесор раніше (пішов на I/O) — лишається на своєму поверсі
//      («мабуть, інтерактивний»).
//   5. (Необов'язково) кожні boostInterval тіків усі процеси з черг піднімаються
//      на поверх 0 — щоб довгі процеси не «голодували».
//
// Отже, MLFQ сам, без знання burst наперед, «вгадує», хто короткий, а хто довгий.
// Це «зворотний зв'язок»: поведінка процесу змінює його поверх.
#pragma once

#include <deque>
#include <vector>

#include "scheduler.h"

class MLFQScheduler : public Scheduler {
public:
    // quanta — квант для кожного поверху, починаючи з 0-го.
    // 0 на останньому поверсі означає «без кванта» (там FCFS).
    explicit MLFQScheduler(std::vector<int> quanta = {2, 4, 0}, int boostInterval = 0);

    std::string name() const override;
    void addReady(Process* p, ReadyReason reason, int time) override;
    Process* pickNext(int time) override;
    bool hasReady() const override;
    bool shouldPreempt(const Process* running, int time) const override;
    int quantumFor(const Process* p) const override;
    void onTick(int time) override;
    void reset() override;
    std::vector<const Process*> readyOrder() const override;

private:
    std::vector<int> quanta_;
    int boostInterval_;
    std::vector<std::deque<Process*>> queues_;  // queues_[0] — найвищий поверх
};
