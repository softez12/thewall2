#include <windows.h>
#include <clocale>
#include <string>
#include "ui.hpp"
#include "fileio.hpp"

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

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrev;
    (void)lpCmdLine;
    (void)nCmdShow;

    // ".UTF-8" — корректное имя локали для MSVC CRT ("C.UTF-8" она не понимает).
    setlocale(LC_ALL, ".UTF-8");
    setlocale(LC_NUMERIC, "C");

    enable_dpi_awareness();

    // Каталог данных создаём сразу — на него рассчитывают все модули.
    io::appdata_dir();

    return UI::run(hInst, SW_SHOW);
}
