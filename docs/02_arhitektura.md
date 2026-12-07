# Крок 2. Архітектура програми (простою мовою)

## Головна ідея: розділити «годинник» і «правило»

Будь-який алгоритм планування робить ту саму рутину: приймає процеси, що
прийшли, рахує час, переводить процеси між станами, малює діаграму Ганта.
Відрізняється лише **одне рішення: кого запустити наступним**.

Тому програма поділена на дві частини:

1. **Симулятор (`Simulator`)** — це «годинник». Він однаковий для всіх
   алгоритмів і робить усю рутину.
2. **Планувальник (`Scheduler`)** — це «правило черги». Для кожного алгоритму
   свій маленький клас, який лише відповідає на запитання симулятора.

Аналогія з банком: симулятор — це сам банк (двері, годинник, табло),
планувальник — інструкція для касира, кого кликати. Хочемо інше правило —
міняємо тільки інструкцію, банк не перебудовуємо.

У термінах ООП це **наслідування і поліморфізм**: є базовий клас `Scheduler`
з віртуальними функціями, а кожен алгоритм — його нащадок. На захисті це
варто назвати, бо це гарна відповідь на питання «чому така архітектура».
Ще це називають патерном **«Стратегія» (Strategy)**.

## Файли

| Файл | Що в ньому |
|---|---|
| `include/process.h`, `src/process.cpp` | структура `Process` і стани `State` |
| `include/scheduler.h`, `src/scheduler.cpp` | базовий клас `Scheduler` |
| `include/simulator.h`, `src/simulator.cpp` | двигун симуляції + структури результату |
| `include/metrics.h`, `src/metrics.cpp` | підрахунок середніх метрик |
| `src/main.cpp` | поки що — тестовий запуск на прикладі з конспекту |
| `build.bat` | збирання програми однією командою |

## Діаграма класів

```mermaid
classDiagram
    class Process {
        +int pid
        +int arrival
        +int burst
        +int priority
        +State state
        +int remaining
        +int startTime
        +int completionTime
        +reset()
        +turnaround() int
        +waiting() int
        +response() int
    }
    class Scheduler {
        <<abstract>>
        #deque~Process*~ ready_
        +name() string*
        +addReady(p, reason, time)
        +pickNext(time) Process*
        +shouldPreempt(running, time) bool
        +quantumFor(p) int
        +onTick(time)
    }
    class Simulator {
        +run(processes, scheduler) SimulationResult
    }
    class SimulationResult {
        +vector~Process~ processes
        +vector~GanttSlice~ gantt
        +vector~StateEvent~ events
        +int totalTime
        +int busyTime
        +int contextSwitches
    }
    class Metrics {
        +double avgWaiting
        +double avgTurnaround
        +double avgResponse
        +double cpuUtilization
        +double throughput
    }
    Scheduler <|-- FCFSScheduler
    Scheduler <|-- SJFScheduler
    Scheduler <|-- SRTFScheduler
    Scheduler <|-- RoundRobinScheduler
    Scheduler <|-- PriorityScheduler
    Scheduler <|-- MLFQScheduler
    Simulator ..> Scheduler : питає «кого запустити?»
    Simulator --> SimulationResult : створює
    SimulationResult --> Process
    Metrics ..> SimulationResult : рахується з
```

Нащадки (FCFS, SJF, …) з'являться на кроках 3–4.

## Чотири запитання, які симулятор ставить алгоритму

| Функція | Запитання | Хто перевизначає |
|---|---|---|
| `addReady()` | «Процес став готовим — куди поставити?» | MLFQ (у яку з черг) |
| `pickNext()` | «Процесор вільний — кого запускати?» | **усі** алгоритми |
| `shouldPreempt()` | «Відібрати процесор у поточного?» | SRTF, пріоритетний з витісненням |
| `quantumFor()` | «Скільки тіків дати процесу за раз?» | Round Robin, MLFQ |

Наприклад, FCFS — це лише одна функція: `pickNext` повертає першого в черзі.

## Як симулятор рухає час (один тік)

```
для кожного моменту t = 0, 1, 2, ...:
  1. процеси з arrival = t:            new     -> ready
  2. у кого скінчилось I/O:            waiting -> ready
  3. якщо скінчився квант
     або алгоритм каже «витіснити»:   running -> ready
  4. процесор вільний? алгоритм обирає: ready   -> running
  5. поточний процес відпрацьовує 1 тік (або процесор простоює)
  6. процес закінчив?                  running -> terminated
     настав час I/O?                   running -> waiting
```

Порядок кроків 1 і 3 важливий: процес, що **щойно прийшов**, стає в чергу
**раніше**, ніж туди повернеться витіснений. Це та сама домовленість, що й у
ручному прикладі Round Robin у конспекті.

## Що вже перевірено

1. **Приклад з конспекту** через тестовий планувальник «бери першого в
   черзі» (він поводиться як FCFS) дав рівно 5,75 / 10,25 / 5,75, тобто
   збігся з ручним розрахунком.
2. **Простій процесора і I/O**: процес P1 (прихід 2, burst 4, після 2 тіків
   іде на I/O на 3 тіки) і P2 (прихід 3, burst 2). Діаграма:
   `простій 0–2 | P1 2–4 | P2 4–6 | простій 6–7 | P1 7–9`, завантаження ЦП
   6/9 ≈ 66,7 %. Збігається з розрахунком вручну.

## Чому моделюємо по тіках, а не «стрибками»

Можна було б одразу перестрибувати до наступної події (так швидше), але
тік-за-тіком значно **простіше зрозуміти і пояснити**: на кожному тіку видно,
що відбувається. Для курсової з сотнями-тисячами процесів швидкості
вистачає з запасом. Це можна згадати в записці як свідоме рішення.
