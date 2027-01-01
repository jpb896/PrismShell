#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <richedit.h>
#include <dwmapi.h>
#include <algorithm>
#include <string>
#include <vector>
#include "../common/os_era.h"
#include "../common/file_io.h"
#include "../common/prism_ribbon.h"
#include "../common/native_ribbon.h"
#include "ruler.h"
#include "../common/app_icons.h"

enum WpCmd {
    ID_WP_NEW = 101, ID_WP_OPEN, ID_WP_SAVE, ID_WP_SAVEAS, ID_WP_PRINT, ID_WP_EXIT,
    ID_WP_UNDO = 201, ID_WP_CUT, ID_WP_COPY, ID_WP_PASTE,
    ID_WP_BOLD = 301, ID_WP_ITALIC, ID_WP_UNDERLINE, ID_WP_COLOR,
    ID_WP_ALIGN_L = 401, ID_WP_ALIGN_C, ID_WP_ALIGN_R, ID_WP_BULLET,
    ID_WP_INDENT_DEC, ID_WP_INDENT_INC, ID_WP_LINESPACING, ID_WP_JUSTIFY,
    ID_WP_REDO = 205, ID_WP_SELECTALL = 432,
    ID_WP_FONT_COMBO = 501, ID_WP_SIZE_COMBO, ID_WP_ZOOM_SLIDER,
    ID_WP_ERA_2000 = 600, ID_WP_ERA_XP, ID_WP_ERA_VISTA, ID_WP_ERA_7, ID_WP_ERA_8, ID_WP_ERA_10,
    ID_WP_ZOOM_IN = 650, ID_WP_ZOOM_OUT, ID_WP_ZOOM_100,
    ID_WP_ABOUT = 701
};

static HMENU g_hClassicMenu;
static PrismRibbon g_ribbon;
static NativeRibbonHost g_nativeRibbon;
static ShellEra g_era;
static HWND g_hwndMain, g_hwndRebar, g_hwndStdBar, g_hwndFmtBar, g_hwndFontCombo, g_hwndSizeCombo, g_hwndRuler, g_hwndRich, g_hwndStatus, g_hwndZoom;
static HFONT g_hUiFont;
static HBRUSH g_hDeskBrush;
static HIMAGELIST g_hStdIml;
static HWND g_hwndScroll;          // page view's scroll bar, at the window edge
static RECT g_page{};              // the white sheet, in client coordinates (page view)
static int g_deskTop = 0;
static bool g_richHasOwnScroll = true;
static std::wstring g_filePath;
static bool g_dirty = false;
static int g_zoomPct = 100;
static COLORREF g_curColor = RGB(0, 0, 0);
static COLORREF g_customColors[16] = {};

void UpdateWpTitle() {
    size_t sep = g_filePath.find_last_of(L"\\/");
    std::wstring name = g_filePath.empty()
        ? L"Document"
        : (sep == std::wstring::npos ? g_filePath : g_filePath.substr(sep + 1));
    std::wstring title = (g_dirty ? L"*" : L"") + name + L" - Writer++";
    SetWindowTextW(g_hwndMain, title.c_str());
}

void UpdateWordCount() {
    if (!g_hwndStatus || !g_hwndRich) return;
    int len = GetWindowTextLengthW(g_hwndRich);
    std::wstring txt(len + 1, L'\0');
    GetWindowTextW(g_hwndRich, txt.data(), len + 1);
    txt.resize(len);

    int words = 0;
    bool inWord = false;
    for (wchar_t ch : txt) {
        if (ch == L' ' || ch == L'\r' || ch == L'\n' || ch == L'\t') inWord = false;
        else if (!inWord) { inWord = true; ++words; }
    }
    wchar_t buf[160];
    wsprintfW(buf, L"  Words: %d   |   Characters: %d   |   Era: %s", words, len, EraName(g_era));
    SendMessageW(g_hwndStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(buf));

    if (g_era >= ShellEra::Win7) {
        wchar_t zbuf[32];
        wsprintfW(zbuf, L"  %d%%", g_zoomPct);
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(zbuf));
    }
}

void ResizeWpLayout();

bool PageView() { return g_era >= ShellEra::Win7; }

void ApplyZoomPct(int pct) {
    g_zoomPct = std::clamp(pct, 50, 250);
    SendMessageW(g_hwndRich, EM_SETZOOM, static_cast<WPARAM>(g_zoomPct), 100);
    if (g_hwndZoom) SendMessageW(g_hwndZoom, TBM_SETPOS, TRUE, static_cast<LPARAM>(g_zoomPct));
    ResizeWpLayout();
    UpdateWordCount();
}

void ToggleCharFormat(DWORD mask, DWORD effect) {
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = mask;
    SendMessageW(g_hwndRich, EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    cf.dwEffects ^= effect;
    SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
}

void ApplyFontName(const wchar_t* face) {
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE;
    wcscpy_s(cf.szFaceName, face);
    SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    SetFocus(g_hwndRich);
}

void ApplyFontSizePt(int pt) {
    if (pt <= 0) return;
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SIZE;
    cf.yHeight = pt * 20;
    SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    SetFocus(g_hwndRich);
}

void PickTextColor() {
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hwndMain;
    cc.rgbResult = g_curColor;
    cc.lpCustColors = g_customColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        g_curColor = cc.rgbResult;
        CHARFORMAT2W cf{};
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR;
        cf.crTextColor = g_curColor;
        SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    }
    SetFocus(g_hwndRich);
}

void SetParaAlign(WORD align) {
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_ALIGNMENT;
    pf.wAlignment = align;
    SendMessageW(g_hwndRich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
}

void ToggleBullets() {
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_NUMBERING;
    SendMessageW(g_hwndRich, EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
    pf.wNumbering = (pf.wNumbering == PFN_BULLET) ? 0 : PFN_BULLET;
    SendMessageW(g_hwndRich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
}

void ChangeIndent(LONG twips) {
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    SendMessageW(g_hwndRich, EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
    LONG start = std::max<LONG>(0, pf.dxStartIndent + twips);
    pf.dwMask = PFM_STARTINDENT;
    pf.dxStartIndent = start;
    SendMessageW(g_hwndRich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
    Ruler::Sync();
}

void LineSpacingMenu() {
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    SendMessageW(g_hwndRich, EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
    const LONG spacing[] = { 20, 23, 30, 40 };   // twentieths of a line
    const wchar_t* names[] = { L"1.0", L"1.15", L"1.5", L"2.0" };
    HMENU menu = CreatePopupMenu();
    for (int i = 0; i < 4; ++i)
        AppendMenuW(menu, MF_STRING | (pf.bLineSpacingRule == 5 && pf.dyLineSpacing == spacing[i] ? MF_CHECKED : 0), i + 1, names[i]);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (pf.dySpaceAfter ? MF_CHECKED : 0), 10, L"Add 10pt space after paragraphs");
    POINT pt{};
    GetCursorPos(&pt);
    int pick = TrackPopupMenu(menu, TPM_RETURNCMD, pt.x, pt.y, 0, g_hwndMain, nullptr);
    DestroyMenu(menu);
    if (pick >= 1 && pick <= 4) {
        pf.dwMask = PFM_LINESPACING;
        pf.bLineSpacingRule = 5;
        pf.dyLineSpacing = spacing[pick - 1];
    } else if (pick == 10) {
        pf.dwMask = PFM_SPACEAFTER;
        pf.dySpaceAfter = pf.dySpaceAfter ? 0 : 200;
    } else {
        return;
    }
    SendMessageW(g_hwndRich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
}

DWORD CALLBACK StreamInCb(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    DWORD read = 0;
    BOOL ok = ReadFile(reinterpret_cast<HANDLE>(dwCookie), pbBuff, static_cast<DWORD>(cb), &read, nullptr);
    *pcb = static_cast<LONG>(read);
    return ok ? 0 : 1;
}

DWORD CALLBACK StreamOutCb(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    DWORD written = 0;
    BOOL ok = WriteFile(reinterpret_cast<HANDLE>(dwCookie), pbBuff, static_cast<DWORD>(cb), &written, nullptr);
    *pcb = static_cast<LONG>(written);
    return ok ? 0 : 1;
}

void OpenRichFile(const std::wstring& path) {
    bool isRtf = (path.size() >= 4 && _wcsicmp(path.c_str() + path.size() - 4, L".rtf") == 0);
    if (isRtf) {
        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            EDITSTREAM es{ reinterpret_cast<DWORD_PTR>(hFile), 0, StreamInCb };
            SendMessageW(g_hwndRich, EM_STREAMIN, SF_RTF, reinterpret_cast<LPARAM>(&es));
            CloseHandle(hFile);
        }
    }
    else {
        LoadedDocument doc = LoadTextFile(path);
        SetWindowTextW(g_hwndRich, doc.text.c_str());
    }
    g_filePath = path;
    g_dirty = false;
    UpdateWpTitle();
    UpdateWordCount();
}

void SaveRichFile(bool saveAs) {
    if (saveAs || g_filePath.empty()) {
        wchar_t file[MAX_PATH] = L"Document.rtf";
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_hwndMain;
        ofn.lpstrFilter = L"Rich Text Format (*.rtf)\0*.rtf\0Plain Text (*.txt)\0*.txt\0";
        ofn.lpstrFile = file;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = L"rtf";
        ofn.Flags = OFN_OVERWRITEPROMPT;
        if (!GetSaveFileNameW(&ofn)) return;
        g_filePath = file;
    }
    bool isRtf = (g_filePath.size() >= 4 && _wcsicmp(g_filePath.c_str() + g_filePath.size() - 4, L".rtf") == 0);
    HANDLE hFile = CreateFileW(g_filePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        EDITSTREAM es{ reinterpret_cast<DWORD_PTR>(hFile), 0, StreamOutCb };
        SendMessageW(g_hwndRich, EM_STREAMOUT, isRtf ? SF_RTF : (SF_TEXT | SF_UNICODE), reinterpret_cast<LPARAM>(&es));
        CloseHandle(hFile);
        g_dirty = false;
        UpdateWpTitle();
    }
}

HIMAGELIST CreateWriterToolbarImageList() {
    HIMAGELIST himl = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 5, 1);
    if (!himl) return nullptr;
    const COLORREF colors[5] = {
        RGB(70, 130, 180),
        RGB(218, 165, 32),
        RGB(46, 139, 87),
        RGB(100, 100, 110),
        RGB(120, 90, 180)
    };
    HDC hdcScreen = GetDC(nullptr);
    for (int i = 0; i < 5; ++i) {
        HDC hdcMem = CreateCompatibleDC(hdcScreen);
        HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, 16, 16);
        HBITMAP hbmMask = CreateBitmap(16, 16, 1, 1, nullptr);
        HGDIOBJ oldBm = SelectObject(hdcMem, hbm);
        RECT r{ 0, 0, 16, 16 };
        HBRUSH br = CreateSolidBrush(colors[i]);
        FillRect(hdcMem, &r, br);
        DeleteObject(br);
        SelectObject(hdcMem, oldBm);
        DeleteDC(hdcMem);
        ImageList_Add(himl, hbm, hbmMask);
        DeleteObject(hbm);
        DeleteObject(hbmMask);
    }
    ReleaseDC(nullptr, hdcScreen);
    return himl;
}

// ---- default formatting ------------------------------------------------------

const wchar_t* DefaultFace() { return g_era <= ShellEra::WinXP ? L"Times New Roman" : L"Calibri"; }

// An empty RichEdit otherwise inherits the bold "System" font, so spell out every attribute.
void SetDefaultFormat() {
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_WEIGHT | CFM_BOLD | CFM_ITALIC |
                CFM_UNDERLINE | CFM_STRIKEOUT | CFM_COLOR;
    cf.dwEffects = CFE_AUTOCOLOR;
    cf.yHeight = (g_era <= ShellEra::WinXP ? 10 : 11) * 20;
    cf.bCharSet = DEFAULT_CHARSET;
    cf.wWeight = FW_NORMAL;
    wcscpy_s(cf.szFaceName, DefaultFace());
    SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&cf));
    if (GetWindowTextLengthW(g_hwndRich) == 0) {
        SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&cf));
        // Windows 7 WordPad's paragraph defaults: 1.15 lines, 10 pt after
        PARAFORMAT2 pf{};
        pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_LINESPACING | PFM_SPACEAFTER;
        pf.bLineSpacingRule = g_era >= ShellEra::Win7 ? 5 : 0;
        pf.dyLineSpacing = g_era >= ShellEra::Win7 ? 23 : 0;
        pf.dySpaceAfter = g_era >= ShellEra::Win7 ? 200 : 0;
        SendMessageW(g_hwndRich, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
        SendMessageW(g_hwndRich, EM_EMPTYUNDOBUFFER, 0, 0);
        SendMessageW(g_hwndRich, EM_SETMODIFY, FALSE, 0);
    }
}

void NewDocument() {
    SetWindowTextW(g_hwndRich, L"");
    SetDefaultFormat();
    g_filePath.clear();
    g_dirty = false;
    UpdateWpTitle();
    UpdateWordCount();
    g_nativeRibbon.RefreshFont();
    Ruler::Sync();
}

// ---- page view scrolling -----------------------------------------------------

int ContentHeight() {
    POINT scroll{}, end{};
    SendMessageW(g_hwndRich, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll));
    GETTEXTLENGTHEX gtl{ GTL_NUMCHARS | GTL_PRECISE, 1200 };
    LRESULT n = SendMessageW(g_hwndRich, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&gtl), 0);
    SendMessageW(g_hwndRich, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&end), n);
    return end.y + scroll.y + MulDiv(32, g_zoomPct, 100);
}

void UpdatePageScroll() {
    if (!g_hwndScroll || !g_hwndRich || !PageView()) return;
    RECT rc{};
    GetClientRect(g_hwndRich, &rc);
    POINT scroll{};
    SendMessageW(g_hwndRich, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll));
    int total = ContentHeight();
    bool need = scroll.y > 0 || total > rc.bottom;
    if (need) {
        SCROLLINFO si{ sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS, 0, std::max<int>(total, scroll.y + rc.bottom) - 1,
                       static_cast<UINT>(rc.bottom), static_cast<int>(scroll.y), 0 };
        SetScrollInfo(g_hwndScroll, SB_CTL, &si, TRUE);
    }
    if (need != (IsWindowVisible(g_hwndScroll) != 0)) ShowWindow(g_hwndScroll, need ? SW_SHOWNA : SW_HIDE);
}

void ScrollPageTo(int y) {
    RECT rc{};
    GetClientRect(g_hwndRich, &rc);
    POINT pt{};
    SendMessageW(g_hwndRich, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&pt));
    pt.y = std::clamp<int>(y, 0, std::max<int>(0, ContentHeight() - rc.bottom));
    SendMessageW(g_hwndRich, EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&pt));
    UpdatePageScroll();
}

LRESULT CALLBACK RichSubclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (msg == WM_MOUSEWHEEL && PageView() && !(LOWORD(wParam) & MK_CONTROL)) {
        POINT pt{};
        SendMessageW(hwnd, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&pt));
        ScrollPageTo(pt.y - MulDiv(GET_WHEEL_DELTA_WPARAM(wParam), 60, WHEEL_DELTA));
        return 0;
    }
    LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
    if (msg == WM_PAINT) UpdatePageScroll();
    return r;
}

// The zoom slider lives inside the status bar, which would otherwise swallow its messages
LRESULT CALLBACK StatusSubclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (msg == WM_HSCROLL) return SendMessageW(GetParent(hwnd), msg, wParam, lParam);
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

void CreateRichEdit(bool ownScrollBar) {
    g_richHasOwnScroll = ownScrollBar;
    g_hwndRich = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
        WS_CHILD | WS_VISIBLE | (ownScrollBar ? WS_VSCROLL : 0) |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
        0, 0, 100, 100, g_hwndMain, reinterpret_cast<HMENU>(5), GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(g_hwndRich, RichSubclass, 1, 0);
    SendMessageW(g_hwndRich, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
    SendMessageW(g_hwndRich, EM_EXLIMITTEXT, 0, 0x7FFFFFFE);
}

// RichEdit fixes its scroll bars at creation, so switching between the page view and the
// classic full-width view means a new control with the same document.
void RecreateRichEdit(bool ownScrollBar) {
    std::string rtf;
    EDITSTREAM out{ reinterpret_cast<DWORD_PTR>(&rtf), 0,
        [](DWORD_PTR c, LPBYTE buf, LONG cb, LONG* pcb) -> DWORD {
            reinterpret_cast<std::string*>(c)->append(reinterpret_cast<char*>(buf), cb);
            *pcb = cb;
            return 0;
        } };
    bool empty = GetWindowTextLengthW(g_hwndRich) == 0;
    bool wasDirty = g_dirty;
    if (!empty) SendMessageW(g_hwndRich, EM_STREAMOUT, SF_RTF, reinterpret_cast<LPARAM>(&out));
    DestroyWindow(g_hwndRich);
    CreateRichEdit(ownScrollBar);
    if (!empty) {
        SETTEXTEX st{ ST_DEFAULT, CP_ACP };
        SendMessageW(g_hwndRich, EM_SETTEXTEX, reinterpret_cast<WPARAM>(&st), reinterpret_cast<LPARAM>(rtf.c_str()));
    }
    g_dirty = wasDirty;
    g_nativeRibbon.hwndRich = g_hwndRich;
    SendMessageW(g_hwndRich, EM_SETZOOM, static_cast<WPARAM>(g_zoomPct), 100);
    SetFocus(g_hwndRich);
}

// Desk behind the sheet, and the sheet itself
void PaintDesk(HDC hdc) {
    RECT rc{};
    GetClientRect(g_hwndMain, &rc);
    if (!PageView()) {
        FillRect(hdc, &rc, g_hDeskBrush);
        return;
    }
    int h = std::max<int>(1, rc.bottom - g_deskTop);
    for (int y = g_deskTop; y < rc.bottom; y += 4) {
        RECT band{ 0, y, rc.right, y + 4 };
        HBRUSH br = CreateSolidBrush(Ruler::DeskColor(g_era, (y - g_deskTop) * 100 / h));
        FillRect(hdc, &band, br);
        DeleteObject(br);
    }
    // soft drop shadow down both sides and along the top
    for (int i = 4; i >= 1; --i) {
        int shade = 100 - (5 - i) * 5;
        COLORREF base = Ruler::DeskColor(g_era, 30);
        HBRUSH br = CreateSolidBrush(RGB(GetRValue(base) * shade / 100, GetGValue(base) * shade / 100, GetBValue(base) * shade / 100));
        RECT sh{ g_page.left - i, g_page.top - i / 2, g_page.right + i, g_page.bottom };
        FillRect(hdc, &sh, br);
        DeleteObject(br);
    }
    FillRect(hdc, &g_page, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
}

void ResizeWpLayout() {
    RECT rc{};
    GetClientRect(g_hwndMain, &rc);
    int clientW = rc.right - rc.left;
    int clientH = rc.bottom - rc.top;

    int topH = 0;
    if (g_era >= ShellEra::Win7 && g_nativeRibbon.active) {
        ShowWindow(g_hwndRebar, SW_HIDE);
        if (g_ribbon.hwnd) ShowWindow(g_ribbon.hwnd, SW_HIDE);
        topH = static_cast<int>(g_nativeRibbon.ribbonHeight);
    }
    else if (g_era >= ShellEra::Win7 && g_ribbon.hwnd) {
        ShowWindow(g_hwndRebar, SW_HIDE);
        ShowWindow(g_ribbon.hwnd, SW_SHOW);
        MoveWindow(g_ribbon.hwnd, 0, 0, clientW, 118, TRUE);
        topH = 118;
    }
    else {
        if (g_ribbon.hwnd) ShowWindow(g_ribbon.hwnd, SW_HIDE);
        SetParent(g_hwndFontCombo, g_hwndRebar);
        SetParent(g_hwndSizeCombo, g_hwndRebar);
        ShowWindow(g_hwndRebar, SW_SHOW);
        MoveWindow(g_hwndRebar, 0, 0, clientW, 0, TRUE);
        RECT rr{};
        GetWindowRect(g_hwndRebar, &rr);
        topH = rr.bottom - rr.top;
    }

    SendMessageW(g_hwndStatus, WM_SIZE, 0, 0);
    RECT sr{};
    GetWindowRect(g_hwndStatus, &sr);
    int botH = sr.bottom - sr.top;
    int rulerH = 24;

    if (g_era >= ShellEra::Win7) {
        int parts[3] = { clientW - 210, clientW - 150, -1 };
        SendMessageW(g_hwndStatus, SB_SETPARTS, 3, reinterpret_cast<LPARAM>(parts));
        RECT zrc{};
        SendMessageW(g_hwndStatus, SB_GETRECT, 2, reinterpret_cast<LPARAM>(&zrc));
        ShowWindow(g_hwndZoom, SW_SHOW);
        MoveWindow(g_hwndZoom, zrc.left + 4, zrc.top + 2, (zrc.right - zrc.left) - 22, (zrc.bottom - zrc.top) - 4, TRUE);
    }
    else {
        int parts[1] = { -1 };
        SendMessageW(g_hwndStatus, SB_SETPARTS, 1, reinterpret_cast<LPARAM>(parts));
        ShowWindow(g_hwndZoom, SW_HIDE);
    }

    HDC dc = GetDC(g_hwndMain);
    int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(g_hwndMain, dc);

    if (PageView()) {
        // A US Letter sheet with 1.25" side margins, scaled with the zoom
        int inch = MulDiv(dpi, g_zoomPct, 100);
        int pageW = inch * 17 / 2, margin = inch * 5 / 4;
        int sbW = GetSystemMetrics(SM_CXVSCROLL);
        int viewW = clientW - sbW;
        int pageX = std::max<int>(8, (viewW - pageW) / 2);
        int textW = std::max<int>(inch, std::min<int>(pageW - 2 * margin, viewW - pageX - margin));
        int rulerY = topH + 4;
        int pageY = rulerY + rulerH + 3;
        int textY = pageY + MulDiv(12, g_zoomPct, 100);

        g_deskTop = topH;
        g_page = { pageX, pageY, std::min<int>(pageX + pageW, viewW - 4), clientH - botH };
        MoveWindow(g_hwndRuler, 0, rulerY, clientW, rulerH, TRUE);
        Ruler::SetGeometry(true, pageX, g_page.right - pageX, pageX + margin, textW, inch);
        MoveWindow(g_hwndRich, pageX + margin, textY, textW, std::max<int>(0, clientH - botH - textY), TRUE);
        MoveWindow(g_hwndScroll, clientW - sbW, topH, sbW, std::max<int>(0, clientH - botH - topH), TRUE);
    }
    else {
        g_deskTop = topH;
        int richY = topH + rulerH;
        MoveWindow(g_hwndRuler, 0, topH, clientW, rulerH, TRUE);
        MoveWindow(g_hwndRich, 0, richY, clientW, clientH - richY - botH, TRUE);
        ShowWindow(g_hwndScroll, SW_HIDE);
        RECT inner{};
        GetClientRect(g_hwndRich, &inner);
        POINT origin{ 0, 0 };
        MapWindowPoints(g_hwndRich, g_hwndMain, &origin, 1);
        int textX = origin.x + 1;
        Ruler::SetGeometry(false, 0, clientW, textX, std::max<int>(100, inner.right - 2), MulDiv(dpi, g_zoomPct, 100));
    }
    InvalidateRect(g_hwndMain, nullptr, TRUE);
    InvalidateRect(g_hwndRich, nullptr, TRUE);
    UpdatePageScroll();
}

void ApplyWpEra(ShellEra newEra) {
    g_era = newEra;
    ApplyEraIcons(g_hwndMain, g_era);
    if (g_hDeskBrush) { DeleteObject(g_hDeskBrush); g_hDeskBrush = nullptr; }
    if (g_era == ShellEra::Win7) g_hDeskBrush = CreateSolidBrush(RGB(214, 224, 236));
    else if (g_era >= ShellEra::Win8) g_hDeskBrush = CreateSolidBrush(RGB(240, 240, 240));
    else g_hDeskBrush = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));

    if (g_richHasOwnScroll == PageView()) RecreateRichEdit(!PageView());
    LONG_PTR ex = GetWindowLongPtrW(g_hwndRich, GWL_EXSTYLE);
    ex = PageView() ? (ex & ~WS_EX_CLIENTEDGE) : (ex | WS_EX_CLIENTEDGE);
    SetWindowLongPtrW(g_hwndRich, GWL_EXSTYLE, ex);
    SetWindowPos(g_hwndRich, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    Ruler::era = g_era;

    SendMessageW(g_hwndFontCombo, CB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(DefaultFace()));
    if (GetWindowTextLengthW(g_hwndRich) == 0) SetDefaultFormat();

    if (g_era >= ShellEra::Win7) {
        SetMenu(g_hwndMain, nullptr);
        g_ribbon.SetEra(g_era);
    }
    else {
        SetMenu(g_hwndMain, g_hClassicMenu);
        CheckMenuRadioItem(g_hClassicMenu, ID_WP_ERA_2000, ID_WP_ERA_10, ID_WP_ERA_2000 + static_cast<int>(g_era), MF_BYCOMMAND);
    }
    DrawMenuBar(g_hwndMain);
    ResizeWpLayout();
    UpdateWordCount();
}

HMENU BuildWpMenus() {
    HMENU hMenu = CreateMenu();
    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, ID_WP_NEW, L"&New\tCtrl+N");
    AppendMenuW(hFile, MF_STRING, ID_WP_OPEN, L"&Open...\tCtrl+O");
    AppendMenuW(hFile, MF_STRING, ID_WP_SAVE, L"&Save\tCtrl+S");
    AppendMenuW(hFile, MF_STRING, ID_WP_SAVEAS, L"Save &As...");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, ID_WP_EXIT, L"E&xit");

    HMENU hEdit = CreatePopupMenu();
    AppendMenuW(hEdit, MF_STRING, ID_WP_UNDO, L"&Undo\tCtrl+Z");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hEdit, MF_STRING, ID_WP_CUT, L"Cu&t\tCtrl+X");
    AppendMenuW(hEdit, MF_STRING, ID_WP_COPY, L"&Copy\tCtrl+C");
    AppendMenuW(hEdit, MF_STRING, ID_WP_PASTE, L"&Paste\tCtrl+V");

    HMENU hFmt = CreatePopupMenu();
    AppendMenuW(hFmt, MF_STRING, ID_WP_BOLD, L"&Bold\tCtrl+B");
    AppendMenuW(hFmt, MF_STRING, ID_WP_ITALIC, L"&Italic\tCtrl+I");
    AppendMenuW(hFmt, MF_STRING, ID_WP_UNDERLINE, L"&Underline\tCtrl+U");
    AppendMenuW(hFmt, MF_STRING, ID_WP_COLOR, L"Text &Color...");
    AppendMenuW(hFmt, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFmt, MF_STRING, ID_WP_ALIGN_L, L"Align &Left");
    AppendMenuW(hFmt, MF_STRING, ID_WP_ALIGN_C, L"Align &Center");
    AppendMenuW(hFmt, MF_STRING, ID_WP_ALIGN_R, L"Align &Right");
    AppendMenuW(hFmt, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFmt, MF_STRING, ID_WP_BULLET, L"Toggle &Bullets");

    HMENU hEra = CreatePopupMenu();
    AppendMenuW(hEra, MF_STRING, ID_WP_ERA_2000, L"Windows &2000");
    AppendMenuW(hEra, MF_STRING, ID_WP_ERA_XP, L"Windows &XP");
    AppendMenuW(hEra, MF_STRING, ID_WP_ERA_VISTA, L"Windows &Vista");
    AppendMenuW(hEra, MF_STRING, ID_WP_ERA_7, L"Windows &7");
    AppendMenuW(hEra, MF_STRING, ID_WP_ERA_8, L"Windows &8 / 8.1");
    AppendMenuW(hEra, MF_STRING, ID_WP_ERA_10, L"Windows &10");

    HMENU hView = CreatePopupMenu();
    AppendMenuW(hView, MF_POPUP, reinterpret_cast<UINT_PTR>(hEra), L"&Era Style Preview");

    HMENU hHelp = CreatePopupMenu();
    AppendMenuW(hHelp, MF_STRING, ID_WP_ABOUT, L"&About Writer++");

    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), L"&File");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hEdit), L"&Edit");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFmt), L"F&ormat");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hView), L"&View");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hHelp), L"&Help");
    return hMenu;
}

LRESULT CALLBACK WpWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND: {
        if (g_hDeskBrush) {
            PaintDesk(reinterpret_cast<HDC>(wParam));
            return 1;
        }
        break;
    }
    case WM_VSCROLL: {
        if (reinterpret_cast<HWND>(lParam) == g_hwndScroll) {
            SCROLLINFO si{ sizeof(si), SIF_ALL };
            GetScrollInfo(g_hwndScroll, SB_CTL, &si);
            int y = si.nPos;
            switch (LOWORD(wParam)) {
            case SB_LINEUP: y -= 20; break;
            case SB_LINEDOWN: y += 20; break;
            case SB_PAGEUP: y -= static_cast<int>(si.nPage); break;
            case SB_PAGEDOWN: y += static_cast<int>(si.nPage); break;
            case SB_THUMBTRACK:
            case SB_THUMBPOSITION: y = si.nTrackPos; break;
            }
            ScrollPageTo(y);
            return 0;
        }
        break;
    }
    case WM_MOUSEWHEEL:
        return SendMessageW(g_hwndRich, msg, wParam, lParam);
    case WM_HSCROLL: {
        if (reinterpret_cast<HWND>(lParam) == g_hwndZoom) {
            int pos = static_cast<int>(SendMessageW(g_hwndZoom, TBM_GETPOS, 0, 0));
            ApplyZoomPct(pos);
            return 0;
        }
        break;
    }
    case WM_CREATE: {
        g_hwndMain = hwnd;
        g_hUiFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        g_hwndRebar = CreateWindowExW(WS_EX_TOOLWINDOW, REBARCLASSNAMEW, nullptr,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | RBS_VARHEIGHT | RBS_BANDBORDERS | CCS_NODIVIDER,
            0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);

        g_hwndStdBar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
            WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_NORESIZE | CCS_NOPARENTALIGN | CCS_NODIVIDER,
            0, 0, 0, 0, g_hwndRebar, reinterpret_cast<HMENU>(2), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_hwndStdBar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
        g_hStdIml = CreateWriterToolbarImageList();
        SendMessageW(g_hwndStdBar, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(g_hStdIml));
        TBBUTTON stdBtns[] = {
            { 0, ID_WP_NEW,   TBSTATE_ENABLED, BTNS_BUTTON,{ 0 }, 0, 0 },
            { 1, ID_WP_OPEN,  TBSTATE_ENABLED, BTNS_BUTTON,{ 0 }, 0, 0 },
            { 2, ID_WP_SAVE,  TBSTATE_ENABLED, BTNS_BUTTON,{ 0 }, 0, 0 },
            { 3, ID_WP_PRINT, TBSTATE_ENABLED, BTNS_BUTTON,{ 0 }, 0, 0 },
            { 0, 0,           TBSTATE_ENABLED, BTNS_SEP,{ 0 }, 0, 0 },
            { 4, ID_WP_ABOUT, TBSTATE_ENABLED, BTNS_BUTTON,{ 0 }, 0, 0 }
        };
        SendMessageW(g_hwndStdBar, TB_ADDBUTTONSW, _countof(stdBtns), reinterpret_cast<LPARAM>(stdBtns));

        g_hwndFmtBar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
            WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_LIST | CCS_NORESIZE | CCS_NOPARENTALIGN | CCS_NODIVIDER,
            0, 0, 0, 0, g_hwndRebar, reinterpret_cast<HMENU>(3), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_hwndFmtBar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
        SendMessageW(g_hwndFmtBar, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUiFont), TRUE);
        TBBUTTON fmtBtns[] = {
            { I_IMAGENONE, ID_WP_BOLD,      TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"B") },
            { I_IMAGENONE, ID_WP_ITALIC,    TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"I") },
            { I_IMAGENONE, ID_WP_UNDERLINE, TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"U") },
            { I_IMAGENONE, ID_WP_COLOR,     TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"Color") },
            { 0,           0,               TBSTATE_ENABLED, BTNS_SEP,{ 0 }, 0, 0 },
            { I_IMAGENONE, ID_WP_ALIGN_L,   TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"Left") },
            { I_IMAGENONE, ID_WP_ALIGN_C,   TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"Center") },
            { I_IMAGENONE, ID_WP_ALIGN_R,   TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"Right") },
            { I_IMAGENONE, ID_WP_BULLET,    TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT,{ 0 }, 0, reinterpret_cast<INT_PTR>(L"Bullets") }
        };
        SendMessageW(g_hwndFmtBar, TB_ADDBUTTONSW, _countof(fmtBtns), reinterpret_cast<LPARAM>(fmtBtns));

        g_hwndFontCombo = CreateWindowExW(0, L"COMBOBOX", nullptr,
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            0, 0, 155, 220, g_hwndRebar, reinterpret_cast<HMENU>(ID_WP_FONT_COMBO), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_hwndFontCombo, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUiFont), TRUE);
        const wchar_t* fonts[] = { L"Calibri", L"Times New Roman", L"Arial", L"Segoe UI", L"Tahoma", L"Consolas", L"Courier New", L"Georgia" };
        for (const wchar_t* f : fonts) SendMessageW(g_hwndFontCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(f));
        SendMessageW(g_hwndFontCombo, CB_SETCURSEL, 0, 0);

        g_hwndSizeCombo = CreateWindowExW(0, L"COMBOBOX", nullptr,
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWN | WS_VSCROLL,
            0, 0, 56, 220, g_hwndRebar, reinterpret_cast<HMENU>(ID_WP_SIZE_COMBO), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_hwndSizeCombo, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUiFont), TRUE);
        const wchar_t* sizes[] = { L"8", L"9", L"10", L"11", L"12", L"14", L"16", L"18", L"20", L"24", L"28", L"36", L"48", L"72" };
        for (const wchar_t* s : sizes) SendMessageW(g_hwndSizeCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        SendMessageW(g_hwndSizeCombo, CB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(L"11"));

        REBARBANDINFOW rbbi{ sizeof(rbbi) };
        rbbi.fMask = RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_SIZE;
        rbbi.fStyle = RBBS_GRIPPERALWAYS;
        rbbi.hwndChild = g_hwndStdBar;
        rbbi.cxMinChild = 180;
        rbbi.cyMinChild = 26;
        rbbi.cx = 210;
        SendMessageW(g_hwndRebar, RB_INSERTBANDW, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&rbbi));

        rbbi.fStyle = RBBS_BREAK | RBBS_GRIPPERALWAYS;
        rbbi.hwndChild = g_hwndFontCombo;
        rbbi.cxMinChild = 155;
        rbbi.cyMinChild = 24;
        rbbi.cx = 165;
        SendMessageW(g_hwndRebar, RB_INSERTBANDW, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&rbbi));

        rbbi.fStyle = RBBS_GRIPPERALWAYS;
        rbbi.hwndChild = g_hwndSizeCombo;
        rbbi.cxMinChild = 56;
        rbbi.cyMinChild = 24;
        rbbi.cx = 64;
        SendMessageW(g_hwndRebar, RB_INSERTBANDW, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&rbbi));

        rbbi.fStyle = RBBS_GRIPPERALWAYS;
        rbbi.hwndChild = g_hwndFmtBar;
        rbbi.cxMinChild = 280;
        rbbi.cyMinChild = 26;
        rbbi.cx = 360;
        SendMessageW(g_hwndRebar, RB_INSERTBANDW, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&rbbi));

        bool hasNativeRibbon = (g_era >= ShellEra::Win7) && g_nativeRibbon.TryInit(hwnd, g_hwndRich, GetModuleHandleW(nullptr));
        if (!hasNativeRibbon) {
            g_ribbon.Create(hwnd, GetModuleHandleW(nullptr), g_era, g_hwndFontCombo, g_hwndSizeCombo);
        }

        g_hwndRuler = CreateWindowExW(0, Ruler::ClassName, nullptr, WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(4), GetModuleHandleW(nullptr), nullptr);
        Ruler::era = g_era;
        CreateRichEdit(!PageView());
        g_hwndScroll = CreateWindowExW(0, L"SCROLLBAR", nullptr, WS_CHILD | SBS_VERT,
            0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(7), GetModuleHandleW(nullptr), nullptr);
        SetDefaultFormat();

        // The edit control did not exist yet when the ribbon was initialized
        g_nativeRibbon.hwndRich = g_hwndRich;
        g_nativeRibbon.RefreshFont();

        g_hwndStatus = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
            WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
            0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(6), GetModuleHandleW(nullptr), nullptr);
        SetWindowSubclass(g_hwndStatus, StatusSubclass, 1, 0);
        g_hwndZoom = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
            WS_CHILD | TBS_HORZ | TBS_NOTICKS,
            0, 0, 120, 18, g_hwndStatus, reinterpret_cast<HMENU>(ID_WP_ZOOM_SLIDER), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_hwndZoom, TBM_SETRANGE, TRUE, MAKELONG(50, 250));
        SendMessageW(g_hwndZoom, TBM_SETPOS, TRUE, 100);

        ApplyWpEra(g_era);
        UpdateWpTitle();
        return 0;
    }
    case WM_SIZE:
        ResizeWpLayout();
        return 0;
    case WM_SETFOCUS:
        SetFocus(g_hwndRich);
        return 0;
    case WM_NOTIFY: {
        auto* hdr = reinterpret_cast<NMHDR*>(lParam);
        if (hdr->hwndFrom == g_hwndRich && hdr->code == EN_SELCHANGE) {
            g_nativeRibbon.RefreshFont();
            Ruler::Sync();
            UpdatePageScroll();
        }
        break;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);
        if (code == EN_CHANGE && reinterpret_cast<HWND>(lParam) == g_hwndRich) {
            if (!g_dirty) { g_dirty = true; UpdateWpTitle(); }
            UpdateWordCount();
            UpdatePageScroll();
            return 0;
        }
        if (id == ID_WP_FONT_COMBO && code == CBN_SELCHANGE) {
            LRESULT idx = SendMessageW(g_hwndFontCombo, CB_GETCURSEL, 0, 0);
            wchar_t face[64] = {};
            SendMessageW(g_hwndFontCombo, CB_GETLBTEXT, static_cast<WPARAM>(idx), reinterpret_cast<LPARAM>(face));
            ApplyFontName(face);
            return 0;
        }
        if (id == ID_WP_SIZE_COMBO && (code == CBN_SELCHANGE || code == CBN_EDITCHANGE)) {
            wchar_t num[16] = {};
            if (code == CBN_SELCHANGE) {
                LRESULT idx = SendMessageW(g_hwndSizeCombo, CB_GETCURSEL, 0, 0);
                SendMessageW(g_hwndSizeCombo, CB_GETLBTEXT, static_cast<WPARAM>(idx), reinterpret_cast<LPARAM>(num));
            }
            else {
                GetWindowTextW(g_hwndSizeCombo, num, 16);
            }
            ApplyFontSizePt(_wtoi(num));
            return 0;
        }
        if (id >= ID_WP_ERA_2000 && id <= ID_WP_ERA_10) {
            ApplyWpEra(static_cast<ShellEra>(id - ID_WP_ERA_2000));
            return 0;
        }
        switch (id) {
        case ID_WP_ZOOM_IN: ApplyZoomPct(g_zoomPct + 20); break;
        case ID_WP_ZOOM_OUT: ApplyZoomPct(g_zoomPct - 20); break;
        case ID_WP_ZOOM_100: ApplyZoomPct(100); break;
        case ID_WP_NEW: NewDocument(); break;
        case ID_WP_OPEN: {
            wchar_t file[MAX_PATH] = {};
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFilter = L"Rich Text & Text (*.rtf;.txt)\0*.rtf;.txt\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile = file;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST;
            if (GetOpenFileNameW(&ofn)) OpenRichFile(file);
            break;
        }
        case ID_WP_SAVE: SaveRichFile(false); break;
        case ID_WP_SAVEAS: SaveRichFile(true); break;
        case ID_WP_EXIT: PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
        case ID_WP_UNDO: SendMessageW(g_hwndRich, WM_UNDO, 0, 0); break;
        case ID_WP_CUT: SendMessageW(g_hwndRich, WM_CUT, 0, 0); break;
        case ID_WP_COPY: SendMessageW(g_hwndRich, WM_COPY, 0, 0); break;
        case ID_WP_PASTE: SendMessageW(g_hwndRich, WM_PASTE, 0, 0); break;
        case ID_WP_BOLD: ToggleCharFormat(CFM_BOLD, CFE_BOLD); break;
        case ID_WP_ITALIC: ToggleCharFormat(CFM_ITALIC, CFE_ITALIC); break;
        case ID_WP_UNDERLINE: ToggleCharFormat(CFM_UNDERLINE, CFE_UNDERLINE); break;
        case ID_WP_COLOR: PickTextColor(); break;
        case ID_WP_ALIGN_L: SetParaAlign(PFA_LEFT); break;
        case ID_WP_ALIGN_C: SetParaAlign(PFA_CENTER); break;
        case ID_WP_ALIGN_R: SetParaAlign(PFA_RIGHT); break;
        case ID_WP_BULLET: ToggleBullets(); break;
        case ID_WP_REDO: SendMessageW(g_hwndRich, EM_REDO, 0, 0); break;
        case ID_WP_INDENT_DEC: ChangeIndent(-720); break;
        case ID_WP_INDENT_INC: ChangeIndent(720); break;
        case ID_WP_LINESPACING: LineSpacingMenu(); break;
        case ID_WP_JUSTIFY: SetParaAlign(PFA_JUSTIFY); break;
        case ID_WP_SELECTALL: SendMessageW(g_hwndRich, EM_SETSEL, 0, -1); break;
        case ID_WP_ABOUT: {
            std::wstring msgText = L"Writer++\nActive Shell Era: ";
            msgText += EraName(g_era);
            msgText += L"\n\nClean-room RichEdit50W word processor with ReBar formatting, inch ruler, zoom slider & live word count.";
            MessageBoxW(hwnd, msgText.c_str(), L"About Writer++", MB_ICONINFORMATION);
            break;
        }
        }
        g_nativeRibbon.RefreshFont();
        return 0;
    }
    case WM_DESTROY:
        g_nativeRibbon.Shutdown();
        g_ribbon.DestroyResources();
        if (g_hStdIml) { ImageList_Destroy(g_hStdIml); g_hStdIml = nullptr; }
        if (g_hDeskBrush) { DeleteObject(g_hDeskBrush); g_hDeskBrush = nullptr; }
        if (g_hUiFont) { DeleteObject(g_hUiFont); g_hUiFont = nullptr; }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int nCmdShow) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES | ICC_COOL_CLASSES };
    InitCommonControlsEx(&icc);
    HMODULE hRichEdit = LoadLibraryW(L"msftedit.dll");
    g_era = DetectShellEra();

    Ruler::Register(hInst, &g_hwndRich);

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WpWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    wc.lpszClassName = L"PrismWordPadClass";
    RegisterClassExW(&wc);

    g_hClassicMenu = BuildWpMenus();
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Document - Writer++",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 980, 700,
        nullptr, g_hClassicMenu, hInst, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    if (lpCmdLine && lpCmdLine[0]) {
        std::wstring arg = lpCmdLine;
        if (arg.size() >= 2 && arg.front() == L'"' && arg.back() == L'"')
            arg = arg.substr(1, arg.size() - 2);
        OpenRichFile(arg);
    }

    ACCEL accels[] = {
        { FCONTROL | FVIRTKEY, 'N', ID_WP_NEW },
        { FCONTROL | FVIRTKEY, 'O', ID_WP_OPEN },
        { FCONTROL | FVIRTKEY, 'S', ID_WP_SAVE },
        { FCONTROL | FVIRTKEY, 'B', ID_WP_BOLD },
        { FCONTROL | FVIRTKEY, 'I', ID_WP_ITALIC },
        { FCONTROL | FVIRTKEY, 'U', ID_WP_UNDERLINE }
    };
    HACCEL hAccel = CreateAcceleratorTableW(accels, _countof(accels));
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!TranslateAcceleratorW(hwnd, hAccel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (hAccel) DestroyAcceleratorTable(hAccel);
    if (hRichEdit) FreeLibrary(hRichEdit);
    return static_cast<int>(msg.wParam);
}





