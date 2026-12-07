// ui.cpp — малювання сучасних елементів інтерфейсу.
#include "ui.h"

#include <cmath>

using namespace Gdiplus;

const Hit* HitList::at(float x, float y) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it)
        if (it->r.Contains(x, y)) return &*it;
    return nullptr;
}

const Hit* HitList::scrollAt(float x, float y) const {
    for (const Hit& h : hits_)
        if ((h.act == Act::ScrollProc || h.act == Act::ScrollRes || h.act == Act::ScrollCmp) &&
            h.r.Contains(x, y))
            return &h;
    return nullptr;
}

namespace ui {

namespace {

Color withAlpha(const Color& c, BYTE a) { return Color(a, c.GetR(), c.GetG(), c.GetB()); }

void roundPath(GraphicsPath& path, const RectF& r, float radius) {
    const float d = (std::min)(radius * 2, (std::min)(r.Width, r.Height));
    if (d <= 0.5f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
}

void fill(Graphics& g, const RectF& r, float radius, const Color& c) {
    GraphicsPath p;
    roundPath(p, r, radius);
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

void stroke(Graphics& g, const RectF& r, float radius, const Color& c, float w) {
    GraphicsPath p;
    roundPath(p, r, radius);
    Pen pen(c, w);
    g.DrawPath(&pen, &p);
}

}  // namespace

void text(Graphics& g, const std::wstring& s, const RectF& r, float px, const Color& c, int weight,
          int align, bool vcenter) {
    FontFamily family(weight == 1 ? L"Segoe UI Semibold" : L"Segoe UI");
    Font font(&family, px, weight == 2 ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat f;
    f.SetAlignment(align == 0 ? StringAlignmentNear
                              : align == 1 ? StringAlignmentCenter : StringAlignmentFar);
    f.SetLineAlignment(vcenter ? StringAlignmentCenter : StringAlignmentNear);
    f.SetTrimming(StringTrimmingEllipsisCharacter);
    f.SetFormatFlags(StringFormatFlagsNoWrap);
    if (s.find(L'\n') != std::wstring::npos) f.SetFormatFlags(0);
    SolidBrush b(c);
    g.DrawString(s.c_str(), -1, &font, r, &f, &b);
}

void card(Graphics& g, const RectF& r, float radius) {
    if (radius <= 0) radius = Scf(12);
    // м'яка тінь: кілька напівпрозорих контурів під карткою
    for (int i = 3; i >= 1; --i) {
        RectF s(r.X, r.Y + Scf(1) * i, r.Width, r.Height);
        fill(g, s, radius + i, Color(static_cast<BYTE>(7 * (4 - i)), 27, 42, 65));
    }
    fill(g, r, radius, col::card);
    stroke(g, r, radius, col::border, Scf(1));
}

void cardTitle(Graphics& g, const RectF& r, const std::wstring& title, const std::wstring& badge) {
    const RectF t(r.X + Scf(18), r.Y + Scf(12), r.Width - Scf(36), Scf(24));
    text(g, title, t, Scf(15), col::text, 1);
    if (!badge.empty()) {
        FontFamily family(L"Segoe UI Semibold");
        Font font(&family, Scf(12), FontStyleRegular, UnitPixel);
        RectF bb;
        g.MeasureString(badge.c_str(), -1, &font, PointF(0, 0), &bb);
        const float bw = bb.Width + Scf(14);
        RectF pill(r.X + r.Width - Scf(18) - bw, r.Y + Scf(13), bw, Scf(22));
        fill(g, pill, Scf(11), col::accentSoft);
        text(g, badge, pill, Scf(12), col::accent, 1, 1);
    }
}

void icon(Graphics& g, int kind, const RectF& r, const Color& c) {
    const float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, s = (std::min)(r.Width, r.Height);
    SolidBrush b(c);
    Pen p(c, Scf(2));
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    auto tri = [&](float x0, float dir, float h) {  // трикутник з вершиною в напрямку dir (+1 вправо)
        PointF pts[3] = {PointF(x0, cy - h / 2), PointF(x0, cy + h / 2), PointF(x0 + dir * h * 0.85f, cy)};
        g.FillPolygon(&b, pts, 3);
    };
    switch (kind) {
        case 1:  // плюс
            g.DrawLine(&p, cx - s * 0.32f, cy, cx + s * 0.32f, cy);
            g.DrawLine(&p, cx, cy - s * 0.32f, cx, cy + s * 0.32f);
            break;
        case 2:  // грати
            tri(cx - s * 0.22f, 1, s * 0.56f);
            break;
        case 3:  // пауза
            g.FillRectangle(&b, cx - s * 0.22f, cy - s * 0.26f, s * 0.15f, s * 0.52f);
            g.FillRectangle(&b, cx + s * 0.07f, cy - s * 0.26f, s * 0.15f, s * 0.52f);
            break;
        case 4:  // крок назад
            tri(cx + s * 0.18f, -1, s * 0.46f);
            break;
        case 5:  // крок вперед
            tri(cx - s * 0.18f, 1, s * 0.46f);
            break;
        case 6:  // на початок
            g.FillRectangle(&b, cx - s * 0.28f, cy - s * 0.23f, s * 0.1f, s * 0.46f);
            tri(cx + s * 0.22f, -1, s * 0.46f);
            break;
        case 7:  // в кінець
            tri(cx - s * 0.22f, 1, s * 0.46f);
            g.FillRectangle(&b, cx + s * 0.18f, cy - s * 0.23f, s * 0.1f, s * 0.46f);
            break;
        case 8: {  // стовпчики (порівняння)
            const float w = s * 0.16f;
            g.FillRectangle(&b, cx - s * 0.34f, cy, w, s * 0.3f);
            g.FillRectangle(&b, cx - w / 2, cy - s * 0.3f, w, s * 0.6f);
            g.FillRectangle(&b, cx + s * 0.18f, cy - s * 0.12f, w, s * 0.42f);
            break;
        }
        case 9:  // експорт (стрілка вниз у лоток)
            g.DrawLine(&p, cx, cy - s * 0.32f, cx, cy + s * 0.08f);
            g.DrawLine(&p, cx - s * 0.18f, cy - s * 0.08f, cx, cy + s * 0.1f);
            g.DrawLine(&p, cx + s * 0.18f, cy - s * 0.08f, cx, cy + s * 0.1f);
            g.DrawLine(&p, cx - s * 0.32f, cy + s * 0.3f, cx + s * 0.32f, cy + s * 0.3f);
            break;
    }
}

void button(Graphics& g, HitList& hits, const HoverState& hov, const RectF& r,
            const std::wstring& label, BtnStyle style, Act act, int data, bool enabled, int iconKind) {
    const bool h = enabled && hov.is(act, data);
    const float rad = Scf(8);
    Color fg = col::text;
    switch (style) {
        case BtnStyle::Primary:
            fill(g, r, rad, h ? col::accentHover : col::accent);
            fg = Color(255, 255, 255, 255);
            break;
        case BtnStyle::Secondary:
            fill(g, r, rad, h ? col::hover : col::card);
            stroke(g, r, rad, col::border, Scf(1));
            break;
        case BtnStyle::Ghost:
            if (h) fill(g, r, rad, col::hover);
            fg = col::accent;
            break;
        case BtnStyle::HeaderGhost:
            if (h) fill(g, r, rad, col::headerSoft);
            fg = h ? col::headerText : col::headerMuted;
            break;
        case BtnStyle::HeaderOutline:
            fill(g, r, rad, h ? col::headerSoft : col::header);
            stroke(g, r, rad, withAlpha(col::headerMuted, 140), Scf(1));
            fg = col::headerText;
            break;
    }
    if (!enabled) fg = withAlpha(fg, 110);

    if (iconKind > 0) {
        FontFamily family(L"Segoe UI Semibold");
        Font font(&family, Scf(13), FontStyleRegular, UnitPixel);
        RectF bb;
        g.MeasureString(label.c_str(), -1, &font, PointF(0, 0), &bb);
        const float iw = Scf(14), gap = Scf(7);
        const float total = iw + gap + bb.Width;
        const float x0 = r.X + (r.Width - total) / 2;
        icon(g, iconKind, RectF(x0, r.Y + (r.Height - iw) / 2, iw, iw), fg);
        text(g, label, RectF(x0 + iw + gap - Scf(2), r.Y, bb.Width + Scf(6), r.Height), Scf(13), fg, 1);
    } else {
        text(g, label, r, Scf(13), fg, 1, 1);
    }
    if (enabled) hits.add(r, act, data);
}

void roundIconButton(Graphics& g, HitList& hits, const HoverState& hov, const RectF& r, int iconKind,
                     Act act, bool primary, bool enabled) {
    const bool h = enabled && hov.is(act, 0);
    SolidBrush bg(primary ? (h ? col::accentHover : col::accent) : (h ? col::hover : col::card));
    g.FillEllipse(&bg, r);
    if (!primary) {
        Pen pen(col::border, Scf(1));
        g.DrawEllipse(&pen, r);
    }
    Color fg = primary ? Color(255, 255, 255, 255) : col::text;
    if (!enabled) fg = withAlpha(fg, 90);
    const float pad = r.Width * 0.27f;
    icon(g, iconKind, RectF(r.X + pad, r.Y + pad, r.Width - 2 * pad, r.Height - 2 * pad), fg);
    if (enabled) hits.add(r, act);
}

void segmented(Graphics& g, HitList& hits, const HoverState& hov, const RectF& r,
               const std::vector<std::wstring>& items, int selected, Act act, bool onDark) {
    const float rad = r.Height / 2;
    fill(g, r, rad, onDark ? col::headerSoft : Color(255, 233, 237, 243));
    const float pad = Scf(3);
    const float w = (r.Width - 2 * pad) / items.size();
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        RectF it(r.X + pad + i * w, r.Y + pad, w, r.Height - 2 * pad);
        const bool sel = i == selected, h = hov.is(act, i);
        Color fg;
        if (sel) {
            if (onDark) {
                fill(g, it, it.Height / 2, col::accent);
                fg = col::headerText;
            } else {
                fill(g, RectF(it.X, it.Y + Scf(1), it.Width, it.Height), it.Height / 2,
                     Color(25, 27, 42, 65));
                fill(g, it, it.Height / 2, col::card);
                fg = col::text;
            }
        } else {
            fg = onDark ? (h ? col::headerText : col::headerMuted) : (h ? col::text : col::muted);
        }
        text(g, items[i], it, Scf(13), fg, 1, 1);
        hits.add(it, act, i);
    }
}

int table(Graphics& g, HitList& hits, const RectF& r, const std::vector<std::wstring>& headers,
          const std::vector<std::vector<std::wstring>>& rows, const TableStyle& st, int scroll) {
    const float headH = Scf(32), rowH = Scf(30);
    float sum = 0;
    for (float w : st.widths) sum += w;
    std::vector<float> xs{r.X};
    for (float w : st.widths) xs.push_back(xs.back() + r.Width * w / sum);

    // Шапка
    SolidBrush hb(Color(255, 247, 249, 252));
    g.FillRectangle(&hb, RectF(r.X, r.Y, r.Width, headH));
    Pen line(col::grid, Scf(1));
    g.DrawLine(&line, r.X, r.Y + headH, r.X + r.Width, r.Y + headH);
    const float cpad = Scf(12);
    for (std::size_t c = 0; c < headers.size(); ++c) {
        const int al = c < st.align.size() ? st.align[c] : 0;
        text(g, headers[c], RectF(xs[c] + cpad, r.Y, xs[c + 1] - xs[c] - 2 * cpad, headH), Scf(12),
             col::muted, 1, al);
    }

    const int visible = (std::max)(0, static_cast<int>((r.Height - headH) / rowH));
    const int maxScroll = (std::max)(0, static_cast<int>(rows.size()) - visible);
    scroll = (std::max)(0, (std::min)(scroll, maxScroll));

    // Зона прокручування реєструється першою, щоб рядки були «над» нею для кліків.
    if (st.scrollAct != Act::None) hits.add(r, st.scrollAct);
    Region old;
    g.GetClip(&old);
    g.SetClip(RectF(r.X, r.Y + headH, r.Width, r.Height - headH));
    for (int i = scroll; i < static_cast<int>(rows.size()) && i < scroll + visible + 1; ++i) {
        const float y = r.Y + headH + (i - scroll) * rowH;
        RectF rr(r.X, y, r.Width, rowH);
        if (i == st.selected) {
            SolidBrush sb(col::accentSoft);
            g.FillRectangle(&sb, rr);
        } else if (i == st.hovered) {
            SolidBrush sb(col::hover);
            g.FillRectangle(&sb, rr);
        }
        g.DrawLine(&line, r.X, y + rowH, r.X + r.Width, y + rowH);
        for (std::size_t c = 0; c < rows[i].size() && c + 1 < xs.size(); ++c) {
            float x = xs[c] + cpad;
            if (c == 0 && i < static_cast<int>(st.dotPid.size()) && st.dotPid[i] > 0) {
                SolidBrush db(procColor(st.dotPid[i]));
                const float d = Scf(10);
                g.FillEllipse(&db, x, y + (rowH - d) / 2, d, d);
                x += d + Scf(8);
            }
            const int al = c < st.align.size() ? st.align[c] : 0;
            text(g, rows[i][c], RectF(x, y, xs[c + 1] - x - cpad, rowH), Scf(13),
                 col::text, i == st.selected ? 1 : 0, al);
        }
        if (st.rowAct != Act::None && y + rowH <= r.Y + r.Height + 0.5f) hits.add(rr, st.rowAct, i);
    }
    g.SetClip(&old);

    if (rows.empty()) {
        text(g, L"немає даних", RectF(r.X, r.Y + headH, r.Width, rowH * 2), Scf(13), col::muted, 0, 1);
    }
    // Тонка смуга прокручування
    if (maxScroll > 0) {
        const float trackH = r.Height - headH - Scf(8);
        const float thumbH = (std::max)(Scf(24), trackH * visible / rows.size());
        const float ty = r.Y + headH + Scf(4) + (trackH - thumbH) * scroll / maxScroll;
        fill(g, RectF(r.X + r.Width - Scf(7), ty, Scf(4), thumbH), Scf(2), Color(120, 107, 118, 137));
    }
    return maxScroll;
}

}  // namespace ui
