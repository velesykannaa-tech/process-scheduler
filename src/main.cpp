// main.cpp — головна програма: меню для користувача + режим командного рядка
// для серійних експериментів.
//
// Запуск без параметрів (подвійне клацання) — інтерактивне меню.
// Запуск з параметрами — див. printUsage() нижче або docs/05_instrukciya.md.
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "algorithms.h"
#include "csv_export.h"
#include "input.h"
#include "metrics.h"
#include "report.h"
#include "selftest.h"
#include "simulator.h"

namespace fs = std::filesystem;

namespace {

// ------------------------------------------------------------------
// Стан програми: поточний набір процесів, налаштування, останні результати.
// ------------------------------------------------------------------
struct AppState {
    std::vector<Process> processes;
    std::string datasetName;              // назва набору (для таблиць і CSV)
    AlgoSettings settings;
    std::vector<SimulationResult> lastResults;
    std::vector<Metrics> lastMetrics;
};

std::vector<Process> exampleProcesses() {
    return {{1, 0, 5, 2}, {2, 1, 3, 1}, {3, 2, 8, 4}, {4, 3, 2, 3}};
}

// Таблиця вхідних даних.
void printInputTable(const std::vector<Process>& procs) {
    std::cout << "  +-----+---------+-------+----------+---------------+\n"
              << "  | PID | Arrival | Burst | Priority | I/O (at, dur) |\n"
              << "  +-----+---------+-------+----------+---------------+\n";
    for (const Process& p : procs) {
        std::string io = p.hasIo() ? std::to_string(p.ioAt) + ", " + std::to_string(p.ioDuration)
                                   : "-";
        std::cout << "  |" << std::setw(4) << p.pid << " |" << std::setw(8) << p.arrival << " |"
                  << std::setw(6) << p.burst << " |" << std::setw(9) << p.priority << " |"
                  << std::setw(14) << io << " |\n";
    }
    std::cout << "  +-----+---------+-------+----------+---------------+\n";
}

void printStateLog(const SimulationResult& r) {
    std::cout << "Журнал змін станів:\n";
    for (const StateEvent& e : r.events) {
        std::cout << "  t=" << std::setw(4) << e.time << "  P" << std::left << std::setw(4)
                  << e.pid << std::right << stateToString(e.from) << " -> "
                  << stateToString(e.to) << "\n";
    }
}

// Прогнати всі алгоритми на поточному наборі.
void runAll(AppState& st) {
    Simulator sim(st.settings.switchCost);
    st.lastResults.clear();
    st.lastMetrics.clear();
    for (AlgoId id : allAlgorithms()) {
        auto sched = makeScheduler(id, st.settings);
        st.lastResults.push_back(sim.run(st.processes, *sched));
        st.lastMetrics.push_back(computeMetrics(st.lastResults.back()));
    }
}

// Зберегти останні результати в CSV з префіксом prefix.
bool exportAll(const AppState& st, const std::string& prefix) {
    const fs::path dir = fs::path(prefix).parent_path();
    if (!dir.empty()) {
        std::error_code ec;
        fs::create_directories(dir, ec);
    }
    return exportMetricsCsv(prefix + "_metrics.csv", st.datasetName, st.lastMetrics) &&
           exportProcessesCsv(prefix + "_processes.csv", st.lastResults) &&
           exportGanttCsv(prefix + "_gantt.csv", st.lastResults);
}

// Назва без недозволених у файлі символів.
std::string safeName(std::string s) {
    for (char& c : s) {
        if (c == ' ' || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' ||
            c == '<' || c == '>' || c == '|' || c == ',')
            c = '_';
    }
    return s.empty() ? "results" : s;
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string s;
    if (!std::getline(std::cin, s)) throw std::runtime_error("ввід завершено");
    return s;
}

// ------------------------------------------------------------------
// Пункти меню
// ------------------------------------------------------------------
void menuManual(AppState& st) {
    std::vector<Process> procs = readProcessesManually();
    st.processes = procs;
    st.datasetName = "manual";
    std::cout << "\nВведено " << procs.size() << " процесів.\n";
}

void menuLoadFile(AppState& st) {
    std::vector<std::string> files;
    std::error_code ec;
    if (fs::is_directory("data", ec)) {
        for (const auto& e : fs::directory_iterator("data", ec)) {
            if (e.is_regular_file() && e.path().extension() == ".txt")
                files.push_back(e.path().generic_string());
        }
    }
    std::cout << "\nФайли в папці data:\n";
    if (files.empty()) std::cout << "  (немає .txt файлів)\n";
    for (std::size_t i = 0; i < files.size(); ++i)
        std::cout << "  " << i + 1 << ". " << files[i] << "\n";

    std::string answer = readLine("Номер файлу або шлях до іншого файлу (порожньо — назад): ");
    if (answer.empty()) return;
    std::string path = answer;
    try {
        std::size_t used = 0;
        int k = std::stoi(answer, &used);
        if (used == answer.size() && k >= 1 && k <= static_cast<int>(files.size()))
            path = files[k - 1];
    } catch (...) {
    }

    std::vector<Process> procs;
    std::string error;
    if (!loadProcesses(path, procs, error)) {
        std::cout << "Помилка: " << error << "\n";
        return;
    }
    st.processes = procs;
    st.datasetName = fs::path(path).stem().string();
    std::cout << "Завантажено " << procs.size() << " процесів з " << path << "\n";
}

void menuGenerate(AppState& st) {
    GeneratorParams g;
    std::cout << "\nПараметри випадкового набору:\n";
    g.count = readInt("  кількість процесів (1-10000): ", 1, 10000);
    g.burstMin = readInt("  мінімальний burst (>= 1): ", 1, 100000);
    g.burstMax = readInt("  максимальний burst: ", g.burstMin, 100000);
    g.maxGap = readInt("  макс. проміжок між приходами (0 - всі одразу): ", 0, 100000);
    g.priorityMax = readInt("  макс. пріоритет (0..N): ", 0, 1000);
    g.ioPercent = readInt("  % процесів з I/O (0-100): ", 0, 100);
    if (g.ioPercent > 0) g.ioMaxDuration = readInt("  макс. тривалість I/O: ", 1, 100000);
    g.seed = static_cast<unsigned>(readInt("  зерно генератора (seed, будь-яке число): ", 0,
                                           2000000000));
    st.processes = generateProcesses(g);
    st.datasetName = "random_n" + std::to_string(g.count) + "_seed" + std::to_string(g.seed);
    std::cout << "Згенеровано " << st.processes.size() << " процесів.\n";
}

void menuSave(const AppState& st) {
    std::string name = readLine("Назва файлу (буде збережено в data/, напр. my_set): ");
    if (name.empty()) return;
    name = safeName(name);
    if (fs::path(name).extension() != ".txt") name += ".txt";
    std::error_code ec;
    fs::create_directories("data", ec);
    const std::string path = "data/" + name;
    std::cout << (saveProcesses(path, st.processes) ? "Збережено: " + path
                                                    : "Не вдалося зберегти " + path)
              << "\n";
}

void menuRunOne(AppState& st) {
    std::cout << "\nАлгоритми:\n";
    const auto& algs = allAlgorithms();
    for (std::size_t i = 0; i < algs.size(); ++i)
        std::cout << "  " << i + 1 << ". " << algoDescription(algs[i]) << "\n";
    const int k = readInt("Ваш вибір: ", 1, static_cast<int>(algs.size()));

    auto sched = makeScheduler(algs[k - 1], st.settings);
    SimulationResult r = Simulator(st.settings.switchCost).run(st.processes, *sched);
    Metrics m = computeMetrics(r);

    std::cout << "\n==================== " << r.algorithm << " ====================\n"
              << "\nДіаграма Ганта:\n";
    printGantt(r);
    std::cout << "\nПо процесах:\n";
    printProcessTable(r);
    std::cout << "\nПідсумок:\n";
    printMetrics(m);
    if (readInt("\nПоказати журнал змін станів? (0 - ні, 1 - так): ", 0, 1) == 1)
        printStateLog(r);

    st.lastResults = {r};
    st.lastMetrics = {m};
}

void menuCompare(AppState& st) {
    runAll(st);
    if (readInt("Показати діаграми Ганта для кожного алгоритму? (0 - ні, 1 - так): ", 0, 1) == 1) {
        for (const SimulationResult& r : st.lastResults) {
            std::cout << "\n" << r.algorithm << ":\n";
            printGantt(r);
        }
    }
    std::cout << "\nПорівняння алгоритмів (набір \"" << st.datasetName << "\", "
              << st.processes.size() << " процесів):\n";
    printComparison(st.lastMetrics);
}

void menuExport(const AppState& st) {
    if (st.lastResults.empty()) {
        std::cout << "Спочатку запустіть алгоритм (пункт 6) або порівняння (пункт 7).\n";
        return;
    }
    std::string name = readLine("Назва для файлів (порожньо — \"" + st.datasetName + "\"): ");
    if (name.empty()) name = st.datasetName;
    const std::string prefix = "results/" + safeName(name);
    if (exportAll(st, prefix)) {
        std::cout << "Збережено:\n  " << prefix << "_metrics.csv\n  " << prefix
                  << "_processes.csv\n  " << prefix << "_gantt.csv\n";
    } else {
        std::cout << "Не вдалося зберегти файли в папку results.\n";
    }
}

void menuSettings(AppState& st) {
    AlgoSettings& s = st.settings;
    std::cout << "\nПоточні налаштування: " << settingsToString(s) << "\n\n";
    s.rrQuantum = readInt("Квант Round Robin (1-1000): ", 1, 1000);
    s.agingInterval =
        readInt("Старіння в пріоритетному: кожні скільки тіків (0 - вимкнути): ", 0, 100000);
    const int levels = readInt("Кількість поверхів MLFQ (1-8): ", 1, 8);
    s.mlfqQuanta.assign(levels, 0);
    for (int i = 0; i < levels; ++i) {
        const bool last = i + 1 == levels;
        s.mlfqQuanta[i] = readInt("  квант поверху " + std::to_string(i) +
                                      (last ? " (0 - без обмеження): " : ": "),
                                  last ? 0 : 1, 100000);
    }
    s.mlfqBoost = readInt("Підйом усіх процесів у MLFQ кожні N тіків (0 - вимкнути): ", 0, 1000000);
    s.cfsLatency = readInt("CFS: цільова латентність, тіків (1-1000): ", 1, 1000);
    s.switchCost = readInt("Вартість перемикання контексту, тіків (0 - миттєве): ", 0, 1000);
    std::cout << "Збережено: " << settingsToString(s) << "\n";
}

void interactive() {
    AppState st;
    st.processes = exampleProcesses();
    st.datasetName = "example";

    while (true) {
        std::cout << "\n================ Симулятор планувальника процесів ================\n"
                  << "Набір: \"" << st.datasetName << "\", процесів: " << st.processes.size()
                  << "\nНалаштування: " << settingsToString(st.settings) << "\n\n"
                  << "  1. Ввести процеси вручну\n"
                  << "  2. Завантажити процеси з файлу\n"
                  << "  3. Згенерувати випадковий набір\n"
                  << "  4. Показати поточний набір\n"
                  << "  5. Зберегти поточний набір у файл\n"
                  << "  6. Запустити один алгоритм (діаграма Ганта, таблиця, журнал)\n"
                  << "  7. Порівняти всі алгоритми\n"
                  << "  8. Експортувати останні результати в CSV\n"
                  << "  9. Налаштування (квант, старіння, MLFQ, CFS, перемикання)\n"
                  << " 10. Самоперевірка на прикладі з конспекту\n"
                  << "  0. Вихід\n";
        const int choice = readInt("Ваш вибір: ", 0, 10);
        try {
            switch (choice) {
                case 0: return;
                case 1: menuManual(st); break;
                case 2: menuLoadFile(st); break;
                case 3: menuGenerate(st); break;
                case 4: printInputTable(st.processes); break;
                case 5: menuSave(st); break;
                case 6: menuRunOne(st); break;
                case 7: menuCompare(st); break;
                case 8: menuExport(st); break;
                case 9: menuSettings(st); break;
                case 10: runSelfTest(true); break;
            }
        } catch (const std::invalid_argument& e) {
            std::cout << "Помилка: " << e.what() << "\n";
        }
    }
}

// ------------------------------------------------------------------
// Режим командного рядка (для серій експериментів, крок 6)
// ------------------------------------------------------------------
void printUsage() {
    std::cout <<
        "Використання:\n"
        "  scheduler.exe                 — меню\n"
        "  scheduler.exe --test          — самоперевірка\n"
        "  scheduler.exe [джерело] [налаштування] [вивід]\n"
        "Джерело даних:\n"
        "  --file ШЛЯХ                   — набір з файлу\n"
        "  --random N                    — випадковий набір з N процесів\n"
        "      --seed S --burst-min A --burst-max B --gap G --prio P --io ВІДСОТОК --io-max D\n"
        "Налаштування:\n"
        "  --rr Q  --aging A  --mlfq 2,4,0  --boost B  --cfs-latency L  --cfs-min G\n"
        "  --switch-cost C               — вартість перемикання контексту (тіків)\n"
        "Вивід:\n"
        "  --name НАЗВА                  — назва набору в CSV\n"
        "  --csv ПРЕФІКС                 — зберегти ПРЕФІКС_metrics/_processes/_gantt.csv\n"
        "  --append-metrics ФАЙЛ         — дописати метрики в кінець ФАЙЛУ\n"
        "  --gantt                       — надрукувати діаграми Ганта\n"
        "  --quiet                       — не друкувати таблицю порівняння\n";
}

int commandLine(int argc, char** argv) {
    AppState st;
    GeneratorParams gen;
    bool random = false, showGantt = false, quiet = false;
    std::string file, csvPrefix, appendPath, name;

    auto intArg = [&](int& i) -> int {
        if (i + 1 >= argc) throw std::invalid_argument(std::string("немає значення для ") + argv[i]);
        return std::stoi(argv[++i]);
    };

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--test") return runSelfTest(false) ? 0 : 1;
        else if (a == "--help" || a == "-h") { printUsage(); return 0; }
        else if (a == "--file") { if (i + 1 >= argc) throw std::invalid_argument("немає шляху"); file = argv[++i]; }
        else if (a == "--random") { random = true; gen.count = intArg(i); }
        else if (a == "--seed") gen.seed = static_cast<unsigned>(intArg(i));
        else if (a == "--burst-min") gen.burstMin = intArg(i);
        else if (a == "--burst-max") gen.burstMax = intArg(i);
        else if (a == "--gap") gen.maxGap = intArg(i);
        else if (a == "--prio") gen.priorityMax = intArg(i);
        else if (a == "--io") gen.ioPercent = intArg(i);
        else if (a == "--io-max") gen.ioMaxDuration = intArg(i);
        else if (a == "--rr") st.settings.rrQuantum = intArg(i);
        else if (a == "--aging") st.settings.agingInterval = intArg(i);
        else if (a == "--boost") st.settings.mlfqBoost = intArg(i);
        else if (a == "--cfs-latency") st.settings.cfsLatency = intArg(i);
        else if (a == "--cfs-min") st.settings.cfsMinGranularity = intArg(i);
        else if (a == "--switch-cost") st.settings.switchCost = intArg(i);
        else if (a == "--mlfq") {
            if (i + 1 >= argc) throw std::invalid_argument("немає значення для --mlfq");
            st.settings.mlfqQuanta.clear();
            std::stringstream ss(argv[++i]);
            std::string part;
            while (std::getline(ss, part, ',')) st.settings.mlfqQuanta.push_back(std::stoi(part));
        }
        else if (a == "--csv") { if (i + 1 >= argc) throw std::invalid_argument("немає префікса"); csvPrefix = argv[++i]; }
        else if (a == "--append-metrics") { if (i + 1 >= argc) throw std::invalid_argument("немає файлу"); appendPath = argv[++i]; }
        else if (a == "--name") { if (i + 1 >= argc) throw std::invalid_argument("немає назви"); name = argv[++i]; }
        else if (a == "--gantt") showGantt = true;
        else if (a == "--quiet") quiet = true;
        else throw std::invalid_argument("невідомий параметр " + a + " (див. --help)");
    }
    if (st.settings.rrQuantum <= 0) throw std::invalid_argument("квант RR має бути > 0");

    if (!file.empty()) {
        std::string error;
        if (!loadProcesses(file, st.processes, error)) throw std::invalid_argument(error);
        st.datasetName = fs::path(file).stem().string();
    } else if (random) {
        st.processes = generateProcesses(gen);
        st.datasetName = "random_n" + std::to_string(gen.count) + "_seed" + std::to_string(gen.seed);
    } else {
        st.processes = exampleProcesses();
        st.datasetName = "example";
    }
    if (!name.empty()) st.datasetName = name;

    runAll(st);
    if (showGantt) {
        for (const SimulationResult& r : st.lastResults) {
            std::cout << r.algorithm << ":\n";
            printGantt(r);
        }
    }
    if (!quiet) {
        std::cout << "Набір \"" << st.datasetName << "\", процесів: " << st.processes.size()
                  << "; " << settingsToString(st.settings) << "\n";
        printComparison(st.lastMetrics);
    }
    if (!csvPrefix.empty() && !exportAll(st, csvPrefix))
        throw std::runtime_error("не вдалося записати CSV з префіксом " + csvPrefix);
    if (!appendPath.empty() &&
        !exportMetricsCsv(appendPath, st.datasetName, st.lastMetrics, true))
        throw std::runtime_error("не вдалося дописати " + appendPath);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);  // щоб українські літери показувались правильно
#endif
    try {
        if (argc > 1) return commandLine(argc, argv);
        interactive();
    } catch (const std::exception& e) {
        std::cout << "Помилка: " << e.what() << "\n";
        if (argc > 1) return 2;
        std::cout << "Натисніть Enter, щоб закрити вікно...";
        std::cin.get();
        return 2;
    }
    return 0;
}
