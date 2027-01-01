#pragma once
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

inline HICON LoadSystemIcon(const wchar_t* dll, int index, bool largeIcon) {
    HICON hLarge = nullptr, hSmall = nullptr;
    UINT count = ExtractIconExW(dll, index, largeIcon ? &hLarge : nullptr, largeIcon ? nullptr : &hSmall, 1);
    if (count > 0) {
        return largeIcon ? hLarge : hSmall;
    }
    return nullptr;
}

inline void ApplyWindowShellIcons(HWND hwnd, int shell32Index, const wchar_t* customExe = nullptr, int customResId = 1) {
    if (customExe) {
        HMODULE hMod = LoadLibraryExW(customExe, nullptr, LOAD_LIBRARY_AS_DATAFILE);
        if (hMod) {
            HICON hBig = static_cast<HICON>(LoadImageW(hMod, MAKEINTRESOURCEW(customResId), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
            HICON hSmall = static_cast<HICON>(LoadImageW(hMod, MAKEINTRESOURCEW(customResId), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
            if (hBig && hSmall) {
                SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
                SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
                FreeLibrary(hMod);
                return;
            }
            FreeLibrary(hMod);
        }
    }
    HICON hBig = LoadSystemIcon(L"shell32.dll", shell32Index, true);
    HICON hSmall = LoadSystemIcon(L"shell32.dll", shell32Index, false);
    if (!hBig) hBig = LoadIconW(nullptr, IDI_APPLICATION);
    if (!hSmall) hSmall = LoadIconW(nullptr, IDI_APPLICATION);
    SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
}

// Builds a 16x16 HIMAGELIST from shell32.dll icons with automatic ComCtl32 fallback
inline HIMAGELIST CreateWriterToolbarImageList() {
    HIMAGELIST himl = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 6, 2);
    // Indices in shell32.dll: 0=New Doc, 4=Open Folder, 6=Save/Floppy, 16=Print, 22=Find
    const int indices[] = { 0, 4, 6, 16, 22 };
    for (int idx : indices) {
        HICON hIcon = LoadSystemIcon(L"shell32.dll", idx, false);
        if (!hIcon) hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        ImageList_AddIcon(himl, hIcon);
        DestroyIcon(hIcon);
    }
    return himl;
}

