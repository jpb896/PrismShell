#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include "../common/os_era.h"
#include "../common/file_io.h"

enum CmdId {
    ID_FILE_NEW = 101, ID_FILE_OPEN, ID_FILE_SAVE, ID_FILE_SAVEAS, ID_FILE_EXIT,
    ID_EDIT_UNDO = 201, ID_EDIT_CUT, ID_EDIT_COPY, ID_EDIT_PASTE, ID_EDIT_SELECTALL, ID_EDIT_TIMEDATE,
    ID_FMT_WORDWRAP = 301, ID_FMT_TOGGLE_EOL,
    ID_VIEW_ZOOMIN = 401, ID_VIEW_ZOOMOUT, ID_VIEW_ZOOMRESET, ID_VIEW_STATUSBAR,
    ID_TOOLS_TERMINAL = 501, ID_HELP_ABOUT = 601
};

static ShellEra g_era;
static HWND g_hwndMain, g_hwndEdit, g_hwndStatus;
static HFONT g_hFont;
static std::wstring g_filePath;
static LineEnding g_eol = LineEnding::CRLF;
static TextEncoding g_encoding = TextEncoding::UTF8;
static bool g_dirty = false;
static bool g_showStatus = true;
static int g_fontPt = 11;

void UpdateTitle() {
    size_t sep = g_filePath.find_last_of(L"\\/");
    std::wstring name = g_filePath.empty()
        ? L"Untitled"
        : (sep == std::wstring::npos ? g_filePath : g_filePath.substr(sep + 1));
    std::wstring title = (g_dirty ? L"*" : L"") + name + L" - Notepad";
    SetWindowTextW(g_hwndMain, title.c_str());
}

void UpdateStatusBar() {
    if (!g_showStatus || !g_hwndStatus) return;
    DWORD start = 0, end = 0;
    SendMessageW(g_hwndEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    LRESULT line = SendMessageW(g_hwndEdit, EM_LINEFROMCHAR, start, 0);
    LRESULT lineIdx = SendMessageW(g_hwndEdit, EM_LINEINDEX, line, 0);
    LRESULT col = start - lineIdx;

    wchar_t posBuf[64];
    wsprintfW(posBuf, L"  Ln %d, Col %d", static_cast<int>(line + 1), static_cast<int>(col + 1));

    if (g_era <= ShellEra::LunaXP) {
        wchar_t infoBuf[64];
        wsprintfW(infoBuf, L" %s | %s", g_eol == LineEnding::LF ? L"LF" : L"CRLF",
                  g_encoding == TextEncoding::UTF16_LE ? L"UTF-16" : L"UTF-8");
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(posBuf));
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(infoBuf));
    } else {
        wchar_t zoomBuf[32];
        wsprintfW(zoomBuf, L" %d%%", (g_fontPt * 100) / 11);
        const wchar_t* eolStr = (g_eol == LineEnding::LF) ? L" Unix (LF)" : L" Windows (CRLF)";
        const wchar_t* encStr = (g_encoding == TextEncoding::UTF16_LE) ? L" UTF-16 LE" :
                                (g_encoding == TextEncoding::UTF8_BOM ? L" UTF-8 BOM" : L" UTF-8");
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(posBuf));
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(zoomBuf));
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 2, reinterpret_cast<LPARAM>(eolStr));
        SendMessageW(g_hwndStatus, SB_SETTEXTW, 3, reinterpret_cast<LPARAM>(encStr));
    }
}

void ApplyEditorFont() {
    HDC hdc = GetDC(g_hwndMain);
    int height = -MulDiv(g_fontPt, GetDeviceCaps(hdc, LOGPIXELSY), 72);
    ReleaseDC(g_hwndMain, hdc);

    const wchar_t* face = (g_era <= ShellEra::LunaXP) ? L"Lucida Console" : L"Consolas";
    HFONT hNew = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, face);
    SendMessageW(g_hwndEdit, WM_SETFONT, reinterpret_cast<WPARAM>(hNew), TRUE);
    if (g_hFont) DeleteObject(g_hFont);
    g_hFont = hNew;
    UpdateStatusBar();
}

void ResizeLayout() {
    RECT rc{};
    GetClientRect(g_hwndMain, &rc);
    int statusH = 0;
    if (g_showStatus && g_hwndStatus) {
        SendMessageW(g_hwndStatus, WM_SIZE, 0, 0);
        RECT sr{};
        GetWindowRect(g_hwndStatus, &sr);
        statusH = sr.bottom - sr.top;
        int w = rc.right - rc.left;
        if (g_era <= ShellEra::LunaXP) {
            int parts[2] = { w - 140, -1 };
            SendMessageW(g_hwndStatus, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(parts));
        } else {
            int parts[4] = { w - 310, w - 240, w - 110, -1 };
            SendMessageW(g_hwndStatus, SB_SETPARTS, 4, reinterpret_cast<LPARAM>(parts));
        }
    }
    MoveWindow(g_hwndEdit, 0, 0, rc.right - rc.left, (rc.bottom - rc.top) - statusH, TRUE);
}

std::wstring GetEditorText() {
    int len = GetWindowTextLengthW(g_hwndEdit);
    std::wstring buf(len + 1, L'\0');
    GetWindowTextW(g_hwndEdit, buf.data(), len + 1);
    buf.resize(len);
    return buf;
}

void DoOpenPath(const std::wstring& path) {
    LoadedDocument doc = LoadTextFile(path);
    g_filePath = path;
    g_eol = doc.eol;
    g_encoding = doc.encoding;
    SetWindowTextW(g_hwndEdit, doc.text.c_str());
    g_dirty = false;
    UpdateTitle();
    UpdateStatusBar();
}

void DoOpenDialog() {
    wchar_t file[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwndMain;
    ofn.lpstrFilter = L"Text & Code Files\0*.txt;*.log;*.md;*.c;*.cpp;*.h;*.sh;*.py;*.json;*.xml;*.ini\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) DoOpenPath(file);
}

bool DoSave(bool saveAs) {
    if (saveAs || g_filePath.empty()) {
        wchar_t file[MAX_PATH] = L"Untitled.txt";
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_hwndMain;
        ofn.lpstrFilter = L"Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
        ofn.lpstrFile = file;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = L"txt";
        ofn.Flags = OFN_OVERWRITEPROMPT;
        if (!GetSaveFileNameW(&ofn)) return false;
        g_filePath = file;
    }
    if (SaveTextFile(g_filePath, GetEditorText(), g_eol, g_encoding)) {
        g_dirty = false;
        UpdateTitle();
        return true;
    }
    MessageBoxW(g_hwndMain, L"Failed to save file.", L"Notepad", MB_ICONERROR);
    return false;
}

HMENU BuildMenus() {
    HMENU hMenu = CreateMenu();
    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, ID_FILE_NEW, L"&New\tCtrl+N");
    AppendMenuW(hFile, MF_STRING, ID_FILE_OPEN, L"&Open...\tCtrl+O");
    AppendMenuW(hFile, MF_STRING, ID_FILE_SAVE, L"&Save\tCtrl+S");
    AppendMenuW(hFile, MF_STRING, ID_FILE_SAVEAS, L"Save &As...\tCtrl+Shift+S");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, ID_FILE_EXIT, L"E&xit");

    HMENU hEdit = CreatePopupMenu();
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_UNDO, L"&Undo\tCtrl+Z");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_CUT, L"Cu&t\tCtrl+X");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_COPY, L"&Copy\tCtrl+C");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_PASTE, L"&Paste\tCtrl+V");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_SELECTALL, L"Select &All\tCtrl+A");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_TIMEDATE, L"Time/&Date\tF5");

    HMENU hFmt = CreatePopupMenu();
    AppendMenuW(hFmt, MF_STRING, ID_FMT_TOGGLE_EOL, L"Toggle &Line Ending (CRLF / LF)\tCtrl+L");

    HMENU hView = CreatePopupMenu();
    AppendMenuW(hView, MF_STRING, ID_VIEW_ZOOMIN, L"Zoom &In\tCtrl++");
    AppendMenuW(hView, MF_STRING, ID_VIEW_ZOOMOUT, L"Zoom &Out\tCtrl+-");
    AppendMenuW(hView, MF_STRING, ID_VIEW_ZOOMRESET, L"&Restore Default Zoom\tCtrl+0");
    AppendMenuW(hView, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hView, MF_STRING | MF_CHECKED, ID_VIEW_STATUSBAR, L"&Status Bar");
    AppendMenuW(hView, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hView, MF_STRING, ID_TOOLS_TERMINAL, L"Open Folder in &Linux Terminal\tCtrl+T");

    HMENU hHelp = CreatePopupMenu();
    AppendMenuW(hHelp, MF_STRING, ID_HELP_ABOUT, L"&About Notepad");

    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), L"&File");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hEdit), L"&Edit");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFmt), L"F&ormat");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hView), L"&View");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hHelp), L"&Help");
    return hMenu;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hwndMain = hwnd;
            g_hwndEdit = CreateWindowExW(
                (g_era <= ShellEra::LunaXP) ? WS_EX_CLIENTEDGE : 0,
                L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_hwndEdit, EM_SETLIMITTEXT, 0, 0);

            g_hwndStatus = CreateWindowExW(
                0, STATUSCLASSNAMEW, nullptr,
                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(2), GetModuleHandleW(nullptr), nullptr);

            g_fontPt = (g_era <= ShellEra::LunaXP) ? 10 : 11;
            ApplyEditorFont();
            ResizeLayout();
            UpdateTitle();
            UpdateStatusBar();
            return 0;
        }
        case WM_SIZE:
            ResizeLayout();
            return 0;
        case WM_SETFOCUS:
            SetFocus(g_hwndEdit);
            return 0;
        case WM_COMMAND: {
            if (HIWORD(wParam) == EN_CHANGE && reinterpret_cast<HWND>(lParam) == g_hwndEdit) {
                if (!g_dirty) { g_dirty = true; UpdateTitle(); }
                UpdateStatusBar();
                return 0;
            }
            switch (LOWORD(wParam)) {
                case ID_FILE_NEW:
                    SetWindowTextW(g_hwndEdit, L"");
                    g_filePath.clear();
                    g_dirty = false;
                    UpdateTitle();
                    break;
                case ID_FILE_OPEN: DoOpenDialog(); break;
                case ID_FILE_SAVE: DoSave(false); break;
                case ID_FILE_SAVEAS: DoSave(true); break;
                case ID_FILE_EXIT: PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
                case ID_EDIT_UNDO: SendMessageW(g_hwndEdit, WM_UNDO, 0, 0); break;
                case ID_EDIT_CUT: SendMessageW(g_hwndEdit, WM_CUT, 0, 0); break;
                case ID_EDIT_COPY: SendMessageW(g_hwndEdit, WM_COPY, 0, 0); break;
                case ID_EDIT_PASTE: SendMessageW(g_hwndEdit, WM_PASTE, 0, 0); break;
                case ID_EDIT_SELECTALL: SendMessageW(g_hwndEdit, EM_SETSEL, 0, -1); break;
                case ID_EDIT_TIMEDATE: {
                    SYSTEMTIME st{}; GetLocalTime(&st);
                    wchar_t dt[64];
                    wsprintfW(dt, L"%02d:%02d %04d-%02d-%02d", st.wHour, st.wMinute, st.wYear, st.wMonth, st.wDay);
                    SendMessageW(g_hwndEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(dt));
                    break;
                }
                case ID_FMT_TOGGLE_EOL:
                    g_eol = (g_eol == LineEnding::LF) ? LineEnding::CRLF : LineEnding::LF;
                    g_dirty = true;
                    UpdateTitle();
                    break;
                case ID_VIEW_ZOOMIN:
                    if (g_fontPt < 36) { g_fontPt += 2; ApplyEditorFont(); }
                    break;
                case ID_VIEW_ZOOMOUT:
                    if (g_fontPt > 7) { g_fontPt -= 2; ApplyEditorFont(); }
                    break;
                case ID_VIEW_ZOOMRESET:
                    g_fontPt = (g_era <= ShellEra::LunaXP) ? 10 : 11;
                    ApplyEditorFont();
                    break;
                case ID_VIEW_STATUSBAR:
                    g_showStatus = !g_showStatus;
                    ShowWindow(g_hwndStatus, g_showStatus ? SW_SHOW : SW_HIDE);
                    CheckMenuItem(GetMenu(hwnd), ID_VIEW_STATUSBAR, g_showStatus ? MF_CHECKED : MF_UNCHECKED);
                    ResizeLayout();
                    break;
                case ID_TOOLS_TERMINAL:
                    ShellExecuteW(hwnd, L"open", L"xterm", nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                case ID_HELP_ABOUT: {
                    std::wstring msgText = L"PrismShell Notepad\nDetected Shell Era: ";
                    msgText += EraName(g_era);
                    msgText += L"\n\nClean-room Win32/Linux editor with automatic UTF-8 & LF/CRLF support.";
                    MessageBoxW(hwnd, msgText.c_str(), L"About Notepad", MB_ICONINFORMATION);
                    break;
                }
            }
            UpdateStatusBar();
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
    g_era = DetectShellEra();
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"PrismNotepadClass";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Untitled - Notepad",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 860, 580,
        nullptr, BuildMenus(), hInst, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    if (lpCmdLine && lpCmdLine[0]) {
        std::wstring arg = lpCmdLine;
        if (arg.size() >= 2 && arg.front() == L'"' && arg.back() == L'"')
            arg = arg.substr(1, arg.size() - 2);
        DoOpenPath(arg);
    }

    ACCEL accels[] = {
        { FCONTROL | FVIRTKEY, 'N', ID_FILE_NEW },
        { FCONTROL | FVIRTKEY, 'O', ID_FILE_OPEN },
        { FCONTROL | FVIRTKEY, 'S', ID_FILE_SAVE },
        { FCONTROL | FVIRTKEY, 'L', ID_FMT_TOGGLE_EOL },
        { FCONTROL | FVIRTKEY, 'T', ID_TOOLS_TERMINAL },
        { FCONTROL | FVIRTKEY, VK_OEM_PLUS, ID_VIEW_ZOOMIN },
        { FCONTROL | FVIRTKEY, VK_OEM_MINUS, ID_VIEW_ZOOMOUT },
        { FCONTROL | FVIRTKEY, '0', ID_VIEW_ZOOMRESET },
        { FVIRTKEY, VK_F5, ID_EDIT_TIMEDATE }
    };
    HACCEL hAccel = CreateAcceleratorTableW(accels, _countof(accels));
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!TranslateAcceleratorW(hwnd, hAccel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (msg.message == WM_KEYUP || msg.message == WM_LBUTTONUP) UpdateStatusBar();
    }
    if (hAccel) DestroyAcceleratorTable(hAccel);
    if (g_hFont) DeleteObject(g_hFont);
    return static_cast<int>(msg.wParam);
}
