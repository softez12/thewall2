#include <windows.h>
#include <clocale>
#include "ui.hpp"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrev;
    (void)lpCmdLine;
    (void)nCmdShow;

    // UTF-8 для корректного чтения русских строк и работы GDI+
    setlocale(LC_ALL, "C.UTF-8");
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    return UI::run(hInst, SW_SHOW);
}
