#include "ui.hpp"
#include "auth.hpp"
#include "injector.hpp"
#include "crypto.hpp"
#include "json.hpp"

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

static HWND g_hwnd = nullptr;
static Account g_acc;
static std::string g_user, g_email, g_pass;
static int g_field = 0;
static bool g_logged = false;
static bool g_reg = false;
static bool g_admin_panel = false;
static bool g_chat_view = false;
static bool g_theme_panel = false;
static std::wstring g_status = L"";
static std::vector<ChatItem> g_chats;
static int g_selected_chat = -1;
static std::string g_chat_name_input, g_chat_path_input,
                   g_chat_desc_input, g_chat_img_input, g_chat_url_input;
static int g_admin_field = -1;
static ULONG_PTR g_token = 0;
static int g_mx = -1, g_my = -1;

static InjectMode g_inject_mode = InjectMode::Auto;

static float g_hover_yt = 0.0f, g_hover_vk = 0.0f, g_hover_logout = 0.0f, g_hover_close = 0.0f, g_hover_theme = 0.0f;
static float g_hover_launch = 0.0f, g_hover_admin = 0.0f;
static float g_hover_mode_auto = 0.0f, g_hover_mode_man = 0.0f;
static float g_panel_anim = 0.0f;
static float g_click_pulse = 0.0f;
static float g_theme_blend = 1.0f;
static int g_prev_theme = 0;
static int g_last_screen = -1;

static std::atomic<float> g_inject_progress{ 0.0f };
static std::atomic<int>   g_inject_phase{ 0 };

static Gdiplus::Bitmap* g_bg_cache = nullptr;
static int g_bg_cache_w = 0, g_bg_cache_h = 0;
static int g_bg_last_theme = -1;
static Gdiplus::Bitmap* g_frame_buffer = nullptr;

static std::atomic<bool> g_inject_busy{ false };
static std::mutex g_status_mutex;
static std::wstring g_pending_status;

static const wchar_t* YT_URL = L"https://www.youtube.com/@The_Wall_Community-Offical";
static const wchar_t* VK_URL = L"https://vk.ru/club244311821";
static const wchar_t* ADMIN_NAME = L"ShowYT";

enum ThemeId { THEME_NEON = 0, THEME_WINTER = 1, THEME_SUMMER = 2 };
static int g_theme = THEME_NEON;

struct Theme {
    const wchar_t* name;
    Gdiplus::Color accent1;
    Gdiplus::Color accent2;
    Gdiplus::Color accentGlow;
    Gdiplus::Color bgTop;
    Gdiplus::Color bgBottom;
    Gdiplus::Color textMain;
    Gdiplus::Color textDim;
    Gdiplus::Color panel;
    Gdiplus::Color panelBorder;
    Gdiplus::Color headerBg;
    Gdiplus::Color launchA;
    Gdiplus::Color launchB;
    Gdiplus::Color adminA;
    Gdiplus::Color adminB;
    Gdiplus::Color success;
};

static const Theme THEMES[3] = {
    {
        L"неон",
        Gdiplus::Color(255, 255, 70, 220),
        Gdiplus::Color(255, 70, 220, 255),
        Gdiplus::Color(255, 200, 90, 255),
        Gdiplus::Color(255, 8, 4, 18),
        Gdiplus::Color(255, 14, 6, 28),
        Gdiplus::Color(255, 248, 235, 255),
        Gdiplus::Color(255, 175, 150, 215),
        Gdiplus::Color(235, 12, 8, 26),
        Gdiplus::Color(220, 180, 70, 240),
        Gdiplus::Color(210, 8, 4, 16),
        Gdiplus::Color(255, 255, 70, 220),
        Gdiplus::Color(255, 110, 40, 200),
        Gdiplus::Color(255, 40, 200, 255),
        Gdiplus::Color(255, 10, 110, 220),
        Gdiplus::Color(255, 70, 255, 220)
    },
    {
        L"зимняя",
        Gdiplus::Color(255, 120, 190, 255),
        Gdiplus::Color(255, 70, 130, 220),
        Gdiplus::Color(255, 150, 210, 255),
        Gdiplus::Color(255, 8, 16, 36),
        Gdiplus::Color(255, 20, 44, 86),
        Gdiplus::Color(255, 240, 246, 255),
        Gdiplus::Color(255, 165, 190, 225),
        Gdiplus::Color(225, 12, 30, 66),
        Gdiplus::Color(200, 150, 210, 255),
        Gdiplus::Color(190, 8, 16, 36),
        Gdiplus::Color(255, 120, 190, 255),
        Gdiplus::Color(255, 50, 90, 190),
        Gdiplus::Color(255, 60, 160, 245),
        Gdiplus::Color(255, 30, 90, 190),
        Gdiplus::Color(255, 110, 220, 255)
    },
    {
        L"летняя",
        Gdiplus::Color(255, 255, 150, 70),
        Gdiplus::Color(255, 255, 100, 130),
        Gdiplus::Color(255, 255, 180, 90),
        Gdiplus::Color(255, 40, 22, 40),
        Gdiplus::Color(255, 14, 8, 20),
        Gdiplus::Color(255, 255, 246, 236),
        Gdiplus::Color(255, 215, 185, 170),
        Gdiplus::Color(225, 18, 16, 26),
        Gdiplus::Color(200, 255, 190, 120),
        Gdiplus::Color(160, 20, 14, 22),
        Gdiplus::Color(255, 255, 90, 90),
        Gdiplus::Color(255, 255, 160, 70),
        Gdiplus::Color(255, 60, 210, 190),
        Gdiplus::Color(255, 30, 140, 130),
        Gdiplus::Color(255, 120, 240, 160)
    }
};

static Gdiplus::Color lerp_color(const Gdiplus::Color& a, const Gdiplus::Color& b, float t) {
    auto L = [&](int x, int y) { return (BYTE)(x + (y - x) * t + 0.5f); };
    return Gdiplus::Color(L(a.GetA(), b.GetA()), L(a.GetR(), b.GetR()), L(a.GetG(), b.GetG()), L(a.GetB(), b.GetB()));
}

static Theme blended_theme() {
    if (g_theme_blend >= 0.999f) return THEMES[g_theme];
    const Theme& a = THEMES[g_prev_theme];
    const Theme& b = THEMES[g_theme];
    Theme r = b;
    r.accent1 = lerp_color(a.accent1, b.accent1, g_theme_blend);
    r.accent2 = lerp_color(a.accent2, b.accent2, g_theme_blend);
    r.accentGlow = lerp_color(a.accentGlow, b.accentGlow, g_theme_blend);
    r.bgTop = lerp_color(a.bgTop, b.bgTop, g_theme_blend);
    r.bgBottom = lerp_color(a.bgBottom, b.bgBottom, g_theme_blend);
    r.textMain = lerp_color(a.textMain, b.textMain, g_theme_blend);
    r.textDim = lerp_color(a.textDim, b.textDim, g_theme_blend);
    r.panel = lerp_color(a.panel, b.panel, g_theme_blend);
    r.panelBorder = lerp_color(a.panelBorder, b.panelBorder, g_theme_blend);
    r.headerBg = lerp_color(a.headerBg, b.headerBg, g_theme_blend);
    r.launchA = lerp_color(a.launchA, b.launchA, g_theme_blend);
    r.launchB = lerp_color(a.launchB, b.launchB, g_theme_blend);
    r.adminA = lerp_color(a.adminA, b.adminA, g_theme_blend);
    r.adminB = lerp_color(a.adminB, b.adminB, g_theme_blend);
    r.success = lerp_color(a.success, b.success, g_theme_blend);
    return r;
}

static Theme g_cur_theme;
static Theme& T() { return g_cur_theme; }

static std::wstring theme_path() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d + L"\\theme.txt";
}

static void load_theme() {
    std::ifstream f(theme_path());
    if (!f) return;
    int v = 0;
    f >> v;
    if (v >= 0 && v < 3) g_theme = v;
    g_prev_theme = g_theme;
    g_theme_blend = 1.0f;
}

static void save_theme() {
    std::ofstream f(theme_path(), std::ios::trunc);
    f << g_theme;
}

static std::wstring exe_dir() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s(p);
    auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"" : s.substr(0, pos);
}

static std::wstring appdata_dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::wstring cheats_dir() {
    std::wstring d = appdata_dir() + L"\\cheats";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::wstring cheat_dll_path() {
    return cheats_dir() + L"\\cheat.dll";
}

static std::wstring to_ws(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (len <= 0) {
        std::wstring w;
        for (unsigned char c : s) w.push_back((wchar_t)c);
        return w;
    }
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

static bool is_admin_user() {
    return g_acc.valid && to_ws(g_acc.username) == ADMIN_NAME;
}

static std::wstring direct_download_url(const std::wstring& url) {
    size_t pos = url.find(L"/file/d/");
    if (pos != std::wstring::npos) {
        size_t start = pos + 8;
        size_t end = url.find(L'/', start);
        std::wstring id = (end == std::wstring::npos) ? url.substr(start) : url.substr(start, end - start);
        return L"https://drive.google.com/uc?export=download&id=" + id;
    }
    size_t q = url.find(L"id=");
    if (q != std::wstring::npos) {
        size_t start = q + 3;
        size_t end = url.find(L'&', start);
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
        dir + L"\\resources\\" + name,
        dir + L"\\" + name,
        L"resources\\" + name,
        L"..\\resources\\" + name,
        cheats_dir() + L"\\" + name,
        cheat_dll_path()
    };
    for (auto& c : cands) {
        a = GetFileAttributesW(c.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return c;
    }
    return raw;
}

static bool download_file(const std::wstring& url, const std::wstring& outPath, std::string& err) {
    std::wstring finalUrl = direct_download_url(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = { 0 };
    wchar_t path[4096] = { 0 };
    uc.lpszHostName = host;
    uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 4095;
    if (!WinHttpCrackUrl(finalUrl.c_str(), (DWORD)finalUrl.size(), 0, &uc)) {
        err = "неверная ссылка";
        return false;
    }

    HINTERNET hSession = WinHttpOpen(L"TheWallLoader/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) { err = "WinHttpOpen failed"; return false; }

    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); err = "WinHttpConnect failed"; return false; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path, nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        err = "WinHttpOpenRequest failed";
        return false;
    }

    WinHttpAddRequestHeaders(hRequest, L"User-Agent: TheWallLoader/2.0\r\n", -1L, WINHTTP_ADDREQ_FLAG_ADD);

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, nullptr)) {
        WinHttpCloseHandle(hRequest); WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        err = "ошибка сети";
        return false;
    }

    DWORD status = 0, statusSize = sizeof(status);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
    if (status != 200) {
        WinHttpCloseHandle(hRequest); WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        err = "HTTP " + std::to_string(status);
        return false;
    }

    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        WinHttpCloseHandle(hRequest); WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        err = "не удалось создать файл";
        return false;
    }

    DWORD dwSize = 0;
    do {
        dwSize = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &dwSize)) break;
        if (dwSize == 0) break;
        std::vector<char> buf(dwSize);
        DWORD dwRead = 0;
        if (!WinHttpReadData(hRequest, buf.data(), dwSize, &dwRead)) break;
        if (dwRead > 0) out.write(buf.data(), dwRead);
    } while (dwSize > 0);

    out.close();
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return true;
}

static void rrect_path(Gdiplus::GraphicsPath& p, Gdiplus::Rect r, int rad) {
    float d = (float)(rad * 2);
    p.AddArc((float)r.X, (float)r.Y, d, d, 180.0f, 90.0f);
    p.AddArc((float)(r.X + r.Width) - d, (float)r.Y, d, d, 270.0f, 90.0f);
    p.AddArc((float)(r.X + r.Width) - d, (float)(r.Y + r.Height) - d, d, d, 0.0f, 90.0f);
    p.AddArc((float)r.X, (float)(r.Y + r.Height) - d, d, d, 90.0f, 90.0f);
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

static void panel_card(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad, bool highlight = false) {
    using namespace Gdiplus;
    soft_shadow(g, r, rad, 16, Color(70, 0, 0, 0));
    rrect(g, r, rad, T().panel);
    outline(g, r, rad, highlight ? Color(170, 255, 255, 255) : T().panelBorder, 1.2f);
    outline(g, Rect(r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2), rad,
        Color(26, 255, 255, 255), 1.0f);
}

static void glow_button(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad,
                        Gdiplus::Color c1, Gdiplus::Color c2, float hover, Gdiplus::Color glow) {
    using namespace Gdiplus;

    if (g_click_pulse > 0.01f) {
        int sx = (int)(r.Width * 0.025f * g_click_pulse);
        int sy = (int)(r.Height * 0.025f * g_click_pulse);
        r = Rect(r.X + sx / 2, r.Y + sy / 2, r.Width - sx, r.Height - sy);
    }

    if (hover > 0.01f) {
        for (int i = 8; i >= 1; --i) {
            int a = (int)((3 + (8 - i) * 2) * hover);
            if (a > 0)
                rrect(g, Rect(r.X - i, r.Y - i, r.Width + i * 2, r.Height + i * 2),
                    rad + i, Color(a, glow.GetR(), glow.GetG(), glow.GetB()));
        }
    }
    GraphicsPath p;
    rrect_path(p, r, rad);
    int br_r = (int)(c2.GetR() + (c1.GetR() - c2.GetR()) * hover);
    int br_g = (int)(c2.GetG() + (c1.GetG() - c2.GetG()) * hover);
    int br_b = (int)(c2.GetB() + (c1.GetB() - c2.GetB()) * hover);
    LinearGradientBrush br(
        PointF((float)r.X, (float)r.Y),
        PointF((float)(r.X + r.Width), (float)(r.Y + r.Height)),
        Color(255, (BYTE)br_r, (BYTE)br_g, (BYTE)br_b),
        Color(255, c2.GetR(), c2.GetG(), c2.GetB()));
    g.FillPath(&br, &p);
    Pen pen(Color((BYTE)(120 + 80 * hover), 255, 255, 255), 1.0f);
    g.DrawPath(&pen, &p);
}

static void txt(Gdiplus::Graphics& g, const wchar_t* value, Gdiplus::Font& f,
                float x, float y, Gdiplus::Color color) {
    Gdiplus::SolidBrush b(color);
    g.DrawString(value, -1, &f, Gdiplus::PointF(x, y), &b);
}

static void txt_center(Gdiplus::Graphics& g, const wchar_t* value, Gdiplus::Font& f,
                       float cx, float y, Gdiplus::Color color) {
    Gdiplus::SolidBrush b(color);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentNear);
    g.DrawString(value, -1, &f, Gdiplus::PointF(cx, y), &sf, &b);
}

static void txt_right(Gdiplus::Graphics& g, const wchar_t* value, Gdiplus::Font& f,
                      float rightX, float y, Gdiplus::Color color) {
    Gdiplus::SolidBrush b(color);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentFar);
    sf.SetLineAlignment(Gdiplus::StringAlignmentNear);
    g.DrawString(value, -1, &f, Gdiplus::PointF(rightX, y), &sf, &b);
}

static bool hit(int mx, int my, Gdiplus::Rect r) {
    return mx >= r.X && mx <= r.X + r.Width && my >= r.Y && my <= r.Y + r.Height;
}

static void logout() {
    Auth::clear_session();
    g_logged = false;
    g_admin_panel = false;
    g_chat_view = false;
    g_theme_panel = false;
    g_user.clear();
    g_email.clear();
    g_pass.clear();
    g_acc = Account{};
    g_chats.clear();
    g_selected_chat = -1;
    g_field = 0;
    g_status = L"вы вышли из аккаунта";
}

static bool hit_yt(int x, int y)     { return x >= 712 && x <= 752 && y >= 24 && y <= 60; }
static bool hit_vk(int x, int y)     { return x >= 762 && x <= 802 && y >= 24 && y <= 60; }
static bool hit_theme(int x, int y)  { return x >= 812 && x <= 844 && y >= 24 && y <= 60; }
static bool hit_logout(int x, int y) { return x >= 952 && x <= 1030 && y >= 24 && y <= 60; }
static bool hit_close(int x, int y)  { return x >= 1034 && x <= 1070 && y >= 24 && y <= 60; }

static void open_url(const wchar_t* url) {
    ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
}

static std::wstring browse_file(const wchar_t* filter, const wchar_t* title) {
    std::wstring result;
    OPENFILENAMEW ofn{};
    wchar_t file[MAX_PATH] = L"";
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    ofn.lpstrTitle = title;
    if (GetOpenFileNameW(&ofn)) result = file;
    return result;
}

static bool fetch_cheat_now(const std::string& url, std::wstring& outPath) {
    if (url.empty()) return false;
    std::wstring wurl = to_ws(url);
    outPath = cheat_dll_path();
    std::string err;
    return download_file(wurl, outPath, err);
}

static void inject_async(const std::wstring& dllRaw, const std::wstring& url, const std::wstring& name) {
    (void)name;
    if (g_inject_busy.exchange(true)) return;

    g_inject_progress = 0.0f;
    g_inject_phase = 1;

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
            {
                std::lock_guard<std::mutex> lk(g_status_mutex);
                g_pending_status = std::wstring(L"скачиваю cheat.dll...");
            }
            if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
            if (!download_file(url, target, err)) {
                g_inject_phase = 4;
                {
                    std::lock_guard<std::mutex> lk(g_status_mutex);
                    g_pending_status = std::wstring(L"ошибка загрузки: ") + to_ws(err);
                }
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
            std::lock_guard<std::mutex> lk(g_status_mutex);
            g_pending_status = std::wstring(L"ошибка: файл DLL не найден: ") + dll;
            g_inject_busy.store(false);
            if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
            return;
        }

        InjectResult r = Injector::inject(L"cs2.exe", dll, 0, mode);
        std::wstring msg;
        if (r.ok) {
            g_inject_phase = 3;
            msg = (mode == InjectMode::ManualMap)
                ? std::wstring(L"manual map выполнен")
                : std::wstring(L"инжект выполнен");
        } else {
            g_inject_phase = 4;
            msg = std::wstring(L"ошибка: ") + to_ws(r.error);
        }
        for (int i = 90; i <= 100; ++i) {
            g_inject_progress = (float)i / 100.0f;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        {
            std::lock_guard<std::mutex> lk(g_status_mutex);
            g_pending_status = msg;
        }
        g_inject_busy.store(false);
        if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
    }).detach();
}

// ==================== ФОНЫ ТЕМ ====================

static void draw_pine(Gdiplus::Graphics& g, int bx, int by, int s, bool snow) {
    using namespace Gdiplus;
    SolidBrush trunk(Color(255, 34, 26, 20));
    g.FillRectangle(&trunk, bx - s / 14, by - s / 7, s / 7, s / 7);

    auto tier = [&](int y, int w) {
        PointF pts[] = {
            PointF((float)bx, (float)(y - s * 0.36f)),
            PointF((float)(bx - w), (float)y),
            PointF((float)(bx + w), (float)y)
        };
        SolidBrush dark(Color(255, 14, 42, 46));
        g.FillPolygon(&dark, pts, 3);

        if (snow) {
            PointF snowPts[] = {
                PointF((float)bx, (float)(y - s * 0.36f)),
                PointF((float)(bx - w * 0.78f), (float)(y - s * 0.07f)),
                PointF((float)(bx - w * 0.15f), (float)(y - s * 0.14f)),
                PointF((float)(bx + w * 0.20f), (float)(y - s * 0.06f)),
                PointF((float)(bx + w * 0.75f), (float)(y - s * 0.08f))
            };
            SolidBrush sb(Color(225, 228, 242, 255));
            g.FillPolygon(&sb, snowPts, 5);
        }
    };
    tier(by - s * 0.22f, s * 0.34f);
    tier(by - s * 0.55f, s * 0.27f);
    tier(by - s * 0.88f, s * 0.19f);
}

static void draw_winter_bg(Gdiplus::Graphics& g, int W, int H) {
    using namespace Gdiplus;

    LinearGradientBrush sky(PointF(0.0f, 0.0f), PointF(0.0f, (float)H),
        Color(255, 5, 10, 28), Color(255, 16, 46, 92));
    g.FillRectangle(&sky, 0, 0, W, H);

    auto band = [&](int cx, int cy, int w, int h, Color c) {
        GraphicsPath p;
        p.AddEllipse((float)(cx - w / 2), (float)(cy - h / 2), (float)w, (float)h);
        PathGradientBrush bg(&p);
        bg.SetCenterPoint(PointF((float)cx, (float)cy));
        bg.SetCenterColor(c);
        Color s[] = { Color(0, c.GetR(), c.GetG(), c.GetB()) };
        int cnt = 1;
        bg.SetSurroundColors(s, &cnt);
        g.FillPath(&bg, &p);
    };
    band(W / 2 - 120, 75, 780, 210, Color(130, 80, 255, 190));
    band(W / 2 + 160, 55, 520, 170, Color(100, 120, 240, 255));
    band(W / 2 - 300, 115, 420, 150, Color(90, 70, 220, 180));

    GraphicsPath moon;
    moon.AddEllipse((float)(W - 190), 50.0f, 90.0f, 90.0f);
    PathGradientBrush mb(&moon);
    mb.SetCenterPoint(PointF((float)(W - 145), 95.0f));
    mb.SetCenterColor(Color(255, 240, 248, 255));
    Color mc[] = { Color(0, 200, 225, 255) };
    int mcn = 1;
    mb.SetSurroundColors(mc, &mcn);
    g.FillPath(&mb, &moon);

    for (int i = 0; i < 10; ++i) {
        int bx = 30 + i * (W / 9) + (i % 2 ? 22 : -10);
        int s = 170 + (i % 3) * 34;
        draw_pine(g, bx, H - 120, s, true);
    }

    GraphicsPath hills;
    hills.AddBezier(0.0f, (float)(H - 140), (float)W * 0.25f, (float)(H - 210), (float)W * 0.45f, (float)(H - 110), (float)W * 0.62f, (float)(H - 160));
    hills.AddBezier((float)W * 0.62f, (float)(H - 160), (float)W * 0.78f, (float)(H - 210), (float)W * 0.9f, (float)(H - 140), (float)W, (float)(H - 170));
    hills.AddLine((float)W, (float)(H - 170), (float)W, (float)H);
    hills.AddLine((float)W, (float)H, 0.0f, (float)H);
    hills.CloseFigure();
    SolidBrush hillBrush(Color(255, 226, 238, 252));
    g.FillPath(&hillBrush, &hills);

    int hx = W - 380, hy = H - 250, hs = 150;
    SolidBrush wall(Color(255, 58, 40, 34));
    g.FillRectangle(&wall, hx, hy, hs, (int)(hs * 0.62f));
    SolidBrush roof(Color(255, 30, 20, 18));
    PointF rp[] = {
        PointF((float)(hx - hs * 0.12f), (float)hy),
        PointF((float)(hx + hs * 0.5f), (float)(hy - hs * 0.46f)),
        PointF((float)(hx + hs * 1.12f), (float)hy)
    };
    g.FillPolygon(&roof, rp, 3);

    PointF snowR[] = {
        PointF((float)(hx - hs * 0.12f), (float)hy),
        PointF((float)(hx + hs * 0.5f), (float)(hy - hs * 0.46f)),
        PointF((float)(hx + hs * 1.12f), (float)hy),
        PointF((float)(hx + hs * 0.92f), (float)hy),
        PointF((float)(hx + hs * 0.5f), (float)(hy - hs * 0.30f)),
        PointF((float)(hx + hs * 0.08f), (float)hy)
    };
    SolidBrush snow(Color(235, 236, 246, 255));
    g.FillPolygon(&snow, snowR, 6);

    int wx = hx + hs / 3, wy = hy + hs / 5, ws = hs / 4;
    GraphicsPath wp;
    wp.AddEllipse((float)(wx - ws / 2), (float)(wy - ws / 2), (float)ws, (float)(ws * 1.3f));
    PathGradientBrush wb(&wp);
    wb.SetCenterPoint(PointF((float)wx, (float)wy));
    wb.SetCenterColor(Color(255, 255, 220, 140));
    Color wc[] = { Color(70, 255, 190, 100) };
    int wcn = 1;
    wb.SetSurroundColors(wc, &wcn);
    g.FillPath(&wb, &wp);
    SolidBrush core(Color(255, 255, 236, 170));
    g.FillEllipse(&core, (float)(wx - ws / 3), (float)(wy - ws / 3), (float)(ws * 0.66f), (float)(ws * 0.86f));

    draw_pine(g, 90, H - 30, 270, true);
    draw_pine(g, 240, H - 55, 220, true);
    draw_pine(g, W - 80, H - 40, 310, true);
    draw_pine(g, W - 220, H - 75, 230, true);

    for (int i = 0; i < 140; ++i) {
        int x = (i * 131 + 17) % W;
        int y = (i * 89 + 31) % H;
        int r = (i % 4 == 0) ? 3 : (i % 3 == 0 ? 2 : 1);
        SolidBrush sb(Color((BYTE)(120 + (i % 5) * 25), 235, 245, 255));
        g.FillEllipse(&sb, (float)x, (float)y, (float)r, (float)r);
    }
}

static void draw_palm(Gdiplus::Graphics& g, int tx, int ty, int dir, int scale) {
    using namespace Gdiplus;
    Pen trunk(Color(255, 38, 24, 22), 14.0f);
    trunk.SetStartCap(LineCapRound);
    trunk.SetEndCap(LineCapRound);
    g.DrawLine(&trunk, (float)tx, (float)ty,
        (float)(tx + dir * 40 * scale / 100), (float)(ty - 230 * scale / 100));

    int cx = tx + dir * 40 * scale / 100;
    int cy = ty - 230 * scale / 100;

    for (int a = -85; a <= 85; a += 32) {
        double rad = a * 3.14159 / 180.0;
        int lx = cx + (int)(dir * 120 * cos(rad) * scale / 100);
        int ly = cy + (int)(105 * sin(rad) * scale / 100);
        Pen leaf(Color(255, 20, 100, 70), 10.0f);
        leaf.SetStartCap(LineCapRound);
        leaf.SetEndCap(LineCapRound);
        g.DrawLine(&leaf, (float)cx, (float)cy, (float)lx, (float)ly);
    }
}

static void draw_summer_bg(Gdiplus::Graphics& g, int W, int H) {
    using namespace Gdiplus;

    LinearGradientBrush sky(PointF(0.0f, 0.0f), PointF(0.0f, (float)(H * 0.62f)),
        Color(255, 46, 26, 70), Color(255, 255, 130, 90));
    g.FillRectangle(&sky, 0, 0, W, (int)(H * 0.62f));

    LinearGradientBrush mid(PointF(0.0f, (float)(H * 0.34f)), PointF(0.0f, (float)(H * 0.62f)),
        Color(0, 255, 120, 90), Color(150, 255, 170, 100));
    g.FillRectangle(&mid, 0, (int)(H * 0.34f), W, (int)(H * 0.28f));

    int sunX = W / 2 + 110, sunY = (int)(H * 0.38f);
    GraphicsPath sun;
    sun.AddEllipse((float)(sunX - 90), (float)(sunY - 90), 180.0f, 180.0f);
    PathGradientBrush sb(&sun);
    sb.SetCenterPoint(PointF((float)sunX, (float)sunY));
    sb.SetCenterColor(Color(255, 255, 244, 190));
    Color sc[] = { Color(0, 255, 200, 130) };
    int scn = 1;
    sb.SetSurroundColors(sc, &scn);
    g.FillPath(&sb, &sun);

    GraphicsPath halo;
    halo.AddEllipse((float)(sunX - 240), (float)(sunY - 240), 480.0f, 480.0f);
    PathGradientBrush hb(&halo);
    hb.SetCenterPoint(PointF((float)sunX, (float)sunY));
    hb.SetCenterColor(Color(90, 255, 190, 120));
    Color hc[] = { Color(0, 255, 190, 120) };
    int hcn = 1;
    hb.SetSurroundColors(hc, &hcn);
    g.FillPath(&hb, &halo);

    SolidBrush mountain(Color(140, 40, 28, 70));
    PointF mt[] = {
        PointF(0.0f, (float)(H * 0.55f)),
        PointF((float)W * 0.12f, (float)(H * 0.44f)),
        PointF((float)W * 0.24f, (float)(H * 0.52f)),
        PointF((float)W * 0.36f, (float)(H * 0.42f)),
        PointF((float)W * 0.50f, (float)(H * 0.54f)),
        PointF((float)W * 0.64f, (float)(H * 0.43f)),
        PointF((float)W * 0.78f, (float)(H * 0.53f)),
        PointF((float)W * 0.90f, (float)(H * 0.45f)),
        PointF((float)W, (float)(H * 0.52f)),
        PointF((float)W, (float)(H * 0.62f)),
        PointF(0.0f, (float)(H * 0.62f))
    };
    g.FillPolygon(&mountain, mt, 11);

    LinearGradientBrush sea(PointF(0.0f, (float)(H * 0.60f)), PointF(0.0f, (float)H),
        Color(255, 28, 62, 92), Color(255, 6, 18, 34));
    g.FillRectangle(&sea, 0, (int)(H * 0.60f), W, H - (int)(H * 0.60f));

    for (int i = 0; i < 28; ++i) {
        int y = (int)(H * 0.62f) + i * 8;
        int wdt = 50 + i * 16;
        SolidBrush gl(Color((BYTE)(100 - i * 3), 255, 210, 150));
        g.FillEllipse(&gl, (float)(sunX - wdt / 2), (float)y, (float)wdt, 5.0f);
    }

    GraphicsPath shore;
    shore.AddBezier(0.0f, (float)(H - 70), (float)W * 0.25f, (float)(H - 120), (float)W * 0.5f, (float)(H - 60), (float)W * 0.75f, (float)(H - 100));
    shore.AddBezier((float)W * 0.75f, (float)(H - 100), (float)W * 0.9f, (float)(H - 120), (float)W, (float)(H - 90), (float)W, (float)(H - 90));
    shore.AddLine((float)W, (float)(H - 90), (float)W, (float)H);
    shore.AddLine((float)W, (float)H, 0.0f, (float)H);
    shore.CloseFigure();
    SolidBrush shoreBrush(Color(255, 24, 16, 22));
    g.FillPath(&shoreBrush, &shore);

    draw_palm(g, 80, H - 40, 1, 110);
    draw_palm(g, 190, H - 30, 1, 85);
    draw_palm(g, W - 80, H - 40, -1, 120);
    draw_palm(g, W - 200, H - 30, -1, 92);

    for (int i = 0; i < 50; ++i) {
        int x = (i * 151 + 37) % W;
        int y = (i * 97 + 21) % H;
        int r = (i % 5 == 0) ? 3 : 2;
        SolidBrush sb2(Color(100, 255, 220, 160));
        g.FillEllipse(&sb2, (float)x, (float)y, (float)r, (float)r);
    }
}

static void build_bg_cache(int W, int H) {
    using namespace Gdiplus;
    if (g_bg_cache && g_bg_cache_w == W && g_bg_cache_h == H && g_bg_last_theme == g_theme) return;
    if (g_bg_cache) { delete g_bg_cache; g_bg_cache = nullptr; }

    g_bg_cache = new Bitmap(W, H, PixelFormat32bppPARGB);
    Graphics g(g_bg_cache);
    g.SetSmoothingMode(SmoothingModeAntiAlias);

    LinearGradientBrush base(PointF(0.0f, 0.0f), PointF(0.0f, (float)H), T().bgTop, T().bgBottom);
    g.FillRectangle(&base, 0, 0, W, H);

    if (g_theme == THEME_NEON) {
        Pen grid(Color(20, 255, 255, 255), 1.0f);
        for (int x = 0; x < W; x += 42) g.DrawLine(&grid, x, 0, x, H);
        for (int y = 0; y < H; y += 42) g.DrawLine(&grid, 0, y, W, y);

        auto blob = [&](int cx, int cy, int r, Color c) {
            GraphicsPath p;
            p.AddEllipse((float)(cx - r), (float)(cy - r), (float)(r * 2), (float)(r * 2));
            PathGradientBrush bg(&p);
            bg.SetCenterPoint(PointF((float)cx, (float)cy));
            bg.SetCenterColor(c);
            Color s[] = { Color(0, c.GetR(), c.GetG(), c.GetB()) };
            int cnt = 1;
            bg.SetSurroundColors(s, &cnt);
            g.FillPath(&bg, &p);
        };
        blob(W - 170, 130, 300, Color(140, 255, 70, 220));
        blob(150, H - 200, 260, Color(130, 70, 220, 255));
        blob(W / 2, H / 2, 420, Color(40, 90, 50, 200));

        SolidBrush sil(Color(210, 8, 4, 18));
        g.FillEllipse(&sil, 140.0f, 110.0f, 70.0f, 76.0f);
        PointF body[] = {
            PointF(140.0f, 180.0f), PointF(210.0f, 175.0f), PointF(265.0f, 205.0f),
            PointF(285.0f, 245.0f), PointF(270.0f, 285.0f), PointF(240.0f, 305.0f),
            PointF(210.0f, 355.0f), PointF(160.0f, 365.0f), PointF(120.0f, 350.0f),
            PointF(105.0f, 300.0f), PointF(110.0f, 235.0f), PointF(125.0f, 195.0f)
        };
        g.FillPolygon(&sil, body, 12);
        Pen gun(Color(210, 8, 4, 18), 9.0f);
        gun.SetStartCap(LineCapRound);
        gun.SetEndCap(LineCapRound);
        g.DrawLine(&gun, 205.0f, 220.0f, 325.0f, 212.0f);
        g.DrawLine(&gun, 250.0f, 218.0f, 260.0f, 245.0f);

        FontFamily ff(L"Segoe UI");
        Font fBig(&ff, 120, FontStyleBold | FontStyleItalic, UnitPixel);
        SolidBrush cs2(Color(26, 0, 240, 255));
        g.DrawString(L"CS2", -1, &fBig, PointF((float)(W - 380), 160.0f), &cs2);

        Pen laser1(Color(100, 255, 70, 230), 2.0f);
        g.DrawLine(&laser1, 60.0f, 300.0f, (float)(W - 120), 280.0f);
        Pen laser2(Color(80, 70, 220, 255), 2.0f);
        g.DrawLine(&laser2, 120.0f, 420.0f, (float)(W - 80), 460.0f);
        Pen laser3(Color(70, 200, 120, 255), 1.5f);
        g.DrawLine(&laser3, 80.0f, (float)(H - 140), (float)(W - 160), (float)(H - 110));
    } else if (g_theme == THEME_WINTER) {
        draw_winter_bg(g, W, H);
    } else {
        draw_summer_bg(g, W, H);
    }

    g_bg_cache_w = W;
    g_bg_cache_h = H;
    g_bg_last_theme = g_theme;
}

static void update_animations() {
    auto approach = [](float& v, float target, float step) {
        if (v < target) v = (v + step > target) ? target : v + step;
        else if (v > target) v = (v - step < target) ? target : v - step;
    };
    approach(g_hover_yt,     hit_yt(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_vk,     hit_vk(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_theme,  hit_theme(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_logout, (g_logged && hit_logout(g_mx, g_my)) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_close,  hit_close(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);

    approach(g_hover_mode_auto, (g_mx >= 860 && g_mx <= 930 && g_my >= 234 && g_my <= 256) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_mode_man,  (g_mx >= 936 && g_mx <= 1026 && g_my >= 234 && g_my <= 256) ? 1.0f : 0.0f, 0.14f);

    int screen = g_theme_panel ? 5 : (!g_logged ? 0 : (g_admin_panel ? 1 : (g_chat_view ? 2 : 3)));
    if (screen != g_last_screen) { g_panel_anim = 0.0f; g_last_screen = screen; }
    approach(g_panel_anim, 1.0f, 0.12f);
    approach(g_theme_blend, 1.0f, 0.08f);
    approach(g_click_pulse, 0.0f, 0.12f);
}

void UI::render(HDC hdc) {
    using namespace Gdiplus;

    update_animations();

    {
        std::lock_guard<std::mutex> lk(g_status_mutex);
        if (!g_pending_status.empty()) {
            g_status = g_pending_status;
            g_pending_status.clear();
        }
    }

    g_cur_theme = blended_theme();

    const int W = 1100, H = 700;
    build_bg_cache(W, H);

    if (!g_frame_buffer || g_frame_buffer->GetWidth() != (UINT)W || g_frame_buffer->GetHeight() != (UINT)H) {
        if (g_frame_buffer) { delete g_frame_buffer; g_frame_buffer = nullptr; }
        g_frame_buffer = new Bitmap(W, H, PixelFormat32bppPARGB);
    }

    Graphics g(g_frame_buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    g.DrawImage(g_bg_cache, 0, 0, W, H);

    FontFamily ff(L"Segoe UI");
    Font fBrand(&ff, 15, FontStyleBold, UnitPixel);
    Font fTitle(&ff, 28, FontStyleBold, UnitPixel);
    Font fSub(&ff, 11, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 13, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 11, FontStyleRegular, UnitPixel);
    Font fLabel(&ff, 9, FontStyleBold, UnitPixel);
    Font fTiny(&ff, 8, FontStyleRegular, UnitPixel);

    Color textMain = T().textMain;
    Color textDim = T().textDim;

    SolidBrush header(T().headerBg);
    g.FillRectangle(&header, 0, 0, W, 76);
    Pen div(Color(40, 255, 255, 255), 1.0f);
    g.DrawLine(&div, 0.0f, 76.0f, (float)W, 76.0f);

    rrect(g, Rect(22, 20, 36, 36), 10, T().accent1);
    txt_center(g, L"W", fBtn, 40.0f, 29.0f, Color(255, 255, 255, 255));

    txt(g, L"The Wall Loader", fBrand, 68.0f, 20.0f, textMain);
    txt(g, L"CS2 Software Suite", fTiny, 68.0f, 40.0f, textDim);

    Rect verRect(205, 26, 46, 22);
    rrect(g, verRect, 7, Color(60, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()));
    outline(g, verRect, 7, Color(120, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()), 1.0f);
    txt_center(g, L"v2.0", fTiny, 228.0f, 32.0f, textMain);

    Rect ytRect(712, 24, 40, 36);
    rrect(g, ytRect, 10, Color((BYTE)(30 + 120 * g_hover_yt), 40, 44, 60));
    outline(g, ytRect, 10, Color((BYTE)(70 + 80 * g_hover_yt), 255, 255, 255), 1.0f);
    txt_center(g, L"YT", fTiny, 732.0f, 36.0f, textMain);

    Rect vkRect(762, 24, 40, 36);
    rrect(g, vkRect, 10, Color((BYTE)(30 + 120 * g_hover_vk), 40, 44, 60));
    outline(g, vkRect, 10, Color((BYTE)(70 + 80 * g_hover_vk), 255, 255, 255), 1.0f);
    txt_center(g, L"VK", fTiny, 782.0f, 36.0f, textMain);

    Rect thRect(812, 24, 32, 36);
    rrect(g, thRect, 10, Color((BYTE)(30 + 120 * g_hover_theme), 40, 44, 60));
    outline(g, thRect, 10, Color((BYTE)(70 + 80 * g_hover_theme), 255, 255, 255), 1.0f);
    txt_center(g, L"\u25cf", fTiny, 828.0f, 36.0f, T().accent1);

    if (g_logged) {
        Rect prof(852, 24, 96, 36);
        rrect(g, prof, 10, Color(255, 40, 44, 60));
        outline(g, prof, 10, Color(70, 255, 255, 255), 1.0f);
        std::wstring un = to_ws(g_acc.username);
        std::wstring ui = un.empty() ? L"US" : un.substr(0, 2);
        rrect(g, Rect(858, 29, 26, 26), 7, Color(255, 70, 90, 140));
        txt_center(g, ui.c_str(), fTiny, 871.0f, 37.0f, Color(255, 255, 255, 255));
        txt(g, un.c_str(), fTiny, 890.0f, 30.0f, textMain);
        txt(g, L"• online", fTiny, 890.0f, 42.0f, T().success);
    }

    if (g_logged) {
        Rect lo(952, 24, 78, 36);
        rrect(g, lo, 10, Color((BYTE)(100 + 50 * g_hover_logout), 190, 50, 65));
        outline(g, lo, 10, Color((BYTE)(170 + 50 * g_hover_logout), 255, 120, 130), 1.0f);
        txt_center(g, L"Выйти", fTiny, 991.0f, 36.0f, Color(255, 255, 255, 255));
    }

    Rect closeRect(1034, 24, 36, 36);
    rrect(g, closeRect, 10, Color((BYTE)(30 + 120 * g_hover_close), 40, 44, 60));
    outline(g, closeRect, 10, Color((BYTE)(70 + 80 * g_hover_close), 255, 255, 255), 1.0f);
    Pen cp(Color(255, 240, 242, 250), 2.0f);
    cp.SetStartCap(LineCapRound);
    cp.SetEndCap(LineCapRound);
    g.DrawLine(&cp, 1047.0f, 37.0f, 1057.0f, 47.0f);
    g.DrawLine(&cp, 1057.0f, 37.0f, 1047.0f, 47.0f);

    float pa = g_panel_anim;
    float ease = 1.0f - (1.0f - pa) * (1.0f - pa);
    int slideY = (int)(14.0f * (1.0f - ease));

    if (g_theme_panel) {
        int cw = 520, ch = 340;
        int cx = W / 2 - cw / 2, cy = 150 + slideY;
        panel_card(g, Rect(cx, cy, cw, ch), 16, true);

        txt_center(g, L"Темы", fTitle, (float)W / 2, (float)(80 + slideY), textMain);
        txt_center(g, L"выбери тему интерфейса", fSub, (float)W / 2, (float)(118 + slideY), textDim);

        for (int i = 0; i < 3; i++) {
            int y = cy + 26 + i * 84;
            Rect row(cx + 30, y, cw - 60, 66);
            bool active = (g_theme == i);
            bool hov = hit(g_mx, g_my, row);
            rrect(g, row, 12, active ? Color(130, THEMES[i].accent1.GetR(), THEMES[i].accent1.GetG(), THEMES[i].accent1.GetB())
                                     : Color(hov ? 60 : 35, 255, 255, 255));
            outline(g, row, 12, active ? Color(220, 255, 255, 255) : Color(60, 255, 255, 255), active ? 1.5f : 1.0f);
            txt_center(g, THEMES[i].name, fBtn, (float)(row.X + row.Width / 2), (float)(row.Y + 22), textMain);
        }

        Rect back(W / 2 - 70, 610 + slideY, 140, 40);
        rrect(g, back, 10, Color(255, 38, 40, 54));
        outline(g, back, 10, Color(120, 255, 255, 255), 1.0f);
        txt_center(g, L"BACK", fBtn, (float)(back.X + back.Width / 2), (float)(back.Y + 12), textMain);
    } else if (!g_logged) {
        int cw = 340, ch = g_reg ? 470 : 370;
        int cx = W / 2 - cw / 2, cy = (g_reg ? 148 : 180) + slideY;
        panel_card(g, Rect(cx, cy, cw, ch), 16, true);

        txt_center(g, L"С возвращением", fTitle, (float)W / 2, (float)(86 + slideY), textMain);
        txt_center(g, L"Войдите, чтобы продолжить работу", fSub, (float)W / 2, (float)(124 + slideY), textDim);
        txt_center(g, g_reg ? L"Регистрация" : L"Войти", fBtn, (float)W / 2, (float)(cy + 22), textMain);

        int fx = cx + 30, fw = cw - 60;
        int fy = cy + 62;

        txt(g, L"ИМЯ ПОЛЬЗОВАТЕЛЯ", fLabel, (float)fx, (float)fy, textDim);
        rrect(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 0 ? Color(100, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(32, 255, 255, 255));
        outline(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 0 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring wu = to_ws(g_user);
        txt(g, wu.empty() ? L"Введите имя пользователя" : wu.c_str(),
            fSmall, (float)(fx + 14), (float)(fy + 31), wu.empty() ? textDim : textMain);

        fy += 78;
        if (g_reg) {
            txt(g, L"EMAIL", fLabel, (float)fx, (float)fy, textDim);
            rrect(g, Rect(fx, fy + 18, fw, 42), 12,
                g_field == 1 ? Color(100, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(32, 255, 255, 255));
            outline(g, Rect(fx, fy + 18, fw, 42), 12,
                g_field == 1 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
            std::wstring we = to_ws(g_email);
            txt(g, we.empty() ? L"Введите email" : we.c_str(),
                fSmall, (float)(fx + 14), (float)(fy + 31), we.empty() ? textDim : textMain);
            fy += 78;
        }

        txt(g, L"ПАРОЛЬ", fLabel, (float)fx, (float)fy, textDim);
        rrect(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 2 ? Color(100, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(32, 255, 255, 255));
        outline(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 2 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring wp(g_pass.size(), L'*');
        txt(g, g_pass.empty() ? L"Введите пароль" : wp.c_str(),
            fSmall, (float)(fx + 14), (float)(fy + 31), g_pass.empty() ? textDim : textMain);

        Rect btn(fx, cy + ch - 104, fw, 42);
        glow_button(g, btn, 11, T().accent1, T().accent2, hit(g_mx, g_my, btn) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, g_reg ? L"СОЗДАТЬ АККАУНТ" : L"ВОЙТИ",
            fBtn, (float)W / 2, (float)(btn.Y + 12), Color(255, 255, 255, 255));

        txt_center(g,
            g_reg ? L"Уже есть учетная запись? Войти"
                  : L"У вас нет учетной записи? Зарегистрировать",
            fSmall, (float)W / 2, (float)(cy + ch - 44), textDim);

        txt_center(g, g_status.c_str(), fSmall, (float)W / 2, (float)(cy + ch + 18), T().accent1);
    } else if (g_admin_panel && is_admin_user()) {
        int totalW = 900, leftW = 300, rightW = 580, gap = 20;
        int startX = (W - totalW) / 2;
        int topY = 120 + slideY, colH = 470;

        txt_center(g, L"Admin Panel", fTitle, (float)W / 2, (float)(80 + slideY), textMain);
        txt_center(g, L"Управление библиотекой и пользователями", fSub, (float)W / 2, (float)(112 + slideY), textDim);

        panel_card(g, Rect(startX, topY, leftW, colH), 16);
        txt(g, L"USERS", fLabel, (float)(startX + 20), (float)(topY + 18), textDim);

        auto users = Auth::list_users();
        if (users.empty()) {
            txt(g, L"Нет юзеров", fSmall, (float)(startX + 20), (float)(topY + 50), textDim);
        } else {
            for (size_t i = 0; i < users.size() && i < 10; i++) {
                std::wstring u = to_ws(users[i]);
                txt(g, u.c_str(), fSmall, (float)(startX + 20), (float)(topY + 50 + (int)i * 26), textMain);
            }
        }

        int rx = startX + leftW + gap;
        panel_card(g, Rect(rx, topY, rightW, colH), 16);
        txt(g, L"ADD CHEAT TO LIBRARY", fLabel, (float)(rx + 20), (float)(topY + 18), textDim);

        int rfx = rx + 20, rfw = rightW - 40;

        txt(g, L"NAME", fLabel, (float)rfx, (float)(topY + 42), textDim);
        rrect(g, Rect(rfx, topY + 58, rfw, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 58, rfw, 30), 9,
            g_admin_field == 1 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring cn = to_ws(g_chat_name_input);
        txt(g, cn.empty() ? L"Cheat name" : cn.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 66),
            cn.empty() ? textDim : textMain);

        txt(g, L"DLL PATH", fLabel, (float)rfx, (float)(topY + 96), textDim);
        rrect(g, Rect(rfx, topY + 112, rfw - 100, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 112, rfw - 100, 30), 9,
            g_admin_field == 2 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring cp = to_ws(g_chat_path_input);
        txt(g, cp.empty() ? L"C:\\TheWall2\\cheat.dll" : cp.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 120),
            cp.empty() ? textDim : textMain);

        Rect brRect(rfx + rfw - 92, topY + 112, 92, 30);
        glow_button(g, brRect, 9, T().accent1, T().accent2, hit(g_mx, g_my, brRect) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"BROWSE", fLabel, (float)(brRect.X + 46), (float)(brRect.Y + 9), Color(255, 255, 255, 255));

        txt(g, L"DOWNLOAD URL", fLabel, (float)rfx, (float)(topY + 150), textDim);
        rrect(g, Rect(rfx, topY + 166, rfw, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 166, rfw, 30), 9,
            g_admin_field == 5 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring cu = to_ws(g_chat_url_input);
        txt(g, cu.empty() ? L"https://drive.google.com/..." : cu.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 174),
            cu.empty() ? textDim : textMain);

        txt(g, L"DESCRIPTION", fLabel, (float)rfx, (float)(topY + 204), textDim);
        rrect(g, Rect(rfx, topY + 220, rfw, 32), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 220, rfw, 32), 9,
            g_admin_field == 3 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring cd = to_ws(g_chat_desc_input);
        txt(g, cd.empty() ? L"Cheat description" : cd.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 228),
            cd.empty() ? textDim : textMain);

        txt(g, L"SCREENSHOT PATH", fLabel, (float)rfx, (float)(topY + 258), textDim);
        rrect(g, Rect(rfx, topY + 274, rfw - 100, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 274, rfw - 100, 30), 9,
            g_admin_field == 4 ? T().accent1 : Color(70, 255, 255, 255), 1.0f);
        std::wstring ci = to_ws(g_chat_img_input);
        txt(g, ci.empty() ? L"C:\\TheWall2\\screen.png" : ci.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 282),
            ci.empty() ? textDim : textMain);

        Rect brImg(rfx + rfw - 92, topY + 274, 92, 30);
        glow_button(g, brImg, 9, T().accent1, T().accent2, hit(g_mx, g_my, brImg) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"BROWSE", fLabel, (float)(brImg.X + 46), (float)(brImg.Y + 9), Color(255, 255, 255, 255));

        Rect ab(rfx, topY + 316, rfw, 36);
        glow_button(g, ab, 10, T().accent1, T().accent2, hit(g_mx, g_my, ab) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"ADD TO LIBRARY", fBtn, (float)(ab.X + ab.Width / 2), (float)(ab.Y + 10), Color(255, 255, 255, 255));

        rrect(g, Rect(rfx, topY + 362, rfw, 1), 1, Color(45, 255, 255, 255));
        txt(g, L"LIBRARY", fLabel, (float)rfx, (float)(topY + 374), textDim);
        for (size_t i = 0; i < g_chats.size() && i < 10; i++) {
            int ly = topY + 394 + (int)i * 22;
            std::wstring n = to_ws(g_chats[i].name);
            txt(g, n.c_str(), fSmall, (float)rfx, (float)ly, textMain);

            Rect delRect(rfx + rfw - 52, ly - 2, 48, 18);
            bool hov = hit(g_mx, g_my, delRect);
            rrect(g, delRect, 6, hov ? Color(200, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB())
                                     : Color(90, T().accent2.GetR(), T().accent2.GetG(), T().accent2.GetB()));
            outline(g, delRect, 6, Color(160, 220, 90, 105), 1.0f);
            txt_center(g, L"DEL", fLabel, (float)(delRect.X + delRect.Width / 2), (float)(delRect.Y + 4),
                Color(255, 255, 210, 215));
        }

        Rect back(W / 2 - 70, 610 + slideY, 140, 40);
        rrect(g, back, 10, Color(255, 38, 40, 54));
        outline(g, back, 10, Color(120, 255, 255, 255), 1.0f);
        txt_center(g, L"BACK", fBtn, (float)(back.X + back.Width / 2), (float)(back.Y + 12), textMain);

        txt_center(g, g_status.c_str(), fSmall, (float)W / 2, (float)(668 + slideY), T().accent1);
    } else if (g_chat_view && g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
        const ChatItem& c = g_chats[g_selected_chat];
        std::wstring wn = to_ws(c.name);
        std::wstring wp = to_ws(c.filePath);
        std::wstring wd = to_ws(c.desc);
        std::wstring wi = to_ws(c.imagePath);
        std::wstring wu = to_ws(c.url);

        int cw = 760, ch = 460;
        int cx = W / 2 - cw / 2, cy = 150 + slideY;
        panel_card(g, Rect(cx, cy, cw, ch), 16, true);

        txt_center(g, wn.c_str(), fTitle, (float)W / 2, (float)(88 + slideY), textMain);
        txt_center(g, L"Описание и запуск", fSub, (float)W / 2, (float)(124 + slideY), textDim);

        int tx = cx + 30;
        txt(g, L"NAME", fLabel, (float)tx, (float)(cy + 24), textDim);
        txt(g, wn.c_str(), fBtn, (float)tx, (float)(cy + 44), T().accent1);

        txt(g, L"PATH", fLabel, (float)tx, (float)(cy + 82), textDim);
        txt(g, wp.c_str(), fSmall, (float)tx, (float)(cy + 102), textMain);

        txt(g, L"DOWNLOAD URL", fLabel, (float)tx, (float)(cy + 132), textDim);
        txt(g, wu.empty() ? L"нет ссылки" : wu.c_str(), fSmall, (float)tx, (float)(cy + 152), textMain);

        rrect(g, Rect(tx, cy + 184, 340, 1), 1, Color(45, 255, 255, 255));

        txt(g, L"DESCRIPTION", fLabel, (float)tx, (float)(cy + 200), textDim);
        txt(g, wd.empty() ? L"Описание не указано" : wd.c_str(), fSub, (float)tx, (float)(cy + 220), textMain);

        int imgX = cx + cw - 350, imgY = cy + 40, imgW = 320, imgH = 290;
        rrect(g, Rect(imgX, imgY, imgW, imgH), 12, Color(28, 255, 255, 255));
        outline(g, Rect(imgX, imgY, imgW, imgH), 12, Color(60, 255, 255, 255), 1.0f);

        if (!wi.empty()) {
            Gdiplus::Image img(wi.c_str());
            if (img.GetLastStatus() == Gdiplus::Ok) {
                Gdiplus::Rect r(imgX + 6, imgY + 6, imgW - 12, imgH - 12);
                g.DrawImage(&img, r);
            } else {
                txt_center(g, L"скрин не найден", fSmall,
                    (float)(imgX + imgW / 2), (float)(imgY + imgH / 2 - 8), textDim);
            }
        } else {
            txt_center(g, L"нет скрина", fSmall,
                (float)(imgX + imgW / 2), (float)(imgY + imgH / 2 - 8), textDim);
        }

        Rect lb(cx + 30, cy + ch - 64, 260, 44);
        glow_button(g, lb, 10, T().launchA, T().launchB, hit(g_mx, g_my, lb) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"LAUNCH FOR CS2", fBtn, (float)(lb.X + lb.Width / 2), (float)(lb.Y + 12), Color(255, 255, 255, 255));

        Rect bb(cx + cw - 190, cy + ch - 64, 160, 44);
        rrect(g, bb, 10, Color(255, 38, 40, 54));
        outline(g, bb, 10, Color(120, 255, 255, 255), 1.0f);
        txt_center(g, L"BACK", fBtn, (float)(bb.X + bb.Width / 2), (float)(bb.Y + 12), textMain);

        txt_center(g, g_status.c_str(), fSmall, (float)W / 2, (float)(cy + ch + 18), T().accent1);
    } else {
        Rect pill(W / 2 - 105, 92 + slideY, 210, 24);
        rrect(g, pill, 12, Color(60, 30, 34, 48));
        outline(g, pill, 12, Color(60, 255, 255, 255), 1.0f);
        rrect(g, Rect(pill.X + 10, pill.Y + 8, 8, 8), 4, T().success);
        txt(g, L"СОСТОЯНИЕ КЛИЕНТА: ГОТОВ", fTiny, (float)(pill.X + 24), (float)(pill.Y + 7), textMain);

        txt_center(g, L"Dashboard", fTitle, (float)W / 2, (float)(124 + slideY), textMain);
        txt_center(g, L"Ваше рабочее пространство", fSub, (float)W / 2, (float)(158 + slideY), textDim);

        const int dotY = 184 + slideY;
        const int dotGap = 18;
        static const int dots[4][3] = {
            {240, 78, 92}, {90, 200, 255}, {200, 120, 255}, {120, 255, 180}
        };
        int startDotX = W / 2 - 3 * dotGap / 2;
        for (int i = 0; i < 4; ++i) {
            SolidBrush b(Color(255, dots[i][0], dots[i][1], dots[i][2]));
            g.FillEllipse(&b, (float)(startDotX + i * dotGap - 4), (float)(dotY - 4), 8.0f, 8.0f);
        }

        int leftX = 40, leftY = 220 + slideY, leftW = 260, leftH = 380;
        panel_card(g, Rect(leftX, leftY, leftW, leftH), 14);

        txt(g, L"COMMUNITY", fLabel, (float)(leftX + 18), (float)(leftY + 16), textDim);
        Rect cnt(leftX + leftW - 82, leftY + 12, 66, 18);
        rrect(g, cnt, 6, Color(50, 255, 255, 255));
        std::wstring cntTxt = std::to_wstring(g_chats.size()) + L" активных";
        txt_center(g, cntTxt.c_str(), fTiny, (float)(cnt.X + 33), (float)(cnt.Y + 5), textDim);

        Rect srch(leftX + 14, leftY + 40, leftW - 28, 30);
        rrect(g, srch, 8, Color(30, 255, 255, 255));
        outline(g, srch, 8, Color(50, 255, 255, 255), 1.0f);
        txt(g, L"Поиск по читам...", fTiny, (float)(srch.X + 10), (float)(srch.Y + 9), textDim);

        if (g_chats.empty()) {
            Rect ic(leftX + leftW / 2 - 20, leftY + 130, 40, 40);
            rrect(g, ic, 10, Color(40, 255, 255, 255));
            txt_center(g, L"\u25c7", fBtn, (float)(leftX + leftW / 2), (float)(leftY + 140), textDim);
            txt_center(g, L"Нет доступных читов", fBtn, (float)(leftX + leftW / 2), (float)(leftY + 185), textMain);
            txt_center(g, L"Список пуст или идёт", fTiny, (float)(leftX + leftW / 2), (float)(leftY + 208), textDim);
            txt_center(g, L"синхронизация с сервером", fTiny, (float)(leftX + leftW / 2), (float)(leftY + 222), textDim);

            Rect ex(leftX + 34, leftY + 255, leftW - 68, 32);
            rrect(g, ex, 8, Color(36, 40, 54));
            outline(g, ex, 8, Color(70, 255, 255, 255), 1.0f);
            txt_center(g, L"Показать пример с читом", fTiny,
                (float)(ex.X + ex.Width / 2), (float)(ex.Y + 10), textMain);
        } else {
            for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
                int y = leftY + 80 + (int)i * 40;
                bool sel = ((int)i == g_selected_chat);
                Rect cr(leftX + 14, y, leftW - 28, 34);
                rrect(g, cr, 8, sel ? Color(120, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB())
                                     : Color(32, 255, 255, 255));
                if (sel) outline(g, cr, 8, T().accent1, 1.1f);
                std::wstring n = to_ws(g_chats[i].name);
                txt(g, n.c_str(), fSmall, (float)(cr.X + 12), (float)(cr.Y + 9), textMain);
            }
        }

        int rightX = leftX + leftW + 20;
        int rightW = W - rightX - 40;
        panel_card(g, Rect(rightX, leftY, rightW, leftH), 14);

        txt(g, L"WORKSPACE", fLabel, (float)(rightX + 18), (float)(leftY + 16), textDim);

        Rect modeAuto(860, 234, 70, 22);
        Rect modeMan (936, 234, 90, 22);
        bool autoSel = (g_inject_mode == InjectMode::Auto);
        bool manSel  = (g_inject_mode == InjectMode::ManualMap);
        rrect(g, modeAuto, 7, autoSel ? T().accent1 : Color(40 + (int)(60 * g_hover_mode_auto), 255, 255, 255));
        rrect(g, modeMan,  7, manSel  ? T().accent1 : Color(40 + (int)(60 * g_hover_mode_man), 255, 255, 255));
        outline(g, modeAuto, 7, Color(70, 255, 255, 255), 1.0f);
        outline(g, modeMan,  7, Color(70, 255, 255, 255), 1.0f);
        txt_center(g, L"AUTO",   fTiny, (float)(modeAuto.X + 35), (float)(modeAuto.Y + 6), autoSel ? Color(255,255,255,255) : textMain);
        txt_center(g, L"MANUAL", fTiny, (float)(modeMan.X  + 45), (float)(modeMan.Y  + 6), manSel  ? Color(255,255,255,255) : textMain);

        Rect stBadge(rightX + rightW - 120, leftY + 12, 104, 18);
        rrect(g, stBadge, 6, Color(50, 255, 255, 255));
        txt_center(g, L"Ожидание выбора", fTiny, (float)(stBadge.X + 52), (float)(stBadge.Y + 5), textDim);

        rrect(g, Rect(rightX + 18, leftY + 40, rightW - 36, 1), 1, Color(30, 255, 255, 255));

        Rect mon(rightX + rightW / 2 - 24, leftY + 78, 48, 48);
        rrect(g, mon, 12, Color(40, 60, 66, 86));
        outline(g, mon, 12, Color(80, 255, 255, 255), 1.0f);
        txt_center(g, L"\u25a1", fBtn, (float)(rightX + rightW / 2), (float)(leftY + 90), textMain);

        txt_center(g, L"Выберите чит слева", fBtn, (float)(rightX + rightW / 2), (float)(leftY + 140), textMain);
        txt_center(g, L"Чтобы открыть карточку, настроить конфигурацию и", fTiny,
            (float)(rightX + rightW / 2), (float)(leftY + 164), textDim);
        txt_center(g, L"запустить инжектор вместе с CS2.", fTiny,
            (float)(rightX + rightW / 2), (float)(leftY + 178), textDim);

        int cardY = leftY + 220;
        int cardW = (rightW - 36 - 24) / 3;
        const wchar_t* cardTitles[3] = { L"Процесс CS2", L"Инжектор", L"Защита" };
        const wchar_t* cardValues[3] = { L"Найдена", L"Готов", L"Undetected" };
        for (int i = 0; i < 3; ++i) {
            int cx2 = rightX + 18 + i * (cardW + 12);
            Rect c(cx2, cardY, cardW, 54);
            rrect(g, c, 9, Color(30, 255, 255, 255));
            outline(g, c, 9, Color(40, 255, 255, 255), 1.0f);
            rrect(g, Rect(c.X + 10, c.Y + 17, 16, 16), 8, Color(50, T().success.GetR(), T().success.GetG(), T().success.GetB()));
            txt(g, cardTitles[i], fTiny, (float)(c.X + 34), (float)(c.Y + 10), textDim);
            txt(g, cardValues[i], fSmall, (float)(c.X + 34), (float)(c.Y + 26), textMain);
        }

        Rect log(rightX + 18, leftY + leftH - 46, rightW - 36, 30);
        rrect(g, log, 8, Color(40, 50, 26, 34));
        outline(g, log, 8, Color(80, 190, 70, 80), 1.0f);
        std::wstring logTxt = L"✓ " + g_status;
        txt(g, logTxt.c_str(), fTiny, (float)(log.X + 12), (float)(log.Y + 10), Color(255, 235, 120, 130));
        txt_right(g, L"23:14:08", fTiny, (float)(log.X + log.Width - 12), (float)(log.Y + 10), textDim);

        if (g_inject_phase > 0) {
            int ovX = rightX + rightW / 2 - 220;
            int ovY = leftY + 190;
            Rect ov(ovX, ovY, 440, 90);
            rrect(g, ov, 14, Color(210, 10, 12, 20));
            outline(g, ov, 14, Color(120, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()), 1.4f);

            std::wstring phaseTxt = L"";
            if (g_inject_phase == 1) phaseTxt = L"скачивание cheat.dll...";
            else if (g_inject_phase == 2) phaseTxt = (g_inject_mode == InjectMode::ManualMap) ? L"manual map..." : L"инжект...";
            else if (g_inject_phase == 3) phaseTxt = L"инжект выполнен";
            else if (g_inject_phase == 4) phaseTxt = L"ошибка инжекта";
            txt_center(g, phaseTxt.c_str(), fBtn, (float)(ovX + 220), (float)(ovY + 14), textMain);

            Rect bar(ovX + 30, ovY + 42, 380, 14);
            rrect(g, bar, 7, Color(60, 255, 255, 255));
            int fillW = (int)(bar.Width * std::max(0.0f, std::min(1.0f, g_inject_progress.load())));
            if (fillW > 2) {
                rrect(g, Rect(bar.X, bar.Y, fillW, bar.Height), 7,
                    g_inject_phase == 4 ? Color(255, 240, 78, 92) : T().accent1);
            }
            int pct = (int)(g_inject_progress.load() * 100.0f);
            txt_center(g, (std::to_wstring(pct) + L"%").c_str(), fTiny,
                (float)(ovX + 220), (float)(ovY + 64), textDim);
        }

        SolidBrush foot(T().headerBg);
        g.FillRectangle(&foot, 0, H - 74, W, 74);
        Pen fdiv(Color(40, 255, 255, 255), 1.0f);
        g.DrawLine(&fdiv, 0.0f, (float)(H - 74), (float)W, (float)(H - 74));

        txt(g, L"Задержка: 14 ms", fTiny, 40.0f, (float)(H - 46), textDim);
        txt(g, L"Хоткей меню:", fTiny, 160.0f, (float)(H - 46), textDim);
        Rect ins(232, H - 52, 58, 18);
        rrect(g, ins, 5, Color(60, 255, 255, 255));
        txt_center(g, L"INSERT", fTiny, (float)(ins.X + 29), (float)(ins.Y + 5), textMain);

        txt(g, L"Быстрый запуск:", fTiny, 304.0f, (float)(H - 46), textDim);
        Rect f5(394, H - 52, 34, 18);
        rrect(g, f5, 5, Color(60, 255, 255, 255));
        txt_center(g, L"F5", fTiny, (float)(f5.X + 17), (float)(f5.Y + 5), textMain);

        Rect lb(W - 260, H - 58, 220, 42);
        g_hover_launch = hit(g_mx, g_my, lb) ? 1.0f : 0.0f;
        glow_button(g, lb, 12, T().launchA, T().launchB, g_hover_launch, T().accentGlow);
        txt_center(g, L"LAUNCH FOR CS2", fBtn, (float)(lb.X + lb.Width / 2), (float)(lb.Y + 14), Color(255, 255, 255, 255));

        if (is_admin_user()) {
            Rect ap(W - 480, H - 58, 200, 42);
            g_hover_admin = hit(g_mx, g_my, ap) ? 1.0f : 0.0f;
            glow_button(g, ap, 12, T().adminA, T().adminB, g_hover_admin, T().adminA);
            txt_center(g, L"ADMIN PANEL", fBtn, (float)(ap.X + ap.Width / 2), (float)(ap.Y + 14), Color(255, 255, 250, 235));
        }
    }

    Graphics out(hdc);
    out.DrawImage(g_frame_buffer, 0, 0);
}

void UI::on_click(int x, int y) {
    using namespace Gdiplus;
    if (hit_theme(x, y)) { g_click_pulse = 1.0f; g_theme_panel = !g_theme_panel; return; }
    if (hit_yt(x, y)) { g_click_pulse = 1.0f; open_url(YT_URL); return; }
    if (hit_vk(x, y)) { g_click_pulse = 1.0f; open_url(VK_URL); return; }
    if (g_logged && hit_logout(x, y)) { g_click_pulse = 1.0f; logout(); InvalidateRect(g_hwnd, nullptr, FALSE); return; }
    if (hit_close(x, y)) { g_click_pulse = 1.0f; DestroyWindow(g_hwnd); return; }

    if (g_theme_panel) {
        int cw = 520, ch = 340;
        int cx = 1100 / 2 - cw / 2, cy = 150;
        for (int i = 0; i < 3; i++) {
            Rect row(cx + 30, cy + 26 + i * 84, cw - 60, 66);
            if (hit(x, y, row)) {
                g_click_pulse = 1.0f;
                g_prev_theme = g_theme;
                g_theme = i;
                g_theme_blend = 0.0f;
                save_theme();
                g_theme_panel = false;
                g_bg_last_theme = -1;
                InvalidateRect(g_hwnd, nullptr, FALSE);
                return;
            }
        }
        if (x >= 480 && x <= 620 && y >= 610 && y <= 650) {
            g_click_pulse = 1.0f;
            g_theme_panel = false;
        }
        return;
    }

    if (!g_logged) {
        int cw = 340, ch = g_reg ? 470 : 370;
        int cx = 1100 / 2 - cw / 2, cy = g_reg ? 148 : 180;
        int fx = cx + 30, fw = cw - 60;

        if (x >= fx && x <= fx + fw && y >= cy + 80 && y <= cy + 122) g_field = 0;
        else if (g_reg && x >= fx && x <= fx + fw && y >= cy + 158 && y <= cy + 200) g_field = 1;
        else if ((g_reg && x >= fx && x <= fx + fw && y >= cy + 236 && y <= cy + 278) ||
                 (!g_reg && x >= fx && x <= fx + fw && y >= cy + 158 && y <= cy + 200)) g_field = 2;

        int btnY = cy + ch - 104;
        if (x >= fx && x <= fx + fw && y >= btnY && y <= btnY + 42) {
            g_click_pulse = 1.0f;
            g_acc = g_reg ? Auth::register_account(g_user, g_email, g_pass)
                          : Auth::login(g_user, g_pass);
            if (g_acc.valid) {
                g_logged = true;
                g_chats = Auth::get_chats();
                g_status = std::wstring(L"успешно. добро пожаловать, ") + to_ws(g_acc.username);
            } else {
                g_status = g_reg
                    ? std::wstring(L"такой пользователь уже есть или пусто")
                    : std::wstring(L"неверный логин или пароль");
            }
        }
        else if (x >= cx && x <= cx + cw && y >= cy + ch - 58 && y <= cy + ch - 18) {
            g_click_pulse = 1.0f;
            g_reg = !g_reg;
            g_field = 0;
            g_status = g_reg
                ? std::wstring(L"режим регистрации")
                : std::wstring(L"режим входа");
        }
    } else if (g_admin_panel && is_admin_user()) {
        int totalW = 900, leftW = 300, rightW = 580, gap = 20;
        int startX = (1100 - totalW) / 2;
        int topY = 120;

        if (x >= 480 && x <= 620 && y >= 610 && y <= 650) {
            g_click_pulse = 1.0f;
            g_admin_panel = false;
        }
        else {
            int rx = startX + leftW + gap;
            int rfx = rx + 20, rfw = rightW - 40;

            for (size_t i = 0; i < g_chats.size() && i < 10; i++) {
                int ly = topY + 394 + (int)i * 22;
                if (x >= rfx + rfw - 52 && x <= rfx + rfw - 4 &&
                    y >= ly - 2 && y <= ly + 16) {
                    g_click_pulse = 1.0f;
                    if (Auth::remove_chat(g_chats[i].name)) {
                        g_chats = Auth::get_chats();
                        if (g_selected_chat >= (int)g_chats.size()) g_selected_chat = -1;
                        g_status = std::wstring(L"чит удалён");
                    } else {
                        g_status = std::wstring(L"не удалось удалить");
                    }
                    InvalidateRect(g_hwnd, nullptr, FALSE);
                    return;
                }
            }

            if (x >= rfx + rfw - 92 && x <= rfx + rfw &&
                y >= topY + 112 && y <= topY + 142) {
                g_click_pulse = 1.0f;
                std::wstring picked = browse_file(
                    L"DLL Files (*.dll)\0*.dll\0All Files (*.*)\0*.*\0",
                    L"Выбери DLL");
                if (!picked.empty()) g_chat_path_input = ws_to_utf8(picked);
                InvalidateRect(g_hwnd, nullptr, FALSE);
                return;
            }

            if (x >= rfx + rfw - 92 && x <= rfx + rfw &&
                y >= topY + 274 && y <= topY + 304) {
                g_click_pulse = 1.0f;
                std::wstring picked = browse_file(
                    L"Images (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0All Files (*.*)\0*.*\0",
                    L"Выбери скриншот");
                if (!picked.empty()) g_chat_img_input = ws_to_utf8(picked);
                InvalidateRect(g_hwnd, nullptr, FALSE);
                return;
            }

            if (x >= rfx && x <= rfx + rfw) {
                if (y >= topY + 58 && y <= topY + 88) g_admin_field = 1;
                else if (y >= topY + 112 && y <= topY + 142) g_admin_field = 2;
                else if (y >= topY + 166 && y <= topY + 196) g_admin_field = 5;
                else if (y >= topY + 220 && y <= topY + 252) g_admin_field = 3;
                else if (y >= topY + 274 && y <= topY + 304) g_admin_field = 4;
                else if (y >= topY + 316 && y <= topY + 352) {
                    g_click_pulse = 1.0f;
                    std::string savedPath = g_chat_path_input;

                    if (savedPath.empty() && !g_chat_url_input.empty()) {
                        std::wstring outPath;
                        g_status = std::wstring(L"скачиваю cheat.dll...");
                        InvalidateRect(g_hwnd, nullptr, FALSE);
                        if (fetch_cheat_now(g_chat_url_input, outPath)) {
                            savedPath = ws_to_utf8(outPath);
                            g_chat_path_input = savedPath;
                        } else {
                            g_status = std::wstring(L"ошибка скачивания");
                        }
                    }

                    if (Auth::add_chat(g_chat_name_input, savedPath, g_chat_desc_input,
                                       g_chat_img_input, g_chat_url_input)) {
                        g_chats = Auth::get_chats();
                        g_status = std::wstring(L"чит добавлен");
                    } else {
                        g_status = std::wstring(L"заполни название и ссылку/путь");
                    }
                }
            }
        }
    } else if (g_chat_view && g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
        int cw = 760, ch = 460;
        int cx = 1100 / 2 - cw / 2, cy = 150;
        if (x >= cx + 30 && x <= cx + 290 && y >= cy + ch - 64 && y <= cy + ch - 20) {
            g_click_pulse = 1.0f;
            const ChatItem& c = g_chats[g_selected_chat];
            std::wstring dll = to_ws(c.filePath);
            std::wstring url = to_ws(c.url);
            std::wstring name = to_ws(c.name);
            inject_async(dll, url, name);
        } else if (x >= cx + cw - 190 && x <= cx + cw - 30 && y >= cy + ch - 64 && y <= cy + ch - 20) {
            g_click_pulse = 1.0f;
            g_chat_view = false;
        }
    } else {
        int leftX = 40, leftY = 220, leftW = 260, leftH = 380;
        if (x >= leftX && x <= leftX + leftW && y >= leftY + 80 && y <= leftY + leftH - 80) {
            int idx = (y - (leftY + 80)) / 40;
            if (idx >= 0 && idx < (int)g_chats.size()) {
                g_click_pulse = 1.0f;
                g_selected_chat = idx;
                g_chat_view = true;
            }
        }

        if (x >= 860 && x <= 930 && y >= 234 && y <= 256) {
            g_inject_mode = InjectMode::Auto;
            g_click_pulse = 1.0f;
        }
        if (x >= 936 && x <= 1026 && y >= 234 && y <= 256) {
            g_inject_mode = InjectMode::ManualMap;
            g_click_pulse = 1.0f;
        }

        if (x >= 840 && x <= 1060 && y >= 642 && y <= 684) {
            g_click_pulse = 1.0f;
            if (g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
                const ChatItem& c = g_chats[g_selected_chat];
                std::wstring dll = to_ws(c.filePath);
                std::wstring url = to_ws(c.url);
                std::wstring name = to_ws(c.name);
                inject_async(dll, url, name);
            } else {
                g_status = std::wstring(L"выбери чит слева");
            }
        }

        if (x >= 620 && x <= 820 && y >= 642 && y <= 684 && is_admin_user()) {
            g_click_pulse = 1.0f;
            g_admin_panel = true;
            g_admin_field = -1;
            g_status.clear();
            Auth::refresh_users(false);
            Auth::refresh_chats(false);
        }
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void append_to_field(std::string& target, const std::wstring& text) {
    std::string utf8 = ws_to_utf8(text);
    if (target.size() + utf8.size() > 1000) {
        size_t room = 1000 > target.size() ? 1000 - target.size() : 0;
        utf8.resize(room);
    }
    target += utf8;
}

static std::string* current_field() {
    if (!g_logged) {
        if (g_field == 0) return &g_user;
        if (g_field == 1) return &g_email;
        if (g_field == 2) return &g_pass;
    } else if (g_admin_panel) {
        if (g_admin_field == 1) return &g_chat_name_input;
        if (g_admin_field == 2) return &g_chat_path_input;
        if (g_admin_field == 3) return &g_chat_desc_input;
        if (g_admin_field == 4) return &g_chat_img_input;
        if (g_admin_field == 5) return &g_chat_url_input;
    }
    return nullptr;
}

LRESULT CALLBACK UI::wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCCALCSIZE:
        return 0;

    case WM_CREATE:
        g_hwnd = hwnd;
        load_theme();
        SetTimer(hwnd, 1, 16, nullptr);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_TIMER:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_MOUSEMOVE:
        g_mx = GET_X_LPARAM(lParam);
        g_my = GET_Y_LPARAM(lParam);
        return 0;

    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lParam);
        int y = GET_Y_LPARAM(lParam);
        if (y < 76 && x < 700) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        UI::on_click(x, y);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        UI::render(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CHAR: {
        wchar_t ch = (wchar_t)wParam;
        std::string* f = current_field();
        if (f && ch >= 32) {
            std::wstring s(1, ch);
            append_to_field(*f, s);
        }
        return 0;
    }

    case WM_KEYDOWN: {
        std::string* f = current_field();
        if (f && wParam == VK_BACK && !f->empty()) {
            if ((*f)[f->size() - 1] & 0x80) {
                while (!f->empty() && ((*f)[f->size() - 1] & 0xC0) == 0x80) f->pop_back();
            }
            if (!f->empty()) f->pop_back();
        }
        return 0;
    }

    case WM_APP + 1:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int UI::run(HINSTANCE hInst, int nCmdShow) {
    Gdiplus::GdiplusStartupInput gsi;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &gsi, nullptr);

    WNDCLASSW wc{};
    wc.lpfnWndProc = UI::wnd_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"TheWall2UI";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)CreateSolidBrush(RGB(10, 11, 16));
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, L"TheWall2UI", L"The Wall 2.0",
        WS_POPUP,
        CW_USEDEFAULT, CW_USEDEFAULT,
        1100, 700,
        nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 0;

    g_hwnd = hwnd;
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    Gdiplus::GdiplusShutdown(token);
    return (int)msg.wParam;
}
