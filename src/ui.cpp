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
static float sx[80], sy[80], sv[80], sr[80];
static int g_hover = -1;
static std::wstring g_photo_path;

static void click() { PlaySoundW(L"Windows Logon", nullptr, SND_ALIAS | SND_ASYNC); }

static void init_snow() {
    for (int i = 0; i < 80; i++) {
        sx[i] = (float)(rand() % 1000);
        sy[i] = (float)(rand() % 700);
        sv[i] = 0.2f + (rand() % 100) / 180.0f;
        sr[i] = 1.0f + (rand() % 3);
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

void UI::render(HDC hdc) {
    using namespace Gdiplus;

    int W = 1000, H = 700;
    Bitmap buffer(W, H, PixelFormat32bppARGB);
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    // фон — картинка, если есть, иначе градиент
    if (!g_photo_path.empty()) {
        Image img(g_photo_path.c_str());
        if (img.GetLastStatus() == Ok) {
            g.DrawImage(&img, 0, 0, W, H);
        } else {
            LinearGradientBrush bg(PointF(0, 0), PointF(0, (float)H),
                Color(255, 18, 26, 48), Color(255, 40, 60, 110));
            g.FillRectangle(&bg, 0, 0, W, H);
        }
    } else {
        LinearGradientBrush bg(PointF(0, 0), PointF(0, (float)H),
            Color(255, 18, 26, 48), Color(255, 40, 60, 110));
        g.FillRectangle(&bg, 0, 0, W, H);
    }

    // мягкое затемнение, чтобы белый текст читался
    SolidBrush dim(Color(90, 8, 14, 30));
    g.FillRectangle(&dim, 0, 0, W, H);

    // падающий снег с мягким свечением
    for (int i = 0; i < 80; i++) {
        sy[i] += sv[i] * 1.4f;
        sx[i] += sinf((float)GetTickCount() / 2000.0f + i) * 0.3f;
        if (sy[i] > H) { sy[i] = -5; sx[i] = (float)(rand() % W); }
        SolidBrush glow(Color(60, 255, 255, 255));
        g.FillEllipse(&glow, sx[i] - sr[i], sy[i] - sr[i], sr[i] * 2.4f, sr[i] * 2.4f);
        SolidBrush core(Color(220, 255, 255, 255));
        g.FillEllipse(&core, sx[i], sy[i], sr[i], sr[i]);
    }

    FontFamily ff(L"Segoe UI");
    Font fTitle(&ff, 46, FontStyleBold, UnitPixel);
    Font fSub(&ff, 15, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 18, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 14, FontStyleRegular, UnitPixel);
    Font fTiny(&ff, 12, FontStyleRegular, UnitPixel);

    SolidBrush white(Color(245, 245, 248, 255));
    SolidBrush dimWhite(Color(180, 220, 228, 240));

    // заголовок с тенью
    SolidBrush titleShadow(Color(120, 0, 0, 0));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(42.0f, 46.0f), &titleShadow);
    LinearGradientBrush titleBrush(PointF(40.0f, 40.0f), PointF(420.0f, 90.0f),
        Color(255, 255, 250, 235), Color(255, 180, 220, 255));
    g.DrawString(L"The Wall 2.0", -1, &fTitle, PointF(40.0f, 44.0f), &titleBrush);

    std::wstring sub = L"CS2 \u00b7 \u043d\u043e\u0432\u043e\u0433\u043e\u0434\u043d\u0438\u0439 \u043b\u0430\u0443\u043d\u0447\u0435\u0440 \u00b7 The Wall Team";
    g.DrawString(sub.c_str(), -1, &fSub, PointF(44.0f, 104.0f), &dimWhite);

    // стеклянная карточка
    if (!g_logged) {
        int cx = 340, cy = 190, cw = 320, ch = 440;
        // тень
        SolidBrush shadow(Color(70, 0, 0, 0));
        rrect(g, Rect(cx + 6, cy + 10, cw, ch), 22, Color(70, 0, 0, 0));
        // стекло
        rrect(g, Rect(cx, cy, cw, ch), 22, Color(150, 20, 32, 60));
        rrect(g, Rect(cx + 1, cy + 1, cw - 2, ch - 2), 21, Color(110, 40, 60, 110));
        rrect_border(g, Rect(cx, cy, cw, ch), 22, Color(90, 200, 220, 255), 1.4f);

        std::wstring title = g_reg
            ? L"\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f"
            : L"\u0432\u0445\u043e\u0434";
        g.DrawString(title.c_str(), -1, &fBtn, PointF((float)(cx + 90), (float)(cy + 26)), &white);

        int fx = cx + 30, fw = cw - 60;

        // поле логина
        bool f0 = g_field == 0;
        rrect(g, Rect(fx, cy + 80, fw, 48), 12,
            f0 ? Color(170, 70, 110, 190) : Color(120, 30, 44, 84));
        rrect_border(g, Rect(fx, cy + 80, fw, 48), 12,
            f0 ? Color(255, 160, 220, 255) : Color(80, 160, 200, 255), f0 ? 1.8f : 1.0f);
        std::wstring wu = to_ws(g_user);
        g.DrawString(wu.empty() ? L"\u043b\u043e\u0433\u0438\u043d" : wu.c_str(),
            -1, &fSmall, PointF((float)(fx + 14), (float)(cy + 94)), &white);

        // поле пароля
        bool f1 = g_field == 1;
        rrect(g, Rect(fx, cy + 142, fw, 48), 12,
            f1 ? Color(170, 70, 110, 190) : Color(120, 30, 44, 84));
        rrect_border(g, Rect(fx, cy + 142, fw, 48), 12,
            f1 ? Color(255, 160, 220, 255) : Color(80, 160, 200, 255), f1 ? 1.8f : 1.0f);
        std::wstring wp(g_pass.size(), L'\u2022');
        g.DrawString(wp.empty() ? L"\u043f\u0430\u0440\u043e\u043b\u044c" : wp.c_str(),
            -1, &fSmall, PointF((float)(fx + 14), (float)(cy + 156)), &white);

        // кнопка
        LinearGradientBrush bbrush(PointF((float)fx, (float)(cy + 214)),
            PointF((float)(fx + fw), (float)(cy + 266)),
            Color(255, 80, 180, 255), Color(255, 120, 90, 240));
        rrect(g, Rect(fx, cy + 214, fw, 52), 14, Color(255, 70, 150, 240));
        {
            GraphicsPath p;
            int d = 28;
            p.AddArc(fx, cy + 214, d, d, 180, 90);
            p.AddArc(fx + fw - d, cy + 214, d, d, 270, 90);
            p.AddArc(fx + fw - d, cy + 214 + 52 - d, d, d, 0, 90);
            p.AddArc(fx, cy + 214 + 52 - d, d, d, 90, 90);
            p.CloseFigure();
            g.FillPath(&bbrush, &p);
        }
        std::wstring btn = g_reg
            ? L"\u0441\u043e\u0437\u0434\u0430\u0442\u044c \u0430\u043a\u043a\u0430\u0443\u043d\u0442"
            : L"\u0432\u043e\u0439\u0442\u0438";
        g.DrawString(btn.c_str(), -1, &fBtn, PointF((float)(fx + 28), (float)(cy + 228)), &white);

        std::wstring sw = g_reg
            ? L"\u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0430\u043a\u043a\u0430\u0443\u043d\u0442? \u0432\u043e\u0439\u0442\u0438"
            : L"\u043d\u0435\u0442 \u0430\u043a\u043a\u0430\u0443\u043d\u0442\u0430? \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f";
        g.DrawString(sw.c_str(), -1, &fSmall, PointF((float)(fx + 34), (float)(cy + 286)), &dimWhite);

        g.DrawString(g_status.c_str(), -1, &fTiny, PointF((float)(fx + 14), (float)(cy + 370)), &dimWhite);
    } else {
        // левая панель библиотеки
        rrect(g, Rect(30, 160, 260, 500), 18, Color(150, 20, 32, 60));
        rrect_border(g, Rect(30, 160, 260, 500), 18, Color(90, 200, 220, 255), 1.3f);
        g.DrawString(L"\u0431\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u0430 \u0447\u0438\u0442\u043e\u0432",
            -1, &fBtn, PointF(50.0f, 180.0f), &white);

        for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
            int y = 232 + (int)i * 54;
            rrect(g, Rect(48, y, 224, 46), 10, Color(120, 40, 60, 110));
            std::wstring n = to_ws(g_chats[i].name);
            g.DrawString(n.c_str(), -1, &fSmall, PointF(64.0f, (float)(y + 15)), &white);
        }

        // кнопка инжекта
        rrect(g, Rect(48, 602, 224, 46), 12, Color(255, 70, 170, 120));
        g.DrawString(L"\u0438\u043d\u0436\u0435\u043a\u0442\u043d\u0443\u0442\u044c \u0432 CS2",
            -1, &fBtn, PointF(80.0f, 614.0f), &white);

        // правая панель
        rrect(g, Rect(320, 160, 640, 500), 18, Color(150, 20, 32, 60));
        rrect_border(g, Rect(320, 160, 640, 500), 18, Color(90, 200, 220, 255), 1.3f);
        g.DrawString(L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430 \u2192",
            -1, &fBtn, PointF(500.0f, 380.0f), &white);

        g.DrawString(g_status.c_str(), -1, &fTiny, PointF(336.0f, 636.0f), &dimWhite);

        std::wstring wn = to_ws(g_acc.username);
        g.DrawString(wn.c_str(), -1, &fSmall, PointF(820.0f, 20.0f), &white);
    }

    Graphics out(hdc);
    out.DrawImage(&buffer, 0, 0);
}

void UI::on_click(int x, int y) {
    click();
    if (!g_logged) {
        if (x >= 370 && x <= 630 && y >= 404 && y <= 456) {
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
        } else if (x >= 400 && x <= 640 && y >= 466 && y <= 500) {
            g_reg = !g_reg;
            g_status = g_reg
                ? L"\u0440\u0435\u0436\u0438\u043c \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u0438"
                : L"\u0440\u0435\u0436\u0438\u043c \u0432\u0445\u043e\u0434\u0430";
        } else if (y >= 270 && y <= 318) {
            g_field = 0;
        } else if (y >= 332 && y <= 380) {
            g_field = 1;
        }
    } else {
        if (x >= 48 && x <= 272 && y >= 602 && y <= 648) {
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
