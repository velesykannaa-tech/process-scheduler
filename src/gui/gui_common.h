// gui_common.h — спільне для всіх частин графічного інтерфейсу:
// стан програми, кольори, масштабування під DPI, перетворення рядків,
// допоміжні функції малювання (GDI+).
#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <string>
#include <vector>

#include "algorithms.h"
#include "metrics.h"
#include "process.h"
#include "simulator.h"

// ------------------------------------------------------------------
// Стан програми (один на весь інтерфейс)
// ------------------------------------------------------------------
struct App {
    std::vector<Process> procs;        // поточний набір процесів
    std::wstring dataset = L"example"; // назва набору
    AlgoSettings settings;             // параметри алгоритмів
    AlgoId algo = AlgoId::RR;          // обраний алгоритм

    // Результат запуску одного алгоритму (для анімації і вкладки «Результати»)
    bool hasRun = false;
    AlgoId runAlgo = AlgoId::RR;       // яким алгоритмом отримано run
    bool hasFrames = false;            // чи записані кадри для анімації
    SimulationResult run;
    Metrics runMetrics;
    int frame = 0;                     // номер поточного кадру анімації
    bool playing = false;

    // Порівняння всіх алгоритмів
    bool hasCmp = false;
    std::vector<SimulationResult> cmp;
    std::vector<Metrics> cmpMetrics;
    int chartMetric = 0;               // який показник на діаграмі порівняння
};
App& app();

// ------------------------------------------------------------------
// Масштаб під DPI (на екрані 125 % усе має бути в 1,25 раза більшим)
// ------------------------------------------------------------------
extern int g_dpi;
inline int Sc(int px) { return MulDiv(px, g_dpi, 96); }
inline float Scf(float px) { return px * g_dpi / 96.0f; }

// ------------------------------------------------------------------
// Рядки: ядро працює з UTF-8 (std::string), Windows — з UTF-16 (std::wstring)
// ------------------------------------------------------------------
std::wstring widen(const std::string& s);
std::string narrow(const std::wstring& s);
std::wstring fmt(double v, int digits = 2);   // число з комою: 4,75

// ------------------------------------------------------------------
// Кольори
// ------------------------------------------------------------------
// Сучасна світла тема: темно-синя верхня панель, білі картки на світло-сірому
// тлі, бірюзовий акцент (ті самі кольори, що в презентації).
namespace col {
const Gdiplus::Color bg(255, 243, 245, 249);       // тло вікна
const Gdiplus::Color card(255, 255, 255, 255);     // тло картки
const Gdiplus::Color border(255, 227, 231, 238);   // рамка картки
const Gdiplus::Color text(255, 27, 42, 65);        // основний текст
const Gdiplus::Color muted(255, 107, 118, 137);    // другорядний текст
const Gdiplus::Color grid(255, 236, 239, 244);     // лінії сітки
const Gdiplus::Color idle(255, 229, 231, 235);     // простій процесора
const Gdiplus::Color sw(255, 156, 163, 175);       // перемикання контексту
const Gdiplus::Color accent(255, 15, 124, 128);    // акцент (бірюзовий)
const Gdiplus::Color accentHover(255, 11, 102, 106);
const Gdiplus::Color accentSoft(255, 226, 242, 242);
const Gdiplus::Color header(255, 27, 42, 65);      // верхня панель
const Gdiplus::Color headerSoft(255, 40, 59, 89);  // доріжка перемикача сторінок
const Gdiplus::Color headerText(255, 255, 255, 255);
const Gdiplus::Color headerMuted(255, 169, 180, 198);
const Gdiplus::Color hover(255, 238, 242, 247);    // наведення на рядок/кнопку
const Gdiplus::Color danger(255, 227, 73, 72);
}  // namespace col

// Колір процесу за PID (8 кольорів, перевірених на розрізнюваність;
// далі повторюються, але кожен прямокутник має підпис P1, P2, ...).
Gdiplus::Color procColor(int pid);
// Колір алгоритму на діаграмі порівняння (у порядку allAlgorithms()).
Gdiplus::Color algoColor(int index);
// Чорний або білий текст — що краще читається на цьому тлі.
Gdiplus::Color textOn(const Gdiplus::Color& bg);

// ------------------------------------------------------------------
// Малювання
// ------------------------------------------------------------------
void fillRound(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
               const Gdiplus::Color& fill, const Gdiplus::Color* stroke = nullptr);
// Текст у прямокутнику. align: 0 — ліворуч, 1 — по центру, 2 — праворуч.
void drawText(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::RectF& r,
              float sizePx, const Gdiplus::Color& c, bool bold = false, int align = 0,
              bool vcenter = true);
// Діаграма Ганта: показує відрізки до моменту upTo (-1 — усі),
// cursor >= 0 — вертикальна лінія поточного часу.
void drawGantt(Gdiplus::Graphics& g, const Gdiplus::RectF& r, const SimulationResult& res,
               int upTo, int cursor);

// Назви станів українською.
std::wstring stateName(State s);
// Опис події зміни стану, наприклад «P2 отримав процесор».
std::wstring eventText(const StateEvent& e);
