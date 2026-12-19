#include "injector.hpp"
#include <tlhelp32.h>

DWORD Injector::find_process(const std::wstring& n) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(s, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, n.c_str()) == 0) { pid = pe.th32ProcessID; break; }
        } while (Process32NextW(s, &pe));
    }
    CloseHandle(s);
    return pid;
}

bool Injector::is_process_running(const std::wstring& n) { return find_process(n) != 0; }

bool Injector::inject(const std::wstring& dll, const std::wstring& proc) {
    DWORD pid = find_process(proc);
    if (!pid) return false;
    HANDLE h = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!h) return false;
    SIZE_T sz = (dll.size() + 1) * sizeof(wchar_t);
    LPVOID mem = VirtualAllocEx(h, nullptr, sz, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem) { CloseHandle(h); return false; }
    WriteProcessMemory(h, mem, dll.c_str(), sz, nullptr);
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    auto fn = (LPTHREAD_START_ROUTINE)GetProcAddress(k, "LoadLibraryW");
    HANDLE t = CreateRemoteThread(h, nullptr, 0, fn, mem, 0, nullptr);
    if (!t) { VirtualFreeEx(h, mem, 0, MEM_RELEASE); CloseHandle(h); return false; }
    WaitForSingleObject(t, 5000);
    CloseHandle(t);
    VirtualFreeEx(h, mem, 0, MEM_RELEASE);
    CloseHandle(h);
    return true;
}
