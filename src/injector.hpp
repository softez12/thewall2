#pragma once
#include <windows.h>
#include <string>
#include <vector>

enum class InjectMode {
    Auto = 0,
    ManualMap = 1
};

struct InjectResult {
    bool ok = false;
    std::string error;
    DWORD pid = 0;
};

class Injector {
public:
    static DWORD find_process(const std::wstring& name);
    static bool is_process_running(const std::wstring& name);
    static std::wstring process_name_from_pid(DWORD pid);

    static InjectResult inject(const std::wstring& processName, const std::wstring& dllPath,
                               DWORD pid = 0, InjectMode mode = InjectMode::Auto);

    static bool wait_for_process(const std::wstring& name, DWORD timeoutMs, DWORD& outPid);
    static bool wait_for_window(const std::wstring& name, const std::wstring& title,
                                DWORD timeoutMs, DWORD& outPid);
    static int kill_process(const std::wstring& name);
    static std::wstring steam_path();
    static bool launch(const std::wstring& target, const std::wstring& args);

    static std::string wide_to_utf8(const std::wstring& w);
    static std::wstring utf8_to_wide(const std::string& s);
};
