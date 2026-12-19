#include "injector.hpp"
#include <tlhelp32.h>
#include <shellapi.h>
#include <thread>
#include <chrono>
#include <cstdio>
#include <initializer_list>
#include <algorithm>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

namespace {

std::wstring to_lower(std::wstring v) {
    for (auto& c : v) c = (wchar_t)towlower(c);
    return v;
}

bool name_matches(const std::wstring& exeName, const std::wstring& target) {
    std::wstring a = to_lower(exeName);
    std::wstring b = to_lower(target);
    if (a == b) return true;
    if (b.find(L'.') == std::wstring::npos && a == b + L".exe") return true;
    return false;
}

DWORD find_pid(const std::wstring& target) {
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    if (Process32FirstW(snap, &e)) {
        do {
            if (name_matches(e.szExeFile, target)) { pid = e.th32ProcessID; break; }
        } while (Process32NextW(snap, &e));
    }
    CloseHandle(snap);
    return pid;
}

struct WindowSearch {
    DWORD pid;
    std::wstring title;
    bool found;
};

BOOL CALLBACK enum_windows_proc(HWND hwnd, LPARAM lparam) {
    auto* ctx = reinterpret_cast<WindowSearch*>(lparam);
    if (!IsWindowVisible(hwnd)) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->pid) return TRUE;
    wchar_t buf[512];
    buf[0] = L'\0';
    GetWindowTextW(hwnd, buf, 512);
    std::wstring title = to_lower(std::wstring(buf));
    if (ctx->title.empty() || title.find(ctx->title) != std::wstring::npos) {
        ctx->found = true;
        return FALSE;
    }
    return TRUE;
}

bool has_window(DWORD pid, const std::wstring& title) {
    WindowSearch ctx{ pid, to_lower(title), false };
    EnumWindows(enum_windows_proc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

bool is_module_loaded(DWORD pid, const std::wstring& modulePath) {
    const size_t slash = modulePath.find_last_of(L"\\/");
    const std::wstring moduleName = slash == std::wstring::npos ? modulePath : modulePath.substr(slash + 1);

    for (int attempt = 0; attempt < 5; ++attempt) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
        if (snap == INVALID_HANDLE_VALUE) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        MODULEENTRY32W e{};
        e.dwSize = sizeof(e);
        bool found = false;
        if (Module32FirstW(snap, &e)) {
            do {
                if (_wcsicmp(e.szExePath, modulePath.c_str()) == 0 ||
                    _wcsicmp(e.szModule, moduleName.c_str()) == 0) {
                    found = true;
                    break;
                }
            } while (Module32NextW(snap, &e));
        }
        CloseHandle(snap);
        if (found) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return false;
}

std::string hex_code(DWORD code) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)code);
    return buf;
}

std::string load_error_hint(DWORD code) {
    switch (code) {
        case 0: return "DLL не сообщила код ошибки — обычно DllMain вернул FALSE или DLL только для manual map";
        case 5: return "доступ запрещён — файл блокирует антивирус или защита игры";
        case 87: return "некорректный параметр вызова — путь к DLL должен быть абсолютным";
        case 126: return "не найдена зависимая DLL — положи её рядом с читом или поставь VC++ Redistributable x64";
        case 127: return "в зависимой DLL не найдена нужная функция";
        case 193: return "файл не является корректной x64 DLL";
        case 998: return "нет доступа к памяти процесса — игра запущена с защитой или от админа";
        case 1114: return "DllMain вернул FALSE или DLL не смогла инициализироваться — грузится только manual map";
        case 0xC0000005: return "DLL вызвала нарушение доступа при инициализации";
        case 0xC000007B: return "неверный формат образа DLL";
        case 0xC0000135: return "не найдена зависимая DLL";
        case 0xC0000142: return "DLL не удалось инициализироваться";
        case 0xC0000409: return "DLL аварийно завершилась (fail-fast) — обычно только manual map";
        default: return "Windows не смогла загрузить DLL";
    }
}

struct ImageInfo {
    bool valid = false;
    bool isDll = false;
    WORD machine = 0;
    std::string reason;
};

ImageInfo read_image_info(const std::wstring& path) {
    ImageInfo info;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        info.reason = "не удалось открыть файл";
        return info;
    }

    IMAGE_DOS_HEADER dos{};
    DWORD read = 0;
    if (!ReadFile(file, &dos, sizeof(dos), &read, nullptr) || read != sizeof(dos)) {
        info.reason = "файл слишком мал";
        CloseHandle(file);
        return info;
    }
    if (dos.e_magic != IMAGE_DOS_SIGNATURE) {
        info.reason = "нет MZ-заголовка (по ссылке не бинарник)";
        CloseHandle(file);
        return info;
    }

    LARGE_INTEGER off{};
    off.QuadPart = dos.e_lfanew;
    if (!SetFilePointerEx(file, off, nullptr, FILE_BEGIN)) {
        info.reason = "не удалось прочитать заголовок";
        CloseHandle(file);
        return info;
    }

    DWORD sig = 0;
    if (!ReadFile(file, &sig, sizeof(sig), &read, nullptr) || read != sizeof(sig) ||
        sig != IMAGE_NT_SIGNATURE) {
        info.reason = "нет PE-сигнатуры";
        CloseHandle(file);
        return info;
    }

    IMAGE_FILE_HEADER hdr{};
    if (!ReadFile(file, &hdr, sizeof(hdr), &read, nullptr) || read != sizeof(hdr)) {
        info.reason = "не удалось прочитать PE-заголовок";
        CloseHandle(file);
        return info;
    }
    CloseHandle(file);

    info.valid = true;
    info.machine = hdr.Machine;
    info.isDll = (hdr.Characteristics & IMAGE_FILE_DLL) != 0;
    return info;
}

constexpr DWORD kLoadWithAlteredSearchPath = 0x00000008;
constexpr UINT64 kResultSentinel = 0xFFFFFFFFFFFFFFFFull;

struct RemoteResult {
    UINT64 module;
    UINT64 error;
};
static_assert(sizeof(RemoteResult) == 16, "RemoteResult must stay 16 bytes");

std::vector<BYTE> build_stub(ULONG_PTR pathPtr, ULONG_PTR resultPtr, DWORD flags,
                             ULONG_PTR loadFunction, ULONG_PTR getLastError) {
    std::vector<BYTE> stub;
    stub.reserve(64);
    auto put = [&stub](std::initializer_list<BYTE> bytes) {
        stub.insert(stub.end(), bytes.begin(), bytes.end());
    };
    auto put64 = [&stub](ULONG_PTR v) {
        for (int i = 0; i < 8; ++i) stub.push_back((BYTE)((v >> (i * 8)) & 0xFF));
    };
    auto put32 = [&stub](DWORD v) {
        for (int i = 0; i < 4; ++i) stub.push_back((BYTE)((v >> (i * 8)) & 0xFF));
    };

    put({ 0x53 });
    put({ 0x48, 0x83, 0xEC, 0x20 });
    put({ 0x48, 0xB9 }); put64(pathPtr);
    put({ 0x33, 0xD2 });
    put({ 0x41, 0xB8 }); put32(flags);
    put({ 0x48, 0xB8 }); put64(loadFunction);
    put({ 0xFF, 0xD0 });
    put({ 0x48, 0x89, 0xC3 });
    put({ 0x48, 0xB8 }); put64(getLastError);
    put({ 0xFF, 0xD0 });
    put({ 0x48, 0x89, 0xC1 });
    put({ 0x48, 0xB8 }); put64(resultPtr);
    put({ 0x48, 0x89, 0x18 });
    put({ 0x48, 0x89, 0x48, 0x08 });
    put({ 0x48, 0x89, 0xD8 });
    put({ 0x48, 0x83, 0xC4, 0x20 });
    put({ 0x5B });
    put({ 0xC3 });
    return stub;
}

bool inject_dll(DWORD pid, const std::wstring& dllPath, std::string& error) {
    const ImageInfo image = read_image_info(dllPath);
    if (!image.valid) {
        error = "Файл «" + Injector::wide_to_utf8(dllPath) + "» не PE-файл — " + image.reason;
        return false;
    }
    if (image.machine != IMAGE_FILE_MACHINE_AMD64) {
        char m[16];
        std::snprintf(m, sizeof(m), "0x%04X", (unsigned)image.machine);
        error = "Файл собран не под x64 (machine " + std::string(m) + "). Нужна x64 DLL.";
        return false;
    }
    if (!image.isDll) {
        error = "Файл — EXE, а не DLL (нужен IMAGE_FILE_DLL).";
        return false;
    }

    const DWORD access = PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
        PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ;
    HANDLE process = OpenProcess(access, FALSE, pid);
    if (!process) {
        DWORD code = GetLastError();
        error = "OpenProcess: " + hex_code(code);
        if (code == ERROR_ACCESS_DENIED) error += ". Запусти от имени администратора";
        return false;
    }

    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    ULONG_PTR loadEx = (ULONG_PTR)(k32 ? GetProcAddress(k32, "LoadLibraryExW") : nullptr);
    ULONG_PTR loadLib = (ULONG_PTR)(k32 ? GetProcAddress(k32, "LoadLibraryW") : nullptr);
    ULONG_PTR getErr = (ULONG_PTR)(k32 ? GetProcAddress(k32, "GetLastError") : nullptr);
    if (!loadEx || !loadLib || !getErr) {
        error = "GetProcAddress: " + hex_code(GetLastError());
        CloseHandle(process);
        return false;
    }

    SIZE_T pathSize = (dllPath.size() + 1) * sizeof(wchar_t);
    BYTE* remotePath = (BYTE*)VirtualAllocEx(process, nullptr, pathSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    BYTE* remoteStub = (BYTE*)VirtualAllocEx(process, nullptr, 96, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    BYTE* remoteResult = (BYTE*)VirtualAllocEx(process, nullptr, sizeof(RemoteResult), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remotePath || !remoteStub || !remoteResult) {
        error = "VirtualAllocEx: " + hex_code(GetLastError());
        if (remotePath) VirtualFreeEx(process, remotePath, 0, MEM_RELEASE);
        if (remoteStub) VirtualFreeEx(process, remoteStub, 0, MEM_RELEASE);
        if (remoteResult) VirtualFreeEx(process, remoteResult, 0, MEM_RELEASE);
        CloseHandle(process);
        return false;
    }

    auto cleanup = [&]() {
        VirtualFreeEx(process, remoteResult, 0, MEM_RELEASE);
        VirtualFreeEx(process, remoteStub, 0, MEM_RELEASE);
        VirtualFreeEx(process, remotePath, 0, MEM_RELEASE);
        CloseHandle(process);
    };

    if (!WriteProcessMemory(process, remotePath, dllPath.c_str(), pathSize, nullptr)) {
        error = "WriteProcessMemory(path): " + hex_code(GetLastError());
        cleanup();
        return false;
    }

    bool timedOut = false;
    auto runAttempt = [&](ULONG_PTR fn, DWORD flags, RemoteResult& out, std::string& detail) -> bool {
        out.module = kResultSentinel;
        out.error = kResultSentinel;
        timedOut = false;

        UINT64 sentinel[2] = { kResultSentinel, kResultSentinel };
        if (!WriteProcessMemory(process, remoteResult, sentinel, sizeof(sentinel), nullptr)) {
            detail = "WriteProcessMemory(result): " + hex_code(GetLastError());
            return false;
        }

        auto stub = build_stub((ULONG_PTR)remotePath, (ULONG_PTR)remoteResult, flags, fn, getErr);
        if (!WriteProcessMemory(process, remoteStub, stub.data(), stub.size(), nullptr)) {
            detail = "WriteProcessMemory(stub): " + hex_code(GetLastError());
            return false;
        }

        DWORD oldProtect = 0;
        if (!VirtualProtectEx(process, remoteStub, stub.size(), PAGE_EXECUTE_READ, &oldProtect)) {
            detail = "VirtualProtectEx: " + hex_code(GetLastError());
            return false;
        }
        FlushInstructionCache(process, remoteStub, stub.size());

        HANDLE thread = CreateRemoteThread(process, nullptr, 0,
            (LPTHREAD_START_ROUTINE)remoteStub, nullptr, 0, nullptr);
        if (!thread) {
            detail = "CreateRemoteThread: " + hex_code(GetLastError());
            return false;
        }

        DWORD wr = WaitForSingleObject(thread, 20000);
        CloseHandle(thread);
        timedOut = (wr == WAIT_TIMEOUT);

        RemoteResult read{};
        read.module = kResultSentinel;
        read.error = kResultSentinel;
        if (!ReadProcessMemory(process, remoteResult, &read, sizeof(read), nullptr)) {
            detail = "ReadProcessMemory(result): " + hex_code(GetLastError());
            return false;
        }
        out = read;

        if (wr == WAIT_TIMEOUT) {
            detail = "поток загрузки DLL не завершился за 20 секунд";
            return false;
        }
        return true;
    };

    RemoteResult result{};
    std::string detail;
    DWORD lastCode = 0;

    runAttempt(loadEx, kLoadWithAlteredSearchPath, result, detail);

    bool loaded = result.module != 0 && result.module != kResultSentinel;
    if (!loaded && result.module == 0 && result.error != kResultSentinel)
        lastCode = (DWORD)result.error;

    if (!loaded && !timedOut &&
        (lastCode == 0 || lastCode == 87 || lastCode == 126 || lastCode == 127 || lastCode == 1114)) {
        RemoteResult retry{};
        std::string rd;
        runAttempt(loadEx, 0, retry, rd);
        if (retry.module != 0 && retry.module != kResultSentinel) {
            result = retry;
            loaded = true;
        } else {
            if (retry.module == 0 && retry.error != kResultSentinel && retry.error != 0)
                lastCode = (DWORD)retry.error;
            if (!rd.empty()) detail = rd;

            if (lastCode == 0 || lastCode == 1114) {
                RemoteResult plain{};
                std::string pd;
                runAttempt(loadLib, 0, plain, pd);
                if (plain.module != 0 && plain.module != kResultSentinel) {
                    result = plain;
                    loaded = true;
                } else if (plain.module == 0 && plain.error != kResultSentinel && plain.error != 0) {
                    lastCode = (DWORD)plain.error;
                }
                if (!pd.empty()) detail = pd;
            }
        }
    }

    if (!loaded && timedOut && result.module == kResultSentinel) {
        for (int i = 0; i < 10 && !loaded; ++i) {
            loaded = is_module_loaded(pid, dllPath);
            if (!loaded) std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }

    cleanup();

    if (loaded) return true;

    std::string codeText = lastCode
        ? ("код " + std::to_string(lastCode) + " " + hex_code(lastCode) + " (" + load_error_hint(lastCode) + ")")
        : std::string("код 0 (") + load_error_hint(0) + ")";

    error = "Не удалось загрузить «" + Injector::wide_to_utf8(dllPath) + "»: " + codeText;
    if (!detail.empty()) error += ". Детали: " + detail;
    return false;
}

} // namespace

std::string Injector::wide_to_utf8(const std::wstring& w) {
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (sz <= 1) return {};
    std::string o(sz - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, o.data(), sz, nullptr, nullptr);
    return o;
}

std::wstring Injector::utf8_to_wide(const std::string& s) {
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (sz <= 1) return {};
    std::wstring w(sz - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), sz);
    return w;
}

DWORD Injector::find_process(const std::wstring& name) {
    return find_pid(name);
}

bool Injector::is_process_running(const std::wstring& name) {
    return find_pid(name) != 0;
}

std::wstring Injector::process_name_from_pid(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    wchar_t buf[MAX_PATH];
    DWORD sz = MAX_PATH;
    std::wstring name;
    if (QueryFullProcessImageNameW(h, 0, buf, &sz)) {
        std::wstring full(buf, sz);
        size_t pos = full.find_last_of(L"\\/");
        name = pos == std::wstring::npos ? full : full.substr(pos + 1);
    }
    CloseHandle(h);
    return name;
}

InjectResult Injector::inject(const std::wstring& processName, const std::wstring& dllPath, DWORD pid) {
    InjectResult res;
    if (!pid) pid = find_pid(processName);
    if (!pid) {
        res.error = "Процесс «" + wide_to_utf8(processName) + "» не найден";
        return res;
    }
    res.pid = pid;

    DWORD attrs = GetFileAttributesW(dllPath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        res.error = "Файл DLL не найден: " + wide_to_utf8(dllPath);
        return res;
    }

    std::string err;
    if (!inject_dll(pid, dllPath, err)) {
        res.error = err;
        return res;
    }
    res.ok = true;
    return res;
}

bool Injector::wait_for_process(const std::wstring& name, DWORD timeoutMs, DWORD& outPid) {
    DWORD waited = 0;
    while (true) {
        DWORD pid = find_pid(name);
        if (pid) { outPid = pid; return true; }
        if (waited >= timeoutMs) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        waited += 250;
    }
    return false;
}

bool Injector::wait_for_window(const std::wstring& name, const std::wstring& title,
                               DWORD timeoutMs, DWORD& outPid) {
    DWORD waited = 0;
    while (true) {
        DWORD pid = find_pid(name);
        if (pid && has_window(pid, title)) { outPid = pid; return true; }
        if (waited >= timeoutMs) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        waited += 400;
    }
    return false;
}

int Injector::kill_process(const std::wstring& name) {
    int killed = 0;
    while (true) {
        DWORD pid = find_pid(name);
        if (!pid) break;
        HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (!h) break;
        if (TerminateProcess(h, 0)) killed++;
        CloseHandle(h);
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        if (killed > 8) break;
    }
    int waitMs = 0;
    while (find_pid(name) && waitMs < 8000) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        waitMs += 200;
    }
    return killed;
}

std::wstring Injector::steam_path() {
    wchar_t buf[MAX_PATH * 2];
    DWORD size = sizeof(buf);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamExe",
            RRF_RT_REG_SZ, &type, buf, &size) == ERROR_SUCCESS) {
        std::wstring p(buf, (size / sizeof(wchar_t)) - 1);
        if (!p.empty()) return p;
    }
    const wchar_t* fb[] = {
        L"C:\\Program Files (x86)\\Steam\\steam.exe",
        L"C:\\Program Files\\Steam\\steam.exe"
    };
    for (auto c : fb) {
        if (GetFileAttributesW(c) != INVALID_FILE_ATTRIBUTES) return c;
    }
    return {};
}

bool Injector::launch(const std::wstring& target, const std::wstring& args) {
    HINSTANCE r = ShellExecuteW(nullptr, L"open", target.c_str(),
        args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(r) > 32;
}
