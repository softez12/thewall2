#include "ui.hpp"
#include "auth.hpp"
#include "cheats.hpp"
#include "injector.hpp"
#include "crypto.hpp"
#include "json.hpp"
#include "badges.hpp"
#include "presence.hpp"
#include "profile.hpp"

#include <windows.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <commctrl.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <sstream>
#include <ctime>
#include <vector>
#include <cmath>
#include <thread>
#include <atomic>
#include <mutex>
#include <fstream>
#include <algorithm>
#include <cstdio>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "comdlg32.lib")

using namespace Gdiplus;

static HWND g_hwnd = nullptr;
static Account g_acc;
static std::string g_user, g_email, g_pass;
static int  g_field = 0;
static bool g_logged = false, g_reg = false;

enum Screen { S_HOME, S_LIBRARY, S_FAVORITES, S_PROFILE, S_ADMIN, S_SETTINGS, S_ABOUT };
static Screen g_screen = S_HOME;

static std::wstring g_status = L"";
static int g_mx = -1, g_my = -1;
static int g_mouse_parallax_x = 0, g_mouse_parallax_y = 0;
static InjectMode g_inject_mode = InjectMode::Auto;

static float g_hover_nav[7] = {0};
static float g_hover_close = 0, g_hover_min = 0;
static float g_hover_launch = 0, g_hover_theme = 0;
static float g_hover_link = 0.0f;
static float g_panel_anim = 0.0f;
static float g_click_pulse = 0.0f;
static float g_theme_blend = 1.0f;
static float g_pulse = 0.0f;
static float g_login_anim = 0.0f;
static float g_reg_anim = 0.0f;
static int   g_prev_theme = 0;
static int   g_last_screen = -1;
static std::atomic<float> g_inject_progress{0.0f};
static std::atomic<int>   g_inject_phase{0};
static std::atomic<bool>  g_inject_busy{false};
static std::mutex g_status_mutex;
static std::wstring g_pending_status;

static Profile::Data g_profile;
static std::vector<Presence::Peer> g_peers;
static int g_selected_peer = -1;

static ULONG_PTR g_token = 0;
static Bitmap* g_bg_cache = nullptr;
static Bitmap* g_frame_buffer = nullptr;
static int g_bg_cache_w = 0, g_bg_cache_h = 0;

static const wchar_t* ADMIN_NAME = L"ShowYT";

enum ThemeId { THEME_NEON = 0, THEME_ICE = 1, THEME_SUNSET = 2 };
static int g_theme = THEME_NEON;

struct Theme {
    const wchar_t* name;
    Color accent, accentDim, accentGlow;
    Color bgTop, bgBottom;
    Color textMain, textDim;
    Color panel, panelBorder;
    Color success, danger;
};

static const Theme THEMES[3] = {
    { L"Неон",
      Color(255,150,80,255), Color(255,110,60,200), Color(90,150,80,255),
      Color(255,10,6,18), Color(255,16,8,28),
      Color(255,244,240,255), Color(255,150,140,190),
      Color(255,22,14,38), Color(70,170,120,255),
      Color(255,110,240,180), Color(255,255,90,120) },
    { L"Лёд",
      Color(255,120,190,255), Color(255,70,130,210), Color(90,120,190,255),
      Color(255,8,14,30), Color(255,12,22,44),
      Color(255,235,242,255), Color(255,140,165,200),
      Color(255,14,24,48), Color(70,130,180,255),
      Color(255,110,220,255), Color(255,255,100,120) },
    { L"Закат",
      Color(255,255,140,90), Color(255,230,90,120), Color(90,255,150,90),
      Color(255,30,16,20), Color(255,46,24,28),
      Color(255,255,245,235), Color(255,200,170,160),
      Color(255,34,20,26), Color(70,255,170,120),
      Color(255,120,230,160), Color(255,255,90,90) }
};

static Color lerp_color(const Color& a, const Color& b, float t) {
    auto L = [&](int x, int y){ return (BYTE)(x + (y - x) * t + 0.5f); };
    return Color(L(a.GetA(),b.GetA()), L(a.GetR(),b.GetR()),
                 L(a.GetG(),b.GetG()), L(a.GetB(),b.GetB()));
}
static Theme blended_theme() {
    if (g_theme_blend >= 0.999f) return THEMES[g_theme];
    const Theme& a = THEMES[g_prev_theme];
    const Theme& b = THEMES[g_theme];
    Theme r = b;
    r.accent = lerp_color(a.accent, b.accent, g_theme_blend);
    r.accentDim = lerp_color(a.accentDim, b.accentDim, g_theme_blend);
    r.accentGlow = lerp_color(a.accentGlow, b.accentGlow, g_theme_blend);
    r.bgTop = lerp_color(a.bgTop, b.bgTop, g_theme_blend);
    r.bgBottom = lerp_color(a.bgBottom, b.bgBottom, g_theme_blend);
    r.textMain = lerp_color(a.textMain, b.textMain, g_theme_blend);
    r.textDim = lerp_color(a.textDim, b.textDim, g_theme_blend);
    r.panel = lerp_color(a.panel, b.panel, g_theme_blend);
    r.panelBorder = lerp_color(a.panelBorder, b.panelBorder, g_theme_blend);
    r.success = lerp_color(a.success, b.success, g_theme_blend);
    r.danger = lerp_color(a.danger, b.danger, g_theme_blend);
    return r;
}
static Theme g_cur_theme;
static Theme& T() { return g_cur_theme; }

static std::wstring theme_path() {
    wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d + L"\\theme.txt";
}
static void load_theme() {
    std::ifstream f(theme_path()); if (!f) return;
    int v = 0; f >> v;
    if (v >= 0 && v < 3) g_theme = v;
    g_prev_theme = g_theme; g_theme_blend = 1.0f;
}
static void save_theme() { std::ofstream f(theme_path(), std::ios::trunc); f << g_theme; }

static std::wstring appdata_dir() {
    wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr); return d;
}
static std::wstring cheats_dir() {
    std::wstring d = appdata_dir() + L"\\cheats";
    CreateDirectoryW(d.c_str(), nullptr); return d;
}
static std::wstring cheat_dll_path() { return cheats_dir() + L"\\cheat.dll"; }

static std::wstring to_ws(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (len <= 0) { std::wstring w; for (unsigned char c : s) w.push_back((wchar_t)c); return w; }
    std::wstring w(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), len);
    return w;
}
static std::string ws_to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string s(len, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), len, nullptr, nullptr);
    return s;
}
static bool is_admin_user() { return g_acc.valid && to_ws(g_acc.username) == ADMIN_NAME; }

static std::string get_clipboard_text() {
    std::string out;
    if (!OpenClipboard(g_hwnd)) return out;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* w = (const wchar_t*)GlobalLock(h);
        if (w) {
            int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
            if (len > 1) {
                out.resize(len - 1);
                WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), len, nullptr, nullptr);
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

static std::wstring browse_file(const wchar_t* filter, const wchar_t* title) {
    std::wstring result;
    OPENFILENAMEW ofn{}; wchar_t file[MAX_PATH] = L"";
    ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter; ofn.lpstrFile = file; ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    ofn.lpstrTitle = title;
    if (GetOpenFileNameW(&ofn)) result = file;
    return result;
}

static void rrect_path(GraphicsPath& p, Rect r, int rad) {
    int d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}
static void rrect(Graphics& g, Rect r, int rad, Color c) {
    GraphicsPath p; rrect_path(p, r, rad); SolidBrush b(c); g.FillPath(&b, &p);
}
static void outline(Graphics& g, Rect r, int rad, Color c, float w = 1.0f) {
    GraphicsPath p; rrect_path(p, r, rad); Pen pen(c, w); g.DrawPath(&pen, &p);
}
static void panel_card(Graphics& g, Rect r, int rad, bool hl = false) {
    rrect(g, r, rad, T().panel);
    outline(g, r, rad, hl ? Color(140, T().accent.GetR(), T().accent.GetG(), T().accent.GetB())
                          : T().panelBorder, 1.0f);
}
static void glow_button(Graphics& g, Rect r, int rad, Color c1, Color c2, float hover, Color glow) {
    if (hover > 0.01f) {
        for (int i = 10; i >= 1; --i) {
            int a = (int)((2 + (10 - i) * 1.5f) * hover);
            if (a > 0) rrect(g, Rect(r.X-i, r.Y-i, r.Width+i*2, r.Height+i*2), rad+i,
                            Color(a, glow.GetR(), glow.GetG(), glow.GetB()));
        }
    }
    GraphicsPath p; rrect_path(p, r, rad);
    Color left = lerp_color(c2, c1, hover);
    LinearGradientBrush br(PointF((float)r.X,(float)r.Y), PointF((float)(r.X+r.Width),(float)(r.Y+r.Height)),
        left, c2);
    g.FillPath(&br, &p);
    Pen pen(Color((BYTE)(90+90*hover), 255,255,255), 1.0f);
    g.DrawPath(&pen, &p);
}
static void txt(Graphics& g, const wchar_t* v, Font& f, float x, float y, Color c) {
    SolidBrush b(c); g.DrawString(v, -1, &f, PointF(x, y), &b);
}
static void txt_center(Graphics& g, const wchar_t* v, Font& f, float cx, float y, Color c) {
    SolidBrush b(c); StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentNear);
    g.DrawString(v, -1, &f, PointF(cx, y), &sf, &b);
}
static bool hit(int mx, int my, Rect r) {
    return mx >= r.X && mx <= r.X + r.Width && my >= r.Y && my <= r.Y + r.Height;
}

static void logout() {
    Auth::clear_session();
    if (g_logged) Presence::go_offline(to_ws(g_acc.username));
    g_logged = false; g_screen = S_HOME;
    g_user.clear(); g_email.clear(); g_pass.clear();
    g_acc = Account{};
    g_field = 0; g_status = L"вы вышли из аккаунта";
}

static std::string g_ch_name, g_ch_desc, g_ch_url, g_ch_img;
static int g_admin_tab = 0;
static int g_admin_field = -1;
static int g_lib_scroll = 0;
static int g_badge_shape = 0;

static void build_bg_cache(int W, int H) {
    if (g_bg_cache) { delete g_bg_cache; g_bg_cache = nullptr; }
    g_bg_cache = new Bitmap(W, H, PixelFormat32bppPARGB);
    Graphics g(g_bg_cache);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    LinearGradientBrush bg(PointF(0,0), PointF(0,(float)H), T().bgTop, T().bgBottom);
    g.FillRectangle(&bg, 0, 0, W, H);

    Pen grid(Color(10,255,255,255), 1.0f);
    for (int x = 0; x < W; x += 48) g.DrawLine(&grid, x, 0, x, H);
    for (int y = 0; y < H; y += 48) g.DrawLine(&grid, 0, y, W, y);

    int px = g_mouse_parallax_x / 20;
    int py = g_mouse_parallax_y / 20;

    GraphicsPath p1; p1.AddEllipse(W-560 + px, -200 + py, 800, 680);
    PathGradientBrush g1(&p1);
    g1.SetCenterPoint(PointF((float)(W-160+px),180+py));
    g1.SetCenterColor(Color(70, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()));
    Color s1[] = { Color(0, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()) };
    int c1 = 1; g1.SetSurroundColors(s1,&c1);
    g.FillPath(&g1, &p1);

    GraphicsPath p2; p2.AddEllipse(-200 + px, H-500 + py, 640, 600);
    PathGradientBrush g2(&p2);
    g2.SetCenterPoint(PointF(160+px, (float)(H-240+py)));
    g2.SetCenterColor(Color(60, T().accentDim.GetR(), T().accentDim.GetG(), T().accentDim.GetB()));
    Color s2[] = { Color(0, T().accentDim.GetR(), T().accentDim.GetG(), T().accentDim.GetB()) };
    int c2 = 1; g2.SetSurroundColors(s2,&c2);
    g.FillPath(&g2, &p2);

    g_bg_cache_w = W; g_bg_cache_h = H;
}

static void update_animations() {
    auto approach = [](float& v, float t, float step) {
        if (v < t) v = (v + step > t) ? t : v + step;
        else if (v > t) v = (v - step < t) ? t : v - step;
    };
    for (int i = 0; i < 7; ++i) {
        bool hov = (g_mx >= 16 && g_mx <= 144 && g_my >= 132 + i*48 && g_my <= 132 + i*48 + 38);
        approach(g_hover_nav[i], hov ? 1.0f : 0.0f, 0.18f);
    }
    approach(g_hover_close, (g_mx >= 1040 && g_mx <= 1072 && g_my >= 18 && g_my <= 50) ? 1.0f : 0.0f, 0.18f);
    approach(g_hover_min,   (g_mx >= 1000 && g_mx <= 1032 && g_my >= 18 && g_my <= 50) ? 1.0f : 0.0f, 0.18f);
    approach(g_hover_launch,(g_mx >= 200  && g_mx <= 420  && g_my >= 166 && g_my <= 212) ? 1.0f : 0.0f, 0.18f);
    approach(g_hover_theme, (g_mx >= 16   && g_mx <= 144  && g_my >= 600 && g_my <= 644) ? 1.0f : 0.0f, 0.18f);

    // ссылка внизу логина
    int cx = 1100/2 - 170, cy = 170;
    int yy = cy + 30 + 18; // f1
    yy += 52;
    if (g_reg) yy += 52;
    yy += 18; // f2
    yy += 60; // btn
    int linkY = yy + 70;
    bool hov_link = (!g_logged && g_my >= linkY - 12 && g_my <= linkY + 16 &&
                     g_mx >= 390 && g_mx <= 710);
    approach(g_hover_link, hov_link ? 1.0f : 0.0f, 0.18f);

    int scr = (int)g_screen;
    if (scr != g_last_screen) { g_panel_anim = 0.0f; g_last_screen = scr; }
    approach(g_panel_anim, 1.0f, 0.14f);
    approach(g_theme_blend, 1.0f, 0.08f);
    approach(g_click_pulse, 0.0f, 0.12f);
    approach(g_login_anim, 1.0f, 0.10f);
    approach(g_reg_anim, g_reg ? 1.0f : 0.0f, 0.12f);
    g_pulse += 0.04f;
    if (g_pulse > 6.283f) g_pulse -= 6.283f;
}

static void draw_sidebar(Graphics& g, int W, int H) {
    rrect(g, Rect(0, 0, 160, H), 0, Color(255, 8, 5, 14));
    Pen div(Color(30, 255,255,255), 1.0f);
    g.DrawLine(&div, 160, 0, 160, H);

    Font fLogo(&FontFamily(L"Segoe UI"), 19, FontStyleBold, UnitPixel);
    txt(g, L"K1R1NN", fLogo, 22, 26, T().accent);
    Font fTiny(&FontFamily(L"Segoe UI"), 8, FontStyleRegular, UnitPixel);
    txt(g, L"// VOID LAUNCHER", fTiny, 24, 54, T().textDim);

    const wchar_t* labels[7] = { L"Главная", L"Библиотека", L"Избранное", L"Профиль",
                                L"Админ-панель", L"Настройки", L"О лаунчере" };
    const wchar_t* glyphs[7] = { L"\u2302", L"\u25a6", L"\u2665", L"\u263a",
                                 L"\u2699", L"\u2699", L"\u24d8" };
    for (int i = 0; i < 7; ++i) {
        Rect row(16, 132 + i*48, 128, 38);
        bool active = ((int)g_screen == i);
        float hov = g_hover_nav[i];
        if (active) {
            float p = 0.5f + 0.5f * sinf(g_pulse);
            int a = (int)(90 + 30 * p);
            rrect(g, row, 8, Color(a, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()));
            outline(g, row, 8, Color(160, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()), 1.0f);
            rrect(g, Rect(row.X, row.Y, 3, row.Height), 2, T().accent);
        } else {
            rrect(g, row, 8, Color((BYTE)(10 + 40*hov), 255,255,255));
        }
        txt(g, glyphs[i], fTiny, (float)(row.X+12), (float)(row.Y+13),
            active ? Color(255,255,255,255) : T().textDim);
        Font fNav(&FontFamily(L"Segoe UI"), 11, FontStyleRegular, UnitPixel);
        txt(g, labels[i], fNav, (float)(row.X+30), (float)(row.Y+11),
            active ? Color(255,255,255,255) : T().textMain);
    }

    Rect th(16, 600, 128, 44);
    rrect(g, th, 8, Color((BYTE)(14 + 40*g_hover_theme), 255,255,255));
    outline(g, th, 8, T().panelBorder, 1.0f);
    txt(g, L"Тема", fTiny, 26, 608, T().textDim);
    txt(g, THEMES[g_theme].name, fTiny, 26, 622, T().textMain);
    txt(g, L"v3.0.0", fTiny, 26, 680, T().textDim);
}

static void draw_topbar(Graphics& g, int W) {
    rrect(g, Rect(160, 0, W-160, 44), 0, Color(255, 8, 5, 14));
    Pen div(Color(30, 255,255,255), 1.0f);
    g.DrawLine(&div, 160, 44, W, 44);

    Rect mn(1000, 18, 32, 26), cl(1040, 18, 32, 26);
    rrect(g, mn, 6, Color((BYTE)(10+70*g_hover_min), 255,255,255));
    rrect(g, cl, 6, Color((BYTE)(10+70*g_hover_close), 255,255,255));
    Pen wp(T().textMain, 1.6f);
    g.DrawLine(&wp, 1009, 31, 1023, 31);
    g.DrawLine(&wp, 1052, 26, 1060, 34);
    g.DrawLine(&wp, 1060, 26, 1052, 34);
}

static void draw_home(Graphics& g, int W, int H) {
    float pa = g_panel_anim;
    float ease = 1.0f - (1.0f - pa)*(1.0f - pa);
    int slideY = (int)(10.0f * (1.0f - ease));

    Rect ban(180, 60 + slideY, 640, 190);
    panel_card(g, ban, 14, true);
    Font fBig(&FontFamily(L"Segoe UI"), 32, FontStyleBold, UnitPixel);
    txt(g, L"VOID LAUNCHER", fBig, 200, 84 + slideY, T().textMain);
    Font fSub(&FontFamily(L"Segoe UI"), 12, FontStyleRegular, UnitPixel);
    txt(g, L"Чистая производительность. Только нужное.", fSub, 200, 128 + slideY, T().textDim);

    Rect launch(200, 166 + slideY, 220, 46);
    glow_button(g, launch, 10, T().accent, T().accentDim, g_hover_launch, T().accentGlow);
    Font fBtn(&FontFamily(L"Segoe UI"), 14, FontStyleBold, UnitPixel);
    txt_center(g, L"▶ Запустить CS2", fBtn,
        (float)(launch.X + launch.Width/2), (float)(launch.Y + 14), Color(255,255,255,255));

    Rect st1(440, 166 + slideY, 150, 46), st2(600, 166 + slideY, 150, 46);
    rrect(g, st1, 8, Color(16, 255,255,255));
    outline(g, st1, 8, T().panelBorder, 1.0f);
    rrect(g, st2, 8, Color(16, 255,255,255));
    outline(g, st2, 8, T().panelBorder, 1.0f);
    Font fSmall(&FontFamily(L"Segoe UI"), 9, FontStyleRegular, UnitPixel);
    txt(g, L"ЧИТОВ В БИБЛИОТЕКЕ", fSmall, 456, 176 + slideY, T().textDim);
    txt(g, std::to_wstring(Cheats::all().size()).c_str(), fBtn, 456, 190 + slideY, T().textMain);
    txt(g, L"ОНЛАЙН СЕЙЧАС", fSmall, 616, 176 + slideY, T().textDim);
    txt(g, std::to_wstring(g_peers.size()).c_str(), fBtn, 616, 190 + slideY, T().textMain);

    Font fSec(&FontFamily(L"Segoe UI"), 16, FontStyleBold, UnitPixel);
    txt(g, L"Быстрый старт", fSec, 184, 276 + slideY, T().textMain);

    const wchar_t* qNames[3] = { L"Библиотека", L"Профиль", L"Настройки" };
    const wchar_t* qDescs[3] = { L"Все твои читы", L"Настрой под себя", L"Темы и параметры" };
    const wchar_t* qGlyphs[3] = { L"\u25a6", L"\u263a", L"\u2699" };
    for (int i = 0; i < 3; ++i) {
        Rect card(180 + i*216, 308 + slideY, 200, 110);
        panel_card(g, card, 12, false);
        rrect(g, Rect(card.X+14, card.Y+14, 40, 40), 8,
              Color(30, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()));
        outline(g, Rect(card.X+14, card.Y+14, 40, 40), 8,
                Color(80, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()), 1.0f);
        Font fG(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
        txt_center(g, qGlyphs[i], fG, (float)(card.X+34), (float)(card.Y+22), T().accent);
        Font fN(&FontFamily(L"Segoe UI"), 12, FontStyleBold, UnitPixel);
        txt(g, qNames[i], fN, (float)(card.X+14), (float)(card.Y+64), T().textMain);
        txt(g, qDescs[i], fSmall, (float)(card.X+14), (float)(card.Y+84), T().textDim);
    }

    txt(g, L"Последние обновления", fSec, 184, 448 + slideY, T().textMain);
    Rect upd(180, 480 + slideY, 640, 170);
    panel_card(g, upd, 12, false);
    const wchar_t* upT[3] = { L"Новый движок инжекта", L"Кастомизация профиля", L"Исправлены баги входа" };
    const wchar_t* upD[3] = { L"Manual map стал стабильнее", L"Эффекты ника, теги, баннеры", L"Ctrl+V, автосоздание админа" };
    for (int i = 0; i < 3; ++i) {
        int yy = 500 + slideY + i*48;
        rrect(g, Rect(196, yy, 4, 32), 2, T().accent);
        Font fU(&FontFamily(L"Segoe UI"), 11, FontStyleBold, UnitPixel);
        txt(g, upT[i], fU, 216, (float)yy, T().textMain);
        txt(g, upD[i], fSmall, 216, (float)(yy + 16), T().textDim);
    }
}

static void draw_library(Graphics& g, int W, int H) {
    Font fSec(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"Библиотека", fSec, 184, 60, T().textMain);
    Font fSmall(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
    txt(g, (L"Читов: " + std::to_wstring(Cheats::all().size())).c_str(), fSmall, 184, 88, T().textDim);

    int y = 116 - g_lib_scroll;
    for (size_t i = 0; i < Cheats::all().size(); ++i) {
        const auto& c = Cheats::all()[i];
        Rect row(180, y, 640, 100);
        if (y + 100 > 100 && y < 660) {
            panel_card(g, row, 12, false);
            Rect img(194, y + 14, 120, 72);
            rrect(g, img, 8, Color(18, 255,255,255));
            outline(g, img, 8, T().panelBorder, 1.0f);
            if (!c.image.empty()) {
                std::wstring iw = to_ws(std::string(c.image));
                Bitmap bmp(iw.c_str());
                if (bmp.GetLastStatus() == Ok) {
                    g.DrawImage(&bmp, img);
                } else {
                    Font fI(&FontFamily(L"Segoe UI"), 20, FontStyleBold, UnitPixel);
                    txt_center(g, L"\u25ce", fI, (float)(img.X+60), (float)(img.Y+24), T().accent);
                }
            } else {
                Font fI(&FontFamily(L"Segoe UI"), 20, FontStyleBold, UnitPixel);
                txt_center(g, L"\u25ce", fI, (float)(img.X+60), (float)(img.Y+24), T().accent);
            }
            Font fN(&FontFamily(L"Segoe UI"), 14, FontStyleBold, UnitPixel);
            std::wstring nm = to_ws(std::string(c.name));
            txt(g, nm.empty() ? L"Без названия" : nm.c_str(), fN, 330, (float)(y + 16), T().textMain);
            Font fD(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
            std::wstring ds = to_ws(std::string(c.desc));
            txt(g, ds.empty() ? L"Нет описания" : ds.c_str(), fD, 330, (float)(y + 40), T().textDim);
            Font fA(&FontFamily(L"Segoe UI"), 9, FontStyleRegular, UnitPixel);
            std::wstring au = to_ws(std::string(c.author));
            txt(g, (L"автор: " + (au.empty() ? L"неизвестен" : au)).c_str(), fA, 330, (float)(y + 64), T().textDim);
            Rect btn(720, y + 34, 86, 32);
            glow_button(g, btn, 8, T().accent, T().accentDim, 0.0f, T().accentGlow);
            Font fB(&FontFamily(L"Segoe UI"), 10, FontStyleBold, UnitPixel);
            txt_center(g, L"Установить", fB, (float)(btn.X + btn.Width/2), (float)(btn.Y + 9), Color(255,255,255,255));
        }
        y += 112;
    }
    if (Cheats::all().empty()) {
        Font fE(&FontFamily(L"Segoe UI"), 12, FontStyleRegular, UnitPixel);
        txt_center(g, L"Пока нет читов. Добавь через админ-панель.", fE, 500, 300, T().textDim);
    }
}

static void draw_badge_shape(Graphics& g, Rect r, unsigned int col, int shape, const wchar_t* label) {
    Color c(255, (col>>16)&0xFF, (col>>8)&0xFF, col&0xFF);
    if (shape == 0) {
        rrect(g, r, r.Height/2, c);
        outline(g, r, r.Height/2, Color(120,255,255,255), 1.0f);
    } else if (shape == 1) {
        GraphicsPath p;
        PointF pts[4] = {
            PointF((float)(r.X + r.Width/2), (float)r.Y),
            PointF((float)(r.X + r.Width), (float)(r.Y + r.Height/2)),
            PointF((float)(r.X + r.Width/2), (float)(r.Y + r.Height)),
            PointF((float)r.X, (float)(r.Y + r.Height/2))
        };
        p.AddPolygon(pts, 4);
        SolidBrush b(c); g.FillPath(&b, &p);
        Pen pen(Color(120,255,255,255), 1.0f); g.DrawPath(&pen, &p);
    } else {
        GraphicsPath p;
        float cx = (float)(r.X + r.Width/2), cy = (float)(r.Y + r.Height/2);
        float rx = r.Width/2, ry = r.Height/2;
        PointF pts[6];
        for (int i = 0; i < 6; ++i) {
            float a = (float)(i * 3.14159 / 3.0);
            pts[i] = PointF(cx + rx * cosf(a), cy + ry * sinf(a));
        }
        p.AddPolygon(pts, 6);
        SolidBrush b(c); g.FillPath(&b, &p);
        Pen pen(Color(120,255,255,255), 1.0f); g.DrawPath(&pen, &p);
    }
    if (label && *label) {
        Font fC(&FontFamily(L"Segoe UI"), 9, FontStyleBold, UnitPixel);
        txt_center(g, label, fC, (float)(r.X + r.Width/2), (float)(r.Y + r.Height/2 - 6), Color(255,255,255,255));
    }
}

static void draw_admin(Graphics& g, int W, int H) {
    Font fSec(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"Админ-панель", fSec, 184, 60, T().textMain);
    Font fTiny(&FontFamily(L"Segoe UI"), 9, FontStyleRegular, UnitPixel);
    txt(g, L"Управление читами и значками", fTiny, 184, 88, T().textDim);

    Rect tab0(180, 112, 150, 34), tab1(340, 112, 150, 34);
    rrect(g, tab0, 8, g_admin_tab == 0 ? T().accent : Color(20,255,255,255));
    rrect(g, tab1, 8, g_admin_tab == 1 ? T().accent : Color(20,255,255,255));
    Font fTab(&FontFamily(L"Segoe UI"), 11, FontStyleBold, UnitPixel);
    txt_center(g, L"Читы", fTab, (float)(tab0.X+tab0.Width/2), (float)(tab0.Y+10),
               g_admin_tab == 0 ? Color(255,255,255,255) : T().textDim);
    txt_center(g, L"Значки", fTab, (float)(tab1.X+tab1.Width/2), (float)(tab1.Y+10),
               g_admin_tab == 1 ? Color(255,255,255,255) : T().textDim);

    if (g_admin_tab == 0) {
        Rect box(180, 160, 640, 320);
        panel_card(g, box, 12, true);
        Font fSub(&FontFamily(L"Segoe UI"), 13, FontStyleBold, UnitPixel);
        txt(g, L"Добавить чит", fSub, 196, 174, T().textMain);

        int y = 206;
        struct Field { const wchar_t* lbl; std::string* val; };
        Field fields[3] = {
            { L"Название", &g_ch_name },
            { L"Описание", &g_ch_desc },
            { L"Ссылка на DLL", &g_ch_url }
        };
        for (int i = 0; i < 3; ++i) {
            txt(g, fields[i].lbl, fTiny, 196, (float)y, T().textDim);
            Rect fld(196, y + 14, 608, 34);
            rrect(g, fld, 8, Color(28,255,255,255));
            outline(g, fld, 8, g_admin_field == i ? T().accent : T().panelBorder, 1.0f);
            std::wstring v = to_ws(std::string(*fields[i].val));
            txt(g, v.empty() ? L"" : v.c_str(), fTiny, 210, (float)(y + 24), T().textMain);
            y += 58;
        }

        txt(g, L"Скриншот", fTiny, 196, (float)y, T().textDim);
        Rect imgFld(196, y + 14, 440, 34);
        rrect(g, imgFld, 8, Color(28,255,255,255));
        outline(g, imgFld, 8, T().panelBorder, 1.0f);
        std::wstring iv = to_ws(std::string(g_ch_img));
        txt(g, iv.empty() ? L"не выбран" : iv.c_str(), fTiny, 210, (float)(y + 24), T().textDim);
        Rect pick(646, y + 14, 158, 34);
        glow_button(g, pick, 8, T().accent, T().accentDim, 0.0f, T().accentGlow);
        txt_center(g, L"Выбрать файл", fTab, (float)(pick.X+79), (float)(pick.Y+11), Color(255,255,255,255));

        Rect addBtn(196, y + 72, 200, 40);
        glow_button(g, addBtn, 10, T().accent, T().accentDim, 0.0f, T().accentGlow);
        txt_center(g, L"ДОБАВИТЬ", fTab, (float)(addBtn.X+100), (float)(addBtn.Y+13), Color(255,255,255,255));

        Rect list(180, 496, 640, 150);
        panel_card(g, list, 12, false);
        txt(g, L"Существующие читы", fSub, 196, 508, T().textMain);
        int ly = 536;
        for (size_t i = 0; i < Cheats::all().size() && i < 3; ++i) {
            const auto& c = Cheats::all()[i];
            rrect(g, Rect(196, ly, 608, 28), 6, Color(18,255,255,255));
            Font fC(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
            std::wstring nm = to_ws(std::string(c.name));
            txt(g, nm.c_str(), fC, 208, (float)(ly + 7), T().textMain);
            Rect del(762, ly + 2, 34, 24);
            rrect(g, del, 6, Color(80, T().danger.GetR(), T().danger.GetG(), T().danger.GetB()));
            txt_center(g, L"\u2715", fC, (float)(del.X+17), (float)(del.Y+6), Color(255,255,255,255));
            ly += 34;
        }
    } else {
        Rect box(180, 160, 640, 220);
        panel_card(g, box, 12, true);
        Font fSub(&FontFamily(L"Segoe UI"), 13, FontStyleBold, UnitPixel);
        txt(g, L"Добавить значок", fSub, 196, 174, T().textMain);

        txt(g, L"Название", fTiny, 196, 206, T().textDim);
        Rect nf(196, 220, 260, 34);
        rrect(g, nf, 8, Color(28,255,255,255));
        outline(g, nf, 8, g_admin_field == 0 ? T().accent : T().panelBorder, 1.0f);
        txt(g, to_ws(std::string(g_ch_name)).c_str(), fTiny, 210, 230, T().textMain);

        txt(g, L"Цвет (hex RRGGBB)", fTiny, 472, 206, T().textDim);
        Rect cf(472, 220, 160, 34);
        rrect(g, cf, 8, Color(28,255,255,255));
        outline(g, cf, 8, g_admin_field == 1 ? T().accent : T().panelBorder, 1.0f);
        txt(g, to_ws(std::string(g_ch_desc)).c_str(), fTiny, 486, 230, T().textMain);

        txt(g, L"Форма", fTiny, 648, 206, T().textDim);
        Rect sf(648, 220, 156, 34);
        rrect(g, sf, 8, Color(28,255,255,255));
        outline(g, sf, 8, T().panelBorder, 1.0f);
        const wchar_t* shapes[3] = { L"Круг", L"Ромб", L"Шестиуг." };
        txt(g, shapes[g_badge_shape % 3], fTiny, 662, 230, T().textMain);

        Rect addBtn(196, 290, 220, 40);
        glow_button(g, addBtn, 10, T().accent, T().accentDim, 0.0f, T().accentGlow);
        txt_center(g, L"ДОБАВИТЬ ЗНАЧОК", fTab, (float)(addBtn.X+110), (float)(addBtn.Y+13), Color(255,255,255,255));

        Rect prev(450, 290, 120, 40);
        rrect(g, prev, 8, Color(18,255,255,255));
        outline(g, prev, 8, T().panelBorder, 1.0f);
        unsigned int pc = 0xAA46FF;
        if (!g_ch_desc.empty()) pc = (unsigned int)strtoul(g_ch_desc.c_str(), nullptr, 16);
        draw_badge_shape(g, Rect(prev.X+10, prev.Y+8, 24, 24), pc, g_badge_shape % 3,
                         g_ch_name.empty() ? L"?" : to_ws(std::string(g_ch_name)).substr(0, 1).c_str());

        Rect list(180, 400, 640, 180);
        panel_card(g, list, 12, false);
        txt(g, L"Существующие значки", fSub, 196, 412, T().textMain);
        int ly = 440;
        for (size_t i = 0; i < Cheats::badges().size() && i < 5; ++i) {
            const auto& b = Cheats::badges()[i];
            draw_badge_shape(g, Rect(196, ly, 90, 26), b.color, b.shape, to_ws(std::string(b.label)).c_str());
            Rect del(290, ly + 1, 30, 24);
            rrect(g, del, 6, Color(80, T().danger.GetR(), T().danger.GetG(), T().danger.GetB()));
            Font fC(&FontFamily(L"Segoe UI"), 9, FontStyleBold, UnitPixel);
            txt_center(g, L"\u2715", fC, (float)(del.X+15), (float)(del.Y+6), Color(255,255,255,255));
            ly += 34;
        }
    }
}

static void draw_nick_with_effect(Graphics& g, const std::wstring& nick, Font& f, float x, float y, int effect) {
    switch (effect) {
        case 0:
            txt(g, nick.c_str(), f, x, y, T().textMain);
            break;
        case 1: {
            LinearGradientBrush br(PointF(x, y), PointF(x + 240, y + 30),
                T().accent, Color(255, 255, 120, 200));
            g.DrawString(nick.c_str(), -1, &f, PointF(x, y), &br);
            break;
        }
        case 2: {
            for (int i = 3; i >= 1; --i) {
                SolidBrush b(Color((BYTE)(20*i), T().accent.GetR(), T().accent.GetG(), T().accent.GetB()));
                g.DrawString(nick.c_str(), -1, &f, PointF(x, y), &b);
            }
            SolidBrush b(T().accent);
            g.DrawString(nick.c_str(), -1, &f, PointF(x, y), &b);
            break;
        }
        case 3: {
            SolidBrush r(Color(180,255,60,90));
            g.DrawString(nick.c_str(), -1, &f, PointF(x - 2, y), &r);
            SolidBrush c2(Color(180,60,200,255));
            g.DrawString(nick.c_str(), -1, &f, PointF(x + 2, y), &c2);
            SolidBrush w(Color(255,255,255,255));
            g.DrawString(nick.c_str(), -1, &f, PointF(x, y), &w);
            break;
        }
        case 4: {
            LinearGradientBrush br(PointF(x, y), PointF(x + 220, y + 30),
                Color(255,255,220,120), Color(255,220,160,40));
            g.DrawString(nick.c_str(), -1, &f, PointF(x, y), &br);
            break;
        }
    }
}

static void draw_profile(Graphics& g, int W, int H) {
    Font fSec(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"Профиль", fSec, 184, 60, T().textMain);

    Rect card(180, 96, 640, 560);
    panel_card(g, card, 14, true);

    Rect banner(196, 112, 608, 70);
    rrect(g, banner, 10, Color(40, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()));
    outline(g, banner, 10, T().panelBorder, 1.0f);
    Font fBanner(&FontFamily(L"Segoe UI"), 11, FontStyleRegular, UnitPixel);
    std::wstring st = to_ws(std::string(g_profile.status_text));
    txt(g, st.empty() ? L"статус не задан" : st.c_str(), fBanner, 210, 138, Color(255,255,255,255));

    Rect av(200, 196, 72, 72);
    Color avatarColors[5] = {
        Color(255,150,80,255), Color(255,80,180,255), Color(255,80,200,180),
        Color(255,255,150,90), Color(255,120,190,255)
    };
    Color ac = avatarColors[g_profile.avatar_color % 5];
    rrect(g, av, 36, ac);
    if (g_profile.avatar_frame == 0) {
        outline(g, av, 36, T().accent, 1.0f);
    } else if (g_profile.avatar_frame == 1) {
        outline(g, av, 36, T().accent, 2.0f);
        outline(g, Rect(av.X+4, av.Y+4, av.Width-8, av.Height-8), 32, Color(120,255,255,255), 1.0f);
    } else {
        for (int i = 4; i >= 1; --i) {
            outline(g, Rect(av.X-i, av.Y-i, av.Width+i*2, av.Height+i*2), 36+i,
                    Color((BYTE)(40*i), T().accent.GetR(), T().accent.GetG(), T().accent.GetB()), 1.0f);
        }
        outline(g, av, 36, Color(255,255,255,255), 1.2f);
    }
    Font fAv(&FontFamily(L"Segoe UI"), 26, FontStyleBold, UnitPixel);
    std::wstring un = to_ws(g_acc.username);
    std::wstring init = un.empty() ? L"?" : un.substr(0, 1);
    txt_center(g, init.c_str(), fAv, (float)(av.X+36), (float)(av.Y+18), Color(255,255,255,255));

    Font fName(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    draw_nick_with_effect(g, un.empty() ? L"Гость" : un, fName, 288, 200, g_profile.nick_effect);

    Font fTiny(&FontFamily(L"Segoe UI"), 9, FontStyleRegular, UnitPixel);
    txt(g, L"Пользователь", fTiny, 288, 228, T().accent);
    txt(g, L"Баланс: 0 ₽", fTiny, 288, 244, T().textDim);

    int tx = 288;
    for (size_t i = 0; i < g_profile.tags.size() && i < 3; ++i) {
        std::wstring tg = to_ws(std::string(g_profile.tags[i]));
        int w = 40 + (int)tg.size() * 8;
        Rect tag(tx, 260, w, 20);
        rrect(g, tag, 6, Color(80, T().accent.GetR(), T().accent.GetG(), T().accent.GetB()));
        outline(g, tag, 6, T().accent, 1.0f);
        txt_center(g, tg.c_str(), fTiny, (float)(tx + w/2), 264, Color(255,255,255,255));
        tx += w + 6;
    }

    txt(g, L"ЛЮБИМЫЙ ЧИТ", fTiny, 200, 292, T().textDim);
    Rect fav(200, 310, 600, 36);
    rrect(g, fav, 8, Color(28,255,255,255));
    outline(g, fav, 8, T().panelBorder, 1.0f);
    std::wstring fv = to_ws(std::string(g_profile.favorite_cheat));
    txt(g, fv.empty() ? L"не выбран" : fv.c_str(), fTiny, 214, 322, T().textMain);

    txt(g, L"НАСТРОЙКИ", fTiny, 200, 362, T().textDim);
    struct Toggle { const wchar_t* lbl; bool* val; };
    Toggle toggles[3] = {
        { L"Показывать онлайн-список", &g_profile.show_online_list },
        { L"Показывать бейджи", &g_profile.show_badges },
        { L"Анимации интерфейса", &g_profile.enable_animations }
    };
    for (int i = 0; i < 3; ++i) {
        int yy = 384 + i*38;
        Rect sw(200, yy, 44, 22);
        rrect(g, sw, 11, *toggles[i].val ? T().success : Color(60,255,255,255));
        rrect(g, Rect(*toggles[i].val ? 224 : 204, yy + 3, 16, 16), 8, Color(255,255,255,255));
        Font fT(&FontFamily(L"Segoe UI"), 11, FontStyleRegular, UnitPixel);
        txt(g, toggles[i].lbl, fT, 260, (float)(yy + 3), T().textMain);
    }

    txt(g, L"КАСТОМИЗАЦИЯ", fTiny, 200, 506, T().textDim);

    txt(g, L"Цвет", fTiny, 200, 530, T().textDim);
    for (int i = 0; i < 5; ++i) {
        Rect c(240 + i*28, 526, 22, 22);
        Color cc = avatarColors[i];
        rrect(g, c, 11, cc);
        outline(g, c, 11, g_profile.avatar_color == i ? Color(255,255,255,255) : Color(80,255,255,255), 2.0f);
    }

    txt(g, L"Рамка", fTiny, 200, 562, T().textDim);
    const wchar_t* frames[3] = { L"Тонкая", L"Двойная", L"Свечение" };
    for (int i = 0; i < 3; ++i) {
        Rect b(240 + i*78, 556, 72, 26);
        rrect(g, b, 6, g_profile.avatar_frame == i ? T().accent : Color(28,255,255,255));
        outline(g, b, 6, T().panelBorder, 1.0f);
        Font fB(&FontFamily(L"Segoe UI"), 9, FontStyleBold, UnitPixel);
        txt_center(g, frames[i], fB, (float)(b.X+36), (float)(b.Y+7), Color(255,255,255,255));
    }

    txt(g, L"Ник", fTiny, 200, 594, T().textDim);
    const wchar_t* effects[5] = { L"Обыч.", L"Град.", L"Неон", L"Глитч", L"Золото" };
    for (int i = 0; i < 5; ++i) {
        Rect b(240 + i*64, 588, 58, 26);
        rrect(g, b, 6, g_profile.nick_effect == i ? T().accent : Color(28,255,255,255));
        outline(g, b, 6, T().panelBorder, 1.0f);
        Font fB(&FontFamily(L"Segoe UI"), 9, FontStyleBold, UnitPixel);
        txt_center(g, effects[i], fB, (float)(b.X+29), (float)(b.Y+7), Color(255,255,255,255));
    }

    Rect save(200, 622, 160, 32);
    glow_button(g, save, 8, T().accent, T().accentDim, 0.0f, T().accentGlow);
    Font fBtn(&FontFamily(L"Segoe UI"), 11, FontStyleBold, UnitPixel);
    txt_center(g, L"Сохранить", fBtn, (float)(save.X+80), (float)(save.Y+10), Color(255,255,255,255));

    Rect lo(372, 622, 160, 32);
    rrect(g, lo, 8, Color(40, T().danger.GetR(), T().danger.GetG(), T().danger.GetB()));
    outline(g, lo, 8, Color(120, T().danger.GetR(), T().danger.GetG(), T().danger.GetB()), 1.0f);
    txt_center(g, L"Выйти", fBtn, (float)(lo.X+80), (float)(lo.Y+10), Color(255,255,255,255));
}

static void draw_status(Graphics& g, int W, int H) {
    if (g_status.empty()) return;
    Font fTiny(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
    txt_center(g, g_status.c_str(), fTiny, (float)W/2, (float)(H-24), T().accent);
}

static void draw_login(Graphics& g, int W, int H) {
    float la = g_login_anim;
    float ease = 1.0f - (1.0f - la)*(1.0f - la);
    int slide = (int)(14.0f * (1.0f - ease));

    Font fBig(&FontFamily(L"Segoe UI"), 26, FontStyleBold, UnitPixel);
    txt_center(g, g_reg ? L"Регистрация" : L"С возвращением", fBig, (float)W/2, 90 + slide, T().textMain);
    Font fSub(&FontFamily(L"Segoe UI"), 12, FontStyleRegular, UnitPixel);
    txt_center(g, g_reg ? L"Создайте аккаунт" : L"Войдите, чтобы продолжить",
               fSub, (float)W/2, 126 + slide, T().textDim);

    int cx = W/2 - 170, cy = 170 + slide;
    panel_card(g, Rect(cx, cy, 340, g_reg ? 430 : 370), 16, true);
    Font fLbl(&FontFamily(L"Segoe UI"), 9, FontStyleBold, UnitPixel);

    int y = cy + 30;
    txt(g, L"ИМЯ ПОЛЬЗОВАТЕЛЯ", fLbl, (float)(cx+30), (float)y, T().textDim);
    y += 18;
    Rect f1(cx+30, y, 280, 40);
    rrect(g, f1, 10, Color(32,255,255,255));
    outline(g, f1, 10, g_field==0 ? T().accent : T().panelBorder, 1.0f);
    std::wstring wu = to_ws(g_user);
    txt(g, wu.empty() ? L"Введите имя" : wu.c_str(), fSub, (float)(cx+44), (float)(y+12),
        wu.empty() ? T().textDim : T().textMain);
    y += 52;

    if (g_reg) {
        txt(g, L"EMAIL", fLbl, (float)(cx+30), (float)y, T().textDim);
        y += 18;
        Rect f0(cx+30, y, 280, 40);
        rrect(g, f0, 10, Color(32,255,255,255));
        outline(g, f0, 10, g_field==2 ? T().accent : T().panelBorder, 1.0f);
        std::wstring we = to_ws(g_email);
        txt(g, we.empty() ? L"Введите email" : we.c_str(), fSub, (float)(cx+44), (float)(y+12),
            we.empty() ? T().textDim : T().textMain);
        y += 52;
    }

    txt(g, L"ПАРОЛЬ", fLbl, (float)(cx+30), (float)y, T().textDim);
    y += 18;
    Rect f2(cx+30, y, 280, 40);
    rrect(g, f2, 10, Color(32,255,255,255));
    outline(g, f2, 10, g_field==1 ? T().accent : T().panelBorder, 1.0f);
    std::wstring wp(g_pass.size(), L'*');
    txt(g, g_pass.empty() ? L"Введите пароль" : wp.c_str(), fSub, (float)(cx+44), (float)(y+12),
        g_pass.empty() ? T().textDim : T().textMain);
    y += 60;

    Rect btn(cx+30, y, 280, 42);
    float bh = hit(g_mx, g_my, btn) ? 1.0f : 0.0f;
    glow_button(g, btn, 10, T().accent, T().accentDim, bh, T().accentGlow);
    Font fBtn(&FontFamily(L"Segoe UI"), 13, FontStyleBold, UnitPixel);
    txt_center(g, g_reg ? L"ЗАРЕГИСТРИРОВАТЬСЯ" : L"ВОЙТИ", fBtn,
               (float)W/2, (float)(btn.Y+12), Color(255,255,255,255));

    // ссылка-переключатель — только маленькая область вокруг текста
    int linkY = y + 70;
    Color linkCol = lerp_color(T().accent, Color(255,255,255,255), g_hover_link * 0.6f);
    txt_center(g, g_reg ? L"Уже есть аккаунт? Войти" : L"Нет аккаунта? Зарегистрироваться",
               fSub, (float)W/2, (float)linkY, linkCol);
}

void UI::render(HDC hdc) {
    update_animations();
    {
        std::lock_guard<std::mutex> lk(g_status_mutex);
        if (!g_pending_status.empty()) { g_status = g_pending_status; g_pending_status.clear(); }
    }
    g_cur_theme = blended_theme();
    const int W = 1100, H = 700;
    build_bg_cache(W, H);
    if (!g_frame_buffer || g_frame_buffer->GetWidth() != (UINT)W || g_frame_buffer->GetHeight() != (UINT)H) {
        if (g_frame_buffer) delete g_frame_buffer;
        g_frame_buffer = new Bitmap(W, H, PixelFormat32bppPARGB);
    }
    Graphics g(g_frame_buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    g.DrawImage(g_bg_cache, 0, 0, W, H);

    if (!g_logged) {
        draw_login(g, W, H);
        draw_status(g, W, H);
    } else {
        draw_sidebar(g, W, H);
        draw_topbar(g, W);
        switch (g_screen) {
            case S_HOME:    draw_home(g, W, H); break;
            case S_LIBRARY: draw_library(g, W, H); break;
            case S_ADMIN:   if (is_admin_user()) draw_admin(g, W, H); else draw_home(g, W, H); break;
            case S_PROFILE: draw_profile(g, W, H); break;
            default:        draw_home(g, W, H); break;
        }
        draw_status(g, W, H);
    }

    Graphics screen(hdc);
    screen.SetSmoothingMode(SmoothingModeAntiAlias);
    screen.DrawImage(g_frame_buffer, 0, 0, W, H);
}

LRESULT CALLBACK UI::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        UI::render(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        int nmx = GET_X_LPARAM(lp), nmy = GET_Y_LPARAM(lp);
        g_mouse_parallax_x += (nmx - g_mx) / 4;
        g_mouse_parallax_y += (nmy - g_my) / 4;
        if (g_mouse_parallax_x > 60) g_mouse_parallax_x = 60;
        if (g_mouse_parallax_x < -60) g_mouse_parallax_x = -60;
        if (g_mouse_parallax_y > 60) g_mouse_parallax_y = 60;
        if (g_mouse_parallax_y < -60) g_mouse_parallax_y = -60;
        g_mx = nmx; g_my = nmy;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (g_logged && g_screen == S_LIBRARY) {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            g_lib_scroll -= delta / 120 * 40;
            if (g_lib_scroll < 0) g_lib_scroll = 0;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        g_click_pulse = 1.0f;
        if (g_logged) {
            if (x >= 1040 && x <= 1072 && y >= 18 && y <= 50) { PostQuitMessage(0); return 0; }
            if (x >= 1000 && x <= 1032 && y >= 18 && y <= 50) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
            for (int i = 0; i < 7; ++i) {
                Rect row(16, 132 + i*48, 128, 38);
                if (hit(x, y, row)) {
                    g_screen = (Screen)i;
                    if (g_screen == S_PROFILE) g_profile = Profile::load(to_ws(g_acc.username));
                    if (g_screen == S_ADMIN && !is_admin_user()) g_screen = S_HOME;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            if (x >= 16 && x <= 144 && y >= 600 && y <= 644) {
                g_prev_theme = g_theme;
                g_theme = (g_theme + 1) % 3;
                save_theme();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }

            if (g_screen == S_PROFILE) {
                for (int i = 0; i < 3; ++i) {
                    Rect sw(200, 384 + i*38, 44, 22);
                    if (hit(x, y, sw)) {
                        bool* vals[3] = { &g_profile.show_online_list, &g_profile.show_badges, &g_profile.enable_animations };
                        *vals[i] = !*vals[i];
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                }
                for (int i = 0; i < 5; ++i) {
                    if (hit(x, y, Rect(240 + i*28, 526, 22, 22))) {
                        g_profile.avatar_color = i;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                }
                for (int i = 0; i < 3; ++i) {
                    if (hit(x, y, Rect(240 + i*78, 556, 72, 26))) {
                        g_profile.avatar_frame = i;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                }
                for (int i = 0; i < 5; ++i) {
                    if (hit(x, y, Rect(240 + i*64, 588, 58, 26))) {
                        g_profile.nick_effect = i;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                }
                if (hit(x, y, Rect(200, 622, 160, 32))) {
                    Profile::save(to_ws(g_acc.username), g_profile);
                    g_status = L"профиль сохранён";
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (hit(x, y, Rect(372, 622, 160, 32))) {
                    logout();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }

            if (g_screen == S_ADMIN && is_admin_user()) {
                if (hit(x, y, Rect(180, 112, 150, 34))) { g_admin_tab = 0; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                if (hit(x, y, Rect(340, 112, 150, 34))) { g_admin_tab = 1; InvalidateRect(hwnd, nullptr, FALSE); return 0; }

                if (g_admin_tab == 0) {
                    for (int i = 0; i < 3; ++i) {
                        Rect fld(196, 220 + i*58, 608, 34);
                        if (hit(x, y, fld)) { g_admin_field = i; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                    }
                    if (hit(x, y, Rect(646, 382, 158, 34))) {
                        std::wstring p = browse_file(L"Изображения (*.png;*.jpg;*.bmp)\0*.png;*.jpg;*.bmp\0Все файлы\0*.*\0",
                                                     L"Выберите скриншот");
                        if (!p.empty()) { g_ch_img = ws_to_utf8(p); InvalidateRect(hwnd, nullptr, FALSE); }
                        return 0;
                    }
                    if (hit(x, y, Rect(196, 444, 200, 40))) {
                        if (!g_ch_name.empty()) {
                            CheatItem c;
                            c.id = std::to_string(GetTickCount64());
                            c.name = g_ch_name; c.desc = g_ch_desc;
                            c.url = g_ch_url; c.image = g_ch_img;
                            c.author = g_acc.username;
                            Cheats::add(c);
                            g_ch_name.clear(); g_ch_desc.clear(); g_ch_url.clear(); g_ch_img.clear();
                            g_status = L"чит добавлен";
                        }
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                    int ly = 536;
                    for (size_t i = 0; i < Cheats::all().size() && i < 3; ++i, ly += 34) {
                        if (hit(x, y, Rect(762, ly + 2, 34, 24))) {
                            Cheats::remove(Cheats::all()[i].id);
                            InvalidateRect(hwnd, nullptr, FALSE);
                            return 0;
                        }
                    }
                } else {
                    if (hit(x, y, Rect(196, 220, 260, 34))) { g_admin_field = 0; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                    if (hit(x, y, Rect(472, 220, 160, 34))) { g_admin_field = 1; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                    if (hit(x, y, Rect(648, 220, 156, 34))) {
                        g_badge_shape = (g_badge_shape + 1) % 3;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                    if (hit(x, y, Rect(196, 290, 220, 40))) {
                        if (!g_ch_name.empty()) {
                            BadgeItem b;
                            b.id = std::to_string(GetTickCount64());
                            b.label = g_ch_name;
                            unsigned int col = 0xAA46FF;
                            if (!g_ch_desc.empty()) col = (unsigned int)strtoul(g_ch_desc.c_str(), nullptr, 16);
                            b.color = col;
                            b.shape = g_badge_shape % 3;
                            Cheats::add_badge(b);
                            g_ch_name.clear(); g_ch_desc.clear();
                            g_status = L"значок добавлен";
                        }
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                    int ly = 440;
                    for (size_t i = 0; i < Cheats::badges().size() && i < 5; ++i, ly += 34) {
                        if (hit(x, y, Rect(290, ly + 1, 30, 24))) {
                            Cheats::remove_badge(Cheats::badges()[i].id);
                            InvalidateRect(hwnd, nullptr, FALSE);
                            return 0;
                        }
                    }
                }
            }
        } else {
            SetFocus(hwnd);
            float la = g_login_anim;
            float ease = 1.0f - (1.0f - la)*(1.0f - la);
            int slide = (int)(14.0f * (1.0f - ease));

            int cx = 1100/2 - 170, cy = 170 + slide;
            int yy = cy + 30;
            Rect f1(cx+30, yy+18, 280, 40);
            yy += 52;
            Rect f0;
            bool has_email = g_reg;
            if (g_reg) {
                f0 = Rect(cx+30, yy+18, 280, 40);
                yy += 52;
            }
            Rect f2(cx+30, yy+18, 280, 40);
            yy += 60;
            Rect btn(cx+30, yy, 280, 42);
            int linkY = yy + 70;

            if (hit(x, y, f1)) { g_field = 0; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (has_email && hit(x, y, f0)) { g_field = 2; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (hit(x, y, f2)) { g_field = 1; InvalidateRect(hwnd, nullptr, FALSE); return 0; }

            if (hit(x, y, btn)) {
                if (g_reg) {
                    if (g_user.empty() || g_pass.empty()) g_status = L"заполните все поля";
                    else if (Auth::register_user(g_user, g_email, g_pass)) {
                        g_status = L"аккаунт создан, войдите";
                        g_reg = false; g_pass.clear();
                    } else g_status = L"имя уже занято";
                } else {
                    if (g_user.empty() || g_pass.empty()) g_status = L"заполните все поля";
                    else if (Auth::login(g_user, g_pass)) {
                        g_logged = true;
                        g_acc = Auth::current();
                        g_profile = Profile::load(to_ws(g_acc.username));
                        Presence::heartbeat(
                            to_ws(g_acc.username),
                            to_ws(std::string(g_profile.favorite_cheat))
                        );
                        g_peers = Presence::fetch();
                        g_status = L"вы вошли";
                    } else g_status = L"неверное имя или пароль";
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }

            // переключатель только в узкой зоне ссылки, а не по всей панели
            if (y >= linkY - 10 && y <= linkY + 20 && x >= 380 && x <= 720) {
                g_reg = !g_reg; g_pass.clear(); g_status.clear();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_CHAR: {
        if (!g_logged) {
            char c = (char)wp;
            if (c >= 32 && c < 127) {
                if (g_field == 0) g_user.push_back(c);
                else if (g_field == 1) g_pass.push_back(c);
                else if (g_field == 2) g_email.push_back(c);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (g_screen == S_ADMIN && is_admin_user()) {
            char c = (char)wp;
            if (c >= 32 && c < 127) {
                if (g_admin_tab == 0) {
                    if (g_admin_field == 0) g_ch_name.push_back(c);
                    else if (g_admin_field == 1) g_ch_desc.push_back(c);
                    else if (g_admin_field == 2) g_ch_url.push_back(c);
                } else {
                    if (g_admin_field == 0) g_ch_name.push_back(c);
                    else if (g_admin_field == 1) g_ch_desc.push_back(c);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_KEYDOWN: {
        if (!g_logged) {
            if (wp == VK_BACK) {
                if (g_field == 0 && !g_user.empty()) g_user.pop_back();
                else if (g_field == 1 && !g_pass.empty()) g_pass.pop_back();
                else if (g_field == 2 && !g_email.empty()) g_email.pop_back();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wp == 'V' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                std::string clip = get_clipboard_text();
                for (char c : clip) {
                    if (c == '\r' || c == '\n') continue;
                    if (c >= 32 && c < 127) {
                        if (g_field == 0) g_user.push_back(c);
                        else if (g_field == 1) g_pass.push_back(c);
                        else if (g_field == 2) g_email.push_back(c);
                    }
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
        } else if (g_screen == S_ADMIN && is_admin_user() && wp == VK_BACK) {
            if (g_admin_tab == 0) {
                if (g_admin_field == 0 && !g_ch_name.empty()) g_ch_name.pop_back();
                else if (g_admin_field == 1 && !g_ch_desc.empty()) g_ch_desc.pop_back();
                else if (g_admin_field == 2 && !g_ch_url.empty()) g_ch_url.pop_back();
            } else {
                if (g_admin_field == 0 && !g_ch_name.empty()) g_ch_name.pop_back();
                else if (g_admin_field == 1 && !g_ch_desc.empty()) g_ch_desc.pop_back();
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        return 0;
    }
    case WM_TIMER:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_APP + 1:
        g_peers = Presence::fetch();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int UI::run(HINSTANCE h, int n) {
    GdiplusStartupInput si;
    GdiplusStartup(&g_token, &si, nullptr);
    Auth::ensure_admin();
    Cheats::load();
    load_theme();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = UI::wnd_proc;
    wc.hInstance = h;
    wc.lpszClassName = L"K1R1NNVoidUI";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(0, L"K1R1NNVoidUI", L"K1R1NN // VOID",
        WS_POPUP | WS_VISIBLE, 100, 100, 1100, 700, nullptr, nullptr, h, nullptr);

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    SetForegroundWindow(g_hwnd);
    SetFocus(g_hwnd);
    SetTimer(g_hwnd, 1, 16, nullptr);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    GdiplusShutdown(g_token);
    return 0;
}
