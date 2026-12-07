// form_dialog.cpp — модальна форма в сучасному стилі: підписи, поля в
// заокруглених рамках, кнопки «OK» і «Скасувати», намальовані через GDI+.
#include "form_dialog.h"

#include <windowsx.h>

#include "ui.h"

using namespace Gdiplus;

namespace {

struct FormState {
    std::vector<HWND> edits;
    std::vector<RectF> boxes;
    std::vector<std::wstring> labels;
    std::wstring note;
    std::vector<FormField>* fields = nullptr;
    RectF okRect, cancelRect;
    HitList hits;
    HoverState hover;
    bool done = false;
    bool ok = false;
};
FormState* g_form = nullptr;
HFONT g_formFont = nullptr;
HBRUSH g_formWhite = nullptr;

void accept() {
    for (std::size_t i = 0; i < g_form->edits.size(); ++i) {
        wchar_t buf[256];
        GetWindowTextW(g_form->edits[i], buf, 256);
        (*g_form->fields)[i].value = buf;
    }
    g_form->ok = true;
    g_form->done = true;
}

void paintForm(Graphics& g, int w, int h) {
    FormState& f = *g_form;
    f.hits.clear();
    SolidBrush bg(col::card);
    g.FillRectangle(&bg, 0, 0, w, h);
    const float pad = Scf(20);
    if (!f.note.empty()) {
        RectF nr(pad, Scf(16), w - 2 * pad, Scf(40));
        SolidBrush nb(col::accentSoft);
        g.FillRectangle(&nb, nr);
        ui::text(g, f.note, RectF(nr.X + Scf(12), nr.Y, nr.Width - Scf(24), nr.Height), Scf(12.5f),
                 col::accent, 0, 0, true);
    }
    const HWND focus = GetFocus();
    for (std::size_t i = 0; i < f.boxes.size(); ++i) {
        const RectF& b = f.boxes[i];
        ui::text(g, f.labels[i], RectF(pad, b.Y, b.X - pad - Scf(12), b.Height), Scf(13.5f), col::text);
        GraphicsPath p;
        const float d = Scf(12);
        p.AddArc(b.X, b.Y, d, d, 180, 90);
        p.AddArc(b.GetRight() - d, b.Y, d, d, 270, 90);
        p.AddArc(b.GetRight() - d, b.GetBottom() - d, d, d, 0, 90);
        p.AddArc(b.X, b.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
        const bool fo = focus == f.edits[i];
        Pen pen(fo ? col::accent : col::border, fo ? Scf(1.6f) : Scf(1));
        g.DrawPath(&pen, &p);
    }
    ui::button(g, f.hits, f.hover, f.cancelRect, L"Скасувати", BtnStyle::Secondary, Act::Del);
    ui::button(g, f.hits, f.hover, f.okRect, L"OK", BtnStyle::Primary, Act::Run);
}

LRESULT CALLBACK FormProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
            HGDIOBJ old = SelectObject(mem, bmp);
            {
                Graphics g(mem);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                if (g_form) paintForm(g, rc.right, rc.bottom);
            }
            BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetTextColor(dc, RGB(27, 42, 65));
            SetBkColor(dc, RGB(255, 255, 255));
            return reinterpret_cast<LRESULT>(g_formWhite);
        }
        case WM_MOUSEMOVE:
            if (g_form) {
                const Hit* h = g_form->hits.at(static_cast<float>(GET_X_LPARAM(lp)),
                                               static_cast<float>(GET_Y_LPARAM(lp)));
                HoverState nh;
                if (h) nh = {h->act, h->data};
                if (nh.act != g_form->hover.act) {
                    g_form->hover = nh;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        case WM_SETCURSOR:
            if (g_form && g_form->hover.act != Act::None && LOWORD(lp) == HTCLIENT) {
                SetCursor(LoadCursor(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN:
            if (g_form) {
                const Hit* h = g_form->hits.at(static_cast<float>(GET_X_LPARAM(lp)),
                                               static_cast<float>(GET_Y_LPARAM(lp)));
                if (h && h->act == Act::Run) accept();
                if (h && h->act == Act::Del) g_form->done = true;
            }
            return 0;
        case WM_COMMAND:
            if (!g_form) break;
            if (LOWORD(wp) == IDOK) { accept(); return 0; }       // Enter
            if (LOWORD(wp) == IDCANCEL) { g_form->done = true; return 0; }  // Esc
            if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_CLOSE:
            if (g_form) g_form->done = true;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

bool runForm(HWND owner, const std::wstring& title, std::vector<FormField>& fields,
             const std::wstring& note) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = FormProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = L"SchedFormWnd";
        RegisterClassW(&wc);
        registered = true;
    }
    if (!g_formFont) {
        g_formFont = CreateFontW(-MulDiv(10, g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                 DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_formWhite = CreateSolidBrush(RGB(255, 255, 255));
    }

    const int pad = Sc(20), labelW = Sc(270), editW = Sc(120), rowH = Sc(42);
    const int noteH = note.empty() ? 0 : Sc(52);
    const int clientW = pad * 2 + labelW + editW;
    const int clientH = Sc(16) + noteH + static_cast<int>(fields.size()) * rowH + Sc(16) + Sc(36) + pad;
    RECT rc{0, 0, clientW, clientH};
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);
    RECT own;
    GetWindowRect(owner, &own);
    const int w = rc.right - rc.left, h = rc.bottom - rc.top;
    const int x = own.left + (own.right - own.left - w) / 2;
    const int y = own.top + (own.bottom - own.top - h) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"SchedFormWnd", title.c_str(), style, x, y,
                                w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    FormState st;
    st.fields = &fields;
    st.note = note;
    g_form = &st;

    int yy = Sc(16) + noteH;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        RectF box(static_cast<float>(pad + labelW), static_cast<float>(yy), static_cast<float>(editW),
                  static_cast<float>(Sc(32)));
        st.boxes.push_back(box);
        st.labels.push_back(fields[i].label);
        const int fh = Sc(19);
        HWND e = CreateWindowExW(0, L"EDIT", fields[i].value.c_str(),
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                 pad + labelW + Sc(10), yy + (Sc(32) - fh) / 2, editW - Sc(20), fh, hwnd,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(100 + i)),
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(e, WM_SETFONT, reinterpret_cast<WPARAM>(g_formFont), TRUE);
        st.edits.push_back(e);
        yy += rowH;
    }
    yy += Sc(16);
    st.okRect = RectF(static_cast<float>(clientW - pad - Sc(120)), static_cast<float>(yy),
                      static_cast<float>(Sc(120)), static_cast<float>(Sc(36)));
    st.cancelRect = RectF(static_cast<float>(clientW - pad - Sc(250)), static_cast<float>(yy),
                          static_cast<float>(Sc(120)), static_cast<float>(Sc(36)));

    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    if (!st.edits.empty()) {
        SetFocus(st.edits[0]);
        SendMessageW(st.edits[0], EM_SETSEL, 0, -1);
    }

    // Власний цикл повідомлень, поки форму не закрито (модальність).
    MSG msg;
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    DestroyWindow(hwnd);
    SetForegroundWindow(owner);
    g_form = nullptr;
    return st.ok;
}
