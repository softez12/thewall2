#include "ui.hpp"
#include "auth.hpp"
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
static std::vector<ChatItem> g_chats;
static int g_selected_chat = -1;
static std::string g_chat_name_input, g_chat_path_input, g_chat_desc_input,
                   g_chat_img_input, g_chat_url_input;
static int g_admin_field = -1;
static int g_mx = -1, g_my = -1;
static InjectMode g_inject_mode = InjectMode::Auto;

static float g_hover_nav[7] = {0};
static float g_hover_close = 0, g_hover_min = 0, g_hover_max = 0;
static float g_hover_launch = 0, g_hover_theme = 0;
static float g_panel_anim = 0.0f;
static float g_click_pulse = 0.0f;
static float g_theme_blend = 1.0f;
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

static const wchar_t* YT_URL = L"https://www.youtube.com/@The_Wall_Community-Offical";
static const wchar_t* VK_URL = L"https://vk.ru/club244311821";
static const wchar_t* ADMIN_NAME = L"ShowYT";

enum ThemeId { THEME_NEON = 0, THEME_WINTER = 1, THEME_SUMMER = 2 };
static int g_theme = THEME_NEON;

struct Theme {
    const wchar_t* name;
    Color accent1, accent2, accentGlow;
    Color bgTop, bgBottom;
    Color textMain, textDim;
    Color panel, panelBorder, headerBg;
    Color launchA, launchB;
    Color adminA, adminB;
    Color success;
};
static const Theme THEMES[3] = {
    { L"Неон",
      Color(255,170,70,255), Color(255,110,40,220), Color(255,200,90,255),
      Color(255,12,6,20), Color(255,18,8,32),
      Color(255,248,235,255), Color(255,170,150,215),
      Color(255,22,10,38), Color(120,160,90,255), Color(255,10,5,18),
      Color(255,170,70,255), Color(255,110,40,220),
      Color(255,255,90,180), Color(255,110,40,220),
      Color(255,120,255,200) },
    { L"Зимняя",
      Color(255,120,190,255), Color(255,70,130,220), Color(255,150,210,255),
      Color(255,10,16,34), Color(255,14,24,46),
      Color(255,235,242,255), Color(255,150,175,210),
      Color(255,14,24,50), Color(120,130,180,255), Color(255,10,16,34),
      Color(255,120,190,255), Color(255,70,120,210),
      Color(255,90,190,255), Color(255,40,110,190),
      Color(255,110,220,255) },
    { L"Летняя",
      Color(255,255,150,70), Color(255,255,100,130), Color(255,255,180,90),
      Color(255,56,30,34), Color(255,70,44,50),
      Color(255,255,245,235), Color(255,210,180,165),
      Color(255,26,20,24), Color(120,255,180,110), Color(255,40,26,30),
      Color(255,255,100,90), Color(255,255,70,130),
      Color(255,100,220,180), Color(255,40,150,130),
      Color(255,140,230,150) }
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
    r.accent1 = lerp_color(a.accent1,b.accent1,g_theme_blend);
    r.accent2 = lerp_color(a.accent2,b.accent2,g_theme_blend);
    r.accentGlow = lerp_color(a.accentGlow,b.accentGlow,g_theme_blend);
    r.bgTop = lerp_color(a.bgTop,b.bgTop,g_theme_blend);
    r.bgBottom = lerp_color(a.bgBottom,b.bgBottom,g_theme_blend);
    r.textMain = lerp_color(a.textMain,b.textMain,g_theme_blend);
    r.textDim = lerp_color(a.textDim,b.textDim,g_theme_blend);
    r.panel = lerp_color(a.panel,b.panel,g_theme_blend);
    r.panelBorder = lerp_color(a.panelBorder,b.panelBorder,g_theme_blend);
    r.headerBg = lerp_color(a.headerBg,b.headerBg,g_theme_blend);
    r.launchA = lerp_color(a.launchA,b.launchA,g_theme_blend);
    r.launchB = lerp_color(a.launchB,b.launchB,g_theme_blend);
    r.adminA = lerp_color(a.adminA,b.adminA,g_theme_blend);
    r.adminB = lerp_color(a.adminB,b.adminB,g_theme_blend);
    r.success = lerp_color(a.success,b.success,g_theme_blend);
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

static std::wstring exe_dir() {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s(p); auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"" : s.substr(0, pos);
}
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

static std::wstring direct_download_url(const std::wstring& url) {
    size_t pos = url.find(L"/file/d/");
    if (pos != std::wstring::npos) {
        size_t start = pos + 8, end = url.find(L'/', start);
        std::wstring id = (end == std::wstring::npos) ? url.substr(start) : url.substr(start, end - start);
        return L"https://drive.google.com/uc?export=download&id=" + id;
    }
    size_t q = url.find(L"id=");
    if (q != std::wstring::npos) {
        size_t start = q + 3, end = url.find(L'&', start);
        std::wstring id = (end == std::wstring::npos) ? url.substr(start) : url.substr(start, end - start);
        return L"https://drive.google.com/uc?export=download&id=" + id;
    }
    return url;
}

static std::wstring resolve_dll_path(const std::wstring& raw) {
    if (raw.empty()) return L"";
    DWORD a = GetFileAttributesW(raw.c_str());
    if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return raw;
    if (raw.size() < 2 || raw[1] != L':') {
        std::wstring rel = exe_dir() + L"\\" + raw;
        a = GetFileAttributesW(rel.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return rel;
    }
    size_t slash = raw.find_last_of(L"\\/");
    std::wstring name = slash == std::wstring::npos ? raw : raw.substr(slash + 1);
    std::wstring dir = exe_dir();
    std::vector<std::wstring> cands = {
        dir + L"\\resources\\" + name, dir + L"\\" + name,
        L"resources\\" + name, L"..\\resources\\" + name,
        cheats_dir() + L"\\" + name, cheat_dll_path()
    };
    for (auto& c : cands) {
        a = GetFileAttributesW(c.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return c;
    }
    return raw;
}

static bool download_file(const std::wstring& url, const std::wstring& outPath, std::string& err) {
    std::wstring finalUrl = direct_download_url(url);
    URL_COMPONENTS uc{}; uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {0}, path[4096] = {0};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;  uc.dwUrlPathLength = 4095;
    if (!WinHttpCrackUrl(finalUrl.c_str(), (DWORD)finalUrl.size(), 0, &uc)) { err = "неверная ссылка"; return false; }
    HINTERNET hs = WinHttpOpen(L"TheWallLoader/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hs) { err = "WinHttpOpen"; return false; }
    HINTERNET hc = WinHttpConnect(hs, host, uc.nPort, 0);
    if (!hc) { WinHttpCloseHandle(hs); err = "WinHttpConnect"; return false; }
    DWORD fl = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hr = WinHttpOpenRequest(hc, L"GET", path, nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, fl);
    if (!hr) { WinHttpCloseHandle(hc); WinHttpCloseHandle(hs); err = "OpenRequest"; return false; }
    WinHttpAddRequestHeaders(hr, L"User-Agent: TheWallLoader/2.0\r\n", -1L, WINHTTP_ADDREQ_FLAG_ADD);
    if (!WinHttpSendRequest(hr, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hr, nullptr)) {
        WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
        err = "сеть"; return false;
    }
    DWORD st = 0, ss = sizeof(st);
    WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &st, &ss, WINHTTP_NO_HEADER_INDEX);
    if (st != 200) {
        WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
        err = "HTTP " + std::to_string(st); return false;
    }
    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out) { WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs); err = "файл"; return false; }
    DWORD dsz = 0;
    do {
        dsz = 0;
        if (!WinHttpQueryDataAvailable(hr, &dsz)) break;
        if (dsz == 0) break;
        std::vector<char> b(dsz); DWORD rd = 0;
        if (!WinHttpReadData(hr, b.data(), dsz, &rd)) break;
        if (rd) out.write(b.data(), rd);
    } while (dsz > 0);
    out.close();
    WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
    return true;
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
    outline(g, r, rad, hl ? Color(150,255,255,255) : T().panelBorder, 1.1f);
    outline(g, Rect(r.X+1, r.Y+1, r.Width-2, r.Height-2), rad, Color(22,255,255,255), 1.0f);
}
static void glow_button(Graphics& g, Rect r, int rad, Color c1, Color c2, float hover, Color glow) {
    if (hover > 0.01f) {
        for (int i = 8; i >= 1; --i) {
            int a = (int)((3 + (8 - i) * 2) * hover);
            if (a > 0) rrect(g, Rect(r.X-i, r.Y-i, r.Width+i*2, r.Height+i*2), rad+i,
                            Color(a, glow.GetR(), glow.GetG(), glow.GetB()));
        }
    }
    GraphicsPath p; rrect_path(p, r, rad);
    int br_r = (int)(c2.GetR() + (c1.GetR()-c2.GetR())*hover);
    int br_g = (int)(c2.GetG() + (c1.GetG()-c2.GetG())*hover);
    int br_b = (int)(c2.GetB() + (c1.GetB()-c2.GetB())*hover);
    LinearGradientBrush br(PointF((float)r.X,(float)r.Y), PointF((float)(r.X+r.Width),(float)(r.Y+r.Height)),
        Color(255,(BYTE)br_r,(BYTE)br_g,(BYTE)br_b), Color(255,c2.GetR(),c2.GetG(),c2.GetB()));
    g.FillPath(&br, &p);
    Pen pen(Color((BYTE)(120+80*hover), 255,255,255), 1.0f);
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
    g_acc = Account{}; g_chats.clear(); g_selected_chat = -1;
    g_field = 0; g_status = L"вы вышли из аккаунта";
}
static void open_url(const wchar_t* url) { ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL); }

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

static void inject_async(const std::wstring& dllRaw, const std::wstring& url) {
    if (g_inject_busy.exchange(true)) return;
    g_inject_progress = 0.0f; g_inject_phase = 1;
    InjectMode mode = g_inject_mode;

    std::thread([dllRaw, url, mode] {
        for (int i = 0; i < 30; ++i) {
            g_inject_progress = (float)i / 100.0f;
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        }
        std::wstring dll = resolve_dll_path(dllRaw);
        if (!url.empty()) {
            std::wstring target = cheat_dll_path();
            std::string err;
            { std::lock_guard<std::mutex> lk(g_status_mutex); g_pending_status = L"скачиваю cheat.dll..."; }
            if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
            if (!download_file(url, target, err)) {
                g_inject_phase = 4;
                { std::lock_guard<std::mutex> lk(g_status_mutex); g_pending_status = L"ошибка загрузки: " + to_ws(err); }
                g_inject_busy.store(false);
                if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
                return;
            }
            dll = target;
        }
        g_inject_phase = 2;
        for (int i = 30; i < 90; ++i) {
            g_inject_progress = (float)i / 100.0f;
            std::this_thread::sleep_for(std::chrono::milliseconds(12));
        }
        DWORD attr = GetFileAttributesW(dll.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            g_inject_phase = 4;
            { std::lock_guard<std::mutex> lk(g_status_mutex); g_pending_status = L"ошибка: DLL не найден: " + dll; }
            g_inject_busy.store(false);
            if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
            return;
        }
        InjectResult r = Injector::inject(L"cs2.exe", dll, 0, mode);
        if (r.ok) {
            g_inject_phase = 3;
            { std::lock_guard<std::mutex> lk(g_status_mutex);
              g_pending_status = (mode == InjectMode::ManualMap) ? L"manual map выполнен" : L"инжект выполнен"; }
        } else {
            g_inject_phase = 4;
            { std::lock_guard<std::mutex> lk(g_status_mutex); g_pending_status = L"ошибка: " + to_ws(r.error); }
        }
        for (int i = 90; i <= 100; ++i) {
            g_inject_progress = (float)i / 100.0f;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        g_inject_busy.store(false);
        if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
    }).detach();
}

static void build_bg_cache(int W, int H) {
    if (g_bg_cache) { delete g_bg_cache; g_bg_cache = nullptr; }
    g_bg_cache = new Bitmap(W, H, PixelFormat32bppPARGB);
    Graphics g(g_bg_cache);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    LinearGradientBrush bg(PointF(0,0), PointF(0,(float)H), T().bgTop, T().bgBottom);
    g.FillRectangle(&bg, 0, 0, W, H);
    Pen grid(Color(16,255,255,255), 1.0f);
    for (int x = 0; x < W; x += 40) g.DrawLine(&grid, x, 0, x, H);
    for (int y = 0; y < H; y += 40) g.DrawLine(&grid, 0, y, W, y);
    GraphicsPath p1; p1.AddEllipse(W-520, -160, 760, 620);
    PathGradientBrush g1(&p1);
    g1.SetCenterPoint(PointF((float)(W-140),140));
    g1.SetCenterColor(Color(120, 170, 70, 255));
    Color s1[] = { Color(0,170,70,255) }; int c1 = 1; g1.SetSurroundColors(s1,&c1);
    g.FillPath(&g1, &p1);
    GraphicsPath p2; p2.AddEllipse(-160, H-440, 560, 520);
    PathGradientBrush g2(&p2);
    g2.SetCenterPoint(PointF(140, (float)(H-220)));
    g2.SetCenterColor(Color(110, 110, 40, 220));
    Color s2[] = { Color(0,110,40,220) }; int c2 = 1; g2.SetSurroundColors(s2,&c2);
    g.FillPath(&g2, &p2);
    g_bg_cache_w = W; g_bg_cache_h = H;
}

static void update_animations() {
    auto approach = [](float& v, float t, float step) {
        if (v < t) v = (v + step > t) ? t : v + step;
        else if (v > t) v = (v - step < t) ? t : v - step;
    };
    for (int i = 0; i < 7; ++i) {
        bool hov = (g_mx >= 18 && g_mx <= 138 && g_my >= 140 + i*52 && g_my <= 140 + i*52 + 40);
        approach(g_hover_nav[i], hov ? 1.0f : 0.0f, 0.16f);
    }
    approach(g_hover_close, (g_mx >= 1034 && g_mx <= 1070 && g_my >= 24 && g_my <= 60) ? 1.0f : 0.0f, 0.15f);
    approach(g_hover_min,   (g_mx >= 985  && g_mx <= 1018 && g_my >= 24 && g_my <= 60) ? 1.0f : 0.0f, 0.15f);
    approach(g_hover_max,   (g_mx >= 1020 && g_mx <= 1032 && g_my >= 24 && g_my <= 60) ? 1.0f : 0.0f, 0.15f);
    approach(g_hover_launch,(g_mx >= 130  && g_mx <= 410  && g_my >= 160 && g_my <= 230) ? 1.0f : 0.0f, 0.15f);
    approach(g_hover_theme, (g_mx >= 18   && g_mx <= 138  && g_my >= 590 && g_my <= 680) ? 1.0f : 0.0f, 0.15f);
    int scr = (int)g_screen;
    if (scr != g_last_screen) { g_panel_anim = 0.0f; g_last_screen = scr; }
    approach(g_panel_anim, 1.0f, 0.13f);
    approach(g_theme_blend, 1.0f, 0.08f);
    approach(g_click_pulse, 0.0f, 0.12f);
}

static void draw_sidebar(Graphics& g, int W, int H) {
    rrect(g, Rect(0, 0, 150, H), 0, Color(255, 10, 5, 18));
    Pen div(Color(45, 170, 100, 255), 1.0f);
    g.DrawLine(&div, 150, 0, 150, H);

    SolidBrush lb(Color(255, 170, 90, 255));
    PointF V[] = { PointF(45, 18), PointF(75, 78), PointF(105, 18), PointF(88, 18), PointF(75, 50), PointF(62, 18) };
    g.FillPolygon(&lb, V, 6);
    Font fLogo(&FontFamily(L"Segoe UI"), 20, FontStyleBold, UnitPixel);
    txt(g, L"VOID", fLogo, 50, 84, T().textMain);
    Font fTiny(&FontFamily(L"Segoe UI"), 9, FontStyleRegular, UnitPixel);
    txt(g, L"CS2 LAUNCHER", fTiny, 48, 108, T().textDim);

    const wchar_t* labels[7] = { L"Главная", L"Библиотека", L"Избранное", L"Профиль",
                                L"Админ-панель", L"Настройки", L"О лаунчере" };
    const wchar_t* glyphs[7] = { L"\u2302", L"\u25a6", L"\u2665", L"\u263a",
                                 L"\u2699", L"\u2699", L"\u24d8" };
    for (int i = 0; i < 7; ++i) {
        Rect row(14, 140 + i*52, 122, 40);
        bool active = ((int)g_screen == i);
        float hov = g_hover_nav[i];
        if (active) {
            rrect(g, row, 10, Color(255, 120, 40, 220));
            outline(g, row, 10, Color(180, 200, 100, 255), 1.2f);
            glow_button(g, Rect(row.X, row.Y, 4, row.Height), 2, T().accent1, T().accent1, 1.0f, T().accentGlow);
        } else {
            rrect(g, row, 10, Color((BYTE)(20 + 60*hov), 170, 90, 255));
        }
        txt(g, glyphs[i], fTiny, (float)(row.X+12), (float)(row.Y+13),
            active ? Color(255,255,255,255) : T().textDim);
        Font fNav(&FontFamily(L"Segoe UI"), 11, FontStyleRegular, UnitPixel);
        txt(g, labels[i], fNav, (float)(row.X+32), (float)(row.Y+12),
            active ? Color(255,255,255,255) : T().textMain);
    }

    Rect th(14, 590, 122, 44);
    rrect(g, th, 10, Color((BYTE)(30 + 60*g_hover_theme), 170, 90, 255));
    outline(g, th, 10, T().panelBorder, 1.0f);
    txt(g, L"Тема оформления", fTiny, 22, 600, T().textDim);
    txt(g, THEMES[g_theme].name, fTiny, 22, 616, T().textMain);
    Font fVer(&FontFamily(L"Segoe UI"), 8, FontStyleRegular, UnitPixel);
    txt(g, L"Версия: 1.0.0", fVer, 22, 680, T().textDim);
}

static void draw_topbar(Graphics& g, int W) {
    rrect(g, Rect(150, 0, W-150, 48), 0, Color(255, 12, 6, 22));
    Pen div(Color(40, 170, 100, 255), 1.0f);
    g.DrawLine(&div, 150, 48, W, 48);
    rrect(g, Rect(170, 12, 330, 26), 8, Color(30, 255, 255, 255));
    Font fSearch(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
    txt(g, L"Поиск по библиотеке...", fSearch, 200, 18, T().textDim);

    Rect mn(985, 24, 34, 32), mx(1020, 24, 14, 32), cl(1034, 24, 36, 32);
    rrect(g, mn, 8, Color((BYTE)(20+80*g_hover_min), 255,255,255));
    rrect(g, mx, 8, Color((BYTE)(20+80*g_hover_max), 255,255,255));
    rrect(g, cl, 8, Color((BYTE)(20+80*g_hover_close), 255,255,255));
    Pen wp(Color(255,240,242,250), 2.0f);
    g.DrawLine(&wp, 995, 34, 1008, 34);
    g.DrawRectangle(&wp, 1024, 34, 6, 6);
    g.DrawLine(&wp, 1047, 37, 1057, 47);
    g.DrawLine(&wp, 1057, 37, 1047, 47);
}

static void draw_home(Graphics& g, int W, int H) {
    float pa = g_panel_anim;
    float ease = 1.0f - (1.0f - pa)*(1.0f - pa);
    int slideY = (int)(12.0f * (1.0f - ease));

    Rect ban(165, 62 + slideY, 660, 170);
    rrect(g, ban, 14, Color(255, 30, 14, 50));
    outline(g, ban, 14, Color(140, 170, 90, 255), 1.2f);
    Font fBig(&FontFamily(L"Segoe UI"), 34, FontStyleBold, UnitPixel);
    txt(g, L"COUNTER STRIKE 2", fBig, 185, 82 + slideY, Color(255,255,255,255));
    Font fSub(&FontFamily(L"Segoe UI"), 12, FontStyleRegular, UnitPixel);
    txt(g, L"Играйте. Улучшайте. Побеждайте.", fSub, 185, 130 + slideY, T().textDim);

    Rect launch(185, 165 + slideY, 220, 46);
    glow_button(g, launch, 10, T().launchA, T().launchB, g_hover_launch, T().accentGlow);
    Font fBtn(&FontFamily(L"Segoe UI"), 14, FontStyleBold, UnitPixel);
    txt_center(g, L"▶ Запустить CS2", fBtn,
        (float)(launch.X + launch.Width/2), (float)(launch.Y + 14), Color(255,255,255,255));

    Font fSec(&FontFamily(L"Segoe UI"), 16, FontStyleBold, UnitPixel);
    txt(g, L"Библиотека", fSec, 175, 250 + slideY, T().textMain);
    Font fLink(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
    txt(g, L"Показать всё  →", fLink, 720, 254 + slideY, T().accent1);
    Font fSmall(&FontFamily(L"Segoe UI"), 10, FontStyleBold, UnitPixel);

    const wchar_t* names[4] = { L"Aim Helper", L"Wallhack", L"BunnyHop", L"Trigger Bot" };
    const wchar_t* descs[4] = { L"Идеальный прицел", L"Вид врагов сквозь стены", L"Автоматический прыжок", L"Автоматический выстрел" };
    const wchar_t* dl[4] = { L"1.2k", L"980", L"740", L"690" };
    for (int i = 0; i < 4; ++i) {
        Rect card(165 + i*172, 280 + slideY, 160, 180);
        panel_card(g, card, 12, false);
        rrect(g, Rect(card.X+12, card.Y+12, 52, 52), 10, Color(40, 170, 90, 255));
        outline(g, Rect(card.X+12, card.Y+12, 52, 52), 10, Color(120, 170, 90, 255), 1.0f);
        Font fIcon(&FontFamily(L"Segoe UI"), 22, FontStyleBold, UnitPixel);
        txt_center(g, L"\u25ce", fIcon, (float)(card.X+38), (float)(card.Y+24), T().accent1);

        Font fName(&FontFamily(L"Segoe UI"), 12, FontStyleBold, UnitPixel);
        txt(g, names[i], fName, (float)(card.X+12), (float)(card.Y+76), T().textMain);
        txt(g, descs[i], fLink, (float)(card.X+12), (float)(card.Y+96), T().textDim);

        Rect btn(card.X+12, card.Y+136, 92, 30);
        glow_button(g, btn, 8, T().accent1, T().accent2, 0.0f, T().accentGlow);
        txt_center(g, L"Установить", fSmall,
            (float)(btn.X + btn.Width/2), (float)(btn.Y + 9), Color(255,255,255,255));
        txt(g, L"\u2193", fSmall, (float)(card.X+126), (float)(card.Y+140), T().textDim);
        txt(g, dl[i], fLink, (float)(card.X+136), (float)(card.Y+143), T().textDim);
    }

    Rect ad(165, 480 + slideY, 660, 130);
    panel_card(g, ad, 14, true);
    Font fAdm(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"\u265b Админ-панель", fAdm, 185, 496 + slideY, T().textMain);
    txt(g, L"Управление пользователями и контентом", fLink, 185, 524 + slideY, T().textDim);
    Rect open(740, 498 + slideY, 70, 28);
    glow_button(g, open, 8, T().adminA, T().adminB, 0.0f, T().accentGlow);
    txt_center(g, L"Открыть →", fSmall,
        (float)(open.X + open.Width/2), (float)(open.Y + 7), Color(255,255,255,255));

    const wchar_t* acts[5] = { L"Участники", L"Выдать роль", L"Блокировка", L"Добавить материал", L"Статистика" };
    const wchar_t* agly[5] = { L"\u263a", L"\u2714", L"\u2298", L"\u002b", L"\u25a6" };
    for (int i = 0; i < 5; ++i) {
        Rect a(185 + i*128, 546 + slideY, 118, 50);
        rrect(g, a, 9, Color(40, 170, 90, 255));
        outline(g, a, 9, Color(100, 170, 90, 255), 1.0f);
        Font fG(&FontFamily(L"Segoe UI"), 16, FontStyleBold, UnitPixel);
        txt_center(g, agly[i], fG, (float)(a.X + a.Width/2), (float)(a.Y + 8), T().accent1);
        txt_center(g, acts[i], fLink, (float)(a.X + a.Width/2), (float)(a.Y + 32), T().textMain);
    }
}

static void draw_online(Graphics& g, int W, int H) {
    Rect pan(840, 236, 244, 380);
    panel_card(g, pan, 14, false);
    Font fSec(&FontFamily(L"Segoe UI"), 14, FontStyleBold, UnitPixel);
    txt(g, L"\u25cf Онлайн", fSec, 856, 248, T().success);
    std::wstring cnt = L"(" + std::to_wstring(g_peers.size()) + L")";
    txt_center(g, cnt.c_str(), fSec, 1050, 248, T().textMain);

    int y = 280;
    for (size_t i = 0; i < g_peers.size() && i < 8; ++i, y += 40) {
        const auto& p = g_peers[i];
        Rect row(852, y, 220, 34);
        rrect(g, row, 8, (int)i == g_selected_peer ? Color(120, 170, 90, 255) : Color(25, 255,255,255));
        rrect(g, Rect(row.X+8, row.Y+9, 16, 16), 8, Color(255, 110, 70, 220));
        Font fName(&FontFamily(L"Segoe UI"), 10, FontStyleBold, UnitPixel);
        std::wstring un = p.username;
        txt(g, un.c_str(), fName, (float)(row.X+32), (float)(row.Y+4), T().textMain);
        Font fTiny(&FontFamily(L"Segoe UI"), 8, FontStyleRegular, UnitPixel);
        std::wstring st = (p.status == L"online") ? L"● В игре CS2" : L"● Оффлайн";
        txt(g, st.c_str(), fTiny, (float)(row.X+32), (float)(row.Y+19),
            p.status == L"online" ? T().success : T().textDim);
    }
}

static void draw_right(Graphics& g, int W, int H) {
    Rect prof(840, 62, 244, 160);
    panel_card(g, prof, 14, true);
    Font fName(&FontFamily(L"Segoe UI"), 15, FontStyleBold, UnitPixel);
    std::wstring un = to_ws(g_acc.username);
    txt(g, un.empty() ? L"Гость" : un.c_str(), fName, 880, 80, T().textMain);
    Font fTiny(&FontFamily(L"Segoe UI"), 9, FontStyleRegular, UnitPixel);
    txt(g, L"Пользователь", fTiny, 880, 100, T().accent1);
    txt(g, L"Онлайн: 842", fTiny, 880, 130, T().textDim);
    txt(g, L"Баланс: 0 ₽", fTiny, 880, 148, T().textDim);
    Rect pbtn(860, 176, 100, 28), sbtn(966, 176, 100, 28);
    rrect(g, pbtn, 7, Color(60, 170, 90, 255));
    rrect(g, sbtn, 7, Color(60, 170, 90, 255));
    txt_center(g, L"Профиль", fTiny, (float)(pbtn.X+pbtn.Width/2), (float)(pbtn.Y+8), T().textMain);
    txt_center(g, L"Настройки", fTiny, (float)(sbtn.X+sbtn.Width/2), (float)(sbtn.Y+8), T().textMain);

    draw_online(g, W, H);

    Rect news(840, 628, 244, 62);
    panel_card(g, news, 12, false);
    txt(g, L"\u25c8 Новости", fName, 856, 638, T().textMain);
    txt(g, L"Обновление лаунчера v1.0.0", fTiny, 856, 658, T().textDim);
    txt(g, L"14.04.2025", fTiny, 856, 674, T().textDim);
}

static void draw_library(Graphics& g, int W, int H) {
    Font fSec(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"Библиотека", fSec, 175, 70, T().textMain);
    int y = 110;
    for (auto& c : g_chats) {
        Rect row(170, y, 640, 60);
        panel_card(g, row, 10, false);
        Font fN(&FontFamily(L"Segoe UI"), 13, FontStyleBold, UnitPixel);
        std::wstring n = to_ws(c.name);
        txt(g, n.c_str(), fN, 190, y+10, T().textMain);
        Font fD(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
        std::wstring d = to_ws(c.desc);
        txt(g, d.c_str(), fD, 190, y+32, T().textDim);
        y += 72;
        if (y > 600) break;
    }
}

static void draw_admin(Graphics& g, int W, int H) {
    Font fSec(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"Админ-панель", fSec, 175, 70, T().textMain);
    Font fTiny(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
    txt(g, L"Только ShowYT может выдавать бейджи и роли", fTiny, 175, 100, T().textDim);

    Rect bh(170, 130, 640, 200);
    panel_card(g, bh, 12, true);
    txt(g, L"Выдать бейдж пользователю", fSec, 185, 144, T().textMain);
    int y = 180;
    for (auto& peer : g_peers) {
        Rect row(185, y, 600, 30);
        rrect(g, row, 7, Color(30, 255,255,255));
        std::wstring un = peer.username;
        txt(g, un.c_str(), fTiny, 195, y+8, T().textMain);
        y += 34;
        if (y > 310) break;
    }
    for (size_t i = 0; i < Badges::all().size() && i < 10; ++i) {
        const auto& b = Badges::all()[i];
        Rect chip(185 + (int)(i%5)*118, 320 + (int)(i/5)*30, 110, 24);
        rrect(g, chip, 6, Color(60, b.color & 0xFF, (b.color>>8)&0xFF, (b.color>>16)&0xFF));
        outline(g, chip, 6, Color(140, 255,255,255), 1.0f);
        std::wstring lbl = b.label;
        txt_center(g, lbl.c_str(), fTiny, (float)(chip.X+chip.Width/2), (float)(chip.Y+6),
                   Color(255,255,255,255));
    }
}

static void draw_profile(Graphics& g, int W, int H) {
    Font fSec(&FontFamily(L"Segoe UI"), 18, FontStyleBold, UnitPixel);
    txt(g, L"Профиль", fSec, 175, 70, T().textMain);

    Rect card(170, 110, 640, 480);
    panel_card(g, card, 14, true);
    std::wstring un = to_ws(g_acc.username);
    Font fName(&FontFamily(L"Segoe UI"), 20, FontStyleBold, UnitPixel);
    txt(g, un.empty() ? L"Гость" : un.c_str(), fName, 195, 130, T().textMain);

    Font fLbl(&FontFamily(L"Segoe UI"), 10, FontStyleBold, UnitPixel);
    txt(g, L"ЛЮБИМЫЙ ЧИТ", fLbl, 195, 180, T().textDim);
    Rect fav(195, 200, 360, 34);
    rrect(g, fav, 8, Color(30, 255,255,255));
    std::wstring fv = g_profile.favorite_cheat;
    txt(g, fv.empty() ? L"не выбран" : fv.c_str(), fLbl, 210, 210, T().textMain);

    txt(g, L"НАСТРОЙКИ", fLbl, 195, 250, T().textDim);
    Rect t1(195, 270, 32, 18), t2(195, 300, 32, 18), t3(195, 330, 32, 18);
    rrect(g, t1, 9, g_profile.show_online_list ? T().success : Color(80,255,255,255));
    rrect(g, t2, 9, g_profile.show_badges ? T().success : Color(80,255,255,255));
    rrect(g, t3, 9, g_profile.enable_animations ? T().success : Color(80,255,255,255));
    txt(g, L"Показывать онлайн-список", fLbl, 235, 272, T().textMain);
    txt(g, L"Показывать бейджи", fLbl, 235, 302, T().textMain);
    txt(g, L"Анимации интерфейса", fLbl, 235, 332, T().textMain);

    Rect save(195, 500, 160, 36);
    glow_button(g, save, 9, T().accent1, T().accent2, 0.0f, T().accentGlow);
    txt_center(g, L"Сохранить", fLbl, (float)(save.X+save.Width/2), (float)(save.Y+12), Color(255,255,255,255));
}

static void draw_status(Graphics& g, int W, int H) {
    if (g_status.empty()) return;
    Font fTiny(&FontFamily(L"Segoe UI"), 10, FontStyleRegular, UnitPixel);
    txt_center(g, g_status.c_str(), fTiny, (float)W/2, (float)(H-24), T().accent1);
}

static void draw_login(Graphics& g, int W, int H) {
    Font fBig(&FontFamily(L"Segoe UI"), 26, FontStyleBold, UnitPixel);
    txt_center(g, g_reg ? L"Регистрация" : L"С возвращением", fBig, (float)W/2, 90, T().textMain);
    Font fSub(&FontFamily(L"Segoe UI"), 12, FontStyleRegular, UnitPixel);
    txt_center(g, g_reg ? L"Создайте аккаунт" : L"Войдите, чтобы продолжить",
               fSub, (float)W/2, 126, T().textDim);

    int cx = W/2 - 170, cy = 170;
    panel_card(g, Rect(cx, cy, 340, g_reg ? 430 : 370), 16, true);
    Font fLbl(&FontFamily(L"Segoe UI"), 9, FontStyleBold, UnitPixel);

    int y = cy + 30;
    txt(g, L"ИМЯ ПОЛЬЗОВАТЕЛЯ", fLbl, (float)(cx+30), (float)y, T().textDim);
    y += 18;
    Rect f1(cx+30, y, 280, 40);
    rrect(g, f1, 10, Color(32,255,255,255));
    outline(g, f1, 10, g_field==0 ? T().accent1 : Color(70,255,255,255), 1.0f);
    std::wstring wu = to_ws(g_user);
    txt(g, wu.empty() ? L"Введите имя" : wu.c_str(), fSub, (float)(cx+44), (float)(y+12),
        wu.empty() ? T().textDim : T().textMain);
    y += 52;

    if (g_reg) {
        txt(g, L"EMAIL", fLbl, (float)(cx+30), (float)y, T().textDim);
        y += 18;
        Rect f0(cx+30, y, 280, 40);
        rrect(g, f0, 10, Color(32,255,255,255));
        outline(g, f0, 10, g_field==2 ? T().accent1 : Color(70,255,255,255), 1.0f);
        std::wstring we = to_ws(g_email);
        txt(g, we.empty() ? L"Введите email" : we.c_str(), fSub, (float)(cx+44), (float)(y+12),
            we.empty() ? T().textDim : T().textMain);
        y += 52;
    }

    txt(g, L"ПАРОЛЬ", fLbl, (float)(cx+30), (float)y, T().textDim);
    y += 18;
    Rect f2(cx+30, y, 280, 40);
    rrect(g, f2, 10, Color(32,255,255,255));
    outline(g, f2, 10, g_field==1 ? T().accent1 : Color(70,255,255,255), 1.0f);
    std::wstring wp(g_pass.size(), L'*');
    txt(g, g_pass.empty() ? L"Введите пароль" : wp.c_str(), fSub, (float)(cx+44), (float)(y+12),
        g_pass.empty() ? T().textDim : T().textMain);
    y += 60;

    Rect btn(cx+30, y, 280, 42);
    glow_button(g, btn, 10, T().accent1, T().accent2, hit(g_mx, g_my, btn)?1.0f:0.0f, T().accentGlow);
    Font fBtn(&FontFamily(L"Segoe UI"), 13, FontStyleBold, UnitPixel);
    txt_center(g, g_reg ? L"ЗАРЕГИСТРИРОВАТЬСЯ" : L"ВОЙТИ", fBtn,
               (float)W/2, (float)(btn.Y+12), Color(255,255,255,255));

    txt_center(g, g_reg ? L"Уже есть аккаунт? Войти" : L"Нет аккаунта? Зарегистрироваться",
               fSub, (float)W/2, (float)(y + 70), T().accent1);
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
        draw_right(g, W, H);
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
    case WM_MOUSEMOVE:
        g_mx = GET_X_LPARAM(lp); g_my = GET_Y_LPARAM(lp);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        g_click_pulse = 1.0f;
        if (g_logged) {
            if (x >= 1034 && x <= 1070 && y >= 24 && y <= 60) { PostQuitMessage(0); return 0; }
            if (x >= 985 && x <= 1018 && y >= 24 && y <= 60) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
            for (int i = 0; i < 7; ++i) {
                Rect row(14, 140 + i*52, 122, 40);
                if (hit(x, y, row)) {
                    g_screen = (Screen)i;
                    if (g_screen == S_PROFILE) g_profile = Profile::load(to_ws(g_acc.username));
                    if (g_screen == S_ADMIN && !is_admin_user()) g_screen = S_HOME;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            if (x >= 14 && x <= 136 && y >= 590 && y <= 634) {
                g_prev_theme = g_theme;
                g_theme = (g_theme + 1) % 3;
                save_theme();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            int oy = 280;
            for (size_t i = 0; i < g_peers.size() && i < 8; ++i, oy += 40) {
                Rect row(852, oy, 220, 34);
                if (hit(x, y, row)) {
                    g_selected_peer = (int)i;
                    g_screen = S_PROFILE;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
        } else {
            SetFocus(hwnd);
            int cx = 1100/2 - 170, cy = 170;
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
                    if (g_user.empty() || g_pass.empty()) {
                        g_status = L"заполните все поля";
                    } else if (Auth::register_user(g_user, g_email, g_pass)) {
                        g_status = L"аккаунт создан, войдите";
                        g_reg = false;
                        g_pass.clear();
                    } else {
                        g_status = L"имя уже занято";
                    }
                } else {
                    if (g_user.empty() || g_pass.empty()) {
                        g_status = L"заполните все поля";
                    } else if (Auth::login(g_user, g_pass)) {
                        g_logged = true;
                        g_acc = Auth::current();
                        g_profile = Profile::load(to_ws(g_acc.username));
                        Presence::heartbeat(to_ws(g_acc.username), g_profile.favorite_cheat);
                        g_peers = Presence::fetch();
                        g_status = L"вы вошли";
                    } else {
                        g_status = L"неверное имя или пароль";
                    }
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }

            if (y >= linkY - 10 && y <= linkY + 30) {
                g_reg = !g_reg;
                g_pass.clear();
                g_status.clear();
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
    load_theme();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = UI::wnd_proc;
    wc.hInstance = h;
    wc.lpszClassName = L"TheWall2UI";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(0, L"TheWall2UI", L"The Wall 2.0",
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
