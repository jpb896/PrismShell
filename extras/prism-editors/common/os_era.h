#pragma once
#include <windows.h>

enum class ShellEra {
    Classic2K,   // Windows 2000 (5.0)
    LunaXP,      // Windows XP (5.1 / 5.2)
    AeroWin7,    // Windows Vista / 7 (6.0 / 6.1)
    ModernWin10  // Windows 8 / 10 / 11 (6.2+)
};

inline ShellEra DetectShellEra() {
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
