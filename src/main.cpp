#include <windows.h>
#include <clocale>
#include <exception>
#include <string>
#include "ui.hpp"
#include "fileio.hpp"
#include "log.hpp"

namespace {

// Включаем DPI-awareness до создания окон: иначе на 125-150% масштабе
// вся вёрстка «плывёт» и хитбоксы расходятся с картинкой.
void enable_dpi_awareness() {
    using SetCtxFn = BOOL(WINAPI*)(void*);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (HANDLE)-4
        auto setCtx = (SetCtxFn)(void*)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (setCtx && setCtx((void*)(INT_PTR)-4)) return;
    }
    SetProcessDPIAware();
}

LONG WINAPI crash_filter(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord)
        dbg::mark_crash(ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
    else
        dbg::mark("CRASH unknown");
    return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrev;
    (void)lpCmdLine;
    (void)nCmdShow;

    dbg::begin();
    dbg::mark("start");
    SetUnhandledExceptionFilter(crash_filter);

    // ".UTF-8" — корректное имя локали для MSVC CRT ("C.UTF-8" она не понимает).
    setlocale(LC_ALL, ".UTF-8");
    setlocale(LC_NUMERIC, "C");

    enable_dpi_awareness();

    // Каталог данных создаём сразу — на него рассчитывают все модули.
    io::appdata_dir();

    int rc = 1;
    try {
        rc = UI::run(hInst, SW_SHOW);
        dbg::mark("loop finished");
    } catch (const std::exception& e) {
        dbg::mark(std::string("EXCEPTION c++: ") + e.what());
    } catch (...) {
        dbg::mark("EXCEPTION c++: unknown");
    }
    return rc;
}
