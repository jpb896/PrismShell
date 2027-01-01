#pragma once
#include <windows.h>
#include <cwctype>
#include <string>

enum class ShellEra {
    Classic2K,   // Windows 2000 (5.0)
    LunaXP,      // Windows XP (5.1 / 5.2)
    AeroWin7,    // Windows Vista / 7 (6.0 / 6.1)
    ModernWin10  // Windows 8 / 10 / 11 (6.2+)
};

inline ShellEra DetectShellEra() {
    // 1. Check win4wine shell env vars or WINEPREFIX name (e.g. win7, xp, win2k, reactos)
    const wchar_t* vars[] = { L"W4W_SHELL", L"WIN4WINE_SHELL", L"WINEPREFIX" };
    for (const wchar_t* var : vars) {
        wchar_t buf[512] = {};
        if (GetEnvironmentVariableW(var, buf, 512) > 0) {
            std::wstring val(buf);
            for (auto& ch : val) ch = towlower(ch);
            if (val.find(L"win2k") != std::wstring::npos || val.find(L"2000") != std::wstring::npos)
                return ShellEra::Classic2K;
            if (val.find(L"xp") != std::wstring::npos || val.find(L"reactos") != std::wstring::npos)
                return ShellEra::LunaXP;
            if (val.find(L"win7") != std::wstring::npos || val.find(L"vista") != std::wstring::npos)
                return ShellEra::AeroWin7;
            if (val.find(L"win10") != std::wstring::npos || val.find(L"win11") != std::wstring::npos)
                return ShellEra::ModernWin10;
        }
    }

    // 2. Fallback to RtlGetVersion()
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    OSVERSIONINFOW osvi{};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll) {
        auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
        if (fn && fn(&osvi) == 0) {
            if (osvi.dwMajorVersion < 5 || (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 0))
                return ShellEra::Classic2K;
            if (osvi.dwMajorVersion == 5)
                return ShellEra::LunaXP;
            if (osvi.dwMajorVersion == 6 && osvi.dwMinorVersion <= 1)
                return ShellEra::AeroWin7;
            return ShellEra::ModernWin10;
        }
    }
    return ShellEra::AeroWin7;
}

inline const wchar_t* EraName(ShellEra era) {
    switch (era) {
        case ShellEra::Classic2K:   return L"Windows 2000 Classic";
        case ShellEra::LunaXP:      return L"Windows XP Luna";
        case ShellEra::AeroWin7:    return L"Windows 7 Aero";
        case ShellEra::ModernWin10: return L"Windows 10/11 Modern";
    }
    return L"Windows";
}
