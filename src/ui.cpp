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
#include <vector>
#include <cmath>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winmm.lib")

static HWND g_hwnd = nullptr;
static Account g_acc;
static std::string g_user, g_pass;
static int g_field = 0;
static bool g_logged = false;
static bool g_reg = false;
static std::wstring g_status = L"\u0432\u0445\u043e\u0434";
static std::vector<ChatItem> g_chats;
static ULONG_PTR g_token = 0;
static float sx[90], sy[90], sv[90], sr[90], sa[90];
static std::wstring g_photo_path;
static int g_mx = -1, g_my = -1;

static void click() { PlaySoundW(L"SystemNotification", nullptr, SND_ALIAS | SND_ASYNC); }

static void init_snow() {
    for (int i = 0; i < 90; i++) {
        sx[i] = (float)(rand() % 1000);
        sy[i] = (float)(rand() % 700);
        sv[i] = 0.3f + (rand() % 100) / 160.0f;
        sr[i] = 0.8f + (float)(rand() % 3);
        sa[i] = (float)(rand() % 100) / 100.0f;
    }
}

static std::wstring to_ws(const std::string& s) {
    std::wstring w;
    for (char c : s) w.push_back((unsigned char)c);
    return w;
}

static std::wstring exe_dir() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s(p);
    auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"" : s.substr(0, pos);
}

static std::wstring find_bg() {
    std::vector<std::wstring> cands = {
        exe_dir() + L"\\resources\\bg.png",
        exe_dir() + L"\\bg.png",
        L"resources\\bg.png",
        L"..\\resources\\bg.png",
        L"..\\..\\resources\\bg.png"
    };
    for (auto& c : cands) {
        DWORD a = GetFileAttributesW(c.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return c;
    }
    return L"";
}

static void rrect_path(Gdiplus::GraphicsPath& p, Gdiplus::Rect r, int rad) {
    int d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}

static void rrect(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, Gdiplus::Color c) {
    Gdiplus::GraphicsPath p;
    rrect_path(p, r, rad);
    Gdiplus::SolidBrush b(c);
    g.FillPath(&b, &p);
}

static void rrect_border(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, Gdiplus::Color c, float width) {
    Gdiplus::GraphicsPath p;
    rrect_path(p, r, rad);
    Gdiplus::Pen pen(c, width);
    g.DrawPath(&pen, &p);
}

// стекло с неоновым свечением по краям
static void neon_glass(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad) {
    using namespace Gdiplus;

    // внешнее мягкое свечение (циан -> фиолет)
    for (int i = 22; i >= 1; i--) {
        int a = (int)(3 + (22 - i) * 0.9f);
        Color c1(a, 80, 200, 255);
        rrect(g, Rect(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2), rad + i, c1);
    }
    for (int i = 10; i >= 1; i--) {
        int a = (int)(4 + (10 - i) * 1.5f);
        Color c2(a, 160, 90, 255);
        rrect(g, Rect(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2), rad + i, c2);
    }

    // тело стекла
    LinearGradientBrush body(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + r.Height)),
        Color(175, 20, 32, 66),
        Color(150, 8, 14, 36));
    GraphicsPath p;
    rrect_path(p, r, rad);
    g.FillPath(&body, &p);

    // верхний блик
    LinearGradientBrush top(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + 80)),
        Color(60, 200, 235, 255),
        Color(0, 200, 235, 255));
    GraphicsPath tp;
    int d = rad * 2;
    tp.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    tp.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    tp.AddLine(r.X + r.Width, r.Y + 60, r.X, r.Y + 60);
    tp.CloseFigure();
    g.FillPath(&top, &tp);

    // двойная тонкая рамка
    rrect_border(g, r, rad, Color(120, 140, 210, 255), 1.5f);
    rrect_border(g, Rect(r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2), rad,
        Color(45, 255, 255, 255), 1.0f);
}

static void neon_button(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad,
                        Gdiplus::Color c1, Gdiplus::Color c2, bool hover) {
    using namespace Gdiplus;
    if (hover) {
        for (int i = 10; i >= 1; i--) {
            int a = (int)(6 + (10 - i) * 2.2f);
            rrect(g, Rect(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2),
                rad + i, Color(a, 130, 200, 255));
        }
    }
    GraphicsPath p;
    rrect_path(p, r, rad);
    LinearGradientBrush br(
        PointF((float)r.X, (float)r.Y),
        PointF((float)(r.X + r.Width), (float)(r.Y + r.Height)),
        c1, c2);
    g.FillPath(&br, &p);

    // внутренний верхний блик
    LinearGradientBrush hl(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + r.Height / 2)),
        Color(70, 255, 255, 255),
        Color(0, 255, 255, 255));
    g.FillPath(&hl, &p);

    Gdiplus::Pen pen(Color(200, 235, 245, 255), 1.4f);
    g.DrawPath(&pen, &p);
}

static bool hit(int mx, int my, Gdiplus::Rect r) {
    return mx >= r.X && mx <= r.X + r.Width && my >= r.Y && my <= r.Y + r.Height;
}

static void logout() {
    Auth::clear_session();
    g_logged = false;
    g_user.clear();
    g_pass.clear();
    g_acc = Account{};
    g_chats.clear();
    g_field = 0;
    g_status = L"\u0432\u044b \u0432\u044b\u0448\u043b\u0438";
}

void UI::render(HDC hdc) {
    using namespace Gdiplus;

    int W = 1000, H = 700;
    Bitmap buffer(W, H, PixelFormat32bppARGB);
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    if (!g_photo_path.empty()) {
        Image img(g_photo_path.c_str());
        if (img.GetLastStatus() == Ok) g.DrawImage(&img, 0, 0, W, H);
        else {
            LinearGradientBrush bg(PointF(0, 0), PointF(0, (float)H),
                Color(255, 8, 14, 30), Color(255, 20, 30, 70));
            g.FillRectangle(&bg, 0, 0, W, H);
        }
    } else {
        LinearGradientBrush bg(PointF(0, 0), PointF(0, (float)H),
            Color(255, 8, 14, 30), Color(255, 20, 30, 70));
        g.FillRectangle(&bg, 0, 0, W, H);
    }

    // дымка
    SolidBrush haze(Color(100, 6, 10, 24));
    g.FillRectangle(&haze, 0, 0, W, H);

    // падающий снег с ореолом
    DWORD t = GetTickCount();
    for (int i = 0; i < 90; i++) {
        sy[i] += sv[i] * 1.5f;
        sx[i] += sinf((float)t / 2200.0f + i * 0.7f) * 0.5f;
        if (sy[i] > H) { sy[i] = -6; sx[i] = (float)(rand() % W); }
        int ga = (int)(30 + sa[i] * 60);
        SolidBrush glow(Color(ga, 170, 220, 255));
        g.FillEllipse(&glow, sx[i] - sr[i] * 2, sy[i] - sr[i] * 2, sr[i] * 4.6f, sr[i] * 4.6f);
        SolidBrush core(Color((int)(170 + sa[i] * 80), 240, 248, 255));
        g.FillEllipse(&core, sx[i], sy[i], sr[i], sr[i]);
    }

    FontFamily ff(L"Segoe UI");
    Font fTitle(&ff, 48, FontStyleBold, UnitPixel);
    Font fSub(&ff, 15, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 18, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 14, FontStyleRegular, UnitPixel);
    Font fTiny(&ff, 12, FontStyleRegular, UnitPixel);

    SolidBrush whiteText(Color(250, 250, 255, 255));
    SolidBrush dimText(Color(190, 205, 225, 245));
    SolidBrush accent(Color(135, 205, 245, 255));

    // заголовок
    SolidBrush titleShadow(Color(150, 0, 0, 0));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(42.0f, 46.0f), &titleShadow);
    LinearGradientBrush titleBrush(PointF(40.0f, 40.0f), PointF(430.0f, 92.0f),
        Color(255, 250, 252, 255), Color(255, 140, 200, 255));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(40.0f, 44.0f), &titleBrush);

    std::wstring sub = L"CS2 \u00b7 \u043d\u043e\u0432\u043e\u0433\u043e\u0434\u043d\u0438\u0439 \u043b\u0430\u0443\u043d\u0447\u0435\u0440 \u00b7 The Wall Team";
    g.DrawString(sub.c_str(), -1, &fSub, PointF(44.0f, 106.0f), &dimText);

    if (!g_logged) {
        int cx = 330, cy = 180, cw = 340, ch = 460;
        neon_glass(g, Rect(cx, cy, cw, ch), 22);

        std::wstring title = g_reg
            ? L"\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f"
            : L"\u0432\u0445\u043e\u0434";
        g.DrawString(title.c_str(), -1, &fBtn, PointF((float)(cx + 96), (float)(cy + 28)), &whiteText);

        int fx = cx + 30, fw = cw - 60;

        bool f0 = g_field == 0;
        rrect(g, Rect(fx, cy + 90, fw, 48), 12,
            f0 ? Color(180, 45, 90, 165) : Color(130, 20, 32, 68));
        rrect_border(g, Rect(fx, cy + 90, fw, 48), 12,
            f0 ? Color(255, 140, 210, 255) : Color(85, 125, 175, 235), f0 ? 1.8f : 1.0f);
        std::wstring wu = to_ws(g_user);
        g.DrawString(wu.empty() ? L"\u043b\u043e\u0433\u0438\u043d" : wu.c_str(),
            -1, &fSmall, PointF((float)(fx + 16), (float)(cy + 104)), &whiteText);

        bool f1 = g_field == 1;
        rrect(g, Rect(fx, cy + 152, fw, 48), 12,
            f1 ? Color(180, 45, 90, 165) : Color(130, 20, 32, 68));
        rrect_border(g, Rect(fx, cy + 152, fw, 48), 12,
            f1 ? Color(255, 140, 210, 255) : Color(85, 125, 175, 235), f1 ? 1.8f : 1.0f);
        std::wstring wp(g_pass.size(), L'\u2022');
        g.DrawString(wp.empty() ? L"\u043f\u0430\u0440\u043e\u043b\u044c" : wp.c_str(),
            -1, &fSmall, PointF((float)(fx + 16), (float)(cy + 166)), &whiteText);

        Rect btnRect(fx, cy + 224, fw, 52);
        bool hov = hit(g_mx, g_my, btnRect);
        neon_button(g, btnRect, 16,
            Color(255, 80, 170, 255), Color(255, 120, 80, 220), hov);

        std::wstring btn = g_reg
            ? L"\u0441\u043e\u0437\u0434\u0430\u0442\u044c \u0430\u043a\u043a\u0430\u0443\u043d\u0442"
            : L"\u0432\u043e\u0439\u0442\u0438";
        g.DrawString(btn.c_str(), -1, &fBtn, PointF((float)(fx + 30), (float)(cy + 238)), &whiteText);

        std::wstring sw = g_reg
            ? L"\u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0430\u043a\u043a\u0430\u0443\u043d\u0442? \u0432\u043e\u0439\u0442\u0438"
            : L"\u043d\u0435\u0442 \u0430\u043a\u043a\u0430\u0443\u043d\u0442\u0430? \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f";
        g.DrawString(sw.c_str(), -1, &fSmall, PointF((float)(fx + 44), (float)(cy + 296)), &dimText);

        g.DrawString(g_status.c_str(), -1, &fTiny, PointF((float)(fx + 16), (float)(cy + 390)), &accent);
    } else {
        neon_glass(g, Rect(30, 160, 260, 500), 18);
        g.DrawString(L"\u0431\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u0430 \u0447\u0438\u0442\u043e\u0432",
            -1, &fBtn, PointF(50.0f, 180.0f), &whiteText);

        for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
            int y = 232 + (int)i * 54;
            rrect(g, Rect(48, y, 224, 46), 10, Color(120, 24, 40, 86));
            rrect_border(g, Rect(48, y, 224, 46), 10, Color(75, 130, 190, 245), 1.0f);
            std::wstring n = to_ws(g_chats[i].name);
            g.DrawString(n.c_str(), -1, &fSmall, PointF(64.0f, (float)(y + 15)), &whiteText);
        }

        Rect inj(48, 602, 224, 46);
        neon_button(g, inj, 14,
            Color(255, 55, 200, 140), Color(255, 30, 140, 110), hit(g_mx, g_my, inj));
        g.DrawString(L"\u0438\u043d\u0436\u0435\u043a\u0442\u043d\u0443\u0442\u044c \u0432 CS2",
            -1, &fBtn, PointF(84.0f, 614.0f), &whiteText);

        neon_glass(g, Rect(320, 160, 640, 500), 18);
        g.DrawString(L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430 \u2192",
            -1, &fBtn, PointF(500.0f, 380.0f), &whiteText);
        g.DrawString(g_status.c_str(), -1, &fTiny, PointF(336.0f, 636.0f), &accent);

        // ник
        std::wstring wn = to_ws(g_acc.username);
        g.DrawString(wn.c_str(), -1, &fSmall, PointF(770.0f, 22.0f), &whiteText);

        // кнопка выхода
        Rect lo(890, 14, 90, 34);
        neon_button(g, lo, 10,
            Color(200, 60, 40, 55), Color(180, 40, 25, 40), hit(g_mx, g_my, lo));
        g.DrawString(L"\u0432\u044b\u0439\u0442\u0438", -1, &fSmall, PointF(910.0f, 23.0f), &whiteText);
    }

    Graphics out(hdc);
    out.DrawImage(&buffer, 0, 0);
}

void UI::on_click(int x, int y) {
    click();
    if (!g_logged) {
        if (x >= 360 && x <= 640 && y >= 404 && y <= 456) {
            g_acc = g_reg ? Auth::register_local(g_user, g_pass)
                          : Auth::login_local(g_user, g_pass);
            if (g_acc.valid) {
                g_logged = true;
                g_status = L"\u0443\u0441\u043f\u0435\u0448\u043d\u043e. \u0434\u043e\u0431\u0440\u043e \u043f\u043e\u0436\u0430\u043b\u043e\u0432\u0430\u0442\u044c, " + to_ws(g_acc.username);
                g_chats = Auth::get_chats();
            } else {
                g_status = g_reg
                    ? L"\u0442\u0430\u043a\u043e\u0439 \u0430\u043a\u043a\u0430\u0443\u043d\u0442 \u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0438\u043b\u0438 \u043f\u0443\u0441\u0442\u043e"
                    : L"\u043d\u0435\u0432\u0435\u0440\u043d\u044b\u0439 \u043b\u043e\u0433\u0438\u043d \u0438\u043b\u0438 \u043f\u0430\u0440\u043e\u043b\u044c";
            }
        } else if (x >= 380 && x <= 640 && y >= 470 && y <= 510) {
            g_reg = !g_reg;
            g_status = g_reg
                ? L"\u0440\u0435\u0436\u0438\u043c \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u0438"
                : L"\u0440\u0435\u0436\u0438\u043c \u0432\u0445\u043e\u0434\u0430";
        } else if (y >= 270 && y <= 322) {
            g_field = 0;
        } else if (y >= 332 && y <= 384) {
            g_field = 1;
        }
    } else {
        if (x >= 890 && x <= 980 && y >= 14 && y <= 48) {
            logout();
        } else if (x >= 48 && x <= 272 && y >= 602 && y <= 648) {
            if (Injector::is_process_running(L"cs2.exe")) {
                g_status = Injector::inject(L"C:\\TheWall2\\cheat.dll", L"cs2.exe")
                    ? L"\u0438\u043d\u0436\u0435\u043a\u0442 \u0432\u044b\u043f\u043e\u043b\u043d\u0435\u043d"
                    : L"\u043e\u0448\u0438\u0431\u043a\u0430 \u0438\u043d\u0436\u0435\u043a\u0442\u0430";
            } else {
                g_status = L"cs2 \u043d\u0435 \u0437\u0430\u043f\u0443\u0449\u0435\u043d";
            }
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
    case WM_TIMER:
        InvalidateRect(hWnd, nullptr, FALSE);
        break;
    case WM_MOUSEMOVE:
        g_mx = LOWORD(lParam);
        g_my = HIWORD(lParam);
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

    g_photo_path = find_bg();

    g_acc = Auth::load_session();
    if (g_acc.valid) { g_logged = true; g_chats = Auth::get_chats(); }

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
