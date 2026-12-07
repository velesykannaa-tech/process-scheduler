// views.cpp — малювання анімації, діаграми Ганта і діаграми порівняння.
#include "views.h"

#include "ui.h"

#include <cmath>

using namespace Gdiplus;

namespace {

// Картка: біле тло з тінню і заголовком.
RectF card(Graphics& g, const RectF& r, const std::wstring& title) {
    ui::card(g, r, Scf(10));
    ui::text(g, title, RectF(r.X + Scf(14), r.Y + Scf(8), r.Width - Scf(28), Scf(20)), Scf(12),
             col::muted, 1);
    return RectF(r.X + Scf(14), r.Y + Scf(34), r.Width - Scf(28), r.Height - Scf(44));
}

const ProcSnap* findSnap(const TickSnapshot& s, int pid) {
    for (const ProcSnap& p : s.procs)
        if (p.pid == pid) return &p;
    return nullptr;
}

const Process* findProc(int pid) {
    for (const Process& p : app().run.processes)
        if (p.pid == pid) return &p;
    return nullptr;
}

// Підпис під назвою процесу в черзі: те, за чим алгоритм обирає наступного.
std::wstring queueHint(const ProcSnap& p) {
    switch (app().runAlgo) {
        case AlgoId::Priority:
        case AlgoId::PriorityP:
            return L"пріор. " + std::to_wstring(p.effectivePriority);
        case AlgoId::MLFQ:
            return L"рівень " + std::to_wstring(p.queueLevel);
        case AlgoId::CFS:
            return L"v = " + fmt(p.vruntime, 1);
        default:
            return L"зал. " + std::to_wstring(p.remaining);
    }
}

// Невелика плашка процесу (у чергах). style: 0 — заливка кольором, 1 — лише рамка, 2 — бліда.
void procBox(Graphics& g, const RectF& r, int pid, const std::wstring& line2, int style) {
    const Color c = procColor(pid);
    if (style == 0) {
        fillRound(g, r, Scf(6), c);
        drawText(g, L"P" + std::to_wstring(pid), RectF(r.X, r.Y + Scf(4), r.Width, r.Height * 0.5f),
                 Scf(17), textOn(c), true, 1);
        drawText(g, line2, RectF(r.X, r.Y + r.Height * 0.5f, r.Width, r.Height * 0.45f), Scf(12),
                 textOn(c), false, 1);
    } else {
        const Color fill = style == 1 ? col::card : Color(255, 243, 244, 246);
        fillRound(g, r, Scf(6), fill, &c);
        drawText(g, L"P" + std::to_wstring(pid), RectF(r.X, r.Y + Scf(2), r.Width, r.Height * 0.5f),
                 Scf(15), col::text, true, 1);
        drawText(g, line2, RectF(r.X, r.Y + r.Height * 0.5f, r.Width, r.Height * 0.45f), Scf(11.5f),
                 col::muted, false, 1);
    }
}

// Ряд плашок у прямокутнику; якщо не вміщаються — «+N».
void boxRow(Graphics& g, const RectF& area, const std::vector<int>& pids,
            const std::vector<std::wstring>& hints, int style, float bw, float bh,
            const std::wstring& empty) {
    if (pids.empty()) {
        drawText(g, empty, area, Scf(13), col::muted, false, 0);
        return;
    }
    const float gap = Scf(8);
    const int fit = (std::max)(1, static_cast<int>((area.Width + gap) / (bw + gap)));
    const bool overflow = static_cast<int>(pids.size()) > fit;
    const int show = overflow ? fit - 1 : static_cast<int>(pids.size());
    float x = area.X;
    const float y = area.Y + (area.Height - bh) / 2;
    for (int i = 0; i < show; ++i) {
        procBox(g, RectF(x, y, bw, bh), pids[i], hints[i], style);
        x += bw + gap;
    }
    if (overflow) {
        drawText(g, L"+" + std::to_wstring(pids.size() - show), RectF(x, y, bw, bh), Scf(16),
                 col::muted, true, 1);
    }
}

void paintBackground(Graphics& g, int w, int h) {
    SolidBrush bg(col::bg);
    g.FillRectangle(&bg, 0, 0, w, h);
}

}  // namespace

// ==================================================================
// Анімація
// ==================================================================
void paintAnim(Graphics& g, int w, int h) {
    paintBackground(g, w, h);
    const App& a = app();
    const float pad = Scf(12);
    if (!a.hasRun) {
        drawText(g, L"Оберіть алгоритм ліворуч і натисніть «Запустити анімацію»",
                 RectF(0, 0, static_cast<float>(w), static_cast<float>(h)), Scf(16), col::muted,
                 false, 1);
        return;
    }
    if (!a.hasFrames) {
        drawText(g, L"Набір процесів завеликий для покрокової анімації.\n"
                    L"Повні результати — у вкладках «Результати» і «Порівняння».",
                 RectF(0, 0, static_cast<float>(w), static_cast<float>(h)), Scf(16), col::muted,
                 false, 1);
        return;
    }

    const TickSnapshot& s = a.run.snapshots[a.frame];
    const bool last = a.frame + 1 == static_cast<int>(a.run.snapshots.size());
    const float W = w - 2 * pad;

    // ---------- Заголовок ----------
    drawText(g, widen(a.run.algorithm), RectF(pad, pad, W / 2, Scf(30)), Scf(21), col::text, true);
    std::wstring tline = L"Момент часу t = " + std::to_wstring(s.time) + L"   з " +
                         std::to_wstring(a.run.totalTime);
    if (last) tline += L"  — кінець";
    drawText(g, tline, RectF(pad + W / 2, pad, W / 2, Scf(30)), Scf(16), col::accent, true, 2);
    float y = pad + Scf(40);

    // ---------- Процесор і черга готових ----------
    const float rowA = Scf(150);
    const float cpuW = Scf(220);
    RectF cpuIn = card(g, RectF(pad, y, cpuW, rowA), L"ПРОЦЕСОР");
    if (s.cpuPid > 0) {
        const Color c = procColor(s.cpuPid);
        fillRound(g, cpuIn, Scf(8), c);
        drawText(g, L"P" + std::to_wstring(s.cpuPid),
                 RectF(cpuIn.X, cpuIn.Y, cpuIn.Width, cpuIn.Height * 0.62f), Scf(34), textOn(c),
                 true, 1);
        const ProcSnap* ps = findSnap(s, s.cpuPid);
        if (ps) {
            drawText(g, L"залишилось " + std::to_wstring(ps->remaining) + L" тік.",
                     RectF(cpuIn.X, cpuIn.Y + cpuIn.Height * 0.58f, cpuIn.Width,
                           cpuIn.Height * 0.36f),
                     Scf(13), textOn(c), false, 1);
        }
    } else if (s.cpuPid == kSwitchPid) {
        HatchBrush hb(HatchStyleBackwardDiagonal, col::sw, Color(255, 236, 238, 241));
        g.FillRectangle(&hb, cpuIn);
        fillRound(g, RectF(cpuIn.X + Scf(14), cpuIn.Y + cpuIn.Height * 0.2f,
                           cpuIn.Width - Scf(28), cpuIn.Height * 0.6f),
                  Scf(6), col::card);
        drawText(g, L"Перемикання\nконтексту → P" + std::to_wstring(s.switchTarget), cpuIn, Scf(14),
                 col::text, true, 1);
    } else {
        Pen dash(col::sw, Scf(1.5f));
        dash.SetDashStyle(DashStyleDash);
        g.DrawRectangle(&dash, cpuIn);
        drawText(g, last ? L"Роботу завершено" : L"Простій", cpuIn, Scf(18), col::muted, true, 1);
    }

    RectF qIn = card(g, RectF(pad + cpuW + pad, y, W - cpuW - pad, rowA),
                     L"ЧЕРГА ГОТОВИХ (ready)  —  лівий обирається першим");
    {
        std::vector<int> pids;
        std::vector<std::wstring> hints;
        for (int pid : s.readyQueue) {
            const ProcSnap* ps = findSnap(s, pid);
            pids.push_back(pid);
            hints.push_back(ps ? queueHint(*ps) : L"");
        }
        boxRow(g, qIn, pids, hints, 0, Scf(76), Scf(86), L"Черга порожня");
    }
    y += rowA + pad;

    // ---------- Очікують I/O / ще не надійшли / завершені ----------
    const float rowB = Scf(112);
    const float cw = (W - 2 * pad) / 3;
    std::vector<int> waitP, newP, doneP;
    std::vector<std::wstring> waitH, newH, doneH;
    for (const ProcSnap& p : s.procs) {
        const Process* src = findProc(p.pid);
        if (p.state == State::Waiting) {
            waitP.push_back(p.pid);
            waitH.push_back(L"до t=" + std::to_wstring(p.ioDoneAt));
        } else if (p.state == State::New) {
            newP.push_back(p.pid);
            newH.push_back(L"прихід " + std::to_wstring(src ? src->arrival : 0));
        } else if (p.state == State::Terminated) {
            doneP.push_back(p.pid);
            doneH.push_back(L"готово");
        }
    }
    const float bw = Scf(64), bh = Scf(58);
    boxRow(g, card(g, RectF(pad, y, cw, rowB), L"ОЧІКУЮТЬ I/O (waiting)"), waitP, waitH, 1, bw, bh,
           L"немає");
    boxRow(g, card(g, RectF(pad + cw + pad, y, cw, rowB), L"ЩЕ НЕ НАДІЙШЛИ (new)"), newP, newH, 1,
           bw, bh, L"усі вже в системі");
    boxRow(g, card(g, RectF(pad + 2 * (cw + pad), y, cw, rowB),
                   L"ЗАВЕРШЕНІ (terminated): " + std::to_wstring(doneP.size()) + L" з " +
                       std::to_wstring(s.procs.size())),
           doneP, doneH, 2, bw, bh, L"поки немає");
    y += rowB + pad;

    // ---------- Діаграма Ганта, що будується ----------
    const float rowC = Scf(122);
    RectF gIn = card(g, RectF(pad, y, W, rowC), L"ДІАГРАМА ГАНТА (будується крок за кроком)");
    drawGantt(g, gIn, a.run, s.time, s.time);
    y += rowC + pad;

    // ---------- Що сталося в цей момент + стан усіх процесів ----------
    const float rowD = (std::max)(static_cast<float>(h) - y - pad, Scf(60));
    const float eW = W * 0.56f;
    RectF eIn = card(g, RectF(pad, y, eW, rowD),
                     L"ЩО СТАЛОСЯ В МОМЕНТ t = " + std::to_wstring(s.time));
    {
        RectF sIn = card(g, RectF(pad + eW + pad, y, W - eW - pad, rowD), L"СТАН УСІХ ПРОЦЕСІВ");
        const float rh = Scf(22);
        const int perCol = (std::max)(1, static_cast<int>(sIn.Height / rh));
        const int cols = (static_cast<int>(s.procs.size()) + perCol - 1) / perCol;
        const float colW = sIn.Width / (std::max)(1, cols);
        if (colW < Scf(175)) {
            // Процесів забагато, щоб показати кожен, — показуємо підсумок за станами.
            const State order[] = {State::Running, State::Ready, State::Waiting, State::New,
                                   State::Terminated};
            int row = 0;
            for (State st : order) {
                int cnt = 0;
                std::wstring list;
                for (const ProcSnap& p : s.procs) {
                    if (p.state != st) continue;
                    if (cnt < 6) list += (cnt ? L", P" : L"P") + std::to_wstring(p.pid);
                    ++cnt;
                }
                if (cnt > 6) list += L", …";
                std::wstring line = stateName(st) + L": " + std::to_wstring(cnt);
                if (cnt) line += L"   (" + list + L")";
                drawText(g, line, RectF(sIn.X, sIn.Y + row * rh, sIn.Width, rh), Scf(13.5f),
                         cnt ? col::text : col::muted, st == State::Running && cnt, 0);
                ++row;
            }
        } else
        for (int i = 0; i < static_cast<int>(s.procs.size()); ++i) {
            const ProcSnap& p = s.procs[i];
            const float cx = sIn.X + (i / perCol) * colW;
            const float cy = sIn.Y + (i % perCol) * rh;
            fillRound(g, RectF(cx, cy + Scf(5), Scf(12), Scf(12)), Scf(3), procColor(p.pid));
            std::wstring line = L"P" + std::to_wstring(p.pid) + L" — " + stateName(p.state);
            if (p.state != State::Terminated && p.state != State::New)
                line += L" (зал. " + std::to_wstring(p.remaining) + L")";
            const bool active = p.state == State::Running;
            drawText(g, line, RectF(cx + Scf(18), cy, colW - Scf(20), rh), Scf(13.5f),
                     p.state == State::Terminated ? col::muted : col::text, active, 0);
        }
    }
    std::vector<std::wstring> lines;
    for (const StateEvent& e : a.run.events)
        if (e.time == s.time) lines.push_back(L"•  " + eventText(e));
    if (s.cpuPid == kSwitchPid)
        lines.push_back(L"•  процесор зберігає стан попереднього процесу і завантажує P" +
                        std::to_wstring(s.switchTarget));
    if (lines.empty()) {
        if (s.cpuPid > 0)
            lines.push_back(L"•  нічого нового: P" + std::to_wstring(s.cpuPid) +
                            L" продовжує роботу");
        else
            lines.push_back(L"•  нічого нового");
    }
    const float lineH = Scf(22);
    const int maxLines = (std::max)(1, static_cast<int>(eIn.Height / lineH));
    for (int i = 0; i < static_cast<int>(lines.size()) && i < maxLines; ++i) {
        drawText(g, lines[i], RectF(eIn.X, eIn.Y + i * lineH, eIn.Width, lineH), Scf(14),
                 col::text, false, 0);
    }
}

// ==================================================================
// Діаграма Ганта (вкладка «Результати»)
// ==================================================================
void paintGantt(Graphics& g, int w, int h) {
    paintBackground(g, w, h);
    const App& a = app();
    if (!a.hasRun) return;
    const float pad = Scf(4);
    RectF in = card(g, RectF(pad, pad, w - 2 * pad, h - 2 * pad),
                    L"ДІАГРАМА ГАНТА: " + widen(a.run.algorithm) +
                        L"   (смугасті відрізки — перемикання контексту, порожні — простій)");
    drawGantt(g, in, a.run, -1, -1);
}

// ==================================================================
// Діаграма порівняння
// ==================================================================
const std::vector<std::wstring>& chartMetricNames() {
    static const std::vector<std::wstring> names = {
        L"Середній час очікування (менше — краще)",
        L"Середній час обороту (менше — краще)",
        L"Середній час відгуку (менше — краще)",
        L"Кількість перемикань контексту (менше — краще)",
        L"Завантаження ЦП корисною роботою, % (більше — краще)",
    };
    return names;
}

static double metricValue(const Metrics& m, int idx) {
    switch (idx) {
        case 0: return m.avgWaiting;
        case 1: return m.avgTurnaround;
        case 2: return m.avgResponse;
        case 3: return m.contextSwitches;
        default: return m.cpuUtilization;
    }
}

void paintChart(Graphics& g, int w, int h) {
    paintBackground(g, w, h);
    const App& a = app();
    if (!a.hasCmp) {
        drawText(g, L"Натисніть «Порівняти всі алгоритми»",
                 RectF(0, 0, static_cast<float>(w), static_cast<float>(h)), Scf(16), col::muted,
                 false, 1);
        return;
    }
    const float pad = Scf(4);
    const int idx = a.chartMetric;
    RectF in = card(g, RectF(pad, pad, w - 2 * pad, h - 2 * pad), chartMetricNames()[idx]);

    const auto& ms = a.cmpMetrics;
    double maxV = 0;
    int best = 0;
    const bool higherBetter = idx == 4;
    for (int i = 0; i < static_cast<int>(ms.size()); ++i) {
        const double v = metricValue(ms[i], idx);
        maxV = (std::max)(maxV, v);
        const double bv = metricValue(ms[best], idx);
        if (higherBetter ? v > bv : v < bv) best = i;
    }
    if (maxV <= 0) maxV = 1;

    const float labelW = Scf(110), valueW = Scf(130);
    const float rowH = in.Height / (std::max)(1, static_cast<int>(ms.size()));
    const float barH = (std::min)(rowH * 0.62f, Scf(34));
    const float plotX = in.X + labelW;
    const float plotW = in.Width - labelW - valueW;

    Pen axis(col::muted, Scf(1));
    g.DrawLine(&axis, plotX, in.Y, plotX, in.Y + in.Height);
    for (int i = 0; i < static_cast<int>(ms.size()); ++i) {
        const double v = metricValue(ms[i], idx);
        const float cy = in.Y + rowH * i + rowH / 2;
        drawText(g, widen(ms[i].algorithm), RectF(in.X, cy - rowH / 2, labelW - Scf(10), rowH),
                 Scf(14), col::text, i == best, 2);
        const float bwid = static_cast<float>(plotW * v / maxV);
        if (bwid > 0.5f) {
            fillRound(g, RectF(plotX, cy - barH / 2, bwid, barH), Scf(4), algoColor(i));
        }
        std::wstring label = idx == 3 ? std::to_wstring(static_cast<long long>(std::llround(v)))
                                      : fmt(v, 2);
        if (i == best) label += L"   ← найкраще";
        drawText(g, label, RectF(plotX + bwid + Scf(8), cy - rowH / 2, valueW + plotW - bwid, rowH),
                 Scf(13), i == best ? col::text : col::muted, i == best, 0);
    }
}
