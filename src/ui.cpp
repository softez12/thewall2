#include "ui.hpp"
#include "injector.hpp"
#include "crypto.hpp"
#include "json.hpp"

#include <windows.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <mciapi.h>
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
static float g_snowX[40], g_snowY[40], g_snowV[40], g_snowR[40];
static std::wstring g_click_sound;
static std::wstring g_bg_path;

static float g_anim_alpha = 0.0f;
static float g_hover_yt = 0.0f, g_hover_vk = 0.0f, g_hover_logout = 0.0f, g_hover_close = 0.0f, g_hover_theme = 0.0f;
static float g_panel_anim = 0.0f;
static int g_last_screen = -1;

static Gdiplus::Bitmap* g_bg_cache = nullptr;
static int g_bg_cache_w = 0, g_bg_cache_h = 0;
static Gdiplus::Bitmap* g_frame_buffer = nullptr;

static std::atomic<bool> g_inject_busy{ false };
static std::mutex g_status_mutex;
static std::wstring g_pending_status;

static const wchar_t* YT_URL = L"https://youtube.com/";
static const wchar_t* VK_URL = L"https://vk.com/";
static const wchar_t* ADMIN_NAME = L"ShowYT";

// === темы ===
enum ThemeId { THEME_RED = 0, THEME_BLUE = 1, THEME_WINTER = 2, THEME_PURPLE = 3 };
static int g_theme = THEME_RED;

struct Theme {
    const wchar_t* name;
    Gdiplus::Color accent1;
    Gdiplus::Color accent2;
    Gdiplus::Color accentGlow;
    Gdiplus::Color bgTop;
    Gdiplus::Color bgBottom;
    Gdiplus::Color spot1;
    Gdiplus::Color spot2;
    bool light;
    Gdiplus::Color textMain;
    Gdiplus::Color textDim;
    Gdiplus::Color panelTint;
};

static const Theme THEMES[4] = {
    {
        L"\u043a\u0440\u0430\u0441\u043d\u0430\u044f \u0442\u0435\u043c\u0430",
        Gdiplus::Color(255, 235, 75, 88),
        Gdiplus::Color(255, 165, 40, 55),
        Gdiplus::Color(255, 230, 70, 85),
        Gdiplus::Color(255, 10, 14, 30),
        Gdiplus::Color(255, 28, 12, 26),
        Gdiplus::Color(90, 60, 110, 230),
        Gdiplus::Color(95, 230, 60, 85),
        false,
        Gdiplus::Color(255, 245, 246, 252),
        Gdiplus::Color(255, 185, 190, 208),
        Gdiplus::Color(0, 0, 0, 0)
    },
    {
        L"\u0441\u0438\u043d\u044f\u044f \u0442\u0435\u043c\u0430",
        Gdiplus::Color(255, 70, 170, 255),
        Gdiplus::Color(255, 25, 90, 190),
        Gdiplus::Color(255, 80, 160, 255),
        Gdiplus::Color(255, 7, 18, 38),
        Gdiplus::Color(255, 6, 12, 26),
        Gdiplus::Color(100, 40, 120, 230),
        Gdiplus::Color(95, 30, 110, 200),
        false,
        Gdiplus::Color(255, 245, 248, 255),
        Gdiplus::Color(255, 185, 195, 215),
        Gdiplus::Color(0, 0, 0, 0)
    },
    {
        L"\u0437\u0438\u043c\u043d\u044f\u044f \u0442\u0435\u043c\u0430",
        Gdiplus::Color(255, 160, 120, 255),
        Gdiplus::Color(255, 110, 80, 220),
        Gdiplus::Color(255, 170, 130, 255),
        Gdiplus::Color(255, 120, 140, 190),
        Gdiplus::Color(255, 190, 195, 215),
        Gdiplus::Color(110, 180, 200, 255),
        Gdiplus::Color(90, 150, 140, 220),
        true,
        Gdiplus::Color(255, 250, 250, 255),
        Gdiplus::Color(255, 220, 225, 240),
        Gdiplus::Color(60, 120, 140, 200)
    },
    {
        L"\u0444\u0438\u043e\u043b\u0435\u0442\u043e\u0432\u0430\u044f \u0442\u0435\u043c\u0430",
        Gdiplus::Color(255, 150, 70, 255),
        Gdiplus::Color(255, 95, 40, 180),
        Gdiplus::Color(255, 160, 80, 255),
        Gdiplus::Color(255, 20, 10, 35),
        Gdiplus::Color(255, 12, 6, 24),
        Gdiplus::Color(100, 110, 50, 200),
        Gdiplus::Color(95, 80, 30, 160),
        false,
        Gdiplus::Color(255, 245, 240, 255),
        Gdiplus::Color(255, 190, 175, 220),
        Gdiplus::Color(0, 0, 0, 0)
    }
};

static Theme& T() { return const_cast<Theme&>(THEMES[g_theme]); }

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
    if (v >= 0 && v < 4) g_theme = v;
}

static void save_theme() {
    std::ofstream f(theme_path(), std::ios::trunc);
    f << g_theme;
}

static bool is_audio_ext(const std::wstring& p) {
    if (p.size() < 4) return false;
    size_t dot = p.find_last_of(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring e = p.substr(dot + 1);
    for (auto& c : e) c = (wchar_t)towlower(c);
    return e == L"mp3" || e == L"wav" || e == L"ogg" || e == L"m4a" ||
           e == L"wma" || e == L"aac" || e == L"flac";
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

static std::wstring find_audio_in_dir(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring best;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring name = fd.cFileName;
        if (is_audio_ext(name)) { best = dir + L"\\" + name; break; }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return best;
}

static std::wstring find_click_sound() {
    std::wstring dir = exe_dir();
    std::vector<std::wstring> dirs = {
        dir + L"\\resources", dir, L"resources", L"..\\resources", L"..\\..\\resources"
    };
    for (auto& d : dirs) {
        std::wstring found = find_audio_in_dir(d);
        if (!found.empty()) return found;
    }
    return L"";
}

static std::wstring find_bg() {
    std::wstring dir = exe_dir();
    std::vector<std::wstring> cands = {
        dir + L"\\resources\\bg.png",
        dir + L"\\bg.png",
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

static void click() {
    if (g_click_sound.empty()) g_click_sound = find_click_sound();
    if (!g_click_sound.empty()) {
        std::wstring ext = g_click_sound.substr(g_click_sound.find_last_of(L'.') + 1);
        for (auto& c : ext) c = (wchar_t)towlower(c);
        if (ext == L"wav") {
            PlaySoundW(g_click_sound.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
            return;
        }
        std::thread([] {
            std::wstring mci = L"open \"" + g_click_sound + L"\" type mpegvideo alias click";
            if (mciSendStringW(mci.c_str(), nullptr, 0, nullptr) == 0) {
                mciSendStringW(L"play click from 0", nullptr, 0, nullptr);
                mciSendStringW(L"close click", nullptr, 0, nullptr);
            }
        }).detach();
        return;
    }
    PlaySoundW(L"Windows Ding", nullptr, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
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

static void init_snow() {
    for (int i = 0; i < 40; i++) {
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
    if (T().light) {
        LinearGradientBrush body(
            PointF((float)r.X, (float)r.Y),
            PointF((float)r.X, (float)(r.Y + r.Height)),
            Color(hi ? 200 : 170, 110, 90, 170),
            Color(hi ? 180 : 150, 70, 60, 130));
        GraphicsPath p;
        rrect_path(p, r, rad);
        g.FillPath(&body, &p);
    } else {
        LinearGradientBrush body(
            PointF((float)r.X, (float)r.Y),
            PointF((float)r.X, (float)(r.Y + r.Height)),
            Color(hi ? 130 : 110, 34, 34, 52),
            Color(hi ? 105 : 85, 16, 16, 26));
        GraphicsPath p;
        rrect_path(p, r, rad);
        g.FillPath(&body, &p);
    }
    LinearGradientBrush top(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + 70)),
        Color(30, 255, 255, 255),
        Color(0, 255, 255, 255));
    GraphicsPath tp;
    int d = rad * 2;
    tp.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    tp.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    tp.AddLine(r.X + r.Width, r.Y + 50, r.X, r.Y + 50);
    tp.CloseFigure();
    g.FillPath(&top, &tp);
    outline(g, r, rad, Color(hi ? 110 : 70, 255, 255, 255), 1.2f);
    outline(g, Rect(r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2), rad,
        Color(35, 255, 255, 255), 1.0f);
}

static void glow_button(Gdiplus::Graphics& g, Gdiplus::Rect r, int rad,
                        Gdiplus::Color c1, Gdiplus::Color c2, float hover, Gdiplus::Color glow) {
    using namespace Gdiplus;
    if (hover > 0.01f) {
        for (int i = 10; i >= 1; --i) {
            int a = (int)((3 + (10 - i) * 2) * hover);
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
    LinearGradientBrush hl(
        PointF((float)r.X, (float)r.Y),
        PointF((float)r.X, (float)(r.Y + r.Height / 2)),
        Color((BYTE)(50 + 30 * hover), 255, 255, 255), Color(0, 255, 255, 255));
    g.FillPath(&hl, &p);
    Pen pen(Color((BYTE)(170 + 60 * hover), 255, 255, 255), 1.2f);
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
    g_status = L"\u0432\u044b \u0432\u044b\u0448\u043b\u0438 \u0438\u0437 \u0430\u043a\u043a\u0430\u0443\u043d\u0442\u0430";
}

static bool hit_yt(int x, int y)     { return x >= 722 && x <= 762 && y >= 12 && y <= 46; }
static bool hit_vk(int x, int y)     { return x >= 768 && x <= 808 && y >= 12 && y <= 46; }
static bool hit_theme(int x, int y)  { return x >= 814 && x <= 846 && y >= 12 && y <= 46; }
static bool hit_logout(int x, int y) { return x >= 852 && x <= 930 && y >= 12 && y <= 46; }
static bool hit_close(int x, int y)  { return x >= 940 && x <= 986 && y >= 12 && y <= 46; }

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
    std::thread([dllRaw, url] {
        std::wstring dll = resolve_dll_path(dllRaw);

        if (!url.empty()) {
            std::wstring target = cheat_dll_path();
            std::string err;
            {
                std::lock_guard<std::mutex> lk(g_status_mutex);
                g_pending_status = std::wstring(L"\u0441\u043a\u0430\u0447\u0438\u0432\u0430\u044e cheat.dll...");
            }
            if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
            if (!download_file(url, target, err)) {
                std::lock_guard<std::mutex> lk(g_status_mutex);
                g_pending_status = std::wstring(L"\u043e\u0448\u0438\u0431\u043a\u0430 \u0437\u0430\u0433\u0440\u0443\u0437\u043a\u0438: ") + to_ws(err);
                g_inject_busy.store(false);
                if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
                return;
            }
            dll = target;
        }

        DWORD attr = GetFileAttributesW(dll.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            std::lock_guard<std::mutex> lk(g_status_mutex);
            g_pending_status = std::wstring(L"\u043e\u0448\u0438\u0431\u043a\u0430: \u0444\u0430\u0439\u043b DLL \u043d\u0435 \u043d\u0430\u0439\u0434\u0435\u043d: ") + dll;
            g_inject_busy.store(false);
            if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
            return;
        }

        InjectResult r = Injector::inject(L"cs2.exe", dll);
        std::wstring msg;
        if (r.ok) msg = std::wstring(L"\u0438\u043d\u0436\u0435\u043a\u0442 \u0432\u044b\u043f\u043e\u043b\u043d\u0435\u043d");
        else msg = std::wstring(L"\u043e\u0448\u0438\u0431\u043a\u0430: ") + to_ws(r.error);
        {
            std::lock_guard<std::mutex> lk(g_status_mutex);
            g_pending_status = msg;
        }
        g_inject_busy.store(false);
        if (g_hwnd) PostMessageW(g_hwnd, WM_APP + 1, 0, 0);
    }).detach();
}

static void build_bg_cache(int W, int H) {
    using namespace Gdiplus;
    static int last_theme = -1;
    if (g_bg_cache && g_bg_cache_w == W && g_bg_cache_h == H && last_theme == g_theme) return;
    if (g_bg_cache) { delete g_bg_cache; g_bg_cache = nullptr; }

    g_bg_cache = new Bitmap(W, H, PixelFormat32bppPARGB);
    Graphics g(g_bg_cache);
    g.SetSmoothingMode(SmoothingModeAntiAlias);

    if (T().light) {
        LinearGradientBrush bg(PointF(0.0f, 0.0f), PointF(0.0f, (float)H),
            T().bgTop, T().bgBottom);
        g.FillRectangle(&bg, 0, 0, W, H);

        // горы как на зимней теме
        SolidBrush mountain(Color(140, 200, 205, 235));
        PointF m1[] = { PointF(0, 700), PointF(0, 560), PointF(120, 380), PointF(240, 560), PointF(320, 700) };
        g.FillPolygon(&mountain, m1, 5);
        PointF m2[] = { PointF(200, 700), PointF(330, 440), PointF(430, 560), PointF(500, 700) };
        g.FillPolygon(&mountain, m2, 4);
        PointF m3[] = { PointF(580, 700), PointF(760, 370), PointF(880, 560), PointF(960, 700) };
        g.FillPolygon(&mountain, m3, 4);

        SolidBrush ground(Color(150, 220, 225, 245));
        g.FillRectangle(&ground, 0, 620, W, 80);
    } else {
        bool drew = false;
        if (!g_bg_path.empty()) {
            Image img(g_bg_path.c_str());
            if (img.GetLastStatus() == Ok) {
                g.DrawImage(&img, 0, 0, W, H);
                drew = true;
            }
        }
        if (!drew) {
            LinearGradientBrush bg(PointF(0.0f, 0.0f), PointF((float)W, (float)H),
                T().bgTop, T().bgBottom);
            g.FillRectangle(&bg, 0, 0, W, H);
        }
        SolidBrush haze(g_theme == THEME_BLUE ? Color(95, 4, 12, 28) :
                        g_theme == THEME_PURPLE ? Color(90, 8, 4, 18) :
                        Color(85, 8, 10, 22));
        g.FillRectangle(&haze, 0, 0, W, H);

        GraphicsPath bp;
        bp.AddEllipse(40, 20, 400, 340);
        PathGradientBrush pg(&bp);
        pg.SetCenterPoint(PointF(240.0f, 190.0f));
        pg.SetCenterColor(T().spot1);
        Color surround[] = { Color(0, T().spot1.GetR(), T().spot1.GetG(), T().spot1.GetB()) };
        int cnt = 1;
        pg.SetSurroundColors(surround, &cnt);
        g.FillPath(&pg, &bp);

        GraphicsPath rp;
        rp.AddEllipse(660, 360, 340, 320);
        PathGradientBrush pg2(&rp);
        pg2.SetCenterPoint(PointF(830.0f, 520.0f));
        pg2.SetCenterColor(T().spot2);
        Color surround2[] = { Color(0, T().spot2.GetR(), T().spot2.GetG(), T().spot2.GetB()) };
        int cnt2 = 1;
        pg2.SetSurroundColors(surround2, &cnt2);
        g.FillPath(&pg2, &rp);
    }

    g_bg_cache_w = W;
    g_bg_cache_h = H;
    last_theme = g_theme;
}

static void update_animations() {
    auto approach = [](float& v, float target, float step) {
        if (v < target) v = (v + step > target) ? target : v + step;
        else if (v > target) v = (v - step < target) ? target : v - step;
    };
    approach(g_anim_alpha, 1.0f, 0.07f);
    approach(g_hover_yt,     hit_yt(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_vk,     hit_vk(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_theme,  hit_theme(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_logout, (g_logged && hit_logout(g_mx, g_my)) ? 1.0f : 0.0f, 0.14f);
    approach(g_hover_close,  hit_close(g_mx, g_my) ? 1.0f : 0.0f, 0.14f);

    int screen = g_theme_panel ? 5 : (!g_logged ? 0 : (g_admin_panel ? 1 : (g_chat_view ? 2 : 3)));
    if (screen != g_last_screen) { g_panel_anim = 0.0f; g_last_screen = screen; }
    approach(g_panel_anim, 1.0f, 0.12f);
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

    const int W = 1000, H = 700;
    build_bg_cache(W, H);

    if (!g_frame_buffer || g_frame_buffer->GetWidth() != (UINT)W || g_frame_buffer->GetHeight() != (UINT)H) {
        if (g_frame_buffer) { delete g_frame_buffer; g_frame_buffer = nullptr; }
        g_frame_buffer = new Bitmap(W, H, PixelFormat32bppPARGB);
    }

    Graphics g(g_frame_buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    g.DrawImage(g_bg_cache, 0, 0, W, H);

    DWORD t = GetTickCount();
    for (int i = 0; i < 40; ++i) {
        g_snowY[i] += g_snowV[i] * 1.2f;
        g_snowX[i] += sinf((float)t / 2500.0f + i * 0.6f) * 0.25f;
        if (g_snowY[i] > H) { g_snowY[i] = -4; g_snowX[i] = (float)(rand() % W); }
        SolidBrush core(Color(90, 255, 255, 255));
        g.FillEllipse(&core, g_snowX[i], g_snowY[i], g_snowR[i] * 2, g_snowR[i] * 2);
    }

    SolidBrush header(Color(85, 18, 20, 32));
    g.FillRectangle(&header, 0, 0, W, 58);
    Pen divider(Color(45, 255, 255, 255), 1.0f);
    g.DrawLine(&divider, 0, 58, W, 58);

    FontFamily ff(L"Segoe UI");
    Font fBrand(&ff, 18, FontStyleBold, UnitPixel);
    Font fTitle(&ff, 30, FontStyleBold, UnitPixel);
    Font fSub(&ff, 13, FontStyleRegular, UnitPixel);
    Font fBtn(&ff, 14, FontStyleBold, UnitPixel);
    Font fSmall(&ff, 12, FontStyleRegular, UnitPixel);
    Font fLabel(&ff, 10, FontStyleBold, UnitPixel);

    Gdiplus::Color textMain = T().textMain;
    Gdiplus::Color textDim = T().textDim;

    txt_center(g, L"The Wall Loader", fBrand, 448.0f, 17.0f, textMain);
    txt_center(g, L"\u0432\u0435\u0440\u0441\u0438\u044f 2.0", fBrand, 610.0f, 17.0f, T().accent1);

    Rect thRect(814, 12, 32, 34);
    rrect(g, thRect, 9, Color((BYTE)(45 + 160 * g_hover_theme),
        T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()));
    outline(g, thRect, 9, Color((BYTE)(90 + 100 * g_hover_theme), 255, 255, 255), 1.1f);
    txt_center(g, L"\u25cf", fLabel, 830.0f, 23.0f, Color(255, 255, 255, 255));

    Rect ytRect(722, 12, 40, 34);
    rrect(g, ytRect, 9, Color((BYTE)(35 + 180 * g_hover_yt), T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()));
    outline(g, ytRect, 9, Color((BYTE)(70 + 90 * g_hover_yt), 255, 255, 255), 1.1f);
    txt_center(g, L"YT", fLabel, 742.0f, 23.0f, Color(255, 255, 255, 255));

    Rect vkRect(768, 12, 40, 34);
    rrect(g, vkRect, 9, Color((BYTE)(35 + 180 * g_hover_vk), T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()));
    outline(g, vkRect, 9, Color((BYTE)(70 + 90 * g_hover_vk), 255, 255, 255), 1.1f);
    txt_center(g, L"VK", fLabel, 788.0f, 23.0f, Color(255, 255, 255, 255));

    if (g_logged) {
        Rect lo(852, 12, 78, 34);
        rrect(g, lo, 9, Color((BYTE)(110 + 40 * g_hover_logout), T().accent2.GetR(), T().accent2.GetG(), T().accent2.GetB()));
        outline(g, lo, 9, Color((BYTE)(170 + 50 * g_hover_logout), 230, 90, 105), 1.1f);
        txt_center(g, L"\u0412\u042b\u0419\u0422\u0418", fLabel, 891.0f, 23.0f, Color(255, 255, 255, 255));
    }

    Rect closeRect(944, 12, 34, 34);
    rrect(g, closeRect, 10, Color((BYTE)(35 + 140 * g_hover_close), T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()));
    outline(g, closeRect, 10, Color((BYTE)(70 + 90 * g_hover_close), 255, 255, 255), 1.1f);
    Pen closePen(Color(255, 245, 246, 252), 2.0f);
    closePen.SetStartCap(LineCapRound);
    closePen.SetEndCap(LineCapRound);
    g.DrawLine(&closePen, 956, 24, 966, 34);
    g.DrawLine(&closePen, 966, 24, 956, 34);

    rrect(g, Rect(W / 2 - 104, 76, 8, 8), 4, T().accent1);
    txt(g, L"\u0421\u041e\u0421\u0422\u041e\u042f\u041d\u0418\u0415 \u041a\u041b\u0418\u0415\u041d\u0422\u0410",
        fLabel, (float)(W / 2 - 88), 73.0f, textDim);
    txt(g, L"\u0413\u043e\u0442\u043e\u0432", fSmall, (float)(W / 2 + 34), 73.0f, textMain);

    if (g_theme_panel) {
        txt_center(g, L"\u0422\u0435\u043c\u044b", fTitle, (float)W / 2, 86.0f, textMain);
        txt_center(g, L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0442\u0435\u043c\u0443 \u0438\u043d\u0442\u0435\u0440\u0444\u0435\u0439\u0441\u0430",
            fSub, (float)W / 2, 124.0f, textDim);

        int cw = 520, ch = 400;
        int cx = W / 2 - cw / 2, cy = 160;
        glass_card(g, Rect(cx, cy, cw, ch), 16, true);

        for (int i = 0; i < 4; i++) {
            int y = cy + 26 + i * 84;
            Rect row(cx + 30, y, cw - 60, 66);
            bool active = (g_theme == i);
            bool hov = hit(g_mx, g_my, row);
            LinearGradientBrush rb(
                PointF((float)row.X, (float)row.Y),
                PointF((float)(row.X + row.Width), (float)(row.Y + row.Height)),
                active ? Color(150, THEMES[i].accent1.GetR(), THEMES[i].accent1.GetG(), THEMES[i].accent1.GetB())
                       : Color(hov ? 60 : 40, 255, 255, 255),
                Color(40, 20, 22, 34));
            GraphicsPath rp;
            rrect_path(rp, row, 12);
            g.FillPath(&rb, &rp);
            outline(g, row, 12, active ? Color(230, 255, 255, 255) : Color(70, 255, 255, 255), active ? 1.6f : 1.0f);

            txt_center(g, THEMES[i].name, fBtn, (float)(row.X + row.Width / 2), (float)(row.Y + 22),
                Color(255, 248, 249, 253));
        }

        Rect back(W / 2 - 70, 610, 140, 40);
        rrect(g, back, 10, Color(255, 38, 40, 54));
        outline(g, back, 10, Color(120, 255, 255, 255), 1.1f);
        txt_center(g, L"BACK", fBtn, (float)(back.X + back.Width / 2), (float)(back.Y + 12), Color(255, 240, 243, 251));
    } else if (!g_logged) {
        txt_center(g, L"\u0421 \u0432\u043e\u0437\u0432\u0440\u0430\u0449\u0435\u043d\u0438\u0435\u043c", fTitle, (float)W / 2, 86.0f, textMain);
        txt_center(g, L"\u0412\u043e\u0439\u0434\u0438\u0442\u0435, \u0447\u0442\u043e\u0431\u044b \u043f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c \u0440\u0430\u0431\u043e\u0442\u0443",
            fSub, (float)W / 2, 124.0f, textDim);

        int cw = 340, ch = g_reg ? 470 : 370;
        int cx = W / 2 - cw / 2, cy = g_reg ? 148 : 180;
        glass_card(g, Rect(cx, cy, cw, ch), 16, true);

        txt_center(g, g_reg ? L"\u0420\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u044f" : L"\u0412\u043e\u0439\u0442\u0438",
            fBtn, (float)W / 2, cy + 22.0f, textMain);

        int fx = cx + 30, fw = cw - 60;
        int fy = cy + 62;

        txt(g, L"\u0418\u041c\u042f \u041f\u041e\u041b\u042c\u0417\u041e\u0412\u0410\u0422\u0415\u041b\u042f", fLabel, (float)fx, (float)fy, textDim);
        rrect(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 0 ? Color(110, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(32, 255, 255, 255));
        outline(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 0 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
        std::wstring wu = to_ws(g_user);
        txt(g, wu.empty() ? L"\u0412\u0432\u0435\u0434\u0438\u0442\u0435 \u0438\u043c\u044f \u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u0435\u043b\u044f" : wu.c_str(),
            fSmall, (float)(fx + 14), (float)(fy + 31), wu.empty() ? textDim : textMain);

        fy += 78;
        if (g_reg) {
            txt(g, L"EMAIL", fLabel, (float)fx, (float)fy, textDim);
            rrect(g, Rect(fx, fy + 18, fw, 42), 12,
                g_field == 1 ? Color(110, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(32, 255, 255, 255));
            outline(g, Rect(fx, fy + 18, fw, 42), 12,
                g_field == 1 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
            std::wstring we = to_ws(g_email);
            txt(g, we.empty() ? L"\u0412\u0432\u0435\u0434\u0438\u0442\u0435 email" : we.c_str(),
                fSmall, (float)(fx + 14), (float)(fy + 31), we.empty() ? textDim : textMain);
            fy += 78;
        }

        txt(g, L"\u041f\u0410\u0420\u041e\u041b\u042c", fLabel, (float)fx, (float)fy, textDim);
        rrect(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 2 ? Color(110, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(32, 255, 255, 255));
        outline(g, Rect(fx, fy + 18, fw, 42), 12,
            g_field == 2 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
        std::wstring wp(g_pass.size(), L'*');
        txt(g, g_pass.empty() ? L"\u0412\u0432\u0435\u0434\u0438\u0442\u0435 \u043f\u0430\u0440\u043e\u043b\u044c" : wp.c_str(),
            fSmall, (float)(fx + 14), (float)(fy + 31), g_pass.empty() ? textDim : textMain);

        Rect btn(fx, cy + ch - 104, fw, 42);
        glow_button(g, btn, 11, T().accent1, T().accent2, hit(g_mx, g_my, btn) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, g_reg ? L"\u0421\u041e\u0417\u0414\u0410\u0422\u042c \u0410\u041a\u041a\u0410\u0423\u041d\u0422" : L"\u0412\u041e\u0419\u0422\u0418",
            fBtn, (float)W / 2, (float)(btn.Y + 12), Color(255, 255, 255, 255));

        txt_center(g,
            g_reg ? L"\u0423\u0436\u0435 \u0435\u0441\u0442\u044c \u0443\u0447\u0435\u0442\u043d\u0430\u044f \u0437\u0430\u043f\u0438\u0441\u044c? \u0412\u043e\u0439\u0442\u0438"
                  : L"\u0423 \u0432\u0430\u0441 \u043d\u0435\u0442 \u0443\u0447\u0435\u0442\u043d\u043e\u0439 \u0437\u0430\u043f\u0438\u0441\u0438? \u0417\u0430\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0438\u0440\u043e\u0432\u0430\u0442\u044c",
            fSmall, (float)W / 2, (float)(cy + ch - 44), textDim);

        txt_center(g, g_status.c_str(), fSmall, (float)W / 2, (float)(cy + ch + 18), T().accent1);
    } else if (g_admin_panel) {
        txt_center(g, L"Admin Panel", fTitle, (float)W / 2, 78.0f, textMain);
        txt_center(g, L"\u0423\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435 \u0431\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u043e\u0439 \u0438 \u044e\u0437\u0435\u0440\u0430\u043c\u0438",
            fSub, (float)W / 2, 110.0f, textDim);

        int totalW = 900, leftW = 300, rightW = 580, gap = 20;
        int startX = (W - totalW) / 2;
        int topY = 130, colH = 470;

        glass_card(g, Rect(startX, topY, leftW, colH), 16);
        txt(g, L"USERS", fLabel, (float)(startX + 20), (float)(topY + 18), textDim);

        auto users = Auth::list_users();
        if (users.empty()) {
            txt(g, L"\u041d\u0435\u0442 \u044e\u0437\u0435\u0440\u043e\u0432", fSmall,
                (float)(startX + 20), (float)(topY + 50), textDim);
        } else {
            for (size_t i = 0; i < users.size() && i < 14; i++) {
                std::wstring u = to_ws(users[i]);
                txt(g, u.c_str(), fSmall, (float)(startX + 20), (float)(topY + 50 + (int)i * 26), textMain);
            }
        }

        int rx = startX + leftW + gap;
        glass_card(g, Rect(rx, topY, rightW, colH), 16);
        txt(g, L"ADD CHEAT TO LIBRARY", fLabel, (float)(rx + 20), (float)(topY + 18), textDim);

        int rfx = rx + 20, rfw = rightW - 40;

        txt(g, L"NAME", fLabel, (float)rfx, (float)(topY + 42), textDim);
        rrect(g, Rect(rfx, topY + 58, rfw, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 58, rfw, 30), 9,
            g_admin_field == 1 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
        std::wstring cn = to_ws(g_chat_name_input);
        txt(g, cn.empty() ? L"Cheat name" : cn.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 66),
            cn.empty() ? textDim : textMain);

        txt(g, L"DLL PATH", fLabel, (float)rfx, (float)(topY + 96), textDim);
        rrect(g, Rect(rfx, topY + 112, rfw - 100, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 112, rfw - 100, 30), 9,
            g_admin_field == 2 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
        std::wstring cp = to_ws(g_chat_path_input);
        txt(g, cp.empty() ? L"C:\\TheWall2\\cheat.dll" : cp.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 120),
            cp.empty() ? textDim : textMain);

        Rect brRect(rfx + rfw - 92, topY + 112, 92, 30);
        glow_button(g, brRect, 9, T().accent1, T().accent2, hit(g_mx, g_my, brRect) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"BROWSE", fLabel, (float)(brRect.X + 46), (float)(brRect.Y + 9), Color(255, 255, 255, 255));

        txt(g, L"DOWNLOAD URL (Google Drive)", fLabel, (float)rfx, (float)(topY + 150), textDim);
        rrect(g, Rect(rfx, topY + 166, rfw, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 166, rfw, 30), 9,
            g_admin_field == 5 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
        std::wstring cu = to_ws(g_chat_url_input);
        txt(g, cu.empty() ? L"https://drive.google.com/file/d/..." : cu.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 174),
            cu.empty() ? textDim : textMain);

        txt(g, L"DESCRIPTION", fLabel, (float)rfx, (float)(topY + 204), textDim);
        rrect(g, Rect(rfx, topY + 220, rfw, 32), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 220, rfw, 32), 9,
            g_admin_field == 3 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
        std::wstring cd = to_ws(g_chat_desc_input);
        txt(g, cd.empty() ? L"Cheat description" : cd.c_str(), fSmall, (float)(rfx + 14), (float)(topY + 228),
            cd.empty() ? textDim : textMain);

        txt(g, L"SCREENSHOT PATH", fLabel, (float)rfx, (float)(topY + 258), textDim);
        rrect(g, Rect(rfx, topY + 274, rfw - 100, 30), 9, Color(32, 255, 255, 255));
        outline(g, Rect(rfx, topY + 274, rfw - 100, 30), 9,
            g_admin_field == 4 ? T().accent1 : Color(70, 255, 255, 255), 1.1f);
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
        for (size_t i = 0; i < g_chats.size() && i < 3; i++) {
            int ly = topY + 394 + (int)i * 22;
            std::wstring n = to_ws(g_chats[i].name);
            txt(g, n.c_str(), fSmall, (float)rfx, (float)ly, textMain);

            Rect delRect(rfx + rfw - 52, ly - 2, 48, 18);
            bool hov = hit(g_mx, g_my, delRect);
            rrect(g, delRect, 6, hov ? Color(200, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(90, T().accent2.GetR(), T().accent2.GetG(), T().accent2.GetB()));
            outline(g, delRect, 6, Color(160, 220, 90, 105), 1.0f);
            txt_center(g, L"DEL", fLabel, (float)(delRect.X + delRect.Width / 2), (float)(delRect.Y + 4),
                Color(255, 255, 210, 215));
        }

        Rect back(W / 2 - 70, 610, 140, 40);
        rrect(g, back, 10, Color(255, 38, 40, 54));
        outline(g, back, 10, Color(120, 255, 255, 255), 1.1f);
        txt_center(g, L"BACK", fBtn, (float)(back.X + back.Width / 2), (float)(back.Y + 12), Color(255, 240, 243, 251));

        txt_center(g, g_status.c_str(), fSmall, (float)W / 2, 668.0f, T().accent1);
    } else if (g_chat_view && g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
        const ChatItem& c = g_chats[g_selected_chat];
        std::wstring wn = to_ws(c.name);
        std::wstring wp = to_ws(c.filePath);
        std::wstring wd = to_ws(c.desc);
        std::wstring wi = to_ws(c.imagePath);
        std::wstring wu = to_ws(c.url);

        txt_center(g, wn.c_str(), fTitle, (float)W / 2, 92.0f, textMain);
        txt_center(g, L"\u041e\u043f\u0438\u0441\u0430\u043d\u0438\u0435 \u0438 \u0437\u0430\u043f\u0443\u0441\u043a", fSub, (float)W / 2, 130.0f, textDim);

        int cw = 760, ch = 460;
        int cx = W / 2 - cw / 2, cy = 160;
        glass_card(g, Rect(cx, cy, cw, ch), 16, true);

        int tx = cx + 30;
        txt(g, L"NAME", fLabel, (float)tx, (float)(cy + 24), textDim);
        txt(g, wn.c_str(), fBtn, (float)tx, (float)(cy + 44), T().accent1);

        txt(g, L"PATH", fLabel, (float)tx, (float)(cy + 82), textDim);
        txt(g, wp.c_str(), fSmall, (float)tx, (float)(cy + 102), textMain);

        txt(g, L"DOWNLOAD URL", fLabel, (float)tx, (float)(cy + 132), textDim);
        txt(g, wu.empty() ? L"\u043d\u0435\u0442 \u0441\u0441\u044b\u043b\u043a\u0438" : wu.c_str(),
            fSmall, (float)tx, (float)(cy + 152), textMain);

        rrect(g, Rect(tx, cy + 184, 340, 1), 1, Color(45, 255, 255, 255));

        txt(g, L"DESCRIPTION", fLabel, (float)tx, (float)(cy + 200), textDim);
        txt(g, wd.empty() ? L"\u041e\u043f\u0438\u0441\u0430\u043d\u0438\u0435 \u043d\u0435 \u0443\u043a\u0430\u0437\u0430\u043d\u043e" : wd.c_str(),
            fSub, (float)tx, (float)(cy + 220), textMain);

        int imgX = cx + cw - 350, imgY = cy + 40, imgW = 320, imgH = 290;
        rrect(g, Rect(imgX, imgY, imgW, imgH), 12, Color(28, 255, 255, 255));
        outline(g, Rect(imgX, imgY, imgW, imgH), 12, Color(60, 255, 255, 255), 1.1f);

        if (!wi.empty()) {
            Gdiplus::Image img(wi.c_str());
            if (img.GetLastStatus() == Gdiplus::Ok) {
                Gdiplus::Rect r(imgX + 6, imgY + 6, imgW - 12, imgH - 12);
                g.DrawImage(&img, r);
            } else {
                txt_center(g, L"\u0441\u043a\u0440\u0438\u043d \u043d\u0435 \u043d\u0430\u0439\u0434\u0435\u043d", fSmall,
                    (float)(imgX + imgW / 2), (float)(imgY + imgH / 2 - 8), textDim);
            }
        } else {
            txt_center(g, L"\u043d\u0435\u0442 \u0441\u043a\u0440\u0438\u043d\u0430", fSmall,
                (float)(imgX + imgW / 2), (float)(imgY + imgH / 2 - 8), textDim);
        }

        Rect lb(cx + 30, cy + ch - 64, 260, 44);
        glow_button(g, lb, 10, T().accent1, T().accent2, hit(g_mx, g_my, lb) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"LAUNCH FOR CS2", fBtn, (float)(lb.X + lb.Width / 2), (float)(lb.Y + 12), Color(255, 255, 255, 255));

        Rect bb(cx + cw - 190, cy + ch - 64, 160, 44);
        rrect(g, bb, 10, Color(255, 38, 40, 54));
        outline(g, bb, 10, Color(120, 255, 255, 255), 1.1f);
        txt_center(g, L"BACK", fBtn, (float)(bb.X + bb.Width / 2), (float)(bb.Y + 12), Color(255, 240, 243, 251));

        txt_center(g, g_status.c_str(), fSmall, (float)W / 2, (float)(cy + ch + 18), T().accent1);
    } else {
        txt_center(g, L"Dashboard", fTitle, (float)W / 2, 92.0f, textMain);
        txt_center(g, L"\u0412\u0430\u0448\u0435 \u0440\u0430\u0431\u043e\u0447\u0435\u0435 \u043f\u0440\u043e\u0441\u0442\u0440\u0430\u043d\u0441\u0442\u0432\u043e",
            fSub, (float)W / 2, 130.0f, textDim);

        int totalW = 900, sideW = 260, workW = 620, gap = 20;
        int startX = (W - totalW) / 2;
        int topY = 160, colH = 480;

        glass_card(g, Rect(startX, topY, sideW, colH), 16);
        txt(g, L"COMMUNITY", fLabel, (float)(startX + 20), (float)(topY + 20), textDim);

        if (g_chats.empty()) {
            txt(g, L"\u041d\u0435\u0442 \u0447\u0438\u0442\u043e\u0432", fSmall, (float)(startX + 20), (float)(topY + 60), textDim);
        } else {
            for (size_t i = 0; i < g_chats.size() && i < 7; i++) {
                int y = topY + 56 + (int)i * 52;
                bool sel = ((int)i == g_selected_chat);
                Rect cr(startX + 16, y, sideW - 32, 44);
                rrect(g, cr, 9, sel ? Color(120, T().accent1.GetR(), T().accent1.GetG(), T().accent1.GetB()) : Color(38, 255, 255, 255));
                if (sel) outline(g, cr, 9, T().accent1, 1.2f);
                std::wstring n = to_ws(g_chats[i].name);
                txt(g, n.c_str(), fSmall, (float)(cr.X + 14), (float)(cr.Y + 14), textMain);
            }
        }

        Rect lb(startX + 16, topY + colH - 62, sideW - 32, 46);
        glow_button(g, lb, 10, T().accent1, T().accent2, hit(g_mx, g_my, lb) ? 1.0f : 0.0f, T().accentGlow);
        txt_center(g, L"LAUNCH FOR CS2", fBtn, (float)(lb.X + lb.Width / 2), (float)(lb.Y + 13), Color(255, 255, 255, 255));

        int wx = startX + sideW + gap;
        glass_card(g, Rect(wx, topY, workW, colH), 16);
        txt(g, L"Workspace", fBtn, (float)(wx + 24), (float)(topY + 20), textMain);
        txt(g, L"\u0412\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430, \u0447\u0442\u043e\u0431\u044b \u043e\u0442\u043a\u0440\u044b\u0442\u044c \u043a\u0430\u0440\u0442\u043e\u0447\u043a\u0443",
            fSub, (float)(wx + 24), (float)(topY + 58), textDim);
        rrect(g, Rect(wx + 24, topY + 120, workW - 48, 1), 1, Color(45, 255, 255, 255));

        txt(g, g_status.c_str(), fSmall, (float)(wx + 24), (float)(topY + colH - 36), T().accent1);

        if (is_admin_user()) {
            Rect ap(wx + workW - 220, topY + colH - 60, 196, 46);
            glow_button(g, ap, 10, Color(255, 110, 95, 65), Color(255, 70, 60, 40), hit(g_mx, g_my, ap) ? 1.0f : 0.0f, T().accentGlow);
            outline(g, ap, 10, Color(190, 220, 175, 110), 1.1f);
            txt_center(g, L"ADMIN PANEL", fBtn, (float)(ap.X + ap.Width / 2), (float)(ap.Y + 13), Color(255, 248, 214, 150));
        }

        std::wstring wn = to_ws(g_acc.username);
        txt(g, wn.c_str(), fSmall, 700.0f, 21.0f, textMain);
    }

    Graphics out(hdc);
    out.DrawImage(g_frame_buffer, 0, 0);
}

void UI::on_click(int x, int y) {
    if (hit_theme(x, y)) { click(); g_theme_panel = !g_theme_panel; return; }
    if (hit_yt(x, y)) { click(); open_url(YT_URL); return; }
    if (hit_vk(x, y)) { click(); open_url(VK_URL); return; }
    if (g_logged && hit_logout(x, y)) { click(); logout(); InvalidateRect(g_hwnd, nullptr, FALSE); return; }
    if (hit_close(x, y)) { click(); DestroyWindow(g_hwnd); return; }

    if (g_theme_panel) {
        int cw = 520, ch = 400;
        int cx = 1000 / 2 - cw / 2, cy = 160;
        for (int i = 0; i < 4; i++) {
            Rect row(cx + 30, cy + 26 + i * 84, cw - 60, 66);
            if (hit(x, y, row)) {
                click();
                g_theme = i;
                save_theme();
                g_theme_panel = false;
                InvalidateRect(g_hwnd, nullptr, FALSE);
                return;
            }
        }
        if (x >= 430 && x <= 570 && y >= 610 && y <= 650) {
            click();
            g_theme_panel = false;
        }
        return;
    }

    if (!g_logged) {
        int cw = 340, ch = g_reg ? 470 : 370;
        int cx = 1000 / 2 - cw / 2, cy = g_reg ? 148 : 180;
        int fx = cx + 30, fw = cw - 60;

        if (x >= fx && x <= fx + fw && y >= cy + 80 && y <= cy + 122) g_field = 0;
        else if (g_reg && x >= fx && x <= fx + fw && y >= cy + 158 && y <= cy + 200) g_field = 1;
        else if ((g_reg && x >= fx && x <= fx + fw && y >= cy + 236 && y <= cy + 278) ||
                 (!g_reg && x >= fx && x <= fx + fw && y >= cy + 158 && y <= cy + 200)) g_field = 2;

        int btnY = cy + ch - 104;
        if (x >= fx && x <= fx + fw && y >= btnY && y <= btnY + 42) {
            click();
            g_acc = g_reg ? Auth::register_account(g_user, g_email, g_pass)
                          : Auth::login(g_user, g_pass);
            if (g_acc.valid) {
                g_logged = true;
                g_chats = Auth::get_chats();
                g_status = std::wstring(L"\u0443\u0441\u043f\u0435\u0448\u043d\u043e. \u0434\u043e\u0431\u0440\u043e \u043f\u043e\u0436\u0430\u043b\u043e\u0432\u0430\u0442\u044c, ") + to_ws(g_acc.username);
            } else {
                g_status = g_reg
                    ? std::wstring(L"\u0442\u0430\u043a\u043e\u0439 \u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u0435\u043b\u044c \u0443\u0436\u0435 \u0435\u0441\u0442\u044c \u0438\u043b\u0438 \u043f\u0443\u0441\u0442\u043e")
                    : std::wstring(L"\u043d\u0435\u0432\u0435\u0440\u043d\u044b\u0439 \u043b\u043e\u0433\u0438\u043d \u0438\u043b\u0438 \u043f\u0430\u0440\u043e\u043b\u044c");
            }
        }
        else if (x >= cx && x <= cx + cw && y >= cy + ch - 58 && y <= cy + ch - 18) {
            click();
            g_reg = !g_reg;
            g_field = 0;
            g_status = g_reg
                ? std::wstring(L"\u0440\u0435\u0436\u0438\u043c \u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0430\u0446\u0438\u0438")
                : std::wstring(L"\u0440\u0435\u0436\u0438\u043c \u0432\u0445\u043e\u0434\u0430");
        }
    } else if (g_admin_panel) {
        int totalW = 900, leftW = 300, rightW = 580, gap = 20;
        int startX = (1000 - totalW) / 2;
        int topY = 130;

        if (x >= 430 && x <= 570 && y >= 610 && y <= 650) {
            click();
            g_admin_panel = false;
        }
        else {
            int rx = startX + leftW + gap;
            int rfx = rx + 20, rfw = rightW - 40;

            for (size_t i = 0; i < g_chats.size() && i < 3; i++) {
                int ly = topY + 394 + (int)i * 22;
                if (x >= rfx + rfw - 52 && x <= rfx + rfw - 4 &&
                    y >= ly - 2 && y <= ly + 16) {
                    click();
                    if (Auth::remove_chat(g_chats[i].name)) {
                        g_chats = Auth::get_chats();
                        if (g_selected_chat >= (int)g_chats.size()) g_selected_chat = -1;
                        g_status = std::wstring(L"\u0447\u0438\u0442 \u0443\u0434\u0430\u043b\u0451\u043d");
                    } else {
                        g_status = std::wstring(L"\u043d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0443\u0434\u0430\u043b\u0438\u0442\u044c");
                    }
                    InvalidateRect(g_hwnd, nullptr, FALSE);
                    return;
                }
            }

            if (x >= rfx + rfw - 92 && x <= rfx + rfw &&
                y >= topY + 112 && y <= topY + 142) {
                click();
                std::wstring picked = browse_file(
                    L"DLL Files (*.dll)\0*.dll\0All Files (*.*)\0*.*\0",
                    L"\u0412\u044b\u0431\u0435\u0440\u0438 DLL");
                if (!picked.empty()) g_chat_path_input = ws_to_utf8(picked);
                InvalidateRect(g_hwnd, nullptr, FALSE);
                return;
            }

            if (x >= rfx + rfw - 92 && x <= rfx + rfw &&
                y >= topY + 274 && y <= topY + 304) {
                click();
                std::wstring picked = browse_file(
                    L"Images (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0All Files (*.*)\0*.*\0",
                    L"\u0412\u044b\u0431\u0435\u0440\u0438 \u0441\u043a\u0440\u0438\u043d\u0448\u043e\u0442");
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
                    click();
                    std::string savedPath = g_chat_path_input;

                    if (savedPath.empty() && !g_chat_url_input.empty()) {
                        std::wstring outPath;
                        g_status = std::wstring(L"\u0441\u043a\u0430\u0447\u0438\u0432\u0430\u044e cheat.dll...");
                        InvalidateRect(g_hwnd, nullptr, FALSE);
                        if (fetch_cheat_now(g_chat_url_input, outPath)) {
                            savedPath = ws_to_utf8(outPath);
                            g_chat_path_input = savedPath;
                        } else {
                            g_status = std::wstring(L"\u043e\u0448\u0438\u0431\u043a\u0430 \u0441\u043a\u0430\u0447\u0438\u0432\u0430\u043d\u0438\u044f");
                        }
                    }

                    if (Auth::add_chat(g_chat_name_input, savedPath, g_chat_desc_input,
                                       g_chat_img_input, g_chat_url_input)) {
                        g_chats = Auth::get_chats();
                        g_status = std::wstring(L"\u0447\u0438\u0442 \u0434\u043e\u0431\u0430\u0432\u043b\u0435\u043d, cheat.dll \u0432 %APPDATA%\\TheWall2\\cheats");
                    } else {
                        g_status = std::wstring(L"\u0437\u0430\u043f\u043e\u043b\u043d\u0438 \u043d\u0430\u0437\u0432\u0430\u043d\u0438\u0435 \u0438 \u0441\u0441\u044b\u043b\u043a\u0443/\u043f\u0443\u0442\u044c");
                    }
                }
            }
        }
    } else if (g_chat_view && g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
        int cw = 760, ch = 460;
        int cx = 1000 / 2 - cw / 2, cy = 160;
        if (x >= cx + 30 && x <= cx + 290 && y >= cy + ch - 64 && y <= cy + ch - 20) {
            click();
            const ChatItem& c = g_chats[g_selected_chat];
            std::wstring dll = to_ws(c.filePath);
            std::wstring url = to_ws(c.url);
            std::wstring name = to_ws(c.name);
            inject_async(dll, url, name);
        } else if (x >= cx + cw - 190 && x <= cx + cw - 30 && y >= cy + ch - 64 && y <= cy + ch - 20) {
            click();
            g_chat_view = false;
        }
    } else {
        if (x >= 50 && x <= 270 && y >= 620 && y <= 666) {
            click();
            if (g_selected_chat >= 0 && g_selected_chat < (int)g_chats.size()) {
                const ChatItem& c = g_chats[g_selected_chat];
                std::wstring dll = to_ws(c.filePath);
                std::wstring url = to_ws(c.url);
                std::wstring name = to_ws(c.name);
                inject_async(dll, url, name);
            } else {
                g_status = std::wstring(L"\u0432\u044b\u0431\u0435\u0440\u0438 \u0447\u0438\u0442 \u0441\u043b\u0435\u0432\u0430");
            }
        }
        else if (x >= 760 && x <= 960 && y >= 620 && y <= 666 && is_admin_user()) {
            click();
            g_admin_panel = true;
            g_admin_field = -1;
            g_status.clear();
            Auth::refresh_users(false);
            Auth::refresh_chats(false);
        }
        else if (x >= 50 && x <= 270 && y >= 230 && y <= 620) {
            int idx = (y - 230) / 52;
            if (idx >= 0 && idx < (int)g_chats.size()) {
                click();
                g_selected_chat = idx;
                g_chat_view = true;
            }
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
        if (g_field == 1 && g_reg) return &g_email;
        if (g_field == 2) return &g_pass;
        return nullptr;
    }
    if (g_admin_panel) {
        if (g_admin_field == 1) return &g_chat_name_input;
        if (g_admin_field == 2) return &g_chat_path_input;
        if (g_admin_field == 3) return &g_chat_desc_input;
        if (g_admin_field == 4) return &g_chat_img_input;
        if (g_admin_field == 5) return &g_chat_url_input;
    }
    return nullptr;
}

void UI::on_key(wchar_t ch) {
    std::string* field = current_field();
    if (field) {
        if (ch == VK_BACK) {
            if (!field->empty()) field->pop_back();
        } else if (ch == VK_RETURN) {
            on_click(500, 580);
        } else if (ch == VK_TAB) {
            if (!g_logged) {
                if (g_reg) g_field = (g_field + 1) % 3;
                else g_field = (g_field == 0) ? 2 : 0;
            }
        } else if (ch == 22) {
            if (OpenClipboard(g_hwnd)) {
                HANDLE hData = GetClipboardData(CF_UNICODETEXT);
                if (hData) {
                    wchar_t* text = (wchar_t*)GlobalLock(hData);
                    if (text) {
                        append_to_field(*field, text);
                        GlobalUnlock(hData);
                    }
                }
                CloseClipboard();
            }
        } else if (ch >= 32 && ch != 127) {
            wchar_t buf[2] = { ch, 0 };
            append_to_field(*field, buf);
        }
    } else if (ch == VK_ESCAPE) {
        if (g_theme_panel) g_theme_panel = false;
        else if (g_chat_view) g_chat_view = false;
        else logout();
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK UI::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hWnd, 1, 11, nullptr);
        break;
    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hWnd, &pt);
        if (pt.y >= 0 && pt.y < 58) {
            if (hit_close(pt.x, pt.y) || (g_logged && hit_logout(pt.x, pt.y)) ||
                hit_theme(pt.x, pt.y) || hit_yt(pt.x, pt.y) || hit_vk(pt.x, pt.y))
                return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_MOUSEMOVE: {
        g_mx = LOWORD(lParam);
        g_my = HIWORD(lParam);
        break;
    }
    case WM_TIMER: {
        static DWORD lastRefresh = 0;
        DWORD now = GetTickCount();
        if (g_logged && now - lastRefresh > 5000) {
            lastRefresh = now;
            Auth::refresh_chats(false);
            if (is_admin_user()) Auth::refresh_users(false);
            g_chats = Auth::get_chats();
        }
        InvalidateRect(hWnd, nullptr, FALSE);
        break;
    }
    case WM_APP + 1:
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
    load_theme();

    g_bg_path = find_bg();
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
        MARGINS margins{ -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(g_hwnd, &margins);

        BOOL dark = TRUE;
        DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof(dark));

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
        int backdrop = 3;
        DwmSetWindowAttribute(g_hwnd, (DWORD)DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
        int corner = 2;
        DwmSetWindowAttribute(g_hwnd, (DWORD)DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

        ShowWindow(g_hwnd, nCmdShow);
        UpdateWindow(g_hwnd);
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_bg_cache) { delete g_bg_cache; g_bg_cache = nullptr; }
    if (g_frame_buffer) { delete g_frame_buffer; g_frame_buffer = nullptr; }

    GdiplusShutdown(g_token);
    return (int)msg.wParam;
}
