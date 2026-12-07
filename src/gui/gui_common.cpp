// gui_common.cpp
#include "gui_common.h"

#include <cmath>
#include <cstdio>

using namespace Gdiplus;

int g_dpi = 96;

App& app() {
    static App instance;
    return instance;
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr,
                                      0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr,
                        nullptr);
    return s;
}

std::wstring fmt(double v, int digits) {
    wchar_t buf[64];
    swprintf(buf, 64, L"%.*f", digits, v);
    std::wstring s = buf;
    for (wchar_t& c : s)
        if (c == L'.') c = L',';  // в українській — десяткова кома
    return s;
}

// ------------------------------------------------------------------
static const Color kPalette[] = {
    Color(255, 0x2a, 0x78, 0xd6),  // синій
    Color(255, 0xeb, 0x68, 0x34),  // помаранчевий
    Color(255, 0x1b, 0xaf, 0x7a),  // бірюзовий
    Color(255, 0xed, 0xa1, 0x00),  // жовтий
    Color(255, 0xe8, 0x7b, 0xa4),  // рожевий
    Color(255, 0x00, 0x83, 0x00),  // зелений
    Color(255, 0x62, 0x50, 0xd6),  // фіолетовий
    Color(255, 0xe3, 0x49, 0x48),  // червоний
};

Color procColor(int pid) {
    if (pid <= 0) return col::idle;
    return kPalette[(pid - 1) % 8];
}

Color algoColor(int index) { return kPalette[index % 8]; }

Color textOn(const Color& bg) {
    // Відносна яскравість (як у WCAG): світле тло — чорний текст, темне — білий.
    auto lin = [](BYTE c) {
        const double v = c / 255.0;
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    const double L = 0.2126 * lin(bg.GetR()) + 0.7152 * lin(bg.GetG()) + 0.0722 * lin(bg.GetB());
    return L > 0.33 ? Color(255, 20, 20, 20) : Color(255, 255, 255, 255);
}

// ------------------------------------------------------------------
void fillRound(Graphics& g, const RectF& r, float radius, const Color& fill, const Color* stroke) {
    GraphicsPath path;
    const float d = (std::min)(radius * 2, (std::min)(r.Width, r.Height));
    if (d <= 0.5f) {
        path.AddRectangle(r);
    } else {
        path.AddArc(r.X, r.Y, d, d, 180, 90);
        path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
        path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
        path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
        path.CloseFigure();
    }
    SolidBrush b(fill);
    g.FillPath(&b, &path);
    if (stroke) {
        Pen p(*stroke, Scf(1));
        g.DrawPath(&p, &path);
    }
}

void drawText(Graphics& g, const std::wstring& s, const RectF& r, float sizePx, const Color& c,
              bool bold, int align, bool vcenter) {
    FontFamily family(L"Segoe UI");
    Font font(&family, sizePx, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat f;
    f.SetAlignment(align == 0 ? StringAlignmentNear
                              : align == 1 ? StringAlignmentCenter : StringAlignmentFar);
    f.SetLineAlignment(vcenter ? StringAlignmentCenter : StringAlignmentNear);
    f.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush b(c);
    g.DrawString(s.c_str(), -1, &font, r, &f, &b);
}

// Крок підписів осі часу: 1, 2, 5, 10, 20, 50, ... так, щоб підписів було не більше ~maxLabels.
static int niceStep(int total, int maxLabels) {
    const int steps[] = {1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 5000, 10000};
    for (int s : steps)
        if (total / s <= maxLabels) return s;
    return 20000;
}

void drawGantt(Graphics& g, const RectF& r, const SimulationResult& res, int upTo, int cursor) {
    const int total = (std::max)(res.totalTime, 1);
    const float axisH = Scf(20);
    const RectF bar(r.X, r.Y, r.Width, r.Height - axisH);
    const float k = bar.Width / total;  // пікселів на тік

    // Тло смуги і сітка
    SolidBrush bgBrush(Color(255, 250, 250, 251));
    g.FillRectangle(&bgBrush, bar);
    const int step = niceStep(total, static_cast<int>(bar.Width / Scf(38)));
    Pen gridPen(col::grid, Scf(1));
    for (int t = 0; t <= total; t += step) {
        const float x = bar.X + t * k;
        g.DrawLine(&gridPen, x, bar.Y, x, bar.Y + bar.Height);
        drawText(g, std::to_wstring(t), RectF(x - Scf(20), bar.Y + bar.Height, Scf(40), axisH),
                 Scf(11), col::muted, false, 1);
    }

    // Відрізки
    const int limit = upTo < 0 ? total : upTo;
    for (const GanttSlice& s : res.gantt) {
        if (s.start >= limit) break;
        const int end = (std::min)(s.end, limit);
        RectF rr(bar.X + s.start * k, bar.Y + Scf(4), (end - s.start) * k, bar.Height - Scf(8));
        if (s.pid == kIdlePid) continue;  // простій — просто порожнє місце
        if (s.pid == kSwitchPid) {
            HatchBrush hb(HatchStyleBackwardDiagonal, col::sw, Color(255, 236, 238, 241));
            g.FillRectangle(&hb, rr);
            continue;
        }
        const Color c = procColor(s.pid);
        fillRound(g, rr, Scf(3), c);
        // Біла межа між сусідніми відрізками
        Pen sep(Color(255, 255, 255, 255), Scf(1.5f));
        g.DrawLine(&sep, rr.X, rr.Y, rr.X, rr.Y + rr.Height);
        if (rr.Width >= Scf(18)) {
            drawText(g, L"P" + std::to_wstring(s.pid), rr, Scf(12), textOn(c), true, 1);
        }
    }

    // Курсор поточного часу
    if (cursor >= 0) {
        const float x = bar.X + cursor * k;
        Pen cp(col::accent, Scf(2));
        g.DrawLine(&cp, x, bar.Y - Scf(2), x, bar.Y + bar.Height + Scf(2));
    }
    Pen axis(col::muted, Scf(1));
    g.DrawLine(&axis, bar.X, bar.Y + bar.Height, bar.X + bar.Width, bar.Y + bar.Height);
}

std::wstring stateName(State s) {
    switch (s) {
        case State::New:        return L"новий";
        case State::Ready:      return L"готовий";
        case State::Running:    return L"виконується";
        case State::Waiting:    return L"очікує I/O";
        case State::Terminated: return L"завершений";
    }
    return L"?";
}

std::wstring eventText(const StateEvent& e) {
    const std::wstring p = L"P" + std::to_wstring(e.pid);
    if (e.from == State::New && e.to == State::Ready) return p + L" надійшов і став у чергу";
    if (e.from == State::Ready && e.to == State::Running) return p + L" отримав процесор";
    if (e.from == State::Running && e.to == State::Ready)
        return p + L" повернувся в чергу (витіснення або кінець кванта)";
    if (e.from == State::Running && e.to == State::Waiting)
        return p + L" пішов на введення-виведення";
    if (e.from == State::Waiting && e.to == State::Ready) return p + L" завершив I/O, знову в черзі";
    if (e.to == State::Terminated) return p + L" завершився";
    return p + L": " + stateName(e.from) + L" → " + stateName(e.to);
}
