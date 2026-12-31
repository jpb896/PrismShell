/* Write Start menu shortcuts for session/linux-apps.c through IShellLinkW.
 * Reads UTF-8 lines from standard input, one shortcut each, with tab-separated
 * fields: LINK TARGET ARGUMENTS WORKING-DIRECTORY ICON DESCRIPTION (Windows
 * paths; empty fields are left unset; ICON may end in |INDEX to take another
 * icon of the file than its first). Creates the link's folder as needed and
 * prints "ok LINK" or "fail HRESULT LINK" per line. Public Win32 APIs only.
 * Lines that begin with "!" do other things for session/linux-apps.c, and answer
 * with their first field in place of LINK:
 *   !program FILE SOURCE NAME ICON     a copy of the program SOURCE with a name and an icon of its own
 *   !set KEY NAME DATA                 a string in HKEY_LOCAL_MACHINE (NAME empty: the default value)
 *   !clear KEY NAME DATA               takes it out, if it still has DATA, and the keys that are empty then
 *   !default .EXT CLASS                CLASS opens .EXT files, if nothing does so far
 *   !undefault .EXT CLASS              undoes that
 *   !protocol NAME COMMAND             COMMAND opens the addresses NAME:..., if nothing does so far
 *   !unprotocol NAME COMMAND           undoes that
 *   !changed                           tells the shell that the file types have changed
 * session/network-shortcuts.c writes its shortcuts with it too. */
#ifndef UNICODE
#define UNICODE
#endif
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum { LINK, TARGET, ARGUMENTS, DIRECTORY, ICON, DESCRIPTION, FIELDS };

static HRESULT save(WCHAR **field)
{
    WCHAR folder[MAX_PATH], *slash;
    IShellLinkW *link;
    IPersistFile *persist;
    HRESULT hr;
    int error;

    if (wcslen(field[LINK]) >= MAX_PATH) return E_INVALIDARG;
    wcscpy(folder, field[LINK]);
    if (!(slash = wcsrchr(folder, '\\'))) return E_INVALIDARG;
    *slash = 0;
    error = SHCreateDirectoryExW(NULL, folder, NULL);
    if (error != ERROR_SUCCESS && error != ERROR_ALREADY_EXISTS) return HRESULT_FROM_WIN32(error);
    hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link);
    if (FAILED(hr)) return hr;
    hr = IShellLinkW_SetPath(link, field[TARGET]);
    if (SUCCEEDED(hr)) hr = IShellLinkW_SetArguments(link, field[ARGUMENTS]);
    if (SUCCEEDED(hr) && *field[DIRECTORY]) hr = IShellLinkW_SetWorkingDirectory(link, field[DIRECTORY]);
    if (SUCCEEDED(hr) && *field[ICON])
    {
        WCHAR *bar = wcsrchr(field[ICON], '|');
        if (bar) *bar = 0;
        hr = IShellLinkW_SetIconLocation(link, field[ICON], bar ? _wtoi(bar + 1) : 0);
    }
    if (SUCCEEDED(hr) && *field[DESCRIPTION]) hr = IShellLinkW_SetDescription(link, field[DESCRIPTION]);
    if (SUCCEEDED(hr)) hr = IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&persist);
    if (SUCCEEDED(hr))
    {
        hr = IPersistFile_Save(persist, field[LINK], TRUE);
        IPersistFile_Release(persist);
    }
    IShellLinkW_Release(link);
    if (SUCCEEDED(hr)) SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, field[LINK], NULL);
    return hr;
}

/* What Windows reads from a program's file: its icon and its name, for the lists of programs
 * ("Open With", Default Programs). */
struct version
{
    BYTE data[4096];
    DWORD size;
};

/* Begin a block of a version resource, with a text for a value or none; its place, for end(). */
static DWORD begin(struct version *v, const WCHAR *key, const WCHAR *text)
{
    DWORD at = v->size = (v->size + 3) & ~3u, bytes = (wcslen(key) + 1) * sizeof(WCHAR);
    WORD *header = (WORD *)(v->data + at);
    header[1] = text ? wcslen(text) + 1 : 0;
    header[2] = 1;
    memcpy(header + 3, key, bytes);
    v->size = (at + 6 + bytes + 3) & ~3u;
    if (text)
    {
        memcpy(v->data + v->size, text, header[1] * sizeof(WCHAR));
        v->size += header[1] * sizeof(WCHAR);
    }
    return at;
}

static void end(struct version *v, DWORD at)
{
    *(WORD *)(v->data + at) = v->size - at;
}

static void add_text(struct version *v, const WCHAR *key, const WCHAR *text)
{
    WCHAR shortened[256];
    lstrcpynW(shortened, text, ARRAYSIZE(shortened));
    end(v, begin(v, key, shortened));
}

static BOOL add_version(HANDLE update, const WCHAR *file, const WCHAR *name)
{
    static struct version v;
    const WCHAR *base = wcsrchr(file, '\\');
    DWORD root, strings, table, *translation;
    VS_FIXEDFILEINFO *fixed;

    memset(&v, 0, sizeof(v));
    root = begin(&v, L"VS_VERSION_INFO", NULL);
    ((WORD *)v.data)[1] = sizeof(*fixed);
    ((WORD *)v.data)[2] = 0;
    fixed = (VS_FIXEDFILEINFO *)(v.data + v.size);
    fixed->dwSignature = VS_FFI_SIGNATURE;
    fixed->dwStrucVersion = VS_FFI_STRUCVERSION;
    fixed->dwFileVersionMS = fixed->dwProductVersionMS = 0x10000;
    fixed->dwFileFlagsMask = VS_FFI_FILEFLAGSMASK;
    fixed->dwFileOS = VOS_NT_WINDOWS32;
    fixed->dwFileType = VFT_APP;
    v.size += sizeof(*fixed);
    strings = begin(&v, L"StringFileInfo", NULL);
    table = begin(&v, L"040904B0", NULL);
    add_text(&v, L"CompanyName", L"Linux application");
    add_text(&v, L"FileDescription", name);
    add_text(&v, L"FileVersion", L"1.0");
    add_text(&v, L"OriginalFilename", base ? base + 1 : file);
    add_text(&v, L"ProductName", name);
    end(&v, table);
    end(&v, strings);
    strings = begin(&v, L"VarFileInfo", NULL);
    table = begin(&v, L"Translation", NULL);
    ((WORD *)(v.data + table))[1] = sizeof(*translation);
    ((WORD *)(v.data + table))[2] = 0;
    translation = (DWORD *)(v.data + v.size);
    *translation = MAKELONG(0x409, 1200);
    v.size += sizeof(*translation);
    end(&v, table);
    end(&v, strings);
    end(&v, root);
    return UpdateResourceW(update, (WCHAR *)RT_VERSION, MAKEINTRESOURCEW(1), 0x409, v.data, v.size);
}

/* The pictures of an .ico file, and their list, which has numbers where the file has offsets. */
static BOOL add_icon(HANDLE update, const WCHAR *file)
{
    HANDLE handle = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size, got = 0, i, count;
    BYTE *data = NULL, group[6 + 14 * 16];
    BOOL ok = FALSE;

    if (handle == INVALID_HANDLE_VALUE) return FALSE;
    size = GetFileSize(handle, NULL);
    if (size >= 6 && size < 16 << 20 && (data = malloc(size)) && ReadFile(handle, data, size, &got, NULL) && got == size)
    {
        count = ((WORD *)data)[2];
        ok = count && count <= 16 && size >= 6 + 16 * count;
        memcpy(group, data, 6);
        for (i = 0; ok && i < count; i++)
        {
            const BYTE *entry = data + 6 + 16 * i;
            DWORD length = *(const DWORD *)(entry + 8), offset = *(const DWORD *)(entry + 12);
            memcpy(group + 6 + 14 * i, entry, 12);
            *(WORD *)(group + 6 + 14 * i + 12) = i + 1;
            ok = offset <= size && length <= size - offset &&
                 UpdateResourceW(update, (WCHAR *)RT_ICON, MAKEINTRESOURCEW(i + 1), 0, data + offset, length);
        }
        ok = ok && UpdateResourceW(update, (WCHAR *)RT_GROUP_ICON, MAKEINTRESOURCEW(1), 0, group, 6 + 14 * count);
    }
    free(data);
    CloseHandle(handle);
    return ok;
}

static HRESULT last_error(void)
{
    DWORD error = GetLastError();
    return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
}

/* Explorer keeps the names of programs that it has shown; an old one would stay. */
static void forget_name(const WCHAR *file)
{
    static const WCHAR *const caches[] = {
        L"Software\\Microsoft\\Windows\\Shell\\MuiCache", /* Windows Vista */
        L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\Shell\\MuiCache", /* Windows 7 */
    };
    WCHAR name[MAX_PATH + 32];
    HKEY key;
    for (int i = 0; i < 2; i++)
    {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, caches[i], 0, KEY_SET_VALUE | KEY_WOW64_64KEY, &key)) continue;
        RegDeleteValueW(key, file);
        RegDeleteValueW(key, wcscat(wcscpy(name, file), L".FriendlyAppName")); /* Windows 8 */
        RegDeleteValueW(key, wcscat(wcscpy(name, file), L".ApplicationCompany"));
        RegCloseKey(key);
    }
}

static HRESULT make_program(const WCHAR *file, const WCHAR *source, const WCHAR *name, const WCHAR *icon)
{
    WCHAR temporary[MAX_PATH];
    HANDLE update;
    HRESULT hr = S_OK;
    BOOL ok;

    if (wcslen(file) + 5 > MAX_PATH) return E_INVALIDARG;
    wcscat(wcscpy(temporary, file), L".new");
    if (!CopyFileW(source, temporary, FALSE)) return last_error();
    if ((update = BeginUpdateResourceW(temporary, FALSE)))
    {
        /* An icon that cannot be read is none; the program works without it. */
        if (*icon) add_icon(update, icon);
        ok = add_version(update, file, name);
        if (!ok) hr = last_error();
        if (!EndUpdateResourceW(update, !ok) && ok) hr = last_error();
    }
    else hr = last_error();
    if (SUCCEEDED(hr) && !MoveFileExW(temporary, file, MOVEFILE_REPLACE_EXISTING)) hr = last_error();
    if (FAILED(hr)) DeleteFileW(temporary);
    else forget_name(file);
    return hr;
}

/* The registry: the 64-bit programs' part, where the shells look. */
static HRESULT set_text(const WCHAR *path, const WCHAR *name, const WCHAR *data)
{
    HKEY key;
    LONG error = RegCreateKeyExW(HKEY_LOCAL_MACHINE, path, 0, NULL, 0, KEY_WRITE | KEY_WOW64_64KEY, NULL, &key, NULL);
    if (error) return HRESULT_FROM_WIN32(error);
    error = RegSetValueExW(key, *name ? name : NULL, 0, REG_SZ, (const BYTE *)data, (wcslen(data) + 1) * sizeof(WCHAR));
    RegCloseKey(key);
    return HRESULT_FROM_WIN32(error);
}

/* FALSE, and an empty text, where there is no such string. */
static BOOL get_text(const WCHAR *path, const WCHAR *name, WCHAR *data, DWORD count)
{
    DWORD size = (count - 1) * sizeof(WCHAR), type;
    BOOL found = FALSE;
    HKEY key;

    memset(data, 0, count * sizeof(WCHAR));
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_WOW64_64KEY, &key)) return FALSE;
    found = !RegQueryValueExW(key, *name ? name : NULL, NULL, &type, (BYTE *)data, &size) &&
            (type == REG_SZ || type == REG_EXPAND_SZ);
    if (!found) *data = 0;
    RegCloseKey(key);
    return found;
}

static HRESULT clear_text(const WCHAR *path, const WCHAR *name, const WCHAR *data)
{
    WCHAR current[2048], parent[1024], *slash;
    HKEY key;

    if (wcslen(path) >= ARRAYSIZE(parent)) return E_INVALIDARG;
    if (!get_text(path, name, current, ARRAYSIZE(current)) || wcscmp(current, data)) return S_OK;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &key)) return S_OK;
    RegDeleteValueW(key, *name ? name : NULL);
    RegCloseKey(key);
    /* Not the first two parts: they are not this program's. */
    wcscpy(parent, path);
    while ((slash = wcsrchr(parent, '\\')) && wcschr(parent, '\\') != slash)
    {
        DWORD keys = 1, values = 1;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, parent, 0, KEY_READ | KEY_WOW64_64KEY, &key)) break;
        RegQueryInfoKeyW(key, NULL, NULL, NULL, &keys, NULL, NULL, &values, NULL, NULL, NULL, NULL);
        RegCloseKey(key);
        if (keys || values || RegDeleteKeyExW(HKEY_LOCAL_MACHINE, parent, KEY_WOW64_64KEY, 0)) break;
        *slash = 0;
    }
    return S_OK;
}

#define CLASSES L"Software\\Classes\\"
#define BEFORE L"Software\\win4wine\\LinuxApps\\Before" /* the classes that !default has replaced */

/* Whether files of CLASS can be opened. */
static BOOL opens(const WCHAR *class)
{
    WCHAR path[512], verb[128], command[1024];
    if (!*class || wcslen(class) > 200) return FALSE;
    /* A shell extension does it: Windows Vista's compressed folders */
    swprintf(path, ARRAYSIZE(path), CLASSES L"%ls\\CLSID", class);
    if (get_text(path, L"", command, ARRAYSIZE(command)) && *command) return TRUE;
    swprintf(path, ARRAYSIZE(path), CLASSES L"%ls\\shell", class);
    get_text(path, L"", verb, ARRAYSIZE(verb));
    if (!*verb) wcscpy(verb, L"open");
    swprintf(path, ARRAYSIZE(path), CLASSES L"%ls\\shell\\%ls\\command", class, verb);
    if (get_text(path, L"", command, ARRAYSIZE(command)) && *command) return TRUE;
    if (get_text(path, L"DelegateExecute", command, ARRAYSIZE(command)) && *command) return TRUE;
    swprintf(path, ARRAYSIZE(path), CLASSES L"%ls\\shell\\%ls\\DropTarget", class, verb);
    return get_text(path, L"Clsid", command, ARRAYSIZE(command)) && *command;
}

static HRESULT set_default(const WCHAR *extension, const WCHAR *class)
{
    WCHAR path[256], current[512];
    HRESULT hr;
    if (wcslen(extension) > 100) return E_INVALIDARG;
    wcscat(wcscpy(path, CLASSES), extension);
    get_text(path, L"", current, ARRAYSIZE(current));
    if (!wcscmp(current, class) || opens(current)) return S_OK;
    if (*current && wcsncmp(current, L"Linux.", 6) && FAILED(hr = set_text(BEFORE, extension, current))) return hr;
    return set_text(path, L"", class);
}

static HRESULT undo_default(const WCHAR *extension, const WCHAR *class)
{
    WCHAR path[256], current[512], before[512];
    HRESULT hr;
    if (wcslen(extension) > 100) return E_INVALIDARG;
    wcscat(wcscpy(path, CLASSES), extension);
    get_text(path, L"", current, ARRAYSIZE(current));
    if (wcscmp(current, class)) return S_OK;
    if (!get_text(BEFORE, extension, before, ARRAYSIZE(before))) return clear_text(path, L"", class);
    hr = set_text(path, L"", before);
    return SUCCEEDED(hr) ? clear_text(BEFORE, extension, before) : hr;
}

static HRESULT protocol(const WCHAR *name, const WCHAR *command, BOOL undo)
{
    WCHAR path[256], command_path[300], current[1024];
    HRESULT hr;
    if (wcslen(name) > 100) return E_INVALIDARG;
    wcscat(wcscpy(path, CLASSES), name);
    wcscat(wcscpy(command_path, path), L"\\shell\\open\\command");
    if (undo)
    {
        if (!get_text(command_path, L"", current, ARRAYSIZE(current)) || wcscmp(current, command)) return S_OK;
        clear_text(path, L"URL Protocol", L"");
        return clear_text(command_path, L"", command);
    }
    if (get_text(command_path, L"", current, ARRAYSIZE(current)) && *current) return S_OK;
    if (FAILED(hr = set_text(path, L"URL Protocol", L""))) return hr;
    return set_text(command_path, L"", command);
}

static HRESULT other(WCHAR **field, int count)
{
    if (count == 5 && !wcscmp(field[0], L"!program")) return make_program(field[1], field[2], field[3], field[4]);
    if (count == 4 && !wcscmp(field[0], L"!set")) return set_text(field[1], field[2], field[3]);
    if (count == 4 && !wcscmp(field[0], L"!clear")) return clear_text(field[1], field[2], field[3]);
    if (count == 3 && !wcscmp(field[0], L"!default")) return set_default(field[1], field[2]);
    if (count == 3 && !wcscmp(field[0], L"!undefault")) return undo_default(field[1], field[2]);
    if (count == 3 && !wcscmp(field[0], L"!protocol")) return protocol(field[1], field[2], FALSE);
    if (count == 3 && !wcscmp(field[0], L"!unprotocol")) return protocol(field[1], field[2], TRUE);
    if (count == 1 && !wcscmp(field[0], L"!changed"))
    {
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
        return S_OK;
    }
    return E_INVALIDARG;
}

int wmain(void)
{
    static char line[32768];
    static WCHAR wide[32768];
    int failures = 0;

    if (FAILED(CoInitialize(NULL))) return 2;
    while (fgets(line, sizeof(line), stdin))
    {
        WCHAR *field[FIELDS], *cursor = wide;
        char utf8[4 * MAX_PATH];
        int count;

        line[strcspn(line, "\r\n")] = 0;
        if (!*line) continue;
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line, -1, wide, ARRAYSIZE(wide)))
        {
            printf("fail invalid-utf8\n");
            failures++;
            continue;
        }
        for (count = 0; count < FIELDS; count++)
        {
            field[count] = cursor;
            if (!(cursor = wcschr(cursor, '\t'))) break;
            *cursor++ = 0;
        }
        WideCharToMultiByte(CP_UTF8, 0, field[*wide == '!' && count ? 1 : LINK], -1, utf8, sizeof(utf8), NULL, NULL);
        if (count != FIELDS - 1 && *wide != '!')
        {
            printf("fail fields %s\n", utf8);
            failures++;
            continue;
        }
        HRESULT hr = *wide == '!' ? other(field, count + 1) : save(field);
        if (SUCCEEDED(hr)) printf("ok %s\n", utf8);
        else
        {
            printf("fail %#lx %s\n", (unsigned long)hr, utf8);
            failures++;
        }
        fflush(stdout);
    }
    CoUninitialize();
    return failures ? 1 : 0;
}
