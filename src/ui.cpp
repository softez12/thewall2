#include "ui.hpp"
#include "injector.hpp"
#include "crypto.hpp"
#include "json.hpp"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <mciapi.h>
#include <commctrl.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <sstream>
#include <ctime>
#include <vector>
#include <cmath>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")

static HWND g_hwnd = nullptr;
static Account g_acc;
static std::string g_user, g_email, g_pass;
static int g_field = 0;
static bool g_logged = false;
static bool g_reg = false;
static bool g_admin_panel = false;
static std::wstring g_status = L"";
static std::vector<ChatItem> g_chats;
static int g_selected_chat = -1;
static std::string g_admin_email_input, g_chat_name_input, g_chat_path_input;
static int g_admin_field = -1;
static ULONG_PTR g_token = 0;
static int g_mx = -1, g_my = -1;
static float g_snowX[80], g_snowY[80], g_snowV[80], g_snowR[80];
static std::wstring g_click_sound;

static std::wstring find_click_sound() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring exe(p);
    auto pos = exe.find_last_of(L"\\/");
    std::wstring dir = pos == std::wstring::npos ? L"" : exe.substr(0, pos);
    std::vector<std::wstring> cands = {
        dir + L"\\resources\\click.mp3",
        dir + L"\\click.mp3",
        L"resources\\click.mp3",
        L"..\\resources\\click.mp3",
        dir + L"\\resources\\click.wav",
        dir + L"\\click.wav",
        L"resources\\click.wav",
        L"..\\resources\\click.wav"
    };
    for (auto& c : cands) {
        DWORD a = GetFileAttributesW(c.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return c;
    }
    return L"";
}

static void click() {
    if (g_click_sound.empty()) g_click_sound = find_click_sound();
    if (g_click_sound.empty()) return;

    bool is_mp3 = g_click_sound.size() >= 4 &&
        _wcsicmp(g_click_sound.c_str() + g_click_sound.size() - 4, L".mp3") == 0;

    if (is_mp3) {
        std::wstring mci = L"open \"" + g_click_sound + L"\" type mpegvideo alias click";
        if (mciSendStringW(mci.c_str(), nullptr, 0, nullptr) == 0) {
            mciSendStringW(L"play click from 0", nullptr, 0, nullptr);
            mciSendStringW(L"close click", nullptr, 0, nullptr);
        }
    } else {
        PlaySoundW(g_click_sound.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    }
}

static std::wstring to_ws(const std::string& s) {
    std::wstring w;
    for (char c : s) w.push_back((unsigned char)c);
    return w;
}

static void init_snow() {
    for (int i = 0; i < 80; i++) {
        g_snowX[i] = (float)(rand() % 1000);
        g_snowY[i] = (float)(rand() % 700);
        g_snowV[i] = 0.15f + (rand() % 100) / 300.0f;
        g_snowR[i] = 0.8f + (float)(rand() % 3) * 0.5f;
    }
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

static void outline(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, Gdiplus::Color c, float width = 1.0f) {
    Gdiplus::GraphicsPath p;
    rrect_path(p, r, rad);
    Gdiplus::Pen pen(c, width);
    g.DrawPath(&pen, &p);
}

static void soft_shadow(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, int blur, Gdiplus::Color base) {
    for (int i = blur; i >= 1; --i) {
        int a = (int)((float)base.GetA() * (1.0f - (float)i / (blur + 1)));
        rrect(g, Gdiplus::Rect(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2),
            rad + i, Gdiplus::Color((BYTE)a, base.GetR(), base.GetG(), base.GetB()));
    }
}

static void glass_card(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, bool hi = false) {
    using namespace Gdiplus;
    soft_shadow(g, r, rad, hi ? 18 : 12, Color(hi ? 90 : 65, 0, 0, 0));

    LinearGradientBrush body(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + r.Height)),
        Color(hi ? 190 : 175, 28, 30, 42),
        Color(hi ? 160 : 140, 17, 18, 26));
    GraphicsPath p;
    rrect_path(p, r, rad);
    g.FillPath(&body, &p);

    LinearGradientBrush top(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + 56)),
        Color(45, 255, 255, 255),
        Color(0, 255, 255, 255));
    GraphicsPath tp;
    int d = rad * 2;
    tp.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    tp.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    tp.AddLine(r.X + r.Width, r.Y + 40, r.X, r.Y + 40);
    tp.CloseFigure();
    g.FillPath(&top, &tp);

    outline(g, r, rad, Color(hi ? 110 : 75, 90, 96, 125), 1.2f);
    outline(g, Rect(r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2), rad,
        Color(40, 255, 255, 255), 1.0f);
}

static void glow_button(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad,
                        Gdiplus::Color c1, Gdiplus::Color c2, bool hover) {
    using namespace Gdiplus;
    if (hover) {
        for (int i = 10; i >= 1; --i)
            rrect(g, Rect(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2),
                rad + i, Color(6 + (10 - i) * 2, 220, 70, 85));
    }
    GraphicsPath p;
    rrect_path(p, r, rad);
    LinearGradientBrush br(
        PointF((float)r.X, (float)r.Y),
        PointF((float)(r.X + r.Width), (float)(r.Y + r.Height)), c1, c2);
    g.FillPath(&br, &p);

    LinearGradientBrush hl(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + r.Height / 2)),
        Color(70, 255, 255, 255), Color(0, 255, 255, 255));
    g.FillPath(&hl, &p);

    Pen pen(Color(hover ? 230 : 180, 255, 255, 255), 1.2f);
    g.DrawPath(&pen, &p);
}

static void txt(Gdiplus::Graphics& g, const wchar_t* value, Gdiplus::Font& f,
                float x, float y, Gdiplus::Color color) {
    Gdiplus::SolidBrush b(color);
    g.DrawString(value, -1, &f, Gdiplus::PointF(x, y), &b);
}

static bool hit(int mx, int my, Gdiplus::Rect r) {
    return mx >= r.X && mx <= r.X + r.Width && my >= r.Y && my <= r.Y + r.Height;
}

static void logout() {
    Auth::clear_session();
    g_logged = false;
    g_admin_panel = false;
    g_user.clear();
    g_email.clear();
    g_pass.clear();
    g_acc = Account{};
    g_chats.clear();
    g_selected_chat = -1;
    g_field = 0;
    g_status = L"\u0432\u044b \u0432\u044b\u0448\u043b\u0438 \u0438\u0437 \u0430\u043a\u043a\u0430\u0443\u043d\u0442\u0430";
}

static bool hit_logout(int x, int y) { return x >= 870 && x <= 946 && y >= 8 && y <= 52; }
static bool hit_close(int x, int y)  { return x >= 940 && x <= 986 && y >= 8 && y <= 52; }

void UI::render(HDC hdc) {
    using namespace Gdiplus;

    const int W = 1000, H = 700;
    Bitmap buffer(W, H, PixelFormat32bppARGB);
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    // Тёмный фон под блюр
    LinearGradientBrush bg(PointF(0.0f, 0.0f), PointF((float)W, (float)H),
        Color(255, 14, 15, 21), Color(255, 10, 11, 16));
    g.FillRectangle(&bg, 0, 0, W, H);

    LinearGradientBrush glow(PointF(0.0f, 0.0f), PointF(0.0f, 220.0f),
        Color(46, 190, 45, 58), Color(0, 190, 45, 58));
    g.FillRectangle(&glow, 0, 0, W, 220);

    DWORD t = GetTickCount();
    for (int i = 0; i < 80; ++i) {
        g_snowY[i] += g_snowV[i] * 1.2f;
        g_snowX[i] += sinf((float)t / 2500.0f + i * 0.6f) * 0.25f;
        if (g_snowY[i] > H) { g_snowY[i] = -4; g_snowX[i] = (float)(rand() % W); }
        SolidBrush core(Color(60, 255, 255, 255));
        g.FillEllipse(&core, g_snowX[i], g_snowY[i], g_snowR[i] * 2, g_snowR[i] * 2);
    }

    SolidBrush header(Color(255, 16, 17, 23));
    g.FillRectangle(&header, 0, 0, W, 58);
    Pen divider(Color(255, 38, 39, 48), 1.0f);
    g.DrawLine(&divider, 24, 58, 976, 58);

    FontFamily ff(L"Segoe UI");
    Font fBrand(&ff, 18, FontStyleBold, UnitPixel);
    Font fTitle(&ff, 30, FontStyleBold, UnitPixel);
    Font fSub(&ff, 13, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 14, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 12, FontStyleRegular, UnitPixel);
    Font fLabel(&ff, 10, FontStyleBold, UnitPixel);

    // Раздвинутый заголовок
    txt(g, L"The Wall Loader", fBrand, 28.0f, 17.0f, Color(255, 238, 239, 244));
    txt(g, L"2.0 version", fBrand, 185.0f, 17.0f, Color(255, 218, 75, 83));

    rrect(g, Rect(944, 12, 34, 34), 10, Color(255, 31, 32, 40));
    Pen closePen(Color(255, 205, 207, 216), 1.8f);
    closePen.SetStartCap(LineCapRound);
    closePen.SetEndCap(LineCapRound);
    g.DrawLine(&closePen, 956, 24, 966, 34);
    g.DrawLine(&closePen, 966, 24, 956, 34);

    rrect(g, Rect(28, 78, 8, 8), 4, Color(255, 215, 72, 82));
    txt(g, L"CLIENT STATUS", fLabel, 44.0f, 75.0f, Color(255, 126, 129, 143));
    txt(g, L"Ready", fSmall, 148.0f, 75.0f, Color(255, 220, 222, 230));

    if (!g_logged) {
        txt(g, L"Welcome back", fTitle, 370.0f, 125.0f, Color(255, 241, 242, 247));
        txt(g, L"Sign in to continue to your workspace", fSub, 372.0f, 164.0f, Color(255, 133, 136, 150));

        glass_card(g, Rect(340, 200, 320, 460), 18, true);
        txt(g, g_reg ? L"Create account" : L"Sign in", fBtn, 370.0f, 224.0f, Color(255, 238, 239, 245));

        int fy = 262;
        txt(g, L"USERNAME", fLabel, 370.0f, (float)fy, Color(255, 132, 135, 149));
        rrect(g, Rect(370, fy + 18, 260, 42), 10,
            g_field == 0 ? Color(255, 42, 34, 43) : Color(255, 29, 30, 39));
        outline(g, Rect(370, fy + 18, 260, 42), 10,
            g_field == 0 ? Color(255, 197, 62, 75) : Color(255, 53, 54, 65));
        std::wstring wu = to_ws(g_user);
        txt(g, wu.empty() ? L"Enter username" : wu.c_str(), fSmall, 386.0f, (float)(fy + 32),
            wu.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        fy = 338;
        if (g_reg) {
            txt(g, L"EMAIL", fLabel, 370.0f, (float)fy, Color(255, 132, 135, 149));
            rrect(g, Rect(370, fy + 18, 260, 42), 10,
                g_field == 1 ? Color(255, 42, 34, 43) : Color(255, 29, 30, 39));
            outline(g, Rect(370, fy + 18, 260, 42), 10,
                g_field == 1 ? Color(255, 197, 62, 75) : Color(255, 53, 54, 65));
            std::wstring we = to_ws(g_email);
            txt(g, we.empty() ? L"Enter email" : we.c_str(), fSmall, 386.0f, (float)(fy + 32),
                we.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));
            fy += 76;
        }

        txt(g, L"PASSWORD", fLabel, 370.0f, (float)fy, Color(255, 132, 135, 149));
        rrect(g, Rect(370, fy + 18, 260, 42), 10,
            g_field == 2 ? Color(255, 42, 34, 43) : Color(255, 29, 30, 39));
        outline(g, Rect(370, fy + 18, 260, 42), 10,
            g_field == 2 ? Color(255, 197, 62, 75) : Color(255, 53, 54, 65));
        std::wstring wp(g_pass.size(), L'*');
        txt(g, g_pass.empty() ? L"Enter password" : wp.c_str(), fSmall, 386.0f, (float)(fy + 32),
            g_pass.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        Rect btn(370, 560, 260, 46);
        glow_button(g, btn, 11, Color(255, 200, 55, 68), Color(255, 150, 38, 50), hit(g_mx, g_my, btn));
        txt(g, g_reg ? L"CREATE ACCOUNT" : L"SIGN IN", fBtn, 455.0f, 573.0f, Color(255, 255, 255, 255));

        txt(g, g_reg ? L"Already have an account? Sign in" : L"Don't have an account? Register",
            fSmall, 400.0f, 616.0f, Color(255, 151, 153, 165));
        txt(g, g_status.c_str(), fSmall, 370.0f, 640.0f, Color(255, 213, 112, 119));
    } else if (g_admin_panel) {
        txt(g, L"Admin Panel", fTitle, 30.0f, 91.0f, Color(255, 241, 242, 247));
        txt(g, L"Manage admins and library", fSub, 32.0f, 130.0f, Color(255, 132, 135, 149));

        glass_card(g, Rect(30, 160, 440, 500), 16);
        txt(g, L"ADMINS", fLabel, 50.0f, 181.0f, Color(255, 130, 133, 146));

        txt(g, L"EMAIL", fLabel, 50.0f, 215.0f, Color(255, 130, 133, 146));
        rrect(g, Rect(50, 232, 300, 40), 9, Color(255, 29, 30, 39));
        outline(g, Rect(50, 232, 300, 40), 9, Color(255, 53, 54, 65));
        std::wstring we = to_ws(g_admin_email_input);
        txt(g, we.empty() ? L"user@mail.com" : we.c_str(), fSmall, 64.0f, 244.0f,
            we.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        Rect gb(360, 232, 90, 40);
        glow_button(g, gb, 9, Color(255, 200, 55, 68), Color(255, 150, 38, 50), hit(g_mx, g_my, gb));
        txt(g, L"GIVE", fLabel, 382.0f, 245.0f, Color(255, 255, 255, 255));

        rrect(g, Rect(50, 290, 400, 1), 1, Color(255, 45, 46, 57));
        txt(g, L"USERS", fLabel, 50.0f, 310.0f, Color(255, 130, 133, 146));
        auto users = Auth::list_users();
        for (size_t i = 0; i < users.size() && i < 8; i++) {
            std::wstring u = to_ws(users[i]);
            txt(g, u.c_str(), fSmall, 50.0f, (float)(334 + (int)i * 26), Color(255, 222, 223, 231));
        }

        glass_card(g, Rect(490, 160, 470, 500), 16);
        txt(g, L"ADD CHEAT TO LIBRARY", fLabel, 510.0f, 181.0f, Color(255, 130, 133, 146));

        txt(g, L"NAME", fLabel, 510.0f, 215.0f, Color(255, 130, 133, 146));
        rrect(g, Rect(510, 232, 430, 40), 9, Color(255, 29, 30, 39));
        outline(g, Rect(510, 232, 430, 40), 9, Color(255, 53, 54, 65));
        std::wstring cn = to_ws(g_chat_name_input);
        txt(g, cn.empty() ? L"Cheat name" : cn.c_str(), fSmall, 524.0f, 244.0f,
            cn.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        txt(g, L"DLL PATH", fLabel, 510.0f, 285.0f, Color(255, 130, 133, 146));
        rrect(g, Rect(510, 302, 430, 40), 9, Color(255, 29, 30, 39));
        outline(g, Rect(510, 302, 430, 40), 9, Color(255, 53, 54, 65));
        std::wstring cp = to_ws(g_chat_path_input);
        txt(g, cp.empty() ? L"C:\\TheWall2\\cheat.dll" : cp.c_str(), fSmall, 524.0f, 314.0f,
            cp.empty() ? Color(255, 104, 107, 120) : Color(255, 231, 232, 239));

        Rect ab(510, 360, 430, 44);
        glow_button(g, ab, 10, Color(255, 200, 55, 68), Color(255, 150, 38, 50), hit(g_mx, g_my, ab));
        txt(g, L"ADD TO LIBRARY", fBtn, 630.0f, 373.0f, Color(255, 255, 255, 255));

        rrect(g, Rect(510, 425, 430, 1), 1, Color(255, 45, 46, 57));
        txt(g, L"LIBRARY", fLabel, 510.0f, 445.0f, Color(255, 130, 133, 146));
        for (size_t i = 0; i < g_chats.size() && i < 6; i++) {
            std::wstring n = to_ws(g_chats[i].name);
            txt(g, n.c_str(), fSmall, 510.0f, (float)(470 + (int)i * 26), Color(255, 222, 223, 231));
        }

        Rect back(30, 620, 160, 42);
        glow_button(g, back, 10, Color(255, 46, 48, 62), Color(255, 34, 36, 46), hit(g_mx, g_my, back));
        txt(g, L"BACK", fBtn, 88.0f, 632.0f, Color(255, 238, 239, 245));

        txt(g, g_status.c_str(), fSmall, 210.0f, 634.0f, Color(255, 213, 112, 119));
    } else {
        txt(g, L"Dashboard", fTitle, 30.0f, 91.0f, Color(255, 241, 242, 247));
        txt(g, L"Your workspace", fSub, 32.0f, 130.0f, Color(255, 132, 135, 149));

        glass_card(g, Rect(30, 160, 260, 500), 16);
        txt(g, L"COMMUNITY", fLabel, 50.0f, 181.0f, Color(255, 130, 133, 146));

        if (g_chats.empty()) {
            txt(g, L"\u041d\u0435\u0442 \u0447\u0438\u0442\u043e\u0432", fSmall, 65.0f, 232.0f, Color(255, 104, 107, 120));
        } else {
            for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
                int y = 230 + (int)i * 52;
                bool sel = ((int)i == g_selected_chat);
                Rect cr(50, y, 220, 44);
                rrect(g, cr, 9, sel ? Color(255, 78, 34, 42) : Color(255, 30, 31, 41));
                if (sel) outline(g, cr, 9, Color(255, 197, 62, 75));
                std::wstring n = to_ws(g_chats[i].name);
                txt(g, n.c_str(), fSmall, 65.0f, (float)(y + 15), Color(255, 222, 223, 231));
            }
        }

        Rect lb(50, 620, 220, 46);
        glow_button(g, lb, 10, Color(255, 200, 55, 68), Color(255, 150, 38, 50), hit(g_mx, g_my, lb));
        txt(g, L"LAUNCH FOR CS2", fBtn, 88.0f, 634.0f, Color(255, 255, 255, 255));

        glass_card(g, Rect(320, 160, 640, 500), 16);
        txt(g, L"Workspace", fBtn, 350.0f, 190.0f, Color(255, 235, 236, 242));
        if (g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
            std::wstring sn = to_ws(g_chats[g_selected_chat].name);
            std::wstring sp = to_ws(g_chats[g_selected_chat].filePath);
            txt(g, sn.c_str(), fBtn, 350.0f, 230.0f, Color(255, 220, 67, 78));
            txt(g, sp.c_str(), fSmall, 350.0f, 260.0f, Color(255, 160, 163, 175));
        } else {
            txt(g, L"Your content will appear here", fSub, 350.0f, 222.0f, Color(255, 126, 129, 143));
        }
        rrect(g, Rect(350, 300, 580, 1), 1, Color(255, 45, 46, 57));

        txt(g, g_status.c_str(), fSmall, 340.0f, 620.0f, Color(255, 213, 112, 119));

        if (g_acc.is_admin) {
            Rect ap(760, 620, 200, 46);
            glow_button(g, ap, 10, Color(255, 70, 62, 52), Color(255, 50, 46, 40), hit(g_mx, g_my, ap));
            outline(g, ap, 10, Color(255, 145, 112, 63), 1.1f);
            txt(g, L"ADMIN PANEL", fBtn, 805.0f, 634.0f, Color(255, 231, 190, 117));
        }

        std::wstring wn = to_ws(g_acc.username);
        txt(g, wn.c_str(), fSmall, 740.0f, 21.0f, Color(255, 181, 183, 194));

        Rect lo(870, 12, 62, 34);
        glow_button(g, lo, 9, Color(255, 60, 30, 36), Color(255, 42, 24, 28), hit(g_mx, g_my, lo));
        outline(g, lo, 9, Color(255, 190, 60, 72), 1.2f);
        txt(g, L"\u0412\u042b\u0419\u0422\u0418", fLabel, 882.0f, 23.0f, Color(255, 238, 165, 170));
    }

    Graphics out(hdc);
    out.DrawImage(&buffer, 0, 0);
}

void UI::on_click(int x, int y) {
    if (hit_close(x, y)) {
        click();
        DestroyWindow(g_hwnd);
        return;
    }

    if (!g_logged) {
        if (x >= 370 && x <= 630 && y >= 560 && y <= 606) {
            click();
            g_acc = g_reg ? Auth::register_account(g_user, g_email, g_pass)
                          : Auth::login(g_user, g_pass);
            if (g_acc.valid) {
                g_logged = true;
                g_chats = Auth::get_chats();
                g_status = L"\u0443\u0441\u043f\u0435\u0448\u043d\u043e. \u0434\u043e\u0431\u0440\u043e \u043f\u043e\u0436\u0430\u043b\u043e\u0432\u0430\u0442\u044c, " + to_ws(g_acc.username);
            } else {
                g_status = g_reg
                    ? L"\u0442\u0430\u043a\u043e\u0439 \u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u0435\u043b\u044c \u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0438\u043b\u0438 \u043f\u0443\u0441\u0442\u043e"
                    : L"\u043d\u0435\u0432\u0435\u0440\u043d\u044b\u0439 \u043b\u043e\u0433\u0438\u043d \u0438\u043b\u0438 \u043f\u0430\u0440\u043e\u043b\u044c";
            }
        } else if (x >= 400 && x <= 640 && y >= 612 && y <= 640) {
            click();
            g_reg = !g_reg;
            g_field = 0;
            g_status = g_reg
                ? L"\u0440\u0435\u0436\u0438\u043c \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u0438"
                : L"\u0440\u0435\u0436\u0438\u043c \u0432\u0445\u043e\u0434\u0430";
        } else if (y >= 280 && y <= 322) {
            g_field = 0;
        } else if (g_reg && y >= 356 && y <= 398) {
            g_field = 1;
        } else if ((g_reg && y >= 432 && y <= 474) || (!g_reg && y >= 356 && y <= 398)) {
            g_field = 2;
        }
    } else if (g_admin_panel) {
        if (x >= 30 && x <= 190 && y >= 620 && y <= 662) {
            click();
            g_admin_panel = false;
        } else if (x >= 50 && x <= 350 && y >= 232 && y <= 272) {
            g_admin_field = 0;
        } else if (x >= 510 && x <= 940 && y >= 232 && y <= 272) {
            g_admin_field = 1;
        } else if (x >= 510 && x <= 940 && y >= 302 && y <= 342) {
            g_admin_field = 2;
        } else if (x >= 360 && x <= 450 && y >= 232 && y <= 272) {
            click();
            if (Auth::set_admin_by_email(g_acc, g_admin_email_input, true)) {
                g_status = L"\u0430\u0434\u043c\u0438\u043d \u0432\u044b\u0434\u0430\u043d";
            } else {
                g_status = L"\u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u0435\u043b\u044c \u0441 \u0442\u0430\u043a\u043e\u0439 \u043f\u043e\u0447\u0442\u043e\u0439 \u043d\u0435 \u043d\u0430\u0439\u0434\u0435\u043d";
            }
        } else if (x >= 510 && x <= 940 && y >= 360 && y <= 404) {
            click();
            if (Auth::add_chat(g_chat_name_input, g_chat_path_input)) {
                g_chats = Auth::get_chats();
                g_status = L"\u0447\u0438\u0442 \u0434\u043e\u0431\u0430\u0432\u043b\u0435\u043d \u0432 \u0431\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u0443";
            } else {
                g_status = L"\u0437\u0430\u043f\u043e\u043b\u043d\u0438 \u043d\u0430\u0437\u0432\u0430\u043d\u0438\u0435 \u0438 \u043f\u0443\u0442\u044c";
            }
        }
    } else {
        if (hit_logout(x, y)) {
            click();
            logout();
        } else if (x >= 50 && x <= 270 && y >= 620 && y <= 666) {
            click();
            if (g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
                std::wstring dll = to_ws(g_chats[g_selected_chat].filePath);
                InjectResult r = Injector::inject(L"cs2.exe", dll);
                if (r.ok) g_status = L"\u0438\u043d\u0436\u0435\u043a\u0442 \u0432\u044b\u043f\u043e\u043b\u043d\u0435\u043d";
                else g_status = L"\u043e\u0448\u0438\u0431\u043a\u0430: " + to_ws(r.error);
            } else {
                g_status = L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430";
            }
        } else if (x >= 760 && x <= 960 && y >= 620 && y <= 666 && g_acc.is_admin) {
            click();
            g_admin_panel = true;
            g_admin_field = -1;
            g_status.clear();
        } else if (x >= 50 && x <= 270 && y >= 230 && y <= 620) {
            int idx = (y - 230) / 52;
            if (idx >= 0 && idx < (int)g_chats.size()) {
                click();
                g_selected_chat = idx;
            }
        }
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

void UI::on_key(wchar_t ch) {
    if (!g_logged) {
        auto append = [&](std::string& b) {
            if (ch == VK_BACK) { if (!b.empty()) b.pop_back(); }
            else if (ch >= 32 && ch < 127) { if (b.size() < 64) b.push_back((char)ch); }
        };
        if (ch == VK_RETURN) {
            on_click(500, 580);
        } else if (ch == VK_TAB) {
            if (g_reg) g_field = (g_field + 1) % 3;
            else g_field = (g_field == 0) ? 2 : 0;
        } else {
            if (g_field == 0) append(g_user);
            else if (g_field == 1 && g_reg) append(g_email);
            else if (g_field == 2) append(g_pass);
        }
    } else if (g_admin_panel) {
        auto append = [&](std::string& b) {
            if (ch == VK_BACK) { if (!b.empty()) b.pop_back(); }
            else if (ch >= 32 && ch < 127) { if (b.size() < 200) b.push_back((char)ch); }
        };
        if (g_admin_field == 0) append(g_admin_email_input);
        else if (g_admin_field == 1) append(g_chat_name_input);
        else if (g_admin_field == 2) append(g_chat_path_input);
    } else if (ch == VK_ESCAPE) {
        logout();
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK UI::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hWnd, 1, 33, nullptr);
        break;
    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hWnd, &pt);
        if (pt.y >= 0 && pt.y < 58) {
            if (hit_close(pt.x, pt.y) || hit_logout(pt.x, pt.y))
                return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_MOUSEMOVE:
        g_mx = LOWORD(lParam);
        g_my = HIWORD(lParam);
        InvalidateRect(hWnd, nullptr, FALSE);
        break;
    case WM_TIMER:
        InvalidateRect(hWnd, nullptr, FALSE);
        break;
    case WM_ERASEBKGND:
        return 1;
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
    wc.hbrBackground = nullptr;
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"TheWall2Class", L"The Wall Loader 2.0 version",
        WS_POPUP | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 1000, 700,
        nullptr, nullptr, hInst, nullptr);

    if (g_hwnd) {
        // Включаем настоящий тёмный блюр Windows (Acrylic / Mica)
        MARGINS margins{ -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(g_hwnd, &margins);

        BOOL dark = TRUE;
        DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
        int backdrop = 3; // Acrylic
        DwmSetWindowAttribute(g_hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
        int corner = 2; // Rounded
        DwmSetWindowAttribute(g_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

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
