// process.h — модель процесу.
//
// Процес у симуляторі — це просто набір чисел: коли прийшов, скільки йому
// треба процесора, наскільки він важливий, і що з ним зараз відбувається.
#pragma once

#include <string>

// Стани процесу (див. docs/01_teoriya.md, розділ 2).
enum class State {
    New,         // створений, але ще не прийшов у систему
    Ready,       // стоїть у черзі й чекає процесор
    Running,     // зараз виконується на процесорі
    Waiting,     // чекає завершення введення-виведення (I/O)
    Terminated   // завершився
};

// Повертає назву стану текстом (для виводу на екран).
std::string stateToString(State s);

struct Process {
    // ---- Вхідні дані (задаються користувачем / файлом / генератором) ----
    int pid = 0;        // номер процесу
    int arrival = 0;    // момент надходження
    int burst = 0;      // скільки тіків процесора потрібно всього
    int priority = 0;   // пріоритет: МЕНШЕ число = ВАЖЛИВІШИЙ процес

    // Необов'язкове введення-виведення: після того як процес відпрацює
    // ioAt тіків, він на ioDuration тіків переходить у стан Waiting.
    // ioAt = -1 означає «I/O немає».
    int ioAt = -1;
    int ioDuration = 0;

    // ---- Поля, які заповнює симулятор під час роботи ----
    State state = State::New;
    int remaining = 0;         // скільки ще лишилось виконувати
    int executed = 0;          // скільки вже виконано
    int startTime = -1;        // момент ПЕРШОГО отримання процесора
    int completionTime = -1;   // момент завершення
    int ioDoneAt = -1;         // коли закінчиться поточне I/O
    bool ioDone = false;       // чи вже було I/O

    // Допоміжні поля для окремих алгоритмів:
    int effectivePriority = 0; // поточний пріоритет (змінюється при «старінні»)
    int readySince = 0;        // з якого моменту стоїть у черзі (для старіння)
    int queueLevel = 0;        // номер черги в MLFQ (0 — найвища)
    int quantumUsed = 0;       // скільки тіків поспіль процес уже працює
    double vruntime = 0;       // «віртуальний час» виконання (для CFS)

    Process() = default;
    Process(int pid_, int arrival_, int burst_, int priority_ = 0,
            int ioAt_ = -1, int ioDuration_ = 0)
        : pid(pid_), arrival(arrival_), burst(burst_), priority(priority_),
          ioAt(ioAt_), ioDuration(ioDuration_) {}

    // Скинути всі «робочі» поля до початкових — щоб один і той самий набір
    // процесів можна було прогнати через різні алгоритми.
    void reset() {
        state = State::New;
        remaining = burst;
        executed = 0;
        startTime = -1;
        completionTime = -1;
        ioDoneAt = -1;
        ioDone = false;
        effectivePriority = priority;
        readySince = arrival;
        queueLevel = 0;
        quantumUsed = 0;
        vruntime = 0;
    }

    bool hasIo() const { return ioAt > 0 && ioDuration > 0 && ioAt < burst; }

    // ---- Метрики окремого процесу (рахуються після завершення) ----
    int turnaround() const { return completionTime - arrival; }
    // Час очікування = час у системі мінус час на процесорі мінус час на I/O.
    int waiting() const {
        return turnaround() - burst - (hasIo() ? ioDuration : 0);
    }
    int response() const { return startTime - arrival; }
};
