#pragma once
#include <windows.h>
#include <cwctype>
#include <string>

enum class ShellEra {
    Win2000 = 0, // Windows 2000 (5.0)
    WinXP   = 1, // Windows XP (5.1 / 5.2)
    WinVista= 2, // Windows Vista (6.0)
    Win7    = 3, // Windows 7 (6.1)
    Win8    = 4, // Windows 8 / 8.1 (6.2 / 6.3)
    Win10   = 5  // Windows 10 / 11 (10.0)
};

inline ShellEra DetectShellEra() {
    const wchar_t* vars[] = { L"W4W_SHELL", L"WIN4WINE_SHELL", L"WINEPREFIX" };
    for (const wchar_t* var : vars) {
        wchar_t buf[512] = {};
        if (GetEnvironmentVariableW(var, buf, 512) > 0) {
            std::wstring val(buf);
            for (auto& ch : val) ch = towlower(ch);
            if (val.find(L"win2k") != std::wstring::npos || val.find(L"2000") != std::wstring::npos)
                return ShellEra::Win2000;
            if (val.find(L"xp") != std::wstring::npos || val.find(L"reactos") != std::wstring::npos)
                return ShellEra::WinXP;
            if (val.find(L"vista") != std::wstring::npos)
                return ShellEra::WinVista;
            if (val.find(L"win7") != std::wstring::npos)
                return ShellEra::Win7;
            if (val.find(L"win8") != std::wstring::npos)
                return ShellEra::Win8;
            if (val.find(L"win10") != std::wstring::npos || val.find(L"win11") != std::wstring::npos)
                return ShellEra::Win10;
        }
    }

    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    OSVERSIONINFOW osvi{};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll) {
        auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
        if (fn && fn(&osvi) == 0) {
            if (osvi.dwMajorVersion < 5 || (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 0))
                return ShellEra::Win2000;
            if (osvi.dwMajorVersion == 5)
                return ShellEra::WinXP;
            if (osvi.dwMajorVersion == 6 && osvi.dwMinorVersion == 0)
                return ShellEra::WinVista;
            if (osvi.dwMajorVersion == 6 && osvi.dwMinorVersion == 1)
                return ShellEra::Win7;
            if (osvi.dwMajorVersion == 6 && osvi.dwMinorVersion >= 2)
                return ShellEra::Win8;
            return ShellEra::Win10;
        }
    }
    return ShellEra::Win7;
}

inline const wchar_t* EraName(ShellEra era) {
    switch (era) {
        case ShellEra::Win2000:  return L"Windows 2000";
        case ShellEra::WinXP:    return L"Windows XP";
        case ShellEra::WinVista: return L"Windows Vista";
        case ShellEra::Win7:     return L"Windows 7";
        case ShellEra::Win8:     return L"Windows 8 / 8.1";
        case ShellEra::Win10:    return L"Windows 10";
    }
    return L"Windows";
}
