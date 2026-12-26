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
    wchar_t head[256] = L"Неизвестная ошибка";
    if (ep && ep->ExceptionRecord) {
        dbg::mark_crash(ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
        swprintf(head, 256, L"Программа аварийно завершилась.\nКод: 0x%08lX",
                 (unsigned long)ep->ExceptionRecord->ExceptionCode);
    } else {
        dbg::mark("CRASH unknown");
    }
    dbg::show_error(L"The Wall Loader", std::wstring(head) + L"\n\n" + dbg::tail());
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
    // std::terminate (непойманное исключение в потоке) — тоже пишем в журнал
    std::set_terminate([]() {
        dbg::mark("TERMINATE: unhandled exception");
        dbg::show_error(L"The Wall Loader",
                        L"Непойманное исключение.\n\n" + dbg::tail());
        std::_Exit(3);
    });

    // ".UTF-8" — корректное имя локали для MSVC CRT ("C.UTF-8" она не понимает).
    setlocale(LC_ALL, ".UTF-8");
    setlocale(LC_NUMERIC, "C");

    enable_dpi_awareness();

    // Каталог данных создаём сразу — на него рассчитывают все модули.
    io::appdata_dir();

    int rc = 1;
    ULONGLONG started = GetTickCount64();
    try {
        rc = UI::run(hInst, SW_SHOW);
        dbg::mark("loop finished");
    } catch (const std::exception& e) {
        dbg::mark(std::string("EXCEPTION c++: ") + e.what());
        dbg::show_error(L"The Wall Loader",
                        L"Исключение при работе:\n" + std::wstring(dbg::tail()) + L"\n\nЧто-то пошло не так.");
    } catch (...) {
        dbg::mark("EXCEPTION c++: unknown");
        dbg::show_error(L"The Wall Loader", L"Неизвестное исключение.\n" + dbg::tail());
    }

    // Работа закончилась подозрительно быстро и без ошибки в коде — показываем,
    // на каком шаге всё оборвалось (это же видно в startup.log).
    ULONGLONG took = GetTickCount64() - started;
    // нормальный длинный запуск — сбрасываем счётчик падений
    if (took > 15000) dbg::crash_reset();
    if (rc != 0 || took < 1500) {
        dbg::mark("exit fast: rc=" + std::to_string(rc) + " ms=" + std::to_string((long long)took));
        dbg::show_error(L"The Wall Loader",
                        L"Приложение закрылось сразу после запуска (" +
                        std::to_wstring((long long)took) + L" мс).\n\n" + dbg::tail());
    }
    return rc;
}
