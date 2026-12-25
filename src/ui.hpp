#pragma once
#ifndef THEWALL2_UI_HPP
#define THEWALL2_UI_HPP

#include <windows.h>

namespace UI {
    int run(HINSTANCE h, int n);
    void render(HDC hdc);
    LRESULT CALLBACK wnd_proc(HWND, UINT, WPARAM, LPARAM);
}

#endif // THEWALL2_UI_HPP
