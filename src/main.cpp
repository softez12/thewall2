#include <windows.h>
#include <clocale>
#include "ui.hpp"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmd) {
    setlocale(LC_ALL, "C.UTF-8");
    return UI::run(hInst, nCmd);
}
#include <windows.h>
#include "ui.hpp"
int WINAPI WinMain(HINSTANCE h, HINSTANCE, LPSTR, int n) { return UI::run(h, n); }
