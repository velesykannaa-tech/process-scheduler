// ui.h — маленька бібліотека «намальованих» елементів сучасного інтерфейсу.
//
// Усі кнопки, перемикачі, плитки й таблиці малюються самостійно через GDI+
// (а не стандартними сірими елементами Windows). Під час малювання кожен
// інтерактивний елемент реєструє свою «гарячу зону» (Hit); вікно потім за
// координатами миші знаходить, на що навели або натиснули.
#pragma once

#include "gui_common.h"

// Дії, які запускаються кліком.
enum class Act {
    None,
    Nav,         // перемкнути сторінку (data = 0..2)
    Run, Compare, Export,
    Add, Edit, Del, Example, Open, Save, Random,
    Algo,        // вибрати алгоритм (data = індекс)
    ProcRow,     // рядок таблиці процесів (data = індекс)
    First, Prev, Play, Next, Last,
    Speed,       // швидкість анімації (data = індекс)
    Scrub,       // шкала часу (перемотування)
    Metric,      // показник на діаграмі порівняння (data = індекс)
    ScrollProc, ScrollRes, ScrollCmp,  // області з прокручуванням
};

struct Hit {
    Gdiplus::RectF r;
    Act act;
    int data;
};

// Зони, зареєстровані під час останнього малювання вікна.
class HitList {
public:
    void clear() { hits_.clear(); }
    void add(const Gdiplus::RectF& r, Act a, int data = 0) { hits_.push_back({r, a, data}); }
    // Остання зареєстрована зона під точкою (вона намальована «зверху»).
    const Hit* at(float x, float y) const;
    // Область з прокручуванням під точкою (для колеса миші).
    const Hit* scrollAt(float x, float y) const;
private:
    std::vector<Hit> hits_;
};

// Стан наведення: щоб кнопка під мишею підсвічувалась.
struct HoverState {
    Act act = Act::None;
    int data = -1;
    bool is(Act a, int d = 0) const { return act == a && data == d; }
};

// Стиль кнопки.
enum class BtnStyle { Primary, Secondary, Ghost, HeaderGhost, HeaderOutline };

namespace ui {

// Шрифти (пікселі вже з урахуванням DPI передає викликач).
void text(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::RectF& r, float px,
          const Gdiplus::Color& c, int weight = 0, int align = 0, bool vcenter = true);
// weight: 0 — звичайний, 1 — напівжирний, 2 — жирний

void card(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius = 0);
void cardTitle(Gdiplus::Graphics& g, const Gdiplus::RectF& r, const std::wstring& title,
               const std::wstring& badge = L"");

void button(Gdiplus::Graphics& g, HitList& hits, const HoverState& hov, const Gdiplus::RectF& r,
            const std::wstring& label, BtnStyle style, Act act, int data = 0, bool enabled = true,
            int icon = 0);
// Іконки (малюються лініями, без шрифтів): 0 — немає, 1 — «плюс», 2 — «грати»,
// 3 — «пауза», 4 — «крок назад», 5 — «крок вперед», 6 — «на початок», 7 — «в кінець»,
// 8 — «таблиця/порівняння», 9 — «завантажити (експорт)».
void icon(Gdiplus::Graphics& g, int kind, const Gdiplus::RectF& r, const Gdiplus::Color& c);

// Кругла кнопка-іконка (керування анімацією).
void roundIconButton(Gdiplus::Graphics& g, HitList& hits, const HoverState& hov,
                     const Gdiplus::RectF& r, int iconKind, Act act, bool primary, bool enabled);

// Сегментований перемикач («пігулки»). Повертає нічого; виділено selected.
void segmented(Gdiplus::Graphics& g, HitList& hits, const HoverState& hov, const Gdiplus::RectF& r,
               const std::vector<std::wstring>& items, int selected, Act act, bool onDark);

// Таблиця з прокручуванням. widths — частки ширини. Повертає максимальну прокрутку (у рядках).
struct TableStyle {
    std::vector<float> widths;
    std::vector<int> align;      // 0 — ліворуч, 1 — центр, 2 — праворуч (для кожного стовпця)
    int selected = -1;           // виділений рядок
    int hovered = -1;
    std::vector<int> dotPid;     // кольорова позначка процесу в першому стовпці (pid або 0)
    Act rowAct = Act::None;      // дія при кліку на рядок
    Act scrollAct = Act::None;   // для прокручування колесом миші
};
int table(Gdiplus::Graphics& g, HitList& hits, const Gdiplus::RectF& r,
          const std::vector<std::wstring>& headers, const std::vector<std::vector<std::wstring>>& rows,
          const TableStyle& st, int scroll);

}  // namespace ui
