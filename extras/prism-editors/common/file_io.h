#pragma once
#include <windows.h>
#include <string>
#include <vector>

enum class LineEnding { CRLF, LF };
enum class TextEncoding { UTF8, UTF8_BOM, UTF16_LE };

struct LoadedDocument {
    std::wstring text;
    LineEnding eol = LineEnding::CRLF;
    TextEncoding encoding = TextEncoding::UTF8;
};

inline LoadedDocument LoadTextFile(const std::wstring& path) {
    LoadedDocument doc;
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return doc;

    DWORD size = GetFileSize(hFile, nullptr);
    std::vector<BYTE> buf(size);
    DWORD read = 0;
    if (size > 0) ReadFile(hFile, buf.data(), size, &read, nullptr);
    CloseHandle(hFile);

    if (read >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
        doc.encoding = TextEncoding::UTF16_LE;
        doc.text.assign(reinterpret_cast<const wchar_t*>(buf.data() + 2), (read - 2) / sizeof(wchar_t));
    } else {
        size_t offset = 0;
        if (read >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
            doc.encoding = TextEncoding::UTF8_BOM;
            offset = 3;
        }
        int wlen = MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char*>(buf.data() + offset), static_cast<int>(read - offset), nullptr, 0);
        if (wlen > 0) {
            doc.text.resize(wlen);
            MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char*>(buf.data() + offset), static_cast<int>(read - offset), doc.text.data(), wlen);
        }
    }

    size_t crlfCount = 0, lfOnlyCount = 0;
    std::wstring normalized;
    normalized.reserve(doc.text.size() + 64);
    for (size_t i = 0; i < doc.text.size(); ++i) {
        if (doc.text[i] == L'\r' && i + 1 < doc.text.size() && doc.text[i + 1] == L'\n') {
            ++crlfCount;
            normalized += L"\r\n";
            ++i;
        } else if (doc.text[i] == L'\n') {
            ++lfOnlyCount;
            normalized += L"\r\n";
        } else {
            normalized.push_back(doc.text[i]);
        }
    }
    doc.eol = (lfOnlyCount > crlfCount) ? LineEnding::LF : LineEnding::CRLF;
    doc.text = std::move(normalized);
    return doc;
}

inline bool SaveTextFile(const std::wstring& path, const std::wstring& crlfText, LineEnding eol, TextEncoding enc) {
    std::wstring outText;
    if (eol == LineEnding::LF) {
        outText.reserve(crlfText.size());
        for (size_t i = 0; i < crlfText.size(); ++i) {
            if (crlfText[i] == L'\r' && i + 1 < crlfText.size() && crlfText[i + 1] == L'\n') {
                outText.push_back(L'\n');
                ++i;
            } else {
                outText.push_back(crlfText[i]);
            }
        }
    } else {
        outText = crlfText;
    }

    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    if (enc == TextEncoding::UTF16_LE) {
        BYTE bom[2] = {0xFF, 0xFE};
        WriteFile(hFile, bom, 2, &written, nullptr);
        WriteFile(hFile, outText.data(), static_cast<DWORD>(outText.size() * sizeof(wchar_t)), &written, nullptr);
    } else {
        if (enc == TextEncoding::UTF8_BOM) {
            BYTE bom[3] = {0xEF, 0xBB, 0xBF};
            WriteFile(hFile, bom, 3, &written, nullptr);
        }
        int len = WideCharToMultiByte(CP_UTF8, 0, outText.data(), static_cast<int>(outText.size()), nullptr, 0, nullptr, nullptr);
        if (len > 0) {
            std::string utf8(len, '\0');
            WideCharToMultiByte(CP_UTF8, 0, outText.data(), static_cast<int>(outText.size()), utf8.data(), len, nullptr, nullptr);
            WriteFile(hFile, utf8.data(), len, &written, nullptr);
        }
    }
    CloseHandle(hFile);
    return true;
}
