#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "auth.hpp"

struct ChatItem {
    std::string name;
    std::string filePath;
    std::string desc;
    std::string imagePath;
    std::string url;
};

namespace UI {
    int run(HINSTANCE h, int n);
    void render(HDC hdc);
    LRESULT CALLBACK wnd_proc(HWND, UINT, WPARAM, LPARAM);
}
