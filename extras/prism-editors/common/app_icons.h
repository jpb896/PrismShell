#pragma once
#include <windows.h>
#include "os_era.h"

// Icon resources (app.rc): 1 = Windows 7 (also the .exe's icon), 2 = XP, 3 = 2000.
// Vista, 8 and 10 use the Windows 7 set for now.
inline void ApplyEraIcons(HWND hwnd, ShellEra era) {
    int id = era == ShellEra::Win2000 ? 3 : era == ShellEra::WinXP ? 2 : 1;
    auto load = [id](int metric) {
        int s = GetSystemMetrics(metric);
        return LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(id), IMAGE_ICON, s, s, LR_SHARED);
    };
    SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(load(SM_CXICON)));
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(load(SM_CXSMICON)));
}
