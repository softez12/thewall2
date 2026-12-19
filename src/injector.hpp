#pragma once
#include <string>
#include <windows.h>
class Injector {
public:
 static bool inject(const std::wstring&, const std::wstring&);
 static bool is_process_running(const std::wstring&);
 static DWORD find_process(const std::wstring&);
};
