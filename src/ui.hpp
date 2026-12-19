#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "auth.hpp"
struct ChatEntry { std::string name, filePath, imagePath; };
class UI {
public:
 static int run(HINSTANCE, int);
 static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
 static void render(HDC);
 static void on_click(int, int);
 static void on_key(wchar_t);
};
