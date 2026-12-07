// gui_main.cpp — головне вікно графічного інтерфейсу симулятора (сучасний стиль).
//
// Увесь інтерфейс малюється самостійно (GDI+) в одному вікні з подвійною
// буферизацією, як у сучасних застосунках:
//   • верхня панель — назва, перемикач сторінок, кнопки «Запустити», «Порівняти всі», «Експорт»;
//   • ліва панель — картки «Процеси» (таблиця + кнопки), «Алгоритм» (плитки), «Параметри»;
//   • основна область — сторінки «Анімація», «Результати», «Порівняння».
// Стандартні елементи Windows використано лише для полів введення чисел.
//
// Уся логіка планування — у тому самому ядрі, що й у консольній версії
// (Simulator, алгоритми, метрики). Тут лише показ і введення даних.
#include "gui_common.h"

#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>

#include <cstdio>
#include <cwchar>
#include <sstream>

#include "csv_export.h"
#include "form_dialog.h"
#include "input.h"
#include "ui.h"
#include "views.h"

using namespace Gdiplus;

namespace {

// ------------------------------------------------------------------
// Стан вікна
// ------------------------------------------------------------------
HINSTANCE g_inst;
HWND g_main;
HFONT g_font;
HBRUSH g_white;

constexpr UINT_PTR kTimer = 1;
constexpr UINT_PTR kShotTimer = 2;
constexpr UINT WM_RUN_SCRIPT = WM_APP + 1;

int g_page = 0;          // 0 — анімація, 1 — результати, 2 — порівняння
int g_algo = 3;          // обраний алгоритм (індекс в allAlgorithms), за замовчуванням RR
int g_selRow = -1;       // виділений процес у таблиці
int g_speed = 1;         // 0,5× / 1× / 2× / 4×
int g_procScroll = 0, g_resScroll = 0, g_cmpScroll = 0;
const int kSpeedMs[] = {900, 450, 220, 110};

HitList g_hits;
HoverState g_hover;
RectF g_scrubRect;       // шкала часу (для перемотування мишею)
bool g_scrubbing = false;

// Поля параметрів (стандартні EDIT без рамки — рамку малюємо самі)
enum { P_RR, P_AGING, P_MLFQ, P_CFS, P_CFSMIN, P_SW, P_COUNT };
HWND g_edit[P_COUNT];
RectF g_editBox[P_COUNT];
const wchar_t* kParamLabel[P_COUNT] = {L"Квант RR", L"Старіння", L"Рівні MLFQ",
                                       L"CFS латентність", L"CFS мін. квант", L"Перемикання"};

const wchar_t* kAlgoShort[] = {L"FCFS", L"SJF", L"SRTF", L"Round Robin",
                               L"Priority", L"Priority-P", L"MLFQ", L"CFS (Linux)"};

// ------------------------------------------------------------------
// Розмітка (у «базових» пікселях, множиться на масштаб екрана)
// ------------------------------------------------------------------
float HEADER_H() { return Scf(64); }
float SIDE_W() { return Scf(400); }

struct SideLayout {
    RectF procCard, table, row1, row2, algoCard, paramCard;
};

SideLayout sideLayout() {
    SideLayout L;
    const float x = Scf(16), w = SIDE_W() - Scf(32);
    float y = HEADER_H() + Scf(16);
    const float tableH = Scf(32 + 4 * 30);
    L.procCard = RectF(x, y, w, Scf(48) + tableH + Scf(10 + 34 + 6 + 34 + 8));
    L.table = RectF(x + Scf(12), y + Scf(48), w - Scf(24), tableH);
    L.row1 = RectF(x + Scf(12), L.table.GetBottom() + Scf(10), w - Scf(24), Scf(34));
    L.row2 = RectF(x + Scf(12), L.row1.GetBottom() + Scf(6), w - Scf(24), Scf(34));
    y = L.procCard.GetBottom() + Scf(12);
    L.algoCard = RectF(x, y, w, Scf(48 + 4 * 28 + 3 * 6 + 12));
    y = L.algoCard.GetBottom() + Scf(12);
    L.paramCard = RectF(x, y, w, Scf(46 + 20 + 58 + 30 + 14));
    return L;
}

RectF mainArea() {
    RECT rc;
    GetClientRect(g_main, &rc);
    return RectF(SIDE_W(), HEADER_H() + Scf(16), rc.right - SIDE_W() - Scf(16),
                 rc.bottom - HEADER_H() - Scf(32));
}

// ------------------------------------------------------------------
// Допоміжне
// ------------------------------------------------------------------
void message(const std::wstring& text, UINT icon = MB_ICONWARNING) {
    MessageBoxW(g_main, text.c_str(), L"Симулятор планувальника", MB_OK | icon);
}

bool parseInt(const std::wstring& s, int minV, int maxV, int& out) {
    if (s.empty()) return false;
    wchar_t* end = nullptr;
    const long v = std::wcstol(s.c_str(), &end, 10);
    while (end && *end == L' ') ++end;
    if (!end || *end != L'\0' || v < minV || v > maxV) return false;
    out = static_cast<int>(v);
    return true;
}

std::wstring getText(HWND h) {
    wchar_t buf[512];
    GetWindowTextW(h, buf, 512);
    return buf;
}

std::wstring exeDir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p = buf;
    return p.substr(0, p.find_last_of(L"\\/"));
}

// Файли з довільними (зокрема українськими) літерами в шляху — через _wfopen.
bool readFileW(const std::wstring& path, std::string& data) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    char buf[65536];
    std::size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) data.append(buf, n);
    fclose(f);
    return true;
}

bool writeFileW(const std::wstring& path, const std::string& data) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    fclose(f);
    return ok;
}

std::wstring stem(const std::wstring& path) {
    std::wstring s = path.substr(path.find_last_of(L"\\/") + 1);
    const auto dot = s.find_last_of(L'.');
    return dot == std::wstring::npos ? s : s.substr(0, dot);
}

void redraw() { InvalidateRect(g_main, nullptr, FALSE); }

// ------------------------------------------------------------------
// Параметри алгоритмів
// ------------------------------------------------------------------
void showSettings(const AlgoSettings& s) {
    SetWindowTextW(g_edit[P_RR], std::to_wstring(s.rrQuantum).c_str());
    SetWindowTextW(g_edit[P_AGING], std::to_wstring(s.agingInterval).c_str());
    std::wstring m;
    for (std::size_t i = 0; i < s.mlfqQuanta.size(); ++i) {
        if (i) m += L",";
        m += std::to_wstring(s.mlfqQuanta[i]);
    }
    SetWindowTextW(g_edit[P_MLFQ], m.c_str());
    SetWindowTextW(g_edit[P_CFS], std::to_wstring(s.cfsLatency).c_str());
    SetWindowTextW(g_edit[P_CFSMIN], std::to_wstring(s.cfsMinGranularity).c_str());
    SetWindowTextW(g_edit[P_SW], std::to_wstring(s.switchCost).c_str());
}

bool readSettings(AlgoSettings& s) {
    if (!parseInt(getText(g_edit[P_RR]), 1, 1000, s.rrQuantum)) {
        message(L"Квант Round Robin — ціле число від 1 до 1000.");
        return false;
    }
    if (!parseInt(getText(g_edit[P_AGING]), 0, 100000, s.agingInterval)) {
        message(L"Старіння — ціле число від 0 (вимкнено) до 100000.");
        return false;
    }
    if (!parseInt(getText(g_edit[P_CFS]), 1, 1000, s.cfsLatency)) {
        message(L"Латентність CFS — ціле число від 1 до 1000.");
        return false;
    }
    if (!parseInt(getText(g_edit[P_CFSMIN]), 1, 1000, s.cfsMinGranularity)) {
        message(L"Мінімальний квант CFS — ціле число від 1 до 1000.");
        return false;
    }
    if (!parseInt(getText(g_edit[P_SW]), 0, 1000, s.switchCost)) {
        message(L"Вартість перемикання — ціле число від 0 до 1000.");
        return false;
    }
    std::vector<int> q;
    std::wstringstream ss(getText(g_edit[P_MLFQ]));
    std::wstring part;
    while (std::getline(ss, part, L',')) {
        while (!part.empty() && part.front() == L' ') part.erase(part.begin());
        while (!part.empty() && part.back() == L' ') part.pop_back();
        int v;
        if (!parseInt(part, 0, 100000, v)) {
            q.clear();
            break;
        }
        q.push_back(v);
    }
    bool okQ = !q.empty() && q.size() <= 8;
    for (std::size_t i = 0; okQ && i < q.size(); ++i)
        if (q[i] == 0 && i + 1 != q.size()) okQ = false;
    if (!okQ) {
        message(L"Рівні MLFQ — від 1 до 8 квантів через кому, наприклад 2,4,0.\n"
                L"0 (без обмеження) можна лише останнім.");
        return false;
    }
    s.mlfqQuanta = q;
    app().settings = s;
    return true;
}

// ------------------------------------------------------------------
// Анімація
// ------------------------------------------------------------------
int frameCount() { return app().hasFrames ? static_cast<int>(app().run.snapshots.size()) : 0; }

void setPlaying(bool on) {
    App& a = app();
    a.playing = on && a.hasFrames;
    KillTimer(g_main, kTimer);
    if (a.playing) SetTimer(g_main, kTimer, kSpeedMs[g_speed], nullptr);
    redraw();
}

void setFrame(int f) {
    App& a = app();
    if (!a.hasFrames) return;
    const int last = frameCount() - 1;
    a.frame = (std::max)(0, (std::min)(last, f));
    if (a.frame == last && a.playing) setPlaying(false);
    redraw();
}

// ------------------------------------------------------------------
// Дії
// ------------------------------------------------------------------
bool checkProcs() {
    const std::string err = validateProcesses(app().procs);
    if (!err.empty()) {
        message(L"Набір процесів некоректний: " + widen(err));
        return false;
    }
    return true;
}

void doRun() {
    AlgoSettings s;
    if (!readSettings(s) || !checkProcs()) return;
    App& a = app();
    const AlgoId id = allAlgorithms()[g_algo];
    try {
        Simulator sim(s.switchCost);
        auto sched = makeScheduler(id, s);
        SimulationResult r = sim.run(a.procs, *sched);
        // Кадри для анімації записуємо, лише якщо набір не надто великий.
        const bool frames = static_cast<long long>(r.totalTime + 1) * a.procs.size() <= 2000000;
        if (frames) {
            sim.setRecordSnapshots(true);
            auto sched2 = makeScheduler(id, s);
            r = sim.run(a.procs, *sched2);
        }
        a.run = std::move(r);
        a.runMetrics = computeMetrics(a.run);
        a.runAlgo = id;
        a.hasRun = true;
        a.hasFrames = frames;
        a.frame = 0;
        g_resScroll = 0;
    } catch (const std::exception& e) {
        message(L"Помилка: " + widen(e.what()));
        return;
    }
    g_page = 0;
    setPlaying(a.hasFrames);
}

void doCompare() {
    AlgoSettings s;
    if (!readSettings(s) || !checkProcs()) return;
    App& a = app();
    try {
        Simulator sim(s.switchCost);
        a.cmp.clear();
        a.cmpMetrics.clear();
        for (AlgoId id : allAlgorithms()) {
            auto sched = makeScheduler(id, s);
            a.cmp.push_back(sim.run(a.procs, *sched));
            a.cmpMetrics.push_back(computeMetrics(a.cmp.back()));
        }
        a.hasCmp = true;
    } catch (const std::exception& e) {
        message(L"Помилка: " + widen(e.what()));
        return;
    }
    g_page = 2;
    redraw();
}

void setProcs(std::vector<Process> ps, const std::wstring& name) {
    App& a = app();
    a.procs = std::move(ps);
    a.dataset = name;
    g_selRow = -1;
    g_procScroll = 0;
    redraw();
}

bool processForm(const std::wstring& title, Process& p) {
    std::vector<FormField> f = {
        {L"Час надходження (arrival, ≥ 0)", std::to_wstring(p.arrival)},
        {L"Час виконання (burst, > 0)", std::to_wstring(p.burst)},
        {L"Пріоритет (0 — найважливіший)", std::to_wstring(p.priority)},
        {L"I/O після скількох тіків (0 — немає)", std::to_wstring(p.hasIo() ? p.ioAt : 0)},
        {L"Тривалість I/O", std::to_wstring(p.hasIo() ? p.ioDuration : 0)},
    };
    while (runForm(g_main, title, f)) {
        int arr, burst, prio, ioAt, ioDur;
        if (!parseInt(f[0].value, 0, 1000000, arr) || !parseInt(f[1].value, 1, 1000000, burst) ||
            !parseInt(f[2].value, 0, 1000, prio) || !parseInt(f[3].value, 0, 1000000, ioAt) ||
            !parseInt(f[4].value, 0, 1000000, ioDur)) {
            message(L"Усі поля — цілі невід'ємні числа; burst — більше нуля.");
            continue;
        }
        if (ioAt > 0 && (ioAt >= burst || ioDur <= 0)) {
            message(L"I/O має починатися всередині роботи процесу (0 < I/O після < burst) "
                    L"і тривати хоча б 1 тік.");
            continue;
        }
        p.arrival = arr;
        p.burst = burst;
        p.priority = prio;
        p.ioAt = ioAt > 0 ? ioAt : -1;
        p.ioDuration = ioAt > 0 ? ioDur : 0;
        return true;
    }
    return false;
}

void doAdd() {
    App& a = app();
    Process p;
    int maxPid = 0;
    for (const Process& q : a.procs) maxPid = (std::max)(maxPid, q.pid);
    p.pid = maxPid + 1;
    p.burst = 1;
    if (processForm(L"Новий процес P" + std::to_wstring(p.pid), p)) {
        a.procs.push_back(p);
        if (a.dataset == L"example" || a.dataset.empty()) a.dataset = L"manual";
        g_selRow = static_cast<int>(a.procs.size()) - 1;
        redraw();
    }
}

void doEditProc() {
    if (g_selRow < 0 || g_selRow >= static_cast<int>(app().procs.size())) {
        message(L"Спочатку виберіть процес у таблиці.", MB_ICONINFORMATION);
        return;
    }
    Process p = app().procs[g_selRow];
    if (processForm(L"Змінити процес P" + std::to_wstring(p.pid), p)) {
        app().procs[g_selRow] = p;
        redraw();
    }
}

void doDelete() {
    if (g_selRow < 0 || g_selRow >= static_cast<int>(app().procs.size())) {
        message(L"Спочатку виберіть процес у таблиці.", MB_ICONINFORMATION);
        return;
    }
    app().procs.erase(app().procs.begin() + g_selRow);
    g_selRow = -1;
    redraw();
}

void doRandom() {
    static std::vector<FormField> f = {
        {L"Кількість процесів (1–200)", L"8"},       {L"Мінімальний burst", L"1"},
        {L"Максимальний burst", L"10"},              {L"Макс. проміжок між приходами", L"4"},
        {L"Макс. пріоритет (0..N)", L"5"},           {L"Відсоток процесів з I/O (0–100)", L"0"},
        {L"Зерно генератора (seed)", L"1"},
    };
    while (runForm(g_main, L"Випадковий набір процесів", f,
                   L"Те саме зерно (seed) завжди дає той самий набір —\n"
                   L"експеримент можна повторити.")) {
        GeneratorParams g;
        int seed;
        if (!parseInt(f[0].value, 1, 200, g.count) || !parseInt(f[1].value, 1, 100000, g.burstMin) ||
            !parseInt(f[2].value, g.burstMin, 100000, g.burstMax) ||
            !parseInt(f[3].value, 0, 100000, g.maxGap) ||
            !parseInt(f[4].value, 0, 1000, g.priorityMax) ||
            !parseInt(f[5].value, 0, 100, g.ioPercent) ||
            !parseInt(f[6].value, 0, 2000000000, seed)) {
            message(L"Перевірте значення: усі поля — цілі числа в зазначених межах,\n"
                    L"максимальний burst — не менший за мінімальний.");
            continue;
        }
        g.seed = static_cast<unsigned>(seed);
        setProcs(generateProcesses(g), L"random_n" + std::to_wstring(g.count) + L"_seed" +
                                           std::to_wstring(g.seed));
        return;
    }
}

void doExample() {
    setProcs({{1, 0, 5, 2}, {2, 1, 3, 1}, {3, 2, 8, 4}, {4, 3, 2, 3}}, L"example");
}

std::wstring fileDialog(bool save, const wchar_t* filter, const wchar_t* defExt,
                        const std::wstring& defName) {
    wchar_t file[MAX_PATH] = L"";
    wcsncpy(file, defName.c_str(), MAX_PATH - 1);
    const std::wstring dir = exeDir() + (save && wcscmp(defExt, L"csv") == 0 ? L"\\results"
                                                                              : L"\\data");
    OPENFILENAMEW of{};
    of.lStructSize = sizeof of;
    of.hwndOwner = g_main;
    of.lpstrFilter = filter;
    of.lpstrFile = file;
    of.nMaxFile = MAX_PATH;
    of.lpstrInitialDir = dir.c_str();
    of.lpstrDefExt = defExt;
    of.Flags = save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST;
    const BOOL ok = save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of);
    return ok ? std::wstring(file) : L"";
}

bool loadFile(const std::wstring& path) {
    std::string data;
    if (!readFileW(path, data)) return false;
    std::istringstream in(data);
    std::vector<Process> ps;
    std::string err;
    if (!parseProcesses(in, ps, err)) {
        message(L"Помилка у файлі: " + widen(err));
        return false;
    }
    setProcs(std::move(ps), stem(path));
    return true;
}

void doOpen() {
    const std::wstring path = fileDialog(
        false, L"Набори процесів (*.txt)\0*.txt\0Усі файли (*.*)\0*.*\0", L"txt", L"");
    if (!path.empty() && !loadFile(path)) message(L"Не вдалося відкрити файл.");
}

void doSave() {
    const std::wstring path = fileDialog(true, L"Набори процесів (*.txt)\0*.txt\0", L"txt",
                                         app().dataset + L".txt");
    if (path.empty()) return;
    std::ostringstream out;
    writeProcesses(out, app().procs);
    if (!writeFileW(path, out.str())) {
        message(L"Не вдалося зберегти файл.");
    } else {
        app().dataset = stem(path);
        redraw();
    }
}

void doExport() {
    const App& a = app();
    if (!a.hasRun && !a.hasCmp) {
        message(L"Спочатку запустіть алгоритм або порівняння.", MB_ICONINFORMATION);
        return;
    }
    const std::wstring path = fileDialog(true, L"Таблиці CSV (*.csv)\0*.csv\0", L"csv",
                                         a.dataset + L".csv");
    if (path.empty()) return;
    std::wstring prefix = path;
    if (prefix.size() > 4 && _wcsicmp(prefix.c_str() + prefix.size() - 4, L".csv") == 0)
        prefix.resize(prefix.size() - 4);
    std::vector<SimulationResult> results = a.hasCmp ? a.cmp : std::vector<SimulationResult>{a.run};
    std::vector<Metrics> metrics = a.hasCmp ? a.cmpMetrics : std::vector<Metrics>{a.runMetrics};
    for (auto& r : results) r.snapshots.clear();
    std::ostringstream m, p, g;
    writeMetricsCsv(m, narrow(a.dataset), metrics);
    writeProcessesCsv(p, results);
    writeGanttCsv(g, results);
    const bool ok = writeFileW(prefix + L"_metrics.csv", m.str()) &&
                    writeFileW(prefix + L"_processes.csv", p.str()) &&
                    writeFileW(prefix + L"_gantt.csv", g.str());
    if (ok)
        message(L"Збережено три файли:\n" + prefix + L"_metrics.csv\n" + prefix +
                    L"_processes.csv\n" + prefix + L"_gantt.csv",
                MB_ICONINFORMATION);
    else
        message(L"Не вдалося зберегти файли.");
}

// ------------------------------------------------------------------
// Малювання: верхня панель
// ------------------------------------------------------------------
void paintHeader(Graphics& g, float W) {
    SolidBrush hb(col::header);
    g.FillRectangle(&hb, RectF(0, 0, W, HEADER_H()));

    // Логотип: «мікросхема» в бірюзовому квадраті
    const RectF logo(Scf(20), Scf(14), Scf(36), Scf(36));
    {
        GraphicsPath p;
        const float d = Scf(18);
        p.AddArc(logo.X, logo.Y, d, d, 180, 90);
        p.AddArc(logo.GetRight() - d, logo.Y, d, d, 270, 90);
        p.AddArc(logo.GetRight() - d, logo.GetBottom() - d, d, d, 0, 90);
        p.AddArc(logo.X, logo.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
        SolidBrush ab(col::accent);
        g.FillPath(&ab, &p);
        Pen w(Color(255, 255, 255, 255), Scf(1.8f));
        const RectF chip(logo.X + Scf(11), logo.Y + Scf(11), Scf(14), Scf(14));
        g.DrawRectangle(&w, chip);
        for (int i = 0; i < 3; ++i) {
            const float o = chip.X + Scf(3) + i * Scf(4);
            g.DrawLine(&w, o, chip.Y - Scf(4), o, chip.Y);
            g.DrawLine(&w, o, chip.GetBottom(), o, chip.GetBottom() + Scf(4));
            const float v = chip.Y + Scf(3) + i * Scf(4);
            g.DrawLine(&w, chip.X - Scf(4), v, chip.X, v);
            g.DrawLine(&w, chip.GetRight(), v, chip.GetRight() + Scf(4), v);
        }
    }
    ui::text(g, L"Планувальник процесів", RectF(Scf(68), Scf(11), Scf(300), Scf(24)), Scf(17),
             col::headerText, 1);
    ui::text(g, L"Модель планування процесів ОС · 8 алгоритмів",
             RectF(Scf(68), Scf(34), Scf(320), Scf(18)), Scf(12), col::headerMuted);

    ui::segmented(g, g_hits, g_hover, RectF(SIDE_W() + Scf(16), Scf(13), Scf(360), Scf(38)),
                  {L"Анімація", L"Результати", L"Порівняння"}, g_page, Act::Nav, true);

    float x = W - Scf(20);
    auto right = [&](float w) { x -= w; RectF r(x, Scf(14), w, Scf(36)); x -= Scf(10); return r; };
    ui::button(g, g_hits, g_hover, right(Scf(150)), L"Запустити", BtnStyle::Primary, Act::Run, 0,
               true, 2);
    ui::button(g, g_hits, g_hover, right(Scf(170)), L"Порівняти всі", BtnStyle::HeaderOutline,
               Act::Compare, 0, true, 8);
    ui::button(g, g_hits, g_hover, right(Scf(118)), L"Експорт", BtnStyle::HeaderGhost, Act::Export,
               0, true, 9);
}

// ------------------------------------------------------------------
// Малювання: ліва панель
// ------------------------------------------------------------------
void paintSide(Graphics& g) {
    const SideLayout L = sideLayout();
    const App& a = app();

    // ---- Процеси ----
    ui::card(g, L.procCard);
    ui::cardTitle(g, L.procCard, L"Процеси",
                  std::to_wstring(a.procs.size()) + L" · «" + a.dataset + L"»");
    std::vector<std::vector<std::wstring>> rows;
    ui::TableStyle st;
    st.widths = {0.95f, 1.15f, 1.0f, 0.8f, 1.1f};
    st.align = {0, 2, 2, 2, 2};
    for (const Process& p : a.procs) {
        rows.push_back({L"P" + std::to_wstring(p.pid), std::to_wstring(p.arrival),
                        std::to_wstring(p.burst), std::to_wstring(p.priority),
                        p.hasIo() ? std::to_wstring(p.ioAt) + L" / " + std::to_wstring(p.ioDuration)
                                  : L"—"});
        st.dotPid.push_back(p.pid);
    }
    st.selected = g_selRow;
    st.hovered = g_hover.act == Act::ProcRow ? g_hover.data : -1;
    st.rowAct = Act::ProcRow;
    st.scrollAct = Act::ScrollProc;
    const int maxS = ui::table(g, g_hits, L.table, {L"PID", L"Прихід", L"Burst", L"Пр.", L"I/O"},
                               rows, st, g_procScroll);
    g_procScroll = (std::min)(g_procScroll, maxS);

    const float gap = Scf(8);
    {
        const float w = (L.row1.Width - 2 * gap) / 3;
        ui::button(g, g_hits, g_hover, RectF(L.row1.X, L.row1.Y, w, L.row1.Height), L"Додати",
                   BtnStyle::Secondary, Act::Add, 0, true, 1);
        ui::button(g, g_hits, g_hover, RectF(L.row1.X + w + gap, L.row1.Y, w, L.row1.Height),
                   L"Змінити", BtnStyle::Secondary, Act::Edit, 0, g_selRow >= 0);
        ui::button(g, g_hits, g_hover, RectF(L.row1.X + 2 * (w + gap), L.row1.Y, w, L.row1.Height),
                   L"Видалити", BtnStyle::Secondary, Act::Del, 0, g_selRow >= 0);
    }
    {
        const float w = (L.row2.Width - 3 * gap) / 4;
        const std::pair<const wchar_t*, Act> b[] = {{L"Приклад", Act::Example}, {L"Відкрити", Act::Open},
                                                    {L"Зберегти", Act::Save}, {L"Випадково", Act::Random}};
        for (int i = 0; i < 4; ++i)
            ui::button(g, g_hits, g_hover, RectF(L.row2.X + i * (w + gap), L.row2.Y, w, L.row2.Height),
                       b[i].first, BtnStyle::Ghost, b[i].second);
    }

    // ---- Алгоритм: плитки 2 × 4 ----
    ui::card(g, L.algoCard);
    ui::cardTitle(g, L.algoCard, L"Алгоритм");
    {
        const float x0 = L.algoCard.X + Scf(12), y0 = L.algoCard.Y + Scf(48);
        const float w = (L.algoCard.Width - Scf(24) - gap) / 2, h = Scf(28);
        for (int i = 0; i < 8; ++i) {
            RectF r(x0 + (i % 2) * (w + gap), y0 + (i / 2) * (h + Scf(6)), w, h);
            const bool sel = i == g_algo, hv = g_hover.is(Act::Algo, i);
            GraphicsPath p;
            const float d = Scf(16);
            p.AddArc(r.X, r.Y, d, d, 180, 90);
            p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
            p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
            p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
            p.CloseFigure();
            SolidBrush fb(sel ? col::accentSoft : hv ? col::hover : col::card);
            g.FillPath(&fb, &p);
            Pen pen(sel ? col::accent : col::border, sel ? Scf(1.6f) : Scf(1));
            g.DrawPath(&pen, &p);
            SolidBrush db(algoColor(i));
            const float dd = Scf(9);
            g.FillEllipse(&db, r.X + Scf(12), r.Y + (h - dd) / 2, dd, dd);
            ui::text(g, kAlgoShort[i], RectF(r.X + Scf(28), r.Y, r.Width - Scf(32), h), Scf(13),
                     sel ? col::accent : col::text, sel ? 1 : 0);
            g_hits.add(r, Act::Algo, i);
        }
    }

    // ---- Параметри: 3 × 2 поля ----
    ui::card(g, L.paramCard);
    ui::cardTitle(g, L.paramCard, L"Параметри");
    const HWND focus = GetFocus();
    for (int i = 0; i < P_COUNT; ++i) {
        const RectF box = g_editBox[i];
        ui::text(g, kParamLabel[i], RectF(box.X + Scf(2), box.Y - Scf(21), box.Width, Scf(17)), Scf(12),
                 col::muted, 1);
        GraphicsPath p;
        const float d = Scf(12);
        p.AddArc(box.X, box.Y, d, d, 180, 90);
        p.AddArc(box.GetRight() - d, box.Y, d, d, 270, 90);
        p.AddArc(box.GetRight() - d, box.GetBottom() - d, d, d, 0, 90);
        p.AddArc(box.X, box.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
        SolidBrush wb(col::card);
        g.FillPath(&wb, &p);
        const bool f = focus == g_edit[i];
        Pen pen(f ? col::accent : col::border, f ? Scf(1.6f) : Scf(1));
        g.DrawPath(&pen, &p);
    }
}

// ------------------------------------------------------------------
// Малювання: сторінки
// ------------------------------------------------------------------
void emptyState(Graphics& g, const RectF& r, const std::wstring& title, const std::wstring& hint) {
    ui::card(g, r);
    const float cy = r.Y + r.Height / 2;
    SolidBrush cb(col::accentSoft);
    const float d = Scf(64);
    g.FillEllipse(&cb, r.X + r.Width / 2 - d / 2, cy - Scf(80), d, d);
    ui::icon(g, 2, RectF(r.X + r.Width / 2 - Scf(16), cy - Scf(64), Scf(32), Scf(32)), col::accent);
    ui::text(g, title, RectF(r.X, cy - Scf(4), r.Width, Scf(28)), Scf(18), col::text, 1, 1);
    ui::text(g, hint, RectF(r.X, cy + Scf(26), r.Width, Scf(22)), Scf(13), col::muted, 0, 1);
}

void paintAnimPage(Graphics& g, const RectF& area) {
    const App& a = app();
    if (!a.hasRun) {
        emptyState(g, area, L"Ще нічого не змодельовано",
                   L"Оберіть алгоритм ліворуч і натисніть «Запустити» вгорі");
        return;
    }
    // ---- Панель керування ----
    const RectF bar(area.X, area.Y, area.Width, Scf(68));
    ui::card(g, bar);
    const bool en = a.hasFrames;
    float x = bar.X + Scf(16);
    const float cy = bar.Y + bar.Height / 2;
    auto btn = [&](int iconKind, Act act, float d, bool primary) {
        ui::roundIconButton(g, g_hits, g_hover, RectF(x, cy - d / 2, d, d), iconKind, act, primary, en);
        x += d + Scf(8);
    };
    btn(6, Act::First, Scf(36), false);
    btn(4, Act::Prev, Scf(36), false);
    btn(a.playing ? 3 : 2, Act::Play, Scf(46), true);
    btn(5, Act::Next, Scf(36), false);
    btn(7, Act::Last, Scf(36), false);

    // Швидкість (праворуч)
    const RectF speed(bar.GetRight() - Scf(16) - Scf(220), cy - Scf(17), Scf(220), Scf(34));
    ui::segmented(g, g_hits, g_hover, speed, {L"0,5×", L"1×", L"2×", L"4×"}, g_speed, Act::Speed,
                  false);

    // Шкала часу з перемотуванням
    const int frames = frameCount();
    const int cur = en ? a.run.snapshots[a.frame].time : 0;
    const float tx = x + Scf(12), tw = speed.X - Scf(24) - tx - Scf(96);
    ui::text(g, L"t = " + std::to_wstring(cur), RectF(tx, bar.Y + Scf(8), Scf(120), Scf(20)), Scf(13),
             col::text, 1);
    ui::text(g, L"з " + std::to_wstring(a.run.totalTime),
             RectF(tx + tw - Scf(120), bar.Y + Scf(8), Scf(120), Scf(20)), Scf(13), col::muted, 0, 2);
    g_scrubRect = RectF(tx, cy + Scf(2), tw, Scf(20));
    {
        const float ty = cy + Scf(12);
        GraphicsPath tp;
        RectF track(tx, ty - Scf(3), tw, Scf(6));
        tp.AddArc(track.X, track.Y, Scf(6), Scf(6), 90, 180);
        tp.AddArc(track.GetRight() - Scf(6), track.Y, Scf(6), Scf(6), 270, 180);
        tp.CloseFigure();
        SolidBrush trb(Color(255, 226, 231, 238));
        g.FillPath(&trb, &tp);
        const float frac = frames > 1 ? static_cast<float>(a.frame) / (frames - 1) : 0;
        SolidBrush pb(col::accent);
        g.FillRectangle(&pb, RectF(tx, ty - Scf(3), tw * frac, Scf(6)));
        const float kx = tx + tw * frac, kd = Scf(16);
        SolidBrush kb(col::card);
        g.FillEllipse(&kb, kx - kd / 2, ty - kd / 2, kd, kd);
        Pen kp(col::accent, Scf(2.5f));
        g.DrawEllipse(&kp, kx - kd / 2, ty - kd / 2, kd, kd);
    }
    if (en) g_hits.add(g_scrubRect, Act::Scrub);
    ui::text(g, L"кадр " + std::to_wstring(en ? a.frame + 1 : 0) + L" / " + std::to_wstring(frames),
             RectF(tx + tw + Scf(12), bar.Y, Scf(90), bar.Height), Scf(12), col::muted);

    // ---- Сама анімація (картки) ----
    const RectF body(area.X, bar.GetBottom() + Scf(4), area.Width, area.GetBottom() - bar.GetBottom() - Scf(4));
    GraphicsState s = g.Save();
    g.TranslateTransform(body.X - Scf(12), body.Y - Scf(4));
    g.SetClip(RectF(0, 0, body.Width + Scf(24), body.Height + Scf(8)));
    paintAnim(g, static_cast<int>(body.Width + Scf(24)), static_cast<int>(body.Height + Scf(8)));
    g.Restore(s);
}

void kpi(Graphics& g, const RectF& r, const std::wstring& label, const std::wstring& value,
         const std::wstring& unit) {
    ui::card(g, r);
    ui::text(g, label, RectF(r.X + Scf(16), r.Y + Scf(12), r.Width - Scf(32), Scf(18)), Scf(12),
             col::muted, 1);
    ui::text(g, value, RectF(r.X + Scf(16), r.Y + Scf(32), r.Width - Scf(32), Scf(36)), Scf(28),
             col::text, 1);
    ui::text(g, unit, RectF(r.X + Scf(16), r.GetBottom() - Scf(24), r.Width - Scf(32), Scf(16)),
             Scf(11.5f), col::muted);
}

void paintResultsPage(Graphics& g, const RectF& area) {
    const App& a = app();
    if (!a.hasRun) {
        emptyState(g, area, L"Результатів ще немає", L"Натисніть «Запустити», щоб змоделювати алгоритм");
        return;
    }
    const Metrics& m = a.runMetrics;
    // ---- Плитки з показниками ----
    const float gap = Scf(12), kh = Scf(96);
    const float kw = (area.Width - 4 * gap) / 5;
    const std::wstring tiles[5][3] = {
        {L"Сер. очікування", fmt(m.avgWaiting), L"у черзі готових"},
        {L"Сер. оборот", fmt(m.avgTurnaround), L"від приходу до кінця"},
        {L"Сер. відгук", fmt(m.avgResponse), L"до першого запуску"},
        {L"Завантаження ЦП", fmt(m.cpuUtilization, 1) + L" %", L"корисна робота"},
        {L"Перемикань", std::to_wstring(m.contextSwitches),
         m.switchTime > 0 ? fmt(m.switchOverhead, 1) + L" % часу на перемикання" : L"контексту"},
    };
    for (int i = 0; i < 5; ++i)
        kpi(g, RectF(area.X + i * (kw + gap), area.Y, kw, kh), tiles[i][0], tiles[i][1], tiles[i][2]);

    // ---- Діаграма Ганта ----
    const RectF gc(area.X, area.Y + kh + gap, area.Width, Scf(176));
    ui::card(g, gc);
    ui::cardTitle(g, gc, L"Діаграма Ганта", widen(a.run.algorithm) + L" · загальний час " +
                                                std::to_wstring(a.run.totalTime));
    drawGantt(g, RectF(gc.X + Scf(18), gc.Y + Scf(50), gc.Width - Scf(36), gc.Height - Scf(62)), a.run,
              -1, -1);

    // ---- Таблиця по процесах ----
    const RectF tc(area.X, gc.GetBottom() + gap, area.Width, area.GetBottom() - gc.GetBottom() - gap);
    ui::card(g, tc);
    ui::cardTitle(g, tc, L"Результати по процесах");
    std::vector<std::vector<std::wstring>> rows;
    ui::TableStyle st;
    st.widths = {1, 1, 1, 1, 1.2f, 1.2f, 1, 1.1f, 1};
    st.align = {0, 2, 2, 2, 2, 2, 2, 2, 2};
    for (const Process& p : a.run.processes) {
        rows.push_back({L"P" + std::to_wstring(p.pid), std::to_wstring(p.arrival),
                        std::to_wstring(p.burst), std::to_wstring(p.priority),
                        std::to_wstring(p.startTime), std::to_wstring(p.completionTime),
                        std::to_wstring(p.turnaround()), std::to_wstring(p.waiting()),
                        std::to_wstring(p.response())});
        st.dotPid.push_back(p.pid);
    }
    st.scrollAct = Act::ScrollRes;
    const int maxS = ui::table(
        g, g_hits, RectF(tc.X + Scf(12), tc.Y + Scf(48), tc.Width - Scf(24), tc.Height - Scf(60)),
        {L"Процес", L"Прихід", L"Burst", L"Пріоритет", L"Старт", L"Кінець", L"Оборот",
         L"Очікування", L"Відгук"},
        rows, st, g_resScroll);
    g_resScroll = (std::min)(g_resScroll, maxS);
}

void paintComparePage(Graphics& g, const RectF& area) {
    const App& a = app();
    if (!a.hasCmp) {
        emptyState(g, area, L"Порівняння ще не виконано",
                   L"Натисніть «Порівняти всі» — 8 алгоритмів на поточному наборі");
        return;
    }
    ui::segmented(g, g_hits, g_hover, RectF(area.X, area.Y, Scf(620), Scf(36)),
                  {L"Очікування", L"Оборот", L"Відгук", L"Перемикання", L"Завантаження ЦП"},
                  a.chartMetric, Act::Metric, false);
    ui::text(g, L"набір «" + a.dataset + L"» · " + std::to_wstring(a.procs.size()) + L" процесів",
             RectF(area.X + Scf(640), area.Y, area.Width - Scf(640), Scf(36)), Scf(12), col::muted, 0, 2);

    const float top = area.Y + Scf(48);
    const float chartH = (area.GetBottom() - top) * 0.56f;
    GraphicsState s = g.Save();
    g.TranslateTransform(area.X - Scf(4), top - Scf(4));
    paintChart(g, static_cast<int>(area.Width + Scf(8)), static_cast<int>(chartH + Scf(8)));
    g.Restore(s);

    const RectF tc(area.X, top + chartH + Scf(12), area.Width, area.GetBottom() - top - chartH - Scf(12));
    ui::card(g, tc);
    std::vector<std::vector<std::wstring>> rows;
    ui::TableStyle st;
    st.widths = {1.3f, 1, 1, 1, 1.2f, 1, 1, 1.2f};
    st.align = {0, 2, 2, 2, 2, 2, 2, 2};
    for (const Metrics& m : a.cmpMetrics)
        rows.push_back({widen(m.algorithm), fmt(m.avgWaiting), fmt(m.avgTurnaround), fmt(m.avgResponse),
                        fmt(m.cpuUtilization, 1), fmt(m.throughput, 3), std::to_wstring(m.contextSwitches),
                        std::to_wstring(m.switchTime)});
    st.scrollAct = Act::ScrollCmp;
    const int maxS = ui::table(
        g, g_hits, RectF(tc.X + Scf(12), tc.Y + Scf(10), tc.Width - Scf(24), tc.Height - Scf(20)),
        {L"Алгоритм", L"Очікування", L"Оборот", L"Відгук", L"ЦП, %", L"Пропускна",
         L"Перемикань", L"Час CS"},
        rows, st, g_cmpScroll);
    g_cmpScroll = (std::min)(g_cmpScroll, maxS);
}

void paintAll(Graphics& g, int w, int h) {
    g_hits.clear();
    SolidBrush bg(col::bg);
    g.FillRectangle(&bg, 0, 0, w, h);
    paintSide(g);
    const RectF area = mainArea();
    if (g_page == 0) paintAnimPage(g, area);
    else if (g_page == 1) paintResultsPage(g, area);
    else paintComparePage(g, area);
    paintHeader(g, static_cast<float>(w));
}

// ------------------------------------------------------------------
// Розміщення полів введення (вони — справжні EDIT поверх намальованих рамок)
// ------------------------------------------------------------------
void layoutEdits() {
    const SideLayout L = sideLayout();
    const float gap = Scf(12);
    const float w = (L.paramCard.Width - Scf(36) - 2 * gap) / 3;
    const float editH = Scf(30);
    for (int i = 0; i < P_COUNT; ++i) {
        const float x = L.paramCard.X + Scf(18) + (i % 3) * (w + gap);
        const float y = L.paramCard.Y + Scf(46) + Scf(20) + (i / 3) * Scf(58);
        g_editBox[i] = RectF(x, y, w, editH);
        const int fh = MulDiv(18, g_dpi, 96);
        MoveWindow(g_edit[i], static_cast<int>(x + Scf(9)), static_cast<int>(y + (editH - fh) / 2),
                   static_cast<int>(w - Scf(18)), fh, TRUE);
    }
}

// ------------------------------------------------------------------
// Обробка дій мишею
// ------------------------------------------------------------------
void scrubTo(float x) {
    const int frames = frameCount();
    if (frames < 2 || g_scrubRect.Width <= 0) return;
    const float frac = (std::max)(0.0f, (std::min)(1.0f, (x - g_scrubRect.X) / g_scrubRect.Width));
    setFrame(static_cast<int>(frac * (frames - 1) + 0.5f));
}

void onAction(const Hit& h, bool dbl) {
    App& a = app();
    switch (h.act) {
        case Act::Nav: g_page = h.data; break;
        case Act::Run: doRun(); break;
        case Act::Compare: doCompare(); break;
        case Act::Export: doExport(); break;
        case Act::Add: doAdd(); break;
        case Act::Edit: doEditProc(); break;
        case Act::Del: doDelete(); break;
        case Act::Example: doExample(); break;
        case Act::Open: doOpen(); break;
        case Act::Save: doSave(); break;
        case Act::Random: doRandom(); break;
        case Act::Algo: g_algo = h.data; break;
        case Act::ProcRow:
            g_selRow = h.data;
            if (dbl) doEditProc();
            break;
        case Act::First: setPlaying(false); setFrame(0); break;
        case Act::Prev: setPlaying(false); setFrame(a.frame - 1); break;
        case Act::Next: setPlaying(false); setFrame(a.frame + 1); break;
        case Act::Last: setPlaying(false); setFrame(1 << 30); break;
        case Act::Play:
            if (!a.playing && a.hasFrames && a.frame + 1 == frameCount()) a.frame = 0;
            setPlaying(!a.playing);
            break;
        case Act::Speed:
            g_speed = h.data;
            if (a.playing) setPlaying(true);
            break;
        case Act::Metric: a.chartMetric = h.data; break;
        default: break;
    }
    redraw();
}

// ------------------------------------------------------------------
// Автоматичний режим для скріншотів (записка, презентація).
// Приклад: scheduler_gui.exe --algo 6 --switch 1 --run --frame 7 --shot out.png
// ------------------------------------------------------------------
std::vector<std::wstring> g_args;
std::wstring g_shotPath;

bool saveWindowPng(HWND hwnd, const std::wstring& path) {
    RECT r;
    GetWindowRect(hwnd, &r);
    const int w = r.right - r.left, h = r.bottom - r.top;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    PrintWindow(hwnd, mem, 2 /* PW_RENDERFULLCONTENT */);
    SelectObject(mem, old);
    bool ok = false;
    {
        Bitmap image(bmp, nullptr);
        UINT num = 0, size = 0;
        GetImageEncodersSize(&num, &size);
        std::vector<BYTE> buf(size);
        auto* enc = reinterpret_cast<ImageCodecInfo*>(buf.data());
        GetImageEncoders(num, size, enc);
        for (UINT i = 0; i < num; ++i) {
            if (wcscmp(enc[i].MimeType, L"image/png") == 0) {
                ok = image.Save(path.c_str(), &enc[i].Clsid, nullptr) == Ok;
                break;
            }
        }
    }
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return ok;
}

void runScript() {
    std::wstring shot;
    auto next = [](std::size_t& i) { return i + 1 < g_args.size() ? g_args[++i] : std::wstring(); };
    for (std::size_t i = 1; i < g_args.size(); ++i) {
        const std::wstring& a = g_args[i];
        int v = 0;
        if (a == L"--file") {
            loadFile(next(i));
        } else if (a == L"--random") {
            // count,burstMin,burstMax,gap,prioMax,ioPercent,seed
            std::wstringstream ss(next(i));
            std::wstring part;
            std::vector<int> n;
            while (std::getline(ss, part, L',')) n.push_back(std::stoi(part));
            if (n.size() == 7) {
                GeneratorParams gp;
                gp.count = n[0]; gp.burstMin = n[1]; gp.burstMax = n[2]; gp.maxGap = n[3];
                gp.priorityMax = n[4]; gp.ioPercent = n[5]; gp.seed = static_cast<unsigned>(n[6]);
                setProcs(generateProcesses(gp), L"random_n" + std::to_wstring(n[0]) + L"_seed" +
                                                    std::to_wstring(n[6]));
            }
        } else if (a == L"--algo" && parseInt(next(i), 0, 7, v)) g_algo = v;
        else if (a == L"--rr") SetWindowTextW(g_edit[P_RR], next(i).c_str());
        else if (a == L"--aging") SetWindowTextW(g_edit[P_AGING], next(i).c_str());
        else if (a == L"--mlfq") SetWindowTextW(g_edit[P_MLFQ], next(i).c_str());
        else if (a == L"--cfs") SetWindowTextW(g_edit[P_CFS], next(i).c_str());
        else if (a == L"--cfs-min") SetWindowTextW(g_edit[P_CFSMIN], next(i).c_str());
        else if (a == L"--switch") SetWindowTextW(g_edit[P_SW], next(i).c_str());
        else if (a == L"--select" && parseInt(next(i), 0, 10000, v)) g_selRow = v;
        else if (a == L"--run") {
            doRun();
            setPlaying(false);
        } else if (a == L"--compare") doCompare();
        else if (a == L"--frame" && parseInt(next(i), -1, 1 << 30, v)) {
            setFrame(v < 0 ? (1 << 30) : v);
            g_page = 0;
        } else if (a == L"--tab" && parseInt(next(i), 0, 2, v)) g_page = v;
        else if (a == L"--metric" && parseInt(next(i), 0, 4, v)) app().chartMetric = v;
        else if (a == L"--shot") shot = next(i);
    }
    redraw();
    if (!shot.empty()) {
        g_shotPath = shot;
        SetTimer(g_main, kShotTimer, 700, nullptr);
    }
}

// ------------------------------------------------------------------
// Головна віконна процедура
// ------------------------------------------------------------------
LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_main = hwnd;
            for (int i = 0; i < P_COUNT; ++i) {
                g_edit[i] = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                            0, 0, 10, 10, hwnd,
                                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(100 + i)), g_inst, nullptr);
                SendMessageW(g_edit[i], WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
            }
            showSettings(app().settings);
            doExample();
            return 0;
        }
        case WM_SIZE:
            layoutEdits();
            redraw();
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mm = reinterpret_cast<MINMAXINFO*>(lp);
            mm->ptMinTrackSize = {Sc(1280), Sc(800)};
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (rc.right > 0 && rc.bottom > 0) {
                HDC mem = CreateCompatibleDC(hdc);
                HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
                HGDIOBJ old = SelectObject(mem, bmp);
                {
                    Graphics g(mem);
                    g.SetSmoothingMode(SmoothingModeAntiAlias);
                    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                    paintAll(g, rc.right, rc.bottom);
                }
                BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
                SelectObject(mem, old);
                DeleteObject(bmp);
                DeleteDC(mem);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetTextColor(dc, RGB(27, 42, 65));
            SetBkColor(dc, RGB(255, 255, 255));
            return reinterpret_cast<LRESULT>(g_white);
        }
        case WM_COMMAND:
            if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) {
                redraw();
            } else if (lp == 0) {
                // Команди ззовні (скрипт знімків екрана): 1002 — «Додати», 1008 — «Випадково».
                if (LOWORD(wp) == 1002) PostMessageW(hwnd, WM_APP + 2, static_cast<WPARAM>(Act::Add), 0);
                if (LOWORD(wp) == 1008) PostMessageW(hwnd, WM_APP + 2, static_cast<WPARAM>(Act::Random), 0);
            }
            return 0;
        case WM_APP + 2:
            onAction({RectF(), static_cast<Act>(wp), 0}, false);
            return 0;
        case WM_MOUSEMOVE: {
            const float x = static_cast<float>(GET_X_LPARAM(lp)), y = static_cast<float>(GET_Y_LPARAM(lp));
            if (g_scrubbing) {
                scrubTo(x);
                return 0;
            }
            const Hit* h = g_hits.at(x, y);
            HoverState nh;
            if (h && h->act != Act::ScrollProc && h->act != Act::ScrollRes && h->act != Act::ScrollCmp) {
                nh.act = h->act;
                nh.data = h->data;
            }
            if (nh.act != g_hover.act || nh.data != g_hover.data) {
                g_hover = nh;
                redraw();
            }
            TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (g_hover.act != Act::None) {
                g_hover = HoverState{};
                redraw();
            }
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && g_hover.act != Act::None) {
                SetCursor(LoadCursor(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            SetFocus(hwnd);  // забрати фокус з полів, щоб працювали клавіші
            const float x = static_cast<float>(GET_X_LPARAM(lp)), y = static_cast<float>(GET_Y_LPARAM(lp));
            const Hit* h = g_hits.at(x, y);
            if (!h) return 0;
            if (h->act == Act::Scrub) {
                g_scrubbing = true;
                SetCapture(hwnd);
                setPlaying(false);
                scrubTo(x);
                return 0;
            }
            const Hit copy = *h;  // дія може перемалювати вікно і змінити список зон
            onAction(copy, msg == WM_LBUTTONDBLCLK);
            return 0;
        }
        case WM_LBUTTONUP:
            if (g_scrubbing) {
                g_scrubbing = false;
                ReleaseCapture();
            }
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            const Hit* h = g_hits.scrollAt(static_cast<float>(pt.x), static_cast<float>(pt.y));
            if (!h) return 0;
            const int d = -GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA * 3;
            int* s = h->act == Act::ScrollProc ? &g_procScroll : h->act == Act::ScrollRes ? &g_resScroll : &g_cmpScroll;
            *s = (std::max)(0, *s + d);
            redraw();
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_SPACE) onAction({RectF(), Act::Play, 0}, false);
            else if (wp == VK_LEFT) onAction({RectF(), Act::Prev, 0}, false);
            else if (wp == VK_RIGHT) onAction({RectF(), Act::Next, 0}, false);
            return 0;
        case WM_TIMER:
            if (wp == kTimer) setFrame(app().frame + 1);
            if (wp == kShotTimer) {
                KillTimer(hwnd, kShotTimer);
                RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
                saveWindowPng(hwnd, g_shotPath);
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
            }
            return 0;
        case WM_RUN_SCRIPT:
            runScript();
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, kTimer);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    g_inst = inst;
    {
        HDC screen = GetDC(nullptr);
        g_dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(nullptr, screen);
    }
    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    GdiplusStartupInput gsi;
    ULONG_PTR gdiToken;
    GdiplusStartup(&gdiToken, &gsi, nullptr);

    g_font = CreateFontW(-MulDiv(10, g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                         CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_white = CreateSolidBrush(RGB(255, 255, 255));

    WNDCLASSW wc{};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = MainProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.lpszClassName = L"SchedMainWnd";
    RegisterClassW(&wc);

    RECT wr{0, 0, Sc(1320), Sc(776)};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowExW(0, L"SchedMainWnd", L"Планувальник процесів — курсова робота",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                                wr.right - wr.left, wr.bottom - wr.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        for (int i = 0; i < argc; ++i) g_args.push_back(argv[i]);
        LocalFree(argv);
    }
    if (g_args.size() > 1) PostMessageW(hwnd, WM_RUN_SCRIPT, 0, 0);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    GdiplusShutdown(gdiToken);
    return 0;
}
