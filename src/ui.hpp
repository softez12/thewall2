#pragma once
#include <windows.h>
#include "auth.hpp"

class UI {
public:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static int run(HINSTANCE hInst, int nCmdShow);
    static void render(HDC hdc);
    static void on_click(int x, int y);
};
