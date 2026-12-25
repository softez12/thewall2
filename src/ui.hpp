#pragma once
#include <windows.h>
#include <string>
#include <vector>

struct ChatItem {
    std::string name;
    std::string filePath;
    std::string desc;
    std::string imagePath;
    std::string url;
};

struct Account {
    bool valid = false;
    std::string username;
    std::string email;
};

namespace UI {
    int run(HINSTANCE h, int n);
    void render(HDC hdc);
    LRESULT CALLBACK wnd_proc(HWND, UINT, WPARAM, LPARAM);
}
