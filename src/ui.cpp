#include "ui.hpp"
#include "injector.hpp"
#include "crypto.hpp"
#include "json.hpp"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <commctrl.h>
#include <sstream>
#include <ctime>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winmm.lib")

static HWND g_hwnd = nullptr;
static Account g_acc;
static std::string g_user, g_pass;
static int g_field = 0;
static bool g_logged = false;
static bool g_reg = false;
static std::wstring g_status = L"\u0432\u0445\u043e\u0434";
static std::vector<ChatEntry> g_chats;
static ULONG_PTR g_token = 0;
static float sx[60], sy[60], sv[60];

static void click() { PlaySoundW(L"SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC); }

static void init_snow() {
    for (int i = 0; i < 60; i++) {
        sx[i] = (float)(rand() % 1000);
        sy[i] = (float)(rand() % 700);
        sv[i] = 0.3f + (rand() % 100) / 200.0f;
    }
}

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

void UI::render(HDC hdc) {
    using namespace Gdiplus;

    int W = 1000, H = 700;

    Bitmap buffer(W, H, PixelFormat32bppARGB);
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    LinearGradientBrush bg(PointF(0.0f, 0.0f), PointF(0.0f, (float)H),
        Color(255, 8, 14, 30), Color(255, 20, 30, 70));
    g.FillRectangle(&bg, 0, 0, W, H);

    SolidBrush sn(Color(180, 220, 235, 255));
    for (int i = 0; i < 60; i++) {
        sy[i] += sv[i] * 2.0f;
        if (sy[i] > H) { sy[i] = 0; sx[i] = (float)(rand() % W); }
        g.FillEllipse(&sn, sx[i], sy[i], 3.0f, 3.0f);
    }

    FontFamily ff(L"Segoe UI");
    Font fTitle(&ff, 42, FontStyleBold, UnitPixel);
    Font fSub(&ff, 16, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 18, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 14, FontStyleRegular, UnitPixel);

    SolidBrush white(Color(255, 230, 230, 240));
    SolidBrush red(Color(255, 220, 60, 60));
    SolidBrush gold(Color(255, 255, 200, 80));
    SolidBrush green(Color(255, 40, 150, 70));

    PointF tree[] = {
        PointF(70.0f, 90.0f), PointF(110.0f, 30.0f), PointF(150.0f, 90.0f),
        PointF(130.0f, 90.0f), PointF(170.0f, 150.0f), PointF(50.0f, 150.0f),
        PointF(90.0f, 90.0f)
    };
    g.FillPolygon(&green, tree, 7);
    g.FillRectangle(&red, 92, 150, 16, 18);

    PointF star[] = {
        PointF(110.0f, 15.0f), PointF(115.0f, 30.0f), PointF(130.0f, 30.0f),
        PointF(118.0f, 40.0f), PointF(123.0f, 55.0f), PointF(110.0f, 45.0f),
        PointF(97.0f, 55.0f), PointF(102.0f, 40.0f), PointF(90.0f, 30.0f),
        PointF(105.0f, 30.0f)
    };
    g.FillPolygon(&gold, star, 10);

    LinearGradientBrush tb(PointF(200.0f, 40.0f), PointF(900.0f, 100.0f),
        Color(255, 255, 220, 120), Color(255, 255, 160, 60));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(200.0f, 40.0f), &tb);

    std::wstring sub = L"\u043d\u043e\u0432\u043e\u0433\u043e\u0434\u043d\u0438\u0439 \u043b\u0430\u0443\u043d\u0447\u0435\u0440 \u00b7 cs2 \u00b7 \u0432\u043d\u0435\u0448\u043d\u044f\u044f \u0437\u0430\u0433\u0440\u0443\u0437\u043a\u0430";
    g.DrawString(sub.c_str(), -1, &fSub, PointF(205.0f, 100.0f), &white);

    if (!g_logged) {
        rrect(g, Rect(340, 200, 320, 420), 18, Color(255, 25, 35, 70));
        rrect(g, Rect(342, 202, 316, 416), 16, Color(255, 15, 22, 48));

        std::wstring title = g_reg
            ? L"\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f"
            : L"\u0432\u0445\u043e\u0434";
        g.DrawString(title.c_str(), -1, &fBtn, PointF(430.0f, 220.0f), &white);

        rrect(g, Rect(370, 270, 260, 46), 10,
            g_field == 0 ? Color(255, 60, 80, 140) : Color(255, 30, 40, 80));
        std::wstring wu = to_ws(g_user);
        g.DrawString(wu.empty() ? L"\u043b\u043e\u0433\u0438\u043d" : wu.c_str(),
            -1, &fSmall, PointF(385.0f, 285.0f), &white);

        rrect(g, Rect(370, 330, 260, 46), 10,
            g_field == 1 ? Color(255, 60, 80, 140) : Color(255, 30, 40, 80));
        std::wstring wp(g_pass.size(), L'*');
        g.DrawString(wp.empty() ? L"\u043f\u0430\u0440\u043e\u043b\u044c" : wp.c_str(),
            -1, &fSmall, PointF(385.0f, 345.0f), &white);

        rrect(g, Rect(370, 400, 260, 52), 12, Color(255, 200, 60, 60));
        std::wstring btn = g_reg
            ? L"\u0441\u043e\u0437\u0434\u0430\u0442\u044c \u0430\u043a\u043a\u0430\u0443\u043d\u0442"
            : L"\u0432\u043e\u0439\u0442\u0438";
        g.DrawString(btn.c_str(), -1, &fBtn, PointF(420.0f, 415.0f), &white);

        std::wstring sw = g_reg
            ? L"\u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0430\u043a\u043a\u0430\u0443\u043d\u0442? \u0432\u043e\u0439\u0442\u0438"
            : L"\u043d\u0435\u0442 \u0430\u043a\u043a\u0430\u0443\u043d\u0442\u0430? \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f";
        g.DrawString(sw.c_str(), -1, &fSmall, PointF(400.0f, 470.0f), &white);

        g.DrawString(g_status.c_str(), -1, &fSmall, PointF(370.0f, 540.0f), &white);
    } else {
        rrect(g, Rect(30, 160, 260, 500), 16, Color(255, 22, 30, 60));
        g.DrawString(L"\u0431\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u0430 \u0447\u0438\u0442\u043e\u0432",
            -1, &fBtn, PointF(50.0f, 180.0f), &white);

        for (size_t i = 0; i < g_chats.size() && i < 8; i++) {
            int y = 230 + (int)i * 52;
            rrect(g, Rect(50, y, 220, 44), 8, Color(255, 40, 55, 100));
            std::wstring n = to_ws(g_chats[i].name);
            g.DrawString(n.c_str(), -1, &fSmall, PointF(65.0f, (float)(y + 15)), &white);
        }

        rrect(g, Rect(50, 620, 220, 46), 10, Color(255, 40, 150, 70));
        g.DrawString(L"\u0438\u043d\u0436\u0435\u043a\u0442\u043d\u0443\u0442\u044c \u0432 cs2",
            -1, &fBtn, PointF(85.0f, 632.0f), &white);

        rrect(g, Rect(320, 160, 640, 500), 16, Color(255, 22, 30, 60));
        g.DrawString(L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430 \u2192",
            -1, &fBtn, PointF(500.0f, 380.0f), &white);

        g.DrawString(g_status.c_str(), -1, &fSmall, PointF(340.0f, 620.0f), &white);

        if (Auth::is_admin(g_acc)) {
            rrect(g, Rect(760, 620, 200, 46), 10, Color(255, 200, 160, 60));
            g.DrawString(L"\u0437\u0430\u0433\u0440\u0443\u0437\u0438\u0442\u044c \u0447\u0438\u0442",
                -1, &fBtn, PointF(795.0f, 632.0f), &white);
        }

        std::wstring wn = to_ws(g_acc.username);
        g.DrawString(wn.c_str(), -1, &fSmall, PointF(820.0f, 20.0f), &white);
    }

    Graphics out(hdc);
    out.DrawImage(&buffer, 0, 0);
}

void UI::on_click(int x, int y) {
    click();
    if (!g_logged) {
        if (x >= 370 && x <= 630 && y >= 400 && y <= 452) {
            g_acc = g_reg ? Auth::register_account(g_user, g_pass)
                          : Auth::login(g_user, g_pass);
            if (g_acc.valid) {
                g_logged = true;
                g_status = L"\u0443\u0441\u043f\u0435\u0448\u043d\u043e. \u0434\u043e\u0431\u0440\u043e \u043f\u043e\u0436\u0430\u043b\u043e\u0432\u0430\u0442\u044c, " + to_ws(g_acc.username);
            } else {
                g_status = L"\u043e\u0448\u0438\u0431\u043a\u0430 \u0430\u0432\u0442\u043e\u0440\u0438\u0437\u0430\u0446\u0438\u0438";
            }
        } else if (x >= 400 && x <= 600 && y >= 460 && y <= 490) {
            g_reg = !g_reg;
            g_status = g_reg
                ? L"\u0440\u0435\u0436\u0438\u043c \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u0438"
                : L"\u0440\u0435\u0436\u0438\u043c \u0432\u0445\u043e\u0434\u0430";
        } else if (y >= 270 && y <= 316) {
            g_field = 0;
        } else if (y >= 330 && y <= 376) {
            g_field = 1;
        }
    } else {
        if (x >= 50 && x <= 270 && y >= 620 && y <= 666) {
            if (Injector::is_process_running(L"cs2.exe")) {
                g_status = Injector::inject(L"C:\\TheWall2\\cheat.dll", L"cs2.exe")
                    ? L"\u0438\u043d\u0436\u0435\u043a\u0442 \u0432\u044b\u043f\u043e\u043b\u043d\u0435\u043d"
                    : L"\u043e\u0448\u0438\u0431\u043a\u0430 \u0438\u043d\u0436\u0435\u043a\u0442\u0430";
            } else {
                g_status = L"cs2 \u043d\u0435 \u0437\u0430\u043f\u0443\u0449\u0435\u043d";
            }
        } else if (x >= 760 && x <= 960 && y >= 620 && y <= 666) {
            g_status = L"\u0434\u0438\u0430\u043b\u043e\u0433 \u0437\u0430\u0433\u0440\u0443\u0437\u043a\u0438 (\u0434\u0435\u043c\u043e)";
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
            on_click(500, 420);
        } else if (ch == VK_TAB) {
            g_field = 1 - g_field;
        } else if (ch >= 32 && ch < 127) {
            auto& b = g_field == 0 ? g_user : g_pass;
            if (b.size() < 32) b.push_back((char)ch);
        }
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK UI::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hWnd, 1, 16, nullptr);
        break;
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
    init_snow();

    g_acc = Auth::load_session();
    if (g_acc.valid) g_logged = true;

    WNDCLASSW wc{};
    wc.lpfnWndProc = UI::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"TheWall2Class";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(0, L"TheWall2Class", L"The Wall 2.0",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 1000, 700,
        nullptr, nullptr, hInst, nullptr);

    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    GdiplusShutdown(g_token);
    return (int)msg.wParam;
}
