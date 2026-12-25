#pragma once
#ifndef THEWALL2_FILEIO_HPP
#define THEWALL2_FILEIO_HPP

// Небольшой слой работы с файлами по wide-путям.
// Нужен по двум причинам:
//  1) std::ifstream(std::wstring) не переносим (в libc++/mingw такого конструктора нет);
//  2) имена пользователей могут содержать кириллицу — путь обязан быть wide.

#include <windows.h>
#include <shlobj.h>
#include <string>
#include <cstdio>
#include <vector>

namespace io {

inline std::wstring to_wide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (len <= 0) {
        std::wstring w;
        w.reserve(s.size());
        for (unsigned char c : s) w.push_back((wchar_t)c);
        return w;
    }
    std::wstring w((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], len);
    return w;
}

inline std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string s((size_t)len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], len, nullptr, nullptr);
    return s;
}

inline bool exists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool dir_exists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

inline void ensure_dir(const std::wstring& path) {
    if (path.empty() || dir_exists(path)) return;
    CreateDirectoryW(path.c_str(), nullptr);
}

// Рекурсивно создаёт все каталоги пути.
inline void ensure_tree(const std::wstring& path) {
    std::wstring cur;
    for (size_t i = 0; i < path.size(); ++i) {
        cur.push_back(path[i]);
        if (path[i] == L'\\' || path[i] == L'/') {
            if (cur.size() > 3) ensure_dir(cur);
        }
    }
    ensure_dir(path);
}

inline std::wstring appdata_dir() {
    wchar_t p[MAX_PATH] = L"";
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p))) {
        DWORD n = GetEnvironmentVariableW(L"APPDATA", p, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) return L".";
    }
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    ensure_dir(d);
    return d;
}

inline bool read_all(const std::wstring& path, std::string& out) {
    out.clear();
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    char buf[8192];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return true;
}

inline std::string read_text(const std::wstring& path) {
    std::string s;
    read_all(path, s);
    return s;
}

inline bool write_all(const std::wstring& path, const std::string& data) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    bool ok = data.empty() || fwrite(data.data(), 1, data.size(), f) == data.size();
    fclose(f);
    return ok;
}

inline bool append_all(const std::wstring& path, const std::string& data) {
    FILE* f = _wfopen(path.c_str(), L"ab");
    if (!f) return false;
    bool ok = data.empty() || fwrite(data.data(), 1, data.size(), f) == data.size();
    fclose(f);
    return ok;
}

inline std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '\r') continue;
        if (c == '\n') { out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

inline std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

inline std::string sanitize_name(const std::string& in) {
    // Разрешаем буквы/цифры/цифровые знаки, всё потенциально опасное для пути — выкидываем.
    std::string out;
    for (size_t i = 0; i < in.size(); ++i) {
        unsigned char c = (unsigned char)in[i];
        if (c < 0x20) continue;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') continue;
        out.push_back((char)c);
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out == "." || out == "..") out.clear();
    return out;
}

} // namespace io

#endif // THEWALL2_FILEIO_HPP
