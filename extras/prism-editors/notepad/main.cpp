#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <cwctype>
#include <cstring>
#include <string>
#include "../common/os_era.h"
#include "../common/file_io.h"
#include "../common/shell_icons.h"
#include "../common/app_icons.h"

enum CmdId {
    ID_FILE_NEW = 101, ID_FILE_OPEN, ID_FILE_SAVE, ID_FILE_SAVEAS, ID_FILE_EXIT,
    ID_EDIT_UNDO = 201, ID_EDIT_CUT, ID_EDIT_COPY, ID_EDIT_PASTE,
    ID_EDIT_FIND, ID_EDIT_FINDNEXT, ID_EDIT_REPLACE, ID_EDIT_GOTO,
    ID_EDIT_SELECTALL, ID_EDIT_TIMEDATE,
    ID_FMT_TOGGLE_EOL = 301,
    ID_VIEW_ZOOMIN = 401, ID_VIEW_ZOOMOUT, ID_VIEW_ZOOMRESET, ID_VIEW_STATUSBAR,
    ID_ERA_2000 = 450, ID_ERA_XP, ID_ERA_VISTA, ID_ERA_7, ID_ERA_8, ID_ERA_10,
    ID_TOOLS_TERMINAL = 501, ID_HELP_ABOUT = 601
};

static ShellEra g_era;
static HWND g_hwndMain, g_hwndEdit, g_hwndStatus, g_hwndFindDlg;
static HFONT g_hFont;
static UINT g_uFindMsg;
static FINDREPLACEW g_fr{};
static wchar_t g_findWhat[256] = {};
static wchar_t g_replaceWith[256] = {};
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

    if (g_era <= ShellEra::Win7) {
        wchar_t infoBuf[96];
        wsprintfW(infoBuf, L" %s | %s (%s)",
                  g_eol == LineEnding::LF ? L"LF" : L"CRLF",
                  g_encoding == TextEncoding::UTF16_LE ? L"UTF-16" : L"UTF-8",
                  EraName(g_era));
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

    const wchar_t* face = (g_era <= ShellEra::WinXP) ? L"Lucida Console" : L"Consolas";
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
        if (g_era <= ShellEra::Win7) {
            int parts[2] = { w - 210, -1 };
            SendMessageW(g_hwndStatus, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(parts));
        } else {
            int parts[4] = { w - 310, w - 240, w - 110, -1 };
            SendMessageW(g_hwndStatus, SB_SETPARTS, 4, reinterpret_cast<LPARAM>(parts));
        }
    }
    MoveWindow(g_hwndEdit, 0, 0, rc.right - rc.left, (rc.bottom - rc.top) - statusH, TRUE);
}

void ApplyEraStyle(ShellEra newEra) {
    g_era = newEra;
    ApplyEraIcons(g_hwndMain, g_era);
    LONG_PTR exStyle = GetWindowLongPtrW(g_hwndEdit, GWL_EXSTYLE);
    if (g_era <= ShellEra::WinVista) exStyle |= WS_EX_CLIENTEDGE;
    else exStyle &= ~WS_EX_CLIENTEDGE;
    SetWindowLongPtrW(g_hwndEdit, GWL_EXSTYLE, exStyle);
    SetWindowPos(g_hwndEdit, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    g_fontPt = (g_era <= ShellEra::WinXP) ? 10 : 11;
    ApplyEditorFont();
    ResizeLayout();

    HMENU hMenu = GetMenu(g_hwndMain);
    CheckMenuRadioItem(hMenu, ID_ERA_2000, ID_ERA_10, ID_ERA_2000 + static_cast<int>(g_era), MF_BYCOMMAND);
}

std::wstring GetEditorText() {
    int len = GetWindowTextLengthW(g_hwndEdit);
    std::wstring buf(len + 1, L'\0');
    GetWindowTextW(g_hwndEdit, buf.data(), len + 1);
    buf.resize(len);
    return buf;
}

bool DoFindNext(bool matchCase) {
    if (!g_findWhat[0]) return false;
    std::wstring text = GetEditorText();
    std::wstring needle = g_findWhat;
    if (!matchCase) {
        for (auto& c : text) c = towlower(c);
        for (auto& c : needle) c = towlower(c);
    }
    DWORD start = 0, end = 0;
    SendMessageW(g_hwndEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    size_t pos = text.find(needle, end);
    if (pos == std::wstring::npos && end > 0) pos = text.find(needle, 0);
    if (pos != std::wstring::npos) {
        SendMessageW(g_hwndEdit, EM_SETSEL, pos, pos + needle.size());
        SendMessageW(g_hwndEdit, EM_SCROLLCARET, 0, 0);
        UpdateStatusBar();
        return true;
    }
    MessageBoxW(g_hwndMain, L"Cannot find the specified text.", L"Notepad", MB_ICONINFORMATION);
    return false;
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

void ShowGoToLineDialog() {
    LRESULT totalLines = SendMessageW(g_hwndEdit, EM_GETLINECOUNT, 0, 0);
    wchar_t prompt[96];
    wsprintfW(prompt, L"Go to line (1 - %d):", static_cast<int>(totalLines));

    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"#32770", L"Go To Line",
                                WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                300, 260, 260, 125, g_hwndMain, nullptr, GetModuleHandleW(nullptr), nullptr);
    CreateWindowExW(0, L"STATIC", prompt, WS_CHILD | WS_VISIBLE, 14, 12, 220, 18, hDlg, nullptr, nullptr, nullptr);
    HWND hBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"1", WS_CHILD | WS_VISIBLE | ES_NUMBER, 14, 34, 220, 22, hDlg, reinterpret_cast<HMENU>(10), nullptr, nullptr);
    HWND hOk = CreateWindowExW(0, L"BUTTON", L"Go To", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 154, 64, 80, 24, hDlg, reinterpret_cast<HMENU>(IDOK), nullptr, nullptr);
    SendMessageW(hBox, EM_SETSEL, 0, -1);
    SetFocus(hBox);
    EnableWindow(g_hwndMain, FALSE);

    MSG msg{};
    bool done = false;
    while (!done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) done = true;
        else if ((msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) ||
                 (msg.message == WM_LBUTTONUP && msg.hwnd == hOk)) {
            wchar_t num[32] = {};
            GetWindowTextW(hBox, num, 32);
            int target = _wtoi(num);
            if (target >= 1 && target <= totalLines) {
                LRESULT idx = SendMessageW(g_hwndEdit, EM_LINEINDEX, target - 1, 0);
                SendMessageW(g_hwndEdit, EM_SETSEL, idx, idx);
                SendMessageW(g_hwndEdit, EM_SCROLLCARET, 0, 0);
                UpdateStatusBar();
            }
            done = true;
        }
        if (!IsDialogMessageW(hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(g_hwndMain, TRUE);
    DestroyWindow(hDlg);
    SetFocus(g_hwndEdit);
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
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_FIND, L"&Find...\tCtrl+F");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_FINDNEXT, L"Find &Next\tF3");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_REPLACE, L"&Replace...\tCtrl+H");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_GOTO, L"&Go To...\tCtrl+G");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_SELECTALL, L"Select &All\tCtrl+A");
    AppendMenuW(hEdit, MF_STRING, ID_EDIT_TIMEDATE, L"Time/&Date\tF5");

    HMENU hFmt = CreatePopupMenu();
    AppendMenuW(hFmt, MF_STRING, ID_FMT_TOGGLE_EOL, L"Toggle &Line Ending (CRLF / LF)\tCtrl+L");

    HMENU hEraMenu = CreatePopupMenu();
    AppendMenuW(hEraMenu, MF_STRING, ID_ERA_2000, L"Windows &2000");
    AppendMenuW(hEraMenu, MF_STRING, ID_ERA_XP, L"Windows &XP");
    AppendMenuW(hEraMenu, MF_STRING, ID_ERA_VISTA, L"Windows &Vista");
    AppendMenuW(hEraMenu, MF_STRING, ID_ERA_7, L"Windows &7");
    AppendMenuW(hEraMenu, MF_STRING, ID_ERA_8, L"Windows &8 / 8.1");
    AppendMenuW(hEraMenu, MF_STRING, ID_ERA_10, L"Windows &10");

    HMENU hView = CreatePopupMenu();
    AppendMenuW(hView, MF_STRING, ID_VIEW_ZOOMIN, L"Zoom &In\tCtrl++");
    AppendMenuW(hView, MF_STRING, ID_VIEW_ZOOMOUT, L"Zoom &Out\tCtrl+-");
    AppendMenuW(hView, MF_STRING, ID_VIEW_ZOOMRESET, L"&Restore Default Zoom\tCtrl+0");
    AppendMenuW(hView, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hView, MF_STRING | MF_CHECKED, ID_VIEW_STATUSBAR, L"&Status Bar");
    AppendMenuW(hView, MF_POPUP, reinterpret_cast<UINT_PTR>(hEraMenu), L"&Era Style Preview");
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
    if (msg == g_uFindMsg && g_uFindMsg != 0) {
        auto* pfr = reinterpret_cast<FINDREPLACEW*>(lParam);
        if (pfr->Flags & FR_DIALOGTERM) {
            g_hwndFindDlg = nullptr;
        } else if (pfr->Flags & FR_FINDNEXT) {
            DoFindNext((pfr->Flags & FR_MATCHCASE) != 0);
        } else if (pfr->Flags & FR_REPLACE) {
            DWORD s = 0, e = 0;
            SendMessageW(g_hwndEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&s), reinterpret_cast<LPARAM>(&e));
            if (e > s) SendMessageW(g_hwndEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(g_replaceWith));
            DoFindNext((pfr->Flags & FR_MATCHCASE) != 0);
        } else if (pfr->Flags & FR_REPLACEALL) {
            bool matchCase = (pfr->Flags & FR_MATCHCASE) != 0;
            std::wstring text = GetEditorText();
            std::wstring needle = g_findWhat;
            std::wstring hay = text;
            if (!matchCase) {
                for (auto& c : hay) c = towlower(c);
                for (auto& c : needle) c = towlower(c);
            }
            if (!needle.empty()) {
                std::wstring replaced;
                replaced.reserve(text.size());
                size_t pos = 0;
                bool changed = false;
                while (true) {
                    size_t found = hay.find(needle, pos);
                    if (found == std::wstring::npos) {
                        replaced.append(text, pos, std::wstring::npos);
                        break;
                    }
                    replaced.append(text, pos, found - pos);
                    replaced.append(g_replaceWith);
                    pos = found + needle.size();
                    changed = true;
                }
                if (changed) {
                    SetWindowTextW(g_hwndEdit, replaced.c_str());
                    g_dirty = true;
                    UpdateTitle();
                }
            }
        }
        return 0;
    }

    switch (msg) {
        case WM_CREATE: {
            g_hwndMain = hwnd;
            g_uFindMsg = RegisterWindowMessageW(FINDMSGSTRINGW);
            g_hwndEdit = CreateWindowExW(
                0, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_hwndEdit, EM_SETLIMITTEXT, 0, 0);

            g_hwndStatus = CreateWindowExW(
                0, STATUSCLASSNAMEW, nullptr,
                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(2), GetModuleHandleW(nullptr), nullptr);
            ApplyEraStyle(g_era);
            UpdateTitle();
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
            int cmd = LOWORD(wParam);
            if (cmd >= ID_ERA_2000 && cmd <= ID_ERA_10) {
                ApplyEraStyle(static_cast<ShellEra>(cmd - ID_ERA_2000));
                return 0;
            }
            switch (cmd) {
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
                case ID_EDIT_FIND:
                    if (!g_hwndFindDlg) {
                        ZeroMemory(&g_fr, sizeof(g_fr));
                        g_fr.lStructSize = sizeof(g_fr);
                        g_fr.hwndOwner = hwnd;
                        g_fr.lpstrFindWhat = g_findWhat;
                        g_fr.wFindWhatLen = _countof(g_findWhat);
                        g_fr.Flags = FR_DOWN;
                        g_hwndFindDlg = FindTextW(&g_fr);
                    }
                    break;
                case ID_EDIT_FINDNEXT: DoFindNext((g_fr.Flags & FR_MATCHCASE) != 0); break;
                case ID_EDIT_REPLACE:
                    if (!g_hwndFindDlg) {
                        ZeroMemory(&g_fr, sizeof(g_fr));
                        g_fr.lStructSize = sizeof(g_fr);
                        g_fr.hwndOwner = hwnd;
                        g_fr.lpstrFindWhat = g_findWhat;
                        g_fr.lpstrReplaceWith = g_replaceWith;
                        g_fr.wFindWhatLen = _countof(g_findWhat);
                        g_fr.wReplaceWithLen = _countof(g_replaceWith);
                        g_fr.Flags = FR_DOWN;
                        g_hwndFindDlg = ReplaceTextW(&g_fr);
                    }
                    break;
                case ID_EDIT_GOTO: ShowGoToLineDialog(); break;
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
                    g_fontPt = (g_era <= ShellEra::WinXP) ? 10 : 11;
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
                    std::wstring msgText = L"PrismShell Notepad\nActive Shell Era: ";
                    msgText += EraName(g_era);
                    msgText += L"\n\nClean-room Win32/Linux editor with Find/Replace, Go To Line & UTF-8/LF support.";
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
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"PrismNotepadClass";
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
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
        { FCONTROL | FVIRTKEY, 'F', ID_EDIT_FIND },
        { FVIRTKEY, VK_F3, ID_EDIT_FINDNEXT },
        { FCONTROL | FVIRTKEY, 'H', ID_EDIT_REPLACE },
        { FCONTROL | FVIRTKEY, 'G', ID_EDIT_GOTO },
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
        if (g_hwndFindDlg && IsDialogMessageW(g_hwndFindDlg, &msg)) continue;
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

