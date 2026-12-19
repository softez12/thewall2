#include "ui.hpp"
#include "injector.hpp"
#include "crypto.hpp"
#include "json.hpp"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <sstream>
#include <ctime>
#include <vector>
#include <cmath>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")

static HWND g_hwnd = nullptr;
static Account g_acc;
static std::string g_user, g_pass;
static int g_field = 0;
static bool g_logged = false;
static bool g_reg = false;
static std::wstring g_status = L"";
static std::vector<ChatItem> g_chats;
static ULONG_PTR g_token = 0;

static void click() { PlaySoundW(L"SystemNotification", nullptr, SND_ALIAS | SND_ASYNC); }

static std::wstring to_ws(const std::string& s) {
    std::wstring w;
    for (char c : s) w.push_back((unsigned char)c);
    return w;
}

static void rrect(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, Gdiplus::Color c) {
    Gdiplus::GraphicsPath p;
    int d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
    Gdiplus::SolidBrush b(c);
    g.FillPath(&b, &p);
}

static void outline(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, Gdiplus::Color c, float width = 1.0f) {
    Gdiplus::GraphicsPath p;
    int d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
    Gdiplus::Pen pen(c, width);
    g.DrawPath(&pen, &p);
}

static void txt(Gdiplus::Graphics& g, const wchar_t* value, Gdiplus::Font& f,
                float x, float y, Gdiplus::Color color) {
    Gdiplus::SolidBrush b(color);
    g.DrawString(value, -1, &f, Gdiplus::PointF(x, y), &b);
}

static void logout() {
    Auth::clear_session();
    g_logged = false;
    g_user.clear();
    g_pass.clear();
    g_acc = Account{};
    g_chats.clear();
    g_field = 0;
    g_status = L"\u0432\u044b \u0432\u044b\u0448\u043b\u0438 \u0438\u0437 \u0430\u043a\u043a\u0430\u0443\u043d\u0442\u0430";
}

void UI::render(HDC hdc) {
    using namespace Gdiplus;

    Graphics g(hdc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    const int W = 1000, H = 700;

    // фон
    SolidBrush bg(Color(255, 13, 14, 19));
    g.FillRectangle(&bg, 0, 0, W, H);

    // верхнее красное свечение
    LinearGradientBrush glow(PointF(0.0f, 0.0f), PointF(0.0f, 190.0f),
        Color(38, 190, 45, 58), Color(0, 190, 45, 58));
    g.FillRectangle(&glow, 0, 0, W, 190);

    // шапка
    SolidBrush header(Color(255, 17, 18, 24));
    g.FillRectangle(&header, 0, 0, W, 58);
    Pen divider(Color(255, 38, 39, 48), 1.0f);
    g.DrawLine(&divider, 24, 58, 976, 58);

    FontFamily ff(L"Segoe UI");
    Font fBrand(&ff, 18, FontStyleBold, UnitPixel);
    Font fTitle(&ff, 30, FontStyleBold, UnitPixel);
    Font fSub(&ff, 13, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 15, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 12, FontStyleRegular, UnitPixel);
    Font fLabel(&ff, 11, FontStyleBold, UnitPixel);

    txt(g, L"THE WALL", fBrand, 28.0f, 17.0f, Color(255, 238, 239, 244));
    txt(g, L"2.0", fBrand, 126.0f, 17.0f, Color(255, 218, 75, 83));
    txt(g, L"SECURE CLIENT", fLabel, 180.0f, 21.0f, Color(255, 105, 107, 120));

    // кнопка закрытия
    rrect(g, Rect(944, 12, 34, 34), 10, Color(255, 31, 32, 40));
    Pen closePen(Color(255, 205, 207, 216), 1.8f);
    closePen.SetStartCap(LineCapRound);
    closePen.SetEndCap(LineCapRound);
    g.DrawLine(&closePen, 956, 24, 966, 34);
    g.DrawLine(&closePen, 966, 24, 956, 34);

    // индикатор статуса
    rrect(g, Rect(28, 78, 8, 8), 4, Color(255, 215, 72, 82));
    txt(g, L"CLIENT STATUS", fLabel, 44.0f, 75.0f, Color(255, 126, 129, 143));
    txt(g, L"Ready", fSmall, 146.0f, 75.0f, Color(255, 220, 222, 230));

    if (!g_logged) {
        txt(g, L"Welcome back", fTitle, 370.0f, 145.0f, Color(255, 241, 242, 247));
        txt(g, L"Sign in to continue to your workspace", fSub, 372.0f, 184.0f, Color(255, 133, 136, 150));

        rrect(g, Rect(340, 220, 320, 400), 18, Color(255, 22, 23, 31));
        outline(g, Rect(340, 220, 320, 400), 18, Color(255, 43, 44, 55));
        txt(g, g_reg ? L"Create account" : L"Sign in", fBtn, 370.0f, 244.0f, Color(255, 238, 239, 245));
        txt(g, L"USERNAME", fLabel, 370.0f, 281.0f, Color(255, 132, 135, 149));

        rrect(g, Rect(370, 300, 260, 46), 10,
            g_field == 0 ? Color(255, 42, 34, 43) : Color(255, 29, 30, 39));
        outline(g, Rect(370, 300, 260, 46), 10,
            g_field == 0 ? Color(255, 197, 62, 75) : Color(255, 53, 54, 65));
        std::wstring wu = to_ws(g_user);
        txt(g, wu.empty() ? L"Enter username" : wu.c_str(), fSmall, 386.0f, 315.0f,
            wu.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        txt(g, L"PASSWORD", fLabel, 370.0f, 357.0f, Color(255, 132, 135, 149));
        rrect(g, Rect(370, 376, 260, 46), 10,
            g_field == 1 ? Color(255, 42, 34, 43) : Color(255, 29, 30, 39));
        outline(g, Rect(370, 376, 260, 46), 10,
            g_field == 1 ? Color(255, 197, 62, 75) : Color(255, 53, 54, 65));
        std::wstring wp(g_pass.size(), L'*');
        txt(g, g_pass.empty() ? L"Enter password" : wp.c_str(), fSmall, 386.0f, 391.0f,
            g_pass.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        rrect(g, Rect(370, 444, 260, 48), 11, Color(255, 190, 49, 62));
        rrect(g, Rect(370, 444, 260, 2), 1, Color(255, 231, 91, 101));
        txt(g, g_reg ? L"CREATE ACCOUNT" : L"SIGN IN", fBtn, 455.0f, 459.0f, Color(255, 255, 255, 255));

        txt(g, g_reg ? L"Already have an account? Sign in" : L"Don't have an account? Register",
            fSmall, 400.0f, 510.0f, Color(255, 151, 153, 165));

        txt(g, g_status.c_str(), fSmall, 370.0f, 560.0f, Color(255, 213, 112, 119));
        txt(g, L"Your session is protected", fSmall, 412.0f, 590.0f, Color(255, 91, 94, 107));
    } else {
        txt(g, L"Dashboard", fTitle, 30.0f, 91.0f, Color(255, 241, 242, 247));
        txt(g, L"Your workspace", fSub, 32.0f, 130.0f, Color(255, 132, 135, 149));

        // левая панель
        rrect(g, Rect(30, 160, 260, 500), 16, Color(255, 21, 22, 30));
        outline(g, Rect(30, 160, 260, 500), 16, Color(255, 43, 44, 54));
        txt(g, L"COMMUNITY", fLabel, 50.0f, 181.0f, Color(255, 130, 133, 146));

        if (g_chats.empty()) {
            txt(g, L"\u041d\u0435\u0442 \u0447\u0438\u0442\u043e\u0432", fSmall, 65.0f, 232.0f, Color(255, 104, 107, 120));
        } else {
            for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
                int y = 230 + (int)i * 52;
                rrect(g, Rect(50, y, 220, 44), 9, Color(255, 30, 31, 41));
                std::wstring n = to_ws(g_chats[i].name);
                txt(g, n.c_str(), fSmall, 65.0f, (float)(y + 15), Color(255, 222, 223, 231));
            }
        }

        rrect(g, Rect(50, 620, 220, 46), 10, Color(255, 190, 49, 62));
        txt(g, L"LAUNCH FOR CS2", fBtn, 88.0f, 634.0f, Color(255, 255, 255, 255));

        // правая панель
        rrect(g, Rect(320, 160, 640, 500), 16, Color(255, 21, 22, 30));
        outline(g, Rect(320, 160, 640, 500), 16, Color(255, 43, 44, 54));
        txt(g, L"Workspace", fBtn, 350.0f, 190.0f, Color(255, 235, 236, 242));
        txt(g, L"Your content will appear here", fSub, 350.0f, 222.0f, Color(255, 126, 129, 143));
        rrect(g, Rect(350, 280, 580, 1), 1, Color(255, 45, 46, 57));

        txt(g, g_status.c_str(), fSmall, 340.0f, 620.0f, Color(255, 213, 112, 119));

        if (Auth::is_admin(g_acc)) {
            rrect(g, Rect(760, 620, 200, 46), 10, Color(255, 50, 48, 42));
            outline(g, Rect(760, 620, 200, 46), 10, Color(255, 145, 112, 63));
            txt(g, L"ADMIN PANEL", fBtn, 805.0f, 634.0f, Color(255, 231, 190, 117));
        }

        // ник + выход
        std::wstring wn = to_ws(g_acc.username);
        txt(g, wn.c_str(), fSmall, 760.0f, 21.0f, Color(255, 181, 183, 194));

        rrect(g, Rect(884, 12, 50, 34), 9, Color(255, 31, 32, 40));
        outline(g, Rect(884, 12, 50, 34), 9, Color(255, 70, 72, 86));
        txt(g, L"\u0412\u042b\u0419\u0422\u0418", fLabel, 896.0f, 23.0f, Color(255, 205, 207, 216));
    }
}

void UI::on_click(int x, int y) {
    if (x >= 940 && x <= 982 && y >= 8 && y <= 50) {
        click();
        DestroyWindow(g_hwnd);
        return;
    }

    if (!g_logged) {
        if (x >= 370 && x <= 630 && y >= 444 && y <= 492) {
            click();
            g_acc = g_reg ? Auth::register_local(g_user, g_pass)
                          : Auth::login_local(g_user, g_pass);
            if (g_acc.valid) {
                g_logged = true;
                g_chats = Auth::get_chats();
                g_status = L"\u0443\u0441\u043f\u0435\u0448\u043d\u043e. \u0434\u043e\u0431\u0440\u043e \u043f\u043e\u0436\u0430\u043b\u043e\u0432\u0430\u0442\u044c, " + to_ws(g_acc.username);
            } else {
                g_status = g_reg
                    ? L"\u0442\u0430\u043a\u043e\u0439 \u0430\u043a\u043a\u0430\u0443\u043d\u0442 \u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0438\u043b\u0438 \u043f\u0443\u0441\u0442\u043e"
                    : L"\u043d\u0435\u0432\u0435\u0440\u043d\u044b\u0439 \u043b\u043e\u0433\u0438\u043d \u0438\u043b\u0438 \u043f\u0430\u0440\u043e\u043b\u044c";
            }
        } else if (x >= 400 && x <= 600 && y >= 500 && y <= 535) {
            click();
            g_reg = !g_reg;
            g_status = g_reg
                ? L"\u0440\u0435\u0436\u0438\u043c \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u0438"
                : L"\u0440\u0435\u0436\u0438\u043c \u0432\u0445\u043e\u0434\u0430";
        } else if (y >= 300 && y <= 346) {
            g_field = 0;
        } else if (y >= 376 && y <= 422) {
            g_field = 1;
        }
    } else {
        if (x >= 884 && x <= 934 && y >= 12 && y <= 46) {
            click();
            logout();
        } else if (x >= 50 && x <= 270 && y >= 620 && y <= 666) {
            click();
            if (Injector::is_process_running(L"cs2.exe")) {
                g_status = Injector::inject(L"C:\\TheWall2\\cheat.dll", L"cs2.exe")
                    ? L"\u0438\u043d\u0436\u0435\u043a\u0442 \u0432\u044b\u043f\u043e\u043b\u043d\u0435\u043d"
                    : L"\u043e\u0448\u0438\u0431\u043a\u0430 \u0438\u043d\u0436\u0435\u043a\u0442\u0430";
            } else {
                g_status = L"cs2 \u043d\u0435 \u0437\u0430\u043f\u0443\u0449\u0435\u043d";
            }
        } else if (x >= 760 && x <= 960 && y >= 620 && y <= 666 && Auth::is_admin(g_acc)) {
            click();
            g_status = L"\u0430\u0434\u043c\u0438\u043d-\u043f\u0430\u043d\u0435\u043b\u044c (\u0434\u0435\u043c\u043e)";
        }
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

void UI::on_key(wchar_t ch) {
    if (!g_logged) {
        if (ch == VK_BACK) {
            auto& b = g_field == 0 ? g_user : g_pass;
            if (!b.empty()) b.pop_back();
        } else if (ch == VK_RETURN) {
            on_click(500, 468);
        } else if (ch == VK_TAB) {
            g_field = 1 - g_field;
        } else if (ch >= 32 && ch < 127) {
            auto& b = g_field == 0 ? g_user : g_pass;
            if (b.size() < 32) b.push_back((char)ch);
        }
    } else if (ch == VK_ESCAPE) {
        logout();
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK UI::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hWnd, 1, 16, nullptr);
        break;
    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hWnd, &pt);
        if (pt.y >= 0 && pt.y < 58 && pt.x < 936)
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_TIMER:
        InvalidateRect(hWnd, nullptr, FALSE);
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        UI::render(hdc);
        EndPaint(hWnd, &ps);
        break;
    }
    case WM_LBUTTONDOWN:
        UI::on_click(LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_CHAR:
        UI::on_key((wchar_t)wParam);
        break;
    case WM_DESTROY:
        KillTimer(hWnd, 1);
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }
    return 0;
}

int UI::run(HINSTANCE hInst, int nCmdShow) {
    using namespace Gdiplus;
    GdiplusStartupInput gsi;
    GdiplusStartup(&g_token, &gsi, nullptr);

    srand((unsigned)time(nullptr));

    g_acc = Auth::load_session();
    if (g_acc.valid) {
        g_logged = true;
        g_chats = Auth::get_chats();
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = UI::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"TheWall2Class";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"TheWall2Class", L"The Wall 2.0",
        WS_POPUP | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 1000, 700,
        nullptr, nullptr, hInst, nullptr);

    if (g_hwnd) {
        HRGN region = CreateRoundRectRgn(0, 0, 1001, 701, 24, 24);
        SetWindowRgn(g_hwnd, region, TRUE);

        DWM_BLURBEHIND blur{};
        blur.dwFlags = DWM_BB_ENABLE;
        blur.fEnable = TRUE;
        blur.hRgnBlur = nullptr;
        DwmEnableBlurBehindWindow(g_hwnd, &blur);

        MARGINS margins{ -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(g_hwnd, &margins);

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
        int backdrop = 3;
        DwmSetWindowAttribute(g_hwnd, (DWORD)DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
        int corners = 2;
        DwmSetWindowAttribute(g_hwnd, (DWORD)DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));

        ShowWindow(g_hwnd, nCmdShow);
        UpdateWindow(g_hwnd);
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    GdiplusShutdown(g_token);
    return (int)msg.wParam;
}
