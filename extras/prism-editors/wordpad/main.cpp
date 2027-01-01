#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <richedit.h>
#include <string>
#include <vector>
#include <algorithm>
#include "../common/os_era.h"
#include "../common/file_io.h"

enum WpCmd {
    ID_WP_NEW = 101, ID_WP_OPEN, ID_WP_SAVE, ID_WP_EXIT,
    ID_WP_BOLD = 201, ID_WP_ITALIC, ID_WP_UNDERLINE,
    ID_WP_ALIGN_L = 301, ID_WP_ALIGN_C, ID_WP_ALIGN_R,
    ID_WP_BULLET = 401, ID_WP_ABOUT = 501
};

static ShellEra g_era;
static HWND g_hwndMain, g_hwndToolbar, g_hwndRich, g_hwndStatus;
static std::wstring g_filePath;
static bool g_dirty = false;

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
        if (ch == L' ' || ch == L'\r' || ch == L'\n' || ch == L'\t') {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++words;
        }
    }
    wchar_t buf[160];
    wsprintfW(buf, L"  Words: %d   |   Characters: %d   |   Era: %s", words, len, EraName(g_era));
    SendMessageW(g_hwndStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(buf));
}

void ToggleCharFormat(DWORD mask, DWORD effect) {
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = mask;
    SendMessageW(g_hwndRich, EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    cf.dwEffects ^= effect;
    SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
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

DWORD CALLBACK StreamInCb(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    HANDLE hFile = reinterpret_cast<HANDLE>(dwCookie);
    DWORD read = 0;
    BOOL ok = ReadFile(hFile, pbBuff, cb, &read, nullptr);
    *pcb = static_cast<LONG>(read);
    return ok ? 0 : 1;
}

DWORD CALLBACK StreamOutCb(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    HANDLE hFile = reinterpret_cast<HANDLE>(dwCookie);
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, pbBuff, cb, &written, nullptr);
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
    } else {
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

void ResizeWpLayout() {
    RECT rc{};
    GetClientRect(g_hwndMain, &rc);
    SendMessageW(g_hwndToolbar, TB_AUTOSIZE, 0, 0);
    SendMessageW(g_hwndStatus, WM_SIZE, 0, 0);

    RECT tr{}, sr{};
    GetWindowRect(g_hwndToolbar, &tr);
    GetWindowRect(g_hwndStatus, &sr);
    int topH = tr.bottom - tr.top;
    int botH = sr.bottom - sr.top;

    int clientW = rc.right - rc.left;
    int clientH = rc.bottom - rc.top;
    if (g_era >= ShellEra::AeroWin7 && clientW > 760) {
        int pageW = std::min<int>(820, clientW - 64);
        int leftX = (clientW - pageW) / 2;
        MoveWindow(g_hwndRich, leftX, topH + 10, pageW, clientH - topH - botH - 18, TRUE);
    } else {
        MoveWindow(g_hwndRich, 0, topH, clientW, clientH - topH - botH, TRUE);
    }
}

HMENU BuildWpMenus() {
    HMENU hMenu = CreateMenu();
    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, ID_WP_NEW, L"&New\tCtrl+N");
    AppendMenuW(hFile, MF_STRING, ID_WP_OPEN, L"&Open...\tCtrl+O");
    AppendMenuW(hFile, MF_STRING, ID_WP_SAVE, L"&Save\tCtrl+S");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, ID_WP_EXIT, L"E&xit");

    HMENU hFmt = CreatePopupMenu();
    AppendMenuW(hFmt, MF_STRING, ID_WP_BOLD, L"&Bold\tCtrl+B");
    AppendMenuW(hFmt, MF_STRING, ID_WP_ITALIC, L"&Italic\tCtrl+I");
    AppendMenuW(hFmt, MF_STRING, ID_WP_UNDERLINE, L"&Underline\tCtrl+U");
    AppendMenuW(hFmt, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFmt, MF_STRING, ID_WP_ALIGN_L, L"Align &Left");
    AppendMenuW(hFmt, MF_STRING, ID_WP_ALIGN_C, L"Align &Center");
    AppendMenuW(hFmt, MF_STRING, ID_WP_ALIGN_R, L"Align &Right");
    AppendMenuW(hFmt, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFmt, MF_STRING, ID_WP_BULLET, L"Toggle &Bullets");

    HMENU hHelp = CreatePopupMenu();
    AppendMenuW(hHelp, MF_STRING, ID_WP_ABOUT, L"&About Writer++");

    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), L"&File");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFmt), L"F&ormat");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hHelp), L"&Help");
    return hMenu;
}

LRESULT CALLBACK WpWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hwndMain = hwnd;
            g_hwndToolbar = CreateWindowExW(
                0, TOOLBARCLASSNAMEW, nullptr,
                WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_LIST | CCS_TOP,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_hwndToolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);

            TBBUTTON btns[] = {
                { I_IMAGENONE, ID_WP_NEW,       TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"New") },
                { I_IMAGENONE, ID_WP_OPEN,      TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"Open") },
                { I_IMAGENONE, ID_WP_SAVE,      TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"Save") },
                { 0,           0,               TBSTATE_ENABLED, BTNS_SEP,                      {0}, 0, 0 },
                { I_IMAGENONE, ID_WP_BOLD,      TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"B") },
                { I_IMAGENONE, ID_WP_ITALIC,    TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"I") },
                { I_IMAGENONE, ID_WP_UNDERLINE, TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"U") },
                { 0,           0,               TBSTATE_ENABLED, BTNS_SEP,                      {0}, 0, 0 },
                { I_IMAGENONE, ID_WP_ALIGN_L,   TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"Left") },
                { I_IMAGENONE, ID_WP_ALIGN_C,   TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"Center") },
                { I_IMAGENONE, ID_WP_ALIGN_R,   TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"Right") },
                { I_IMAGENONE, ID_WP_BULLET,    TBSTATE_ENABLED, BTNS_AUTOSIZE | BTNS_SHOWTEXT, {0}, 0, reinterpret_cast<INT_PTR>(L"Bullets") }
            };
            SendMessageW(g_hwndToolbar, TB_ADDBUTTONSW, _countof(btns), reinterpret_cast<LPARAM>(btns));

            g_hwndRich = CreateWindowExW(
                WS_EX_CLIENTEDGE, MSFTEDIT_CLASS, L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(2), GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_hwndRich, EM_SETEVENTMASK, 0, ENM_CHANGE);

            CHARFORMAT2W cf{};
            cf.cbSize = sizeof(cf);
            cf.dwMask = CFM_FACE | CFM_SIZE;
            cf.yHeight = 220;
            wcscpy_s(cf.szFaceName, (g_era <= ShellEra::LunaXP) ? L"Times New Roman" : L"Calibri");
            SendMessageW(g_hwndRich, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&cf));

            g_hwndStatus = CreateWindowExW(
                0, STATUSCLASSNAMEW, nullptr,
                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(3), GetModuleHandleW(nullptr), nullptr);

            ResizeWpLayout();
            UpdateWpTitle();
            UpdateWordCount();
            return 0;
        }
        case WM_SIZE:
            ResizeWpLayout();
            return 0;
        case WM_SETFOCUS:
            SetFocus(g_hwndRich);
            return 0;
        case WM_COMMAND: {
            if (HIWORD(wParam) == EN_CHANGE && reinterpret_cast<HWND>(lParam) == g_hwndRich) {
                if (!g_dirty) { g_dirty = true; UpdateWpTitle(); }
                UpdateWordCount();
                return 0;
            }
            switch (LOWORD(wParam)) {
                case ID_WP_NEW:
                    SetWindowTextW(g_hwndRich, L"");
                    g_filePath.clear();
                    g_dirty = false;
                    UpdateWpTitle();
                    UpdateWordCount();
                    break;
                case ID_WP_OPEN: {
                    wchar_t file[MAX_PATH] = {};
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = L"Rich Text & Text (*.rtf;*.txt)\0*.rtf;*.txt\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = file;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.Flags = OFN_FILEMUSTEXIST;
                    if (GetOpenFileNameW(&ofn)) OpenRichFile(file);
                    break;
                }
                case ID_WP_SAVE: SaveRichFile(false); break;
                case ID_WP_EXIT: PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
                case ID_WP_BOLD: ToggleCharFormat(CFM_BOLD, CFE_BOLD); break;
                case ID_WP_ITALIC: ToggleCharFormat(CFM_ITALIC, CFE_ITALIC); break;
                case ID_WP_UNDERLINE: ToggleCharFormat(CFM_UNDERLINE, CFE_UNDERLINE); break;
                case ID_WP_ALIGN_L: SetParaAlign(PFA_LEFT); break;
                case ID_WP_ALIGN_C: SetParaAlign(PFA_CENTER); break;
                case ID_WP_ALIGN_R: SetParaAlign(PFA_RIGHT); break;
                case ID_WP_BULLET: ToggleBullets(); break;
                case ID_WP_ABOUT: {
                    std::wstring msgText = L"Writer++\nDetected Shell Era: ";
                    msgText += EraName(g_era);
                    msgText += L"\n\nClean-room RichEdit50W editor with page-sheet layout & live word count.";
                    MessageBoxW(hwnd, msgText.c_str(), L"About Writer++", MB_ICONINFORMATION);
                    break;
                }
            }
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int nCmdShow) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);
    HMODULE hRichEdit = LoadLibraryW(L"msftedit.dll");
    g_era = DetectShellEra();

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WpWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"PrismWordPadClass";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Document - Writer++",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 960, 680,
        nullptr, BuildWpMenus(), hInst, nullptr);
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
