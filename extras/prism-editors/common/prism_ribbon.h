#pragma once
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <vector>
#include <string>
#include "os_era.h"

struct RibbonBtn {
    int cmdId;
    std::wstring label;
    std::wstring group;
    RECT rc{};
    bool isToggle = false;
    bool active = false;
};

class PrismRibbon {
public:
    HWND hwnd = nullptr;
    HWND parent = nullptr;
    ShellEra era = ShellEra::Win7;
    int activeTab = 0; // 0 = Home, 1 = View
    int hoverIdx = -1;
    std::vector<RibbonBtn> buttons;
    HFONT hFont = nullptr;
    HFONT hBold = nullptr;
    HFONT hSmall = nullptr;

    ~PrismRibbon() {
        DestroyResources();
    }

    void DestroyResources() {
        if (hFont) { DeleteObject(hFont); hFont = nullptr; }
        if (hBold) { DeleteObject(hBold); hBold = nullptr; }
        if (hSmall) { DeleteObject(hSmall); hSmall = nullptr; }
    }

    void Create(HWND hParent, HINSTANCE hInst, ShellEra initialEra) {
        DestroyResources();
        parent = hParent;
        era = initialEra;
        hFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        hBold = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        hSmall = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

        WNDCLASSEXW wc{ sizeof(wc) };
        wc.lpfnWndProc = StaticWndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"PrismRibbonBarClass";
        RegisterClassExW(&wc);

        hwnd = CreateWindowExW(0, wc.lpszClassName, nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                               0, 0, 0, 118, hParent, reinterpret_cast<HMENU>(90), hInst, this);
        RebuildButtons();
    }

    void SetEra(ShellEra newEra) {
        era = newEra;
        if (hwnd) InvalidateRect(hwnd, nullptr, TRUE);
    }

    void RebuildButtons() {
        buttons.clear();
        if (activeTab == 0) {
            buttons.push_back({ 204, L"Paste",   L"Clipboard" });
            buttons.push_back({ 202, L"Cut",     L"Clipboard" });
            buttons.push_back({ 203, L"Copy",    L"Clipboard" });
            buttons.push_back({ 301, L"Bold",    L"Font", {}, true });
            buttons.push_back({ 302, L"Italic",  L"Font", {}, true });
            buttons.push_back({ 303, L"Under",   L"Font", {}, true });
            buttons.push_back({ 304, L"Color",   L"Font" });
            buttons.push_back({ 401, L"Left",    L"Paragraph" });
            buttons.push_back({ 402, L"Center",  L"Paragraph" });
            buttons.push_back({ 403, L"Right",   L"Paragraph" });
            buttons.push_back({ 404, L"Bullets", L"Paragraph" });
            buttons.push_back({ 102, L"Open",    L"File" });
            buttons.push_back({ 103, L"Save",    L"File" });
        } else {
            buttons.push_back({ 650, L"Zoom In",  L"Zoom" });
            buttons.push_back({ 651, L"Zoom Out", L"Zoom" });
            buttons.push_back({ 652, L"100%",     L"Zoom" });
            buttons.push_back({ 603, L"Win 7",    L"Era Style" });
            buttons.push_back({ 604, L"Win 8",    L"Era Style" });
            buttons.push_back({ 605, L"Win 10",   L"Era Style" });
            buttons.push_back({ 601, L"Win XP",   L"Era Style" });
        }
        Layout();
        if (hwnd) InvalidateRect(hwnd, nullptr, TRUE);
    }

    void Layout() {
        if (!hwnd) return;
        int x = 14;
        std::wstring lastGroup;
        for (size_t i = 0; i < buttons.size(); ++i) {
            if (!lastGroup.empty() && buttons[i].group != lastGroup) x += 14;
            lastGroup = buttons[i].group;
            int w = std::max<int>(48, static_cast<int>(buttons[i].label.size() * 7 + 18));
            buttons[i].rc = { x, 34, x + w, 92 };
            x += w + 4;
        }
    }

    void Paint(HDC hdc) {
        RECT rc{};
        GetClientRect(hwnd, &rc);

        COLORREF stripBg, bodyBg, borderCol, tabActiveBg, accentCol, textCol, mutedCol;
        if (era == ShellEra::Win7) {
            stripBg = RGB(217, 228, 241);
            bodyBg = RGB(241, 245, 251);
            borderCol = RGB(182, 196, 214);
            tabActiveBg = RGB(241, 245, 251);
            accentCol = RGB(41, 108, 186);
            textCol = RGB(30, 57, 91);
            mutedCol = RGB(92, 114, 144);
        } else if (era == ShellEra::Win8) {
            stripBg = RGB(245, 246, 247);
            bodyBg = RGB(255, 255, 255);
            borderCol = RGB(218, 220, 224);
            tabActiveBg = RGB(255, 255, 255);
            accentCol = RGB(0, 120, 215);
            textCol = RGB(32, 32, 32);
            mutedCol = RGB(110, 110, 110);
        } else {
            stripBg = RGB(243, 243, 243);
            bodyBg = RGB(255, 255, 255);
            borderCol = RGB(224, 224, 224);
            tabActiveBg = RGB(255, 255, 255);
            accentCol = RGB(0, 103, 192);
            textCol = RGB(24, 24, 24);
            mutedCol = RGB(105, 105, 105);
        }

        HBRUSH hStrip = CreateSolidBrush(stripBg);
        HBRUSH hBody = CreateSolidBrush(bodyBg);
        HBRUSH hAccent = CreateSolidBrush(accentCol);
        HPEN hBorder = CreatePen(PS_SOLID, 1, borderCol);

        RECT topBar = { 0, 0, rc.right, 26 };
        RECT bodyBar = { 0, 26, rc.right, rc.bottom };
        FillRect(hdc, &topBar, hStrip);
        FillRect(hdc, &bodyBar, hBody);

        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ oldFont = SelectObject(hdc, hFont ? hFont : GetStockObject(DEFAULT_GUI_FONT));

        RECT fileRc = { 6, 2, 56, 26 };
        FillRect(hdc, &fileRc, hAccent);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextW(hdc, L"File", -1, &fileRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        const wchar_t* tabs[2] = { L"Home", L"View" };
        for (int t = 0; t < 2; ++t) {
            RECT trc = { 62 + t * 64, 2, 122 + t * 64, 26 };
            if (activeTab == t) {
                HBRUSH hAct = CreateSolidBrush(tabActiveBg);
                FillRect(hdc, &trc, hAct);
                DeleteObject(hAct);
                if (era == ShellEra::Win10) {
                    RECT uline = { trc.left + 8, trc.bottom - 3, trc.right - 8, trc.bottom };
                    FillRect(hdc, &uline, hAccent);
                }
            }
            SetTextColor(hdc, textCol);
            DrawTextW(hdc, tabs[t], -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        HGDIOBJ oldPen = SelectObject(hdc, hBorder);
        MoveToEx(hdc, 0, rc.bottom - 1, nullptr);
        LineTo(hdc, rc.right, rc.bottom - 1);

        std::wstring curGroup;
        int groupStartX = 14;
        for (size_t i = 0; i < buttons.size(); ++i) {
            const auto& b = buttons[i];
            if (!curGroup.empty() && b.group != curGroup) {
                SelectObject(hdc, hSmall ? hSmall : GetStockObject(DEFAULT_GUI_FONT));
                SetTextColor(hdc, mutedCol);
                RECT grc = { groupStartX, 94, buttons[i - 1].rc.right, 114 };
                DrawTextW(hdc, curGroup.c_str(), -1, &grc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc, hBorder);
                int divX = buttons[i - 1].rc.right + 7;
                MoveToEx(hdc, divX, 32, nullptr);
                LineTo(hdc, divX, 110);
                groupStartX = b.rc.left;
            }
            curGroup = b.group;

            if (static_cast<int>(i) == hoverIdx || b.active) {
                HBRUSH hHov = CreateSolidBrush(era == ShellEra::Win7 ? RGB(255, 236, 181) : RGB(229, 241, 251));
                FillRect(hdc, &b.rc, hHov);
                DeleteObject(hHov);
                FrameRect(hdc, &b.rc, hAccent);
            }

            SelectObject(hdc, (b.label == L"Bold" && hBold) ? hBold : (hFont ? hFont : GetStockObject(DEFAULT_GUI_FONT)));
            SetTextColor(hdc, textCol);
            RECT tr = b.rc;
            DrawTextW(hdc, b.label.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        if (!curGroup.empty() && !buttons.empty()) {
            SelectObject(hdc, hSmall ? hSmall : GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(hdc, mutedCol);
            RECT grc = { groupStartX, 94, buttons.back().rc.right, 114 };
            DrawTextW(hdc, curGroup.c_str(), -1, &grc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldFont);
        DeleteObject(hBorder);
        DeleteObject(hAccent);
        DeleteObject(hBody);
        DeleteObject(hStrip);
    }

    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        PrismRibbon* self = reinterpret_cast<PrismRibbon*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = static_cast<PrismRibbon*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

        switch (msg) {
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC hdc = BeginPaint(hwnd, &ps);
                self->Paint(hdc);
                EndPaint(hwnd, &ps);
                return 0;
            }
            case WM_MOUSEMOVE: {
                POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
                int newHover = -1;
                for (size_t i = 0; i < self->buttons.size(); ++i) {
                    if (PtInRect(&self->buttons[i].rc, pt)) { newHover = static_cast<int>(i); break; }
                }
                if (newHover != self->hoverIdx) {
                    self->hoverIdx = newHover;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            case WM_LBUTTONDOWN: {
                POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
                if (pt.y < 26) {
                    if (pt.x >= 6 && pt.x <= 56) {
                        HMENU hFile = CreatePopupMenu();
                        AppendMenuW(hFile, MF_STRING, 101, L"&New\tCtrl+N");
                        AppendMenuW(hFile, MF_STRING, 102, L"&Open...\tCtrl+O");
                        AppendMenuW(hFile, MF_STRING, 103, L"&Save\tCtrl+S");
                        AppendMenuW(hFile, MF_STRING, 104, L"Save &As...");
                        AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
                        AppendMenuW(hFile, MF_STRING, 701, L"&About Writer++");
                        AppendMenuW(hFile, MF_STRING, 106, L"E&xit");
                        RECT wr{};
                        GetWindowRect(hwnd, &wr);
                        TrackPopupMenu(hFile, TPM_LEFTALIGN | TPM_TOPALIGN, wr.left + 6, wr.top + 26, 0, self->parent, nullptr);
                        DestroyMenu(hFile);
                    } else if (pt.x >= 62 && pt.x <= 122) {
                        self->activeTab = 0;
                        self->RebuildButtons();
                    } else if (pt.x >= 126 && pt.x <= 186) {
                        self->activeTab = 1;
                        self->RebuildButtons();
                    }
                    return 0;
                }
                for (auto& b : self->buttons) {
                    if (PtInRect(&b.rc, pt)) {
                        if (b.isToggle) b.active = !b.active;
                        SendMessageW(self->parent, WM_COMMAND, MAKEWPARAM(b.cmdId, 0), 0);
                        InvalidateRect(hwnd, nullptr, FALSE);
                        break;
                    }
                }
                return 0;
            }
            case WM_DESTROY:
                self->DestroyResources();
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
};
