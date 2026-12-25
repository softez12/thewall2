#pragma once
#ifndef THEWALL2_LOG_HPP
#define THEWALL2_LOG_HPP

// Мини-журнал запуска: %APPDATA%\TheWall2\startup.log
// Нужен, чтобы «не запускается» можно было разобрать по шагам, а не гадать.

#include "fileio.hpp"
#include <windows.h>
#include <string>

namespace dbg {

inline std::wstring log_file() { return io::appdata_dir() + L"/startup.log"; }
inline std::wstring crash_file() { return io::appdata_dir() + L"/crashes.txt"; }

// Сколько раз подряд приложение падало. Нужно, чтобы включить «безопасный режим»
// и всё равно запуститься, а не падать по кругу.
inline int crash_count() {
    std::string s = io::read_text(crash_file());
    int n = 0;
    for (char c : s) if (c >= '0' && c <= '9') n = n * 10 + (c - '0');
    return n;
}
inline void crash_reset() { io::write_all(crash_file(), "0\n"); }

inline void begin() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[128];
    snprintf(buf, sizeof(buf), "=== The Wall Loader v4.1  %04d-%02d-%02d %02d:%02d:%02d ===\n",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    io::write_all(log_file(), buf);
}

inline void mark(const char* s) { io::append_all(log_file(), std::string(s) + "\n"); }
inline void mark(const std::string& s) { io::append_all(log_file(), s + "\n"); }

// Хвост журнала — чтобы показать причину сбоя в окне сообщения.
inline std::wstring tail(size_t max_chars = 900) {
    std::string s = io::read_text(log_file());
    if (s.size() > max_chars) s = "..." + s.substr(s.size() - max_chars);
    return io::to_wide(s);
}

inline void show_error(const wchar_t* title, const std::wstring& text) {
    MessageBoxW(nullptr, (std::wstring(text) + L"\n\nЖурнал: " + log_file()).c_str(),
                title, MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
}

// Кто именно упал: адрес сбоя + имя модуля.
inline void mark_crash(DWORD code, void* addr) {
    std::string line = "CRASH code=0x" + [] (DWORD c) {
        char b[16]; snprintf(b, sizeof(b), "%08lX", (unsigned long)c); return std::string(b);
    }(code) + " addr=" + [] (void* a) {
        char b[32]; snprintf(b, sizeof(b), "%p", a); return std::string(b);
    }(addr);

    HMODULE mod = nullptr;
    if (addr && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                   GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   (LPCWSTR)addr, &mod) && mod) {
        wchar_t path[MAX_PATH] = L"";
        GetModuleFileNameW(mod, path, MAX_PATH);
        line += " module=" + io::to_utf8(path);
    }
    io::append_all(log_file(), line + "\n");
    int n = crash_count() + 1;
    io::write_all(crash_file(), std::to_string(n) + "\n");
}

} // namespace dbg

#endif // THEWALL2_LOG_HPP
