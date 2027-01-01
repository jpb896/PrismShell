#pragma once
// WordPad-style ruler: inch scale, indent markers and tab stops, bound to a RichEdit.
#include <windows.h>
#include <windowsx.h>
#include <richedit.h>
#include <algorithm>
#include "../common/os_era.h"

namespace Ruler {

inline const wchar_t* const ClassName = L"PrismRulerClass";

enum class Drag { None, First, Hanging, Left, Right, Tab };

inline HWND hwnd = nullptr;
inline HWND* rich = nullptr;
inline ShellEra era = ShellEra::Win7;
inline bool pageView = true;
inline int pageX = 0, pageW = 0, originX = 0, textW = 576, inch = 96;

// Current paragraph, in twips
inline LONG first = 0, left = 0, right = 0;
inline LONG tabs[MAX_TAB_STOPS] = {};
inline int tabCount = 0;

inline Drag drag = Drag::None;
inline int dragTab = -1;
inline bool dragTabOff = false;
inline LONG dragFirst = 0, dragLeft = 0;

inline int ToPx(LONG twips) { return MulDiv(twips, inch, 1440); }
inline LONG Snap(int px) {                       // nearest 1/8 inch, in twips
    LONG t = MulDiv(px, 1440, inch);
    return (t >= 0 ? (t + 90) / 180 : (t - 90) / 180) * 180;
}

inline COLORREF DeskColor(ShellEra e, int pct) {
    if (e == ShellEra::Win7) return RGB(197 + 18 * pct / 100, 207 + 17 * pct / 100, 224 + 14 * pct / 100);
    if (e >= ShellEra::Win8) return RGB(232, 232, 232);
    return GetSysColor(COLOR_BTNFACE);
}

inline void Redraw() { if (hwnd) InvalidateRect(hwnd, nullptr, FALSE); }

// Read the indents and tabs of the paragraph at the caret
inline void Sync() {
    if (!rich || !*rich || drag != Drag::None) return;
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    SendMessageW(*rich, EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
    first = pf.dxStartIndent;
    left = pf.dxStartIndent + pf.dxOffset;
    right = pf.dxRightIndent;
    tabCount = std::clamp<int>(pf.cTabCount, 0, MAX_TAB_STOPS);
    for (int i = 0; i < tabCount; ++i) tabs[i] = pf.rgxTabs[i] & 0x00FFFFFF;
    Redraw();
}

inline void SetGeometry(bool page, int px, int pw, int origin, int text, int pxPerInch) {
    pageView = page;
    pageX = px; pageW = pw; originX = origin; textW = text; inch = std::max(24, pxPerInch);
    Sync();
    Redraw();
}

inline void ApplyIndents() {
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_STARTINDENT | PFM_OFFSET | PFM_RIGHTINDENT;
    pf.dxStartIndent = first;
    pf.dxOffset = left - first;
    pf.dxRightIndent = right;
    SendMessageW(*rich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
}

inline void ApplyTabs() {
    std::sort(tabs, tabs + tabCount);
    tabCount = static_cast<int>(std::unique(tabs, tabs + tabCount) - tabs);
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_TABSTOPS;
    pf.cTabCount = static_cast<SHORT>(tabCount);
    for (int i = 0; i < tabCount; ++i) pf.rgxTabs[i] = tabs[i];
    SendMessageW(*rich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
}

// Pentagon marker with its tip at (x, tipY); dir = +1 points down, -1 points up
inline void Marker(HDC dc, int x, int tipY, int dir) {
    POINT p[5] = { { x, tipY }, { x - 4, tipY - 4 * dir }, { x - 4, tipY - 7 * dir },
                   { x + 4, tipY - 7 * dir }, { x + 4, tipY - 4 * dir } };
    Polygon(dc, p, 5);
}

inline void Paint(HDC dc, const RECT& rc) {
    HBRUSH bg = CreateSolidBrush(DeskColor(era, 0));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    const int top = 4, bottom = 18, midY = 11;
    int textR = originX + textW;
    RECT strip{ pageView ? pageX : 0, top, pageView ? pageX + pageW : rc.right, bottom };
    HBRUSH margin = CreateSolidBrush(RGB(230, 233, 240));
    FillRect(dc, &strip, margin);
    DeleteObject(margin);
    RECT live{ originX, top, std::min<int>(textR, strip.right), bottom };
    FillRect(dc, &live, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));

    HFONT font = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(30, 55, 90));
    HBRUSH ink = CreateSolidBrush(RGB(40, 60, 95));

    // Eighth-inch ticks, numbered outwards from the left margin
    int from = -(originX - strip.left) * 8 / inch;
    int to = (strip.right - originX) * 8 / inch;
    for (int i = from; i <= to; ++i) {
        int x = originX + i * inch / 8;
        if (x <= strip.left + 2 || x >= strip.right - 2 || i == 0) continue;
        if (i % 8 == 0) {
            wchar_t num[8];
            wsprintfW(num, L"%d", std::abs(i / 8));
            RECT t{ x - 10, top, x + 10, bottom };
            DrawTextW(dc, num, -1, &t, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            int h = (i % 4 == 0) ? 3 : 1;
            RECT t{ x, midY - h, x + (h > 1 ? 1 : 2), midY + h };
            FillRect(dc, &t, ink);
        }
    }

    // Default tab stops: faint ticks every half inch past the last custom stop
    HBRUSH faint = CreateSolidBrush(RGB(140, 152, 172));
    int lastTab = tabCount ? ToPx(tabs[tabCount - 1]) : 0;
    for (int x = inch / 2; x < textW; x += inch / 2) {
        if (x <= lastTab) continue;
        RECT t{ originX + x, bottom + 2, originX + x + 1, bottom + 5 };
        FillRect(dc, &t, faint);
    }
    DeleteObject(faint);

    // Custom tab stops (left-tab "L")
    for (int i = 0; i < tabCount; ++i) {
        if (drag == Drag::Tab && dragTabOff && i == dragTab) continue;
        int x = originX + ToPx(tabs[i]);
        RECT v{ x, midY - 3, x + 2, midY + 5 }, h{ x, midY + 3, x + 7, midY + 5 };
        FillRect(dc, &v, ink);
        FillRect(dc, &h, ink);
    }
    DeleteObject(ink);

    HPEN pen = CreatePen(PS_SOLID, 1, RGB(68, 90, 122));
    HBRUSH face = CreateSolidBrush(RGB(232, 237, 245));
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, face);
    Marker(dc, originX + ToPx(first), 9, 1);                 // first-line indent
    Marker(dc, originX + ToPx(left), 11, -1);                // hanging indent
    Rectangle(dc, originX + ToPx(left) - 4, 18, originX + ToPx(left) + 5, 24);   // left indent
    Marker(dc, textR - ToPx(right), 14, -1);                 // right indent
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldFont);
    DeleteObject(face);
    DeleteObject(pen);
    DeleteObject(font);
}

inline Drag HitTest(int x, int y, int* tab) {
    auto hit = [&](int m) { return std::abs(x - m) <= 5; };
    int fx = originX + ToPx(first), lx = originX + ToPx(left), rx = originX + textW - ToPx(right);
    if (hit(fx) && y < 11) return Drag::First;
    if (hit(lx) && y >= 18) return Drag::Left;
    if (hit(lx) && y >= 11) return Drag::Hanging;
    if (hit(rx) && y >= 9) return Drag::Right;
    for (int i = 0; i < tabCount; ++i) {
        int tx = originX + ToPx(tabs[i]);
        if (x >= tx - 3 && x <= tx + 8) { *tab = i; return Drag::Tab; }
    }
    return Drag::None;
}

inline void DragTo(int x, int y) {
    const LONG width = Snap(textW), minLine = 360;
    LONG pos = Snap(x - originX);
    switch (drag) {
    case Drag::First:
        first = std::clamp<LONG>(pos, 0, std::max<LONG>(0, width - right - minLine));
        break;
    case Drag::Hanging:
        left = std::clamp<LONG>(pos, 0, std::max<LONG>(0, width - right - minLine));
        break;
    case Drag::Left: {                       // moves both, keeping their distance
        LONG d = std::clamp<LONG>(pos, 0, std::max<LONG>(0, width - right - minLine)) - dragLeft;
        d = std::max<LONG>(d, -std::min(dragFirst, dragLeft));
        left = dragLeft + d;
        first = dragFirst + d;
        break;
    }
    case Drag::Right:
        right = std::clamp<LONG>(Snap(originX + textW - x), 0, std::max<LONG>(0, width - std::max(first, left) - minLine));
        break;
    case Drag::Tab:
        tabs[dragTab] = std::clamp<LONG>(pos, 180, width);
        dragTabOff = y < -8 || y > 34;       // pulled off the ruler: delete on release
        Redraw();
        return;                              // applied on release, so the order stays put
    default:
        return;
    }
    ApplyIndents();
    Redraw();
}

inline LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(h, &ps);
        RECT rc{};
        GetClientRect(h, &rc);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        Paint(mem, rc);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
        Sync();
        drag = HitTest(x, y, &dragTab);
        dragTabOff = false;
        if (drag == Drag::None) {            // click on the scale: new tab stop
            if (x <= originX || x >= originX + textW || tabCount >= MAX_TAB_STOPS) return 0;
            dragTab = tabCount;
            tabs[tabCount++] = Snap(x - originX);
            drag = Drag::Tab;
            Redraw();
        }
        dragFirst = first;
        dragLeft = left;
        SetCapture(h);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (drag != Drag::None) DragTo(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    case WM_LBUTTONUP:
        if (drag != Drag::None) {
            if (drag == Drag::Tab) {
                if (dragTabOff) tabs[dragTab] = tabs[--tabCount];
                ApplyTabs();
            }
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (drag != Drag::None) {
            drag = Drag::None;
            Sync();
            SetFocus(*rich);
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wParam, lParam);
}

inline void Register(HINSTANCE inst, HWND* richEdit) {
    rich = richEdit;
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
        if (m == WM_NCCREATE) hwnd = h;
        return WndProc(h, m, w, l);
    };
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ClassName;
    RegisterClassExW(&wc);
}

} // namespace Ruler
