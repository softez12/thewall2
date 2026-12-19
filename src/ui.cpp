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
static float sx[80], sy[80], sv[80], sr[80];
static std::wstring g_photo_path;

static void click() { PlaySoundW(L"SystemNotification", nullptr, SND_ALIAS | SND_ASYNC); }

static void init_snow() {
    for (int i = 0; i < 80; i++) {
        sx[i] = (float)(rand() % 1000);
        sy[i] = (float)(rand() % 700);
        sv[i] = 0.2f + (rand() % 100) / 180.0f;
        sr[i] = 1.0f + (float)(rand() % 3);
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

static void rrect_border(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, Gdiplus::Color c, float width) {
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

static void dark_glass(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad) {
    using namespace Gdiplus;

    for (int i = 14; i >= 1; i--) {
        Gdiplus::Rect o(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2);
        rrect(g, o, rad + i, Color(3 + i / 2, 0, 0, 0));
    }

    LinearGradientBrush body(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + r.Height)),
        Color(165, 18, 28, 58),
        Color(135, 8, 14, 34));

    GraphicsPath p;
    int d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
    g.FillPath(&body, &p);

    LinearGradientBrush top(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + 70)),
        Color(50, 200, 230, 255),
        Color(0, 200, 230, 255));
    GraphicsPath tp;
    tp.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    tp.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    tp.AddLine(r.X + r.Width, r.Y + 50, r.X, r.Y + 50);
    tp.CloseFigure();
    g.FillPath(&top, &tp);

    rrect_border(g, r, rad, Color(95, 150, 210, 255), 1.3f);
    rrect_border(g, Gdiplus::Rect(r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2),
        rad, Color(35, 255, 255, 255), 1.0f);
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

    SolidBrush haze(Color(95, 6, 10, 24));
    g.FillRectangle(&haze, 0, 0, W, H);

    for (int i = 0; i < 80; i++) {
        sy[i] += sv[i] * 1.4f;
        sx[i] += sinf((float)GetTickCount() / 2000.0f + i) * 0.3f;
        if (sy[i] > H) { sy[i] = -5; sx[i] = (float)(rand() % W); }
        SolidBrush glow(Color(50, 200, 230, 255));
        g.FillEllipse(&glow, sx[i] - sr[i], sy[i] - sr[i], sr[i] * 2.8f, sr[i] * 2.8f);
        SolidBrush core(Color(220, 235, 245, 255));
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
    SolidBrush accent(Color(130, 200, 240, 255));

    SolidBrush titleShadow(Color(140, 0, 0, 0));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(42.0f, 46.0f), &titleShadow);
    LinearGradientBrush titleBrush(PointF(40.0f, 40.0f), PointF(430.0f, 92.0f),
        Color(255, 245, 250, 255), Color(255, 140, 200, 255));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(40.0f, 44.0f), &titleBrush);

    std::wstring sub = L"CS2 \u00b7 \u043d\u043e\u0432\u043e\u0433\u043e\u0434\u043d\u0438\u0439 \u043b\u0430\u0443\u043d\u0447\u0435\u0440 \u00b7 The Wall Team";
    g.DrawString(sub.c_str(), -1, &fSub, PointF(44.0f, 106.0f), &dimText);

    if (!g_logged) {
        int cx = 330, cy = 180, cw = 340, ch = 460;
        dark_glass(g, Rect(cx, cy, cw, ch), 22);

        std::wstring title = g_reg
            ? L"\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f"
            : L"\u0432\u0445\u043e\u0434";
        g.DrawString(title.c_str(), -1, &fBtn, PointF((float)(cx + 96), (float)(cy + 28)), &whiteText);

        int fx = cx + 30, fw = cw - 60;

        bool f0 = g_field == 0;
        rrect(g, Rect(fx, cy + 90, fw, 48), 12,
            f0 ? Color(170, 40, 80, 150) : Color(130, 20, 32, 66));
        rrect_border(g, Rect(fx, cy + 90, fw, 48), 12,
            f0 ? Color(255, 130, 200, 255) : Color(80, 120, 170, 235), f0 ? 1.8f : 1.0f);
        std::wstring wu = to_ws(g_user);
        g.DrawString(wu.empty() ? L"\u043b\u043e\u0433\u0438\u043d" : wu.c_str(),
            -1, &fSmall, PointF((float)(fx + 16), (float)(cy + 104)), &whiteText);

        bool f1 = g_field == 1;
        rrect(g, Rect(fx, cy + 152, fw, 48), 12,
            f1 ? Color(170, 40, 80, 150) : Color(130, 20, 32, 66));
        rrect_border(g, Rect(fx, cy + 152, fw, 48), 12,
            f1 ? Color(255, 130, 200, 255) : Color(80, 120, 170, 235), f1 ? 1.8f : 1.0f);
        std::wstring wp(g_pass.size(), L'\u2022');
        g.DrawString(wp.empty() ? L"\u043f\u0430\u0440\u043e\u043b\u044c" : wp.c_str(),
            -1, &fSmall, PointF((float)(fx + 16), (float)(cy + 166)), &whiteText);

        int bx = fx, by = cy + 224, bw = fw, bh = 52;
        GraphicsPath bp;
        int bd = 28;
        bp.AddArc(bx, by, bd, bd, 180, 90);
        bp.AddArc(bx + bw - bd, by, bd, bd, 270, 90);
        bp.AddArc(bx + bw - bd, by + bh - bd, bd, bd, 0, 90);
        bp.AddArc(bx, by + bh - bd, bd, bd, 90, 90);
        bp.CloseFigure();
        LinearGradientBrush bbrush(PointF((float)bx, (float)by), PointF((float)(bx + bw), (float)(by + bh)),
            Color(255, 70, 150, 240), Color(255, 90, 70, 200));
        g.FillPath(&bbrush, &bp);
        Gdiplus::Pen bpen(Color(180, 200, 230, 255), 1.2f);
        g.DrawPath(&bpen, &bp);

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
        dark_glass(g, Rect(30, 160, 260, 500), 18);
        g.DrawString(L"\u0431\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u0430 \u0447\u0438\u0442\u043e\u0432",
            -1, &fBtn, PointF(50.0f, 180.0f), &whiteText);

        for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
            int y = 232 + (int)i * 54;
            rrect(g, Rect(48, y, 224, 46), 10, Color(120, 24, 40, 86));
            rrect_border(g, Rect(48, y, 224, 46), 10, Color(70, 120, 170, 235), 1.0f);
            std::wstring n = to_ws(g_chats[i].name);
            g.DrawString(n.c_str(), -1, &fSmall, PointF(64.0f, (float)(y + 15)), &whiteText);
        }

        int ix = 48, iy = 602, iw = 224, ih = 46;
        GraphicsPath ip;
        int idd = 24;
        ip.AddArc(ix, iy, idd, 24, 180, 90);
        ip.AddArc(ix + iw - idd, iy, idd, 24, 270, 90);
        ip.AddArc(ix + iw - 24, iy + ih - 24, 24, 24, 0, 90);
        ip.AddArc(ix, iy + ih - 24, 24, 24, 90, 90);
        ip.CloseFigure();
        LinearGradientBrush ibr(PointF((float)ix, (float)iy), PointF((float)(ix + iw), (float)(iy + ih)),
            Color(255, 50, 190, 130), Color(255, 30, 130, 100));
        g.FillPath(&ibr, &ip);
        Gdiplus::Pen ipen(Color(180, 200, 235, 255), 1.2f);
        g.DrawPath(&ipen, &ip);
        g.DrawString(L"\u0438\u043d\u0436\u0435\u043a\u0442\u043d\u0443\u0442\u044c \u0432 CS2",
            -1, &fBtn, PointF(84.0f, 614.0f), &whiteText);

        dark_glass(g, Rect(320, 160, 640, 500), 18);
        g.DrawString(L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430 \u2192",
            -1, &fBtn, PointF(500.0f, 380.0f), &whiteText);
        g.DrawString(g_status.c_str(), -1, &fTiny, PointF(336.0f, 636.0f), &accent);

        // ник
        std::wstring wn = to_ws(g_acc.username);
        g.DrawString(wn.c_str(), -1, &fSmall, PointF(780.0f, 22.0f), &whiteText);

        // кнопка выхода
        int lx = 890, ly = 14, lw = 90, lh = 34;
        rrect(g, Rect(lx, ly, lw, lh), 9, Color(180, 50, 30, 40));
        rrect_border(g, Rect(lx, ly, lw, lh), 9, Color(180, 230, 120, 130), 1.1f);
        g.DrawString(L"\u0432\u044b\u0439\u0442\u0438", -1, &fSmall, PointF((float)(lx + 20), (float)(ly + 8)), &whiteText);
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
        // выход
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
