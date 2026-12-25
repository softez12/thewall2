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

// Если Account уже определён в auth.hpp — не дублируй.
// В моём варианте Account живёт в auth.hpp, а тут только объявление для UI.
namespace UI {
    int run(HINSTANCE h, int n);
    void render(HDC hdc);
    LRESULT CALLBACK wnd_proc(HWND, UINT, WPARAM, LPARAM);
}
