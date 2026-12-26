#include "ui.hpp"
#include "auth.hpp"
#include "cheats.hpp"
#include "injector.hpp"
#include "api.hpp"
#include "log.hpp"
#include "sfx.hpp"
#include "json.hpp"
#include "badges.hpp"
#include "presence.hpp"
#include "profile.hpp"
#include "fileio.hpp"
#include "ui_anim.hpp"
#include "ui_theme.hpp"
#include "ui_draw.hpp"
#include "ui_icons.hpp"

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
#include <sstream>
#include <future>
#include <chrono>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <string>
#include <cmath>
#include <thread>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <map>
#include <memory>
#include <random>
#include <functional>
#include <cwchar>
#include <cwctype>
#include <cstdlib>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "advapi32.lib")

using namespace Gdiplus;
using draw::AX;
using draw::AY;

namespace {

// ============================== константы ==============================

// треугольник без выделения памяти (раньше каждый кадр текла память через new PointF[3])
static void add_poly3(GraphicsPath& p, PointF a, PointF b, PointF c) {
    PointF pts[3] = { a, b, c };
    p.AddPolygon(pts, 3);
}

const int   VW = 1100;              // логическая ширина холста
const int   VH = 700;               // логическая высота холста
const float TOPBAR = 48.f;
const float SIDEBAR = 176.f;
const float CX = 200.f;             // левая граница контента
const float CW = 880.f;             // ширина контента
const int   NAV_COUNT = 7;
const float NAV_Y0 = 100.f;    // верх первого пункта бокового меню
const float NAV_STEP = 48.f;   // шаг между пунктами меню
const int   LIB_ROWS = 5;

enum Screen { S_HOME = 0, S_LIBRARY, S_FAVORITES, S_PROFILE, S_ADMIN, S_SETTINGS, S_ABOUT, S_USER };

// ============================== споты (хит-зоны) ==============================

enum SpotId {
    SP_NAV = 0,            // 0..6
    SP_MIN = 10, SP_CLOSE, SP_THEME_BTN, SP_TOP_USER,   // 13 — аватарка/имя в шапке
    SP_LAUNCH = 20, SP_MODE,
    SP_QUICK = 22,         // 22..24
    SP_INJ_START = 26, SP_INJ_MODE = 27,  // 27..28
    SP_ONLINE = 30,        // 30..34
    SP_SEARCH = 40,
    SP_LIB_ROW = 50,       // 50..54
    SP_LIB_INSTALL = 56,   // 56..60
    SP_LIB_FAV = 62,       // 62..66
    SP_PROF_TOGGLE = 160,  // 160..163
    SP_PROF_COLOR = 164,   // 164..173
    SP_PROF_FRAME = 174,   // 174..178
    SP_PROF_NICK = 180,    // 180..187
    SP_PROF_BG = 188,      // 188..190
    SP_PROF_TAG = 191,     // 191..194
    SP_PROF_TAG_FIELD = 195, SP_PROF_TAG_ADD,
    SP_PROF_SAVE, SP_PROF_LOGOUT, SP_PROF_BANNER, SP_PROF_DLL, SP_PROF_MODE = 201,
    SP_PROF_AVATAR_IMG, SP_PROF_BANNER_IMG,   // 205..206 — «своё фото» / «свой баннер»
    SP_PROF_SHAPE = 207,                      // 207..209 — форма аватара
    SP_ADMIN_TAB = 100,    // 100..101
    SP_ADMIN_FIELD = 104,  // 104..106
    SP_ADMIN_PICK = 110, SP_ADMIN_ADD, SP_ADMIN_DEL = 112, // 112..114
    SP_ADMIN_SHAPE = 116,
    SP_ADMIN_GLYPH = 210,   // 210..249 — сетка смайлов
    SP_ADMIN_USER = 250,    // 250..257 — список пользователей
    SP_ADMIN_GRANTED = 260, // 260..279 — выданные значки (снять)
    SP_ADMIN_GRANT = 280,   // 280..310 — доступные значки (выдать)
    SP_ADMIN_SERVER = 311, SP_ADMIN_PULL, SP_ADMIN_PUSH, SP_ADMIN_AUTO, SP_ADMIN_BROWSE,
    // профиль: визитка
    SP_PROF_BIO = 340, SP_PROF_YT, SP_PROF_LINK2, SP_PROF_BANNER_STYLE = 343,  // 343..345
    // оформление темы (в попапе)
    SP_SET_ACCENT = 350,   // 350..355
    SP_SET_INTENSITY = 356,// 356..358
    // чужой профиль
    SP_USER_BACK = 360, SP_USER_LINK = 361, // 361..362
    SP_SET_THEME = 120,    // 120..125
    SP_SET_ROW = 130,      // 130..135
    SP_SET_MODE = 140,     // 140..141
    SP_SET_FOLDER = 144, SP_SET_RESET, SP_SET_TEST, SP_SET_LAUNCH,
    SP_SET_UI = 150,          // 150..158 — стиль интерфейса (3 ряда по 3)
    SP_ABOUT_LINK = 690,   // 690..691 (раньше 150 пересекалось с SP_SET_UI)
    SP_PERF = 692,         // 692 — переключатель «Скорость» в карточке «Интерфейс»
    SP_QUICK_N = 3,
    SP_ONLINE_N = 5,
    // редактор «Своей» темы
    SP_THEME_EDIT = 504,   // кнопка «Настроить» (настройки и попап)
    SP_FE_ROLE = 740,      // 740..754 — роли (15 строк)
    SP_FE_SV = 760, SP_FE_HUE = 761, SP_FE_RGB = 762,   // 762..764 — квадрат, полоса тона, R G B
    SP_FE_PAL = 770,       // 770..781 — 12 готовых цветов
    SP_FE_LIGHT = 790,     // 790..791 — светлая / тёмная
    SP_FE_PAT = 792,       // 792..798 — узор (7 шт.)
    SP_FE_GLOW = 799,      // 799..801 — свечение
    SP_FE_PRESET = 802,    // 802..804 — пресеты
    SP_FE_RESETROLE = 805, SP_FE_RESETALL, SP_FE_CANCEL, SP_FE_DONE,   // 805..808
    SP_LOADER_INTRO = 530, // 530..532 — заставка: полная / короткая / выкл.
    SP_PROF_GLOW = 535,    // 535..537 — свечение аватара
    SP_GUI_OPEN = 505,     // кнопка «Кастомизация GUI» в настройках
    SP_GUI_PAL = 600,      // 600..611 — акцент (12 цветов)
    SP_GUI_RAIN = 612,     // 612..614 — режим акцента
    SP_GUI_BG = 615,       // 615..616 — фон
    SP_GUI_BLUR = 618,     // 618..621 — сила блюра
    SP_GUI_BLURALL = 622,  // 622..623 — блюр только панелей / везде
    SP_GUI_RAD = 624,      // 624..626
    SP_GUI_GLASS = 627,    // 627..629
    SP_GUI_GLOW = 630,     // 630..632
    SP_GUI_RESET = 633, SP_GUI_DONE = 634,
    SP_GUI_OPAC = 635,     // 635..639 — прозрачность всего интерфейса 100/90/80/70/60
    SP_PC_OPAC = 640,      // 640..644 — прозрачность карточек профиля
    SP_PC_BLUR = 645,      // 645..647 — блюр карточек профиля
    SP_PC_RAD = 648,       // 648..651 — скругления карточек профиля
    SP_PC_BORDER = 652,    // 652..654 — обводка карточек профиля
    SP_PC_AVA = 655,       // 655..657 — размер аватара
    SP_PC_NAME = 658,      // 658..670 — цвет ника: 12 цветов + «авто» (670)
    SP_PC_BSPEED = 671,    // 671..673 — скорость баннера
    SP_PC_BIO = 674,       // 674..676 — размер текста «о себе»
    SP_PC_RESET = 677, SP_PC_DONE = 678,
    SP_PROF_CUST = 679,    // кнопка «Настроить профиль» на экране профиля
    SP_COUNT = 900
};

R     g_spot[SP_COUNT];
bool  g_spot_ok[SP_COUNT];
float g_hot[SP_COUNT];

// ============================== состояние приложения ==============================

HWND  g_hwnd = nullptr;
HICON g_icon = nullptr;
float g_dpi = 1.f;

Screen g_screen = S_HOME;
Screen g_last_screen = S_HOME;

Account     g_acc;
std::string g_user, g_email, g_pass;
int         g_field = 0;
bool        g_logged = false, g_reg = false;
bool        g_remember = false;      // «Запомнить меня на 30 дней» (экран входа)
bool        g_restore_pending = false; // восстановить сохранённую сессию на первом кадре
bool        g_search_focus = false, g_status_focus = false, g_tag_focus = false;
std::string g_tag_text;

Profile::Data g_profile;
std::vector<Presence::Peer> g_peers;

// визитка: bio, ссылки, баннер
bool g_bio_focus = false, g_yt_focus = false, g_link2_focus = false;
std::string g_bio_text, g_yt_text, g_link2_text;
int  g_banner_style = 0;

// тонкая настройка темы
int  g_accent_pref = 0;      // 0 — родной акцент темы, 1..6 — свой
int  g_bg_intensity = 1;     // 0 мягкий / 1 обычный / 2 насыщенный
int  g_ui_rad = 1;           // 0 острые / 1 обычные / 2 круглые скругления
int  g_ui_glass = 1;         // 0 плотные панели / 2 прозрачные
int  g_ui_glow = 1;          // 0 тихое свечение / 2 яркое
bool g_safe_mode = false;    // после повторных падений: минимум эффектов
float g_intro_t = 0.f;       // заставка при запуске: 0..g_intro_len с
bool  g_intro_off = false;   // заставку пропустили/закончили
float g_intro_len = 10.2f;   // полная заставка 10.2 с, короткая 4.2 с
int   g_intro_mode = 0;      // 0 полная, 1 короткая, 2 выключена

// редактор «Своей» темы
bool  g_editor = false;        // окно открыто
float g_editor_a = 0.f;        // анимация появления 0..1
th::CustomCfg g_ed_cfg{};      // рабочая копия — применяется сразу
int   g_ed_prev_theme = 0;     // тема до открытия (для «Отмена»)
th::CustomCfg g_ed_orig{};     // цвета до открытия

// кастомизация GUI (отдельное окно из настроек)
struct GuiCfg {
    int   blur = 2;                 // 0 выкл, 1 лёгкий, 2 средний, 3 сильный
    bool  blur_all = false;         // блюр не только у панелей: у всех полупрозрачных поверхностей
    int   opacity = 100;            // прозрачность всего интерфейса, %: 30..100
    bool  rainbow = false;          // радужный акцент (меняется по кругу)
    bool  use_accent = false;       // свой фиксированный акцент
    Color accent = th::rgb(126, 174, 255);
    std::string bg_path;            // свой фон-картинка; пусто — фон темы
};
GuiCfg g_gui;
bool  g_gui_open = false;
float g_gui_a = 0.f;
int   g_gui_ver = 0;                // меняется при правках — пересобирает фон
int   g_bg_gui_built = -1;
void apply_gui_runtime();      // применяет блюр/прозрачность к рисованию (определена ниже)

// стиль карточек профиля: временные значения на время рисования профиля
float g_card_k = 1.f;          // множитель непрозрачности карточки
float g_card_rad = -1.f;       // радиус карточки (-1 — из настроек интерфейса)
bool  g_card_blur = true;      // размывать ли фон под карточкой
float g_banner_k = 1.f;        // скорость анимации баннера

// окно настройки профиля
bool  g_pc_open = false;
float g_pc_a = 0.f;

// окно значков пользователя (админка)
bool  g_bm_open = false;
float g_bm_a = 0.f;
float g_bm_scroll = 0.f;

// просмотр чужого профиля
std::wstring g_view_user;
Profile::Data g_view_data;
std::vector<std::wstring> g_view_badges;
std::vector<std::wstring> g_my_badges;   // кеш значков текущего пользователя

std::wstring g_toast;
float        g_toast_t = -1.f;       // >=0 — тост виден, растёт
bool         g_toast_ok = true;

int   g_theme = 0;
int   g_prev_theme = 0;
float g_theme_blend = 1.f;
th::Theme g_T;

int   g_mx = -999, g_my = -999;
float g_par_x = 0.f, g_par_y = 0.f;  // -1..1 плавный параллакс

float g_time = 0.f;                  // общее время, сек
float g_dt = 0.f;                    // dt кадра
float g_dt_anim = 0.f;               // dt для анимаций (0 при выключенных)

float g_time_anim = 0.f;             // время для декоративных эффектов (замирает без анимаций)
float g_sw[5] = { 0.f, 0.f, 0.f, 0.f, 0.f };   // плавные переключатели
float g_sw_auto = 0.f;                    // тумблер автосинхронизации
Bitmap* g_orb1 = nullptr;
Bitmap* g_orb2 = nullptr;

float g_page = 1.f;                  // переход между экранами
float g_login = 0.f;                 // появление логина
float g_nav_ind = 112.f;             // «ползунок» активного пункта
float g_popup = 0.f;                 // поповер выбора темы
bool  g_theme_popup = false;
float g_press = 0.f;

int   g_lib_scroll = 0;
int   g_lib_scroll_max = 0;
std::string g_search;

struct Ripple { float x, y, t; };
std::vector<Ripple> g_ripples;

// инжектор
std::atomic<bool> g_busy{false};
std::atomic<int>  g_phase{0};        // 0 idle, 1 поиск, 2 запуск, 3 ожидание, 4 инжект, 5 готово, 6 ошибка
std::atomic<int>  g_prog{0};         // 0..1000
std::mutex        g_inj_mx;
std::wstring      g_inj_msg;
bool              g_cs2 = false;
int               g_selected_peer = -1;
bool              g_mouse_tracking = false;
ULONG_PTR         g_token = 0;
float             g_cs2_timer = 0.f;
InjectMode        g_mode = InjectMode::Auto;

float g_presence_timer = 0.f;
float g_heartbeat_timer = 0.f;

// админка
std::string g_ch_name, g_ch_desc, g_ch_url, g_ch_img;
int  g_admin_tab = 0;
int  g_admin_field = -1;
int  g_badge_shape = 0;
std::string  g_badge_glyph = "\xE2\x98\x85";
std::string g_server_text;
bool        g_server_focus = false;
std::vector<std::string> g_admin_users;
std::wstring g_admin_user;
std::vector<std::wstring> g_admin_user_badges;
std::vector<int> g_admin_user_counts;
int g_admin_sel_off = 0;     // прокрутка списка выбора пользователя (значки)
int g_admin_users_off = 0;   // прокрутка таблицы «Пользователи»
int g_admin_grant_off = 0;   // прокрутка доступных значков (с какого значка показываем)
bool g_admin_users_dirty = true;

// 40 смайлов/символов для значков
const wchar_t* kBadgeGlyphs[] = {
    L"\u263A", L"\u263B", L"\u2639", L"\u2665", L"\u2666", L"\u2663", L"\u2660", L"\u2605",
    L"\u2606", L"\u2726", L"\u2727", L"\u272A", L"\u26A1", L"\u2620", L"\u2622", L"\u2623",
    L"\u2694", L"\u2691", L"\u2699", L"\u2696", L"\u269C", L"\u2618", L"\u2600", L"\u2601",
    L"\u2602", L"\u2604", L"\u2615", L"\u263E", L"\u263D", L"\u266B", L"\u266A", L"\u265B",
    L"\u265E", L"\u27A4", L"\u2714", L"\u2716", L"\u221E", L"\u235F", L"\u262F", L"\u273F",
};
const int kBadgeGlyphN = (int)(sizeof(kBadgeGlyphs) / sizeof(kBadgeGlyphs[0]));

// видимые строки списков (для клика)
std::string g_lib_ids[LIB_ROWS];
std::string g_fav_ids[LIB_ROWS];
std::string g_admin_ids[3];
std::string g_admin_badge_ids[5];

// кэш фона
Bitmap* g_frame = nullptr;
Bitmap* g_layer = nullptr;
// фон собирается ОДИН раз в физическом разрешении (тема/размер окна) с запасом
// под параллакс и дальше просто копируется — ни одной перерисовки за кадр
Bitmap* g_bg = nullptr;
float   g_bg_blend_built = -1.f;
int     g_bg_theme_built = -1;
int     g_bg_w = 0, g_bg_h = 0;
float   g_bg_scale = 0.f;
int     g_bg_accent_built = -1, g_bg_int_built = -1;
const int BD_PAD = 28;   // запас фона под параллакс, физические px

struct Star { float x, y, size, phase, speed; };
std::vector<Star> g_stars;

const wchar_t* ADMIN_NAME = L"ShowYT";

// ============================== мелкие помощники ==============================

float A(float cur, float target, float speed) { return anim::approach(cur, target, speed, g_dt_anim); }

void set_spot(int id, R r) {
    if (id < 0 || id >= SP_COUNT) return;
    g_spot[id] = r;
    g_spot_ok[id] = true;
}

bool spot_ok(int id) { return id >= 0 && id < SP_COUNT && g_spot_ok[id]; }
R spot_rect(int id) { return spot_ok(id) ? g_spot[id] : R(); }
float hot(int id) { return (id >= 0 && id < SP_COUNT) ? g_hot[id] : 0.f; }
bool spot_hit(int id, float x, float y) { return spot_ok(id) && g_spot[id].has(x, y); }

// отфильтрованный список библиотеки пересобирается только при изменении
// запроса/списка читов/избранного — раньше Cheats::search() вызывался каждый кадр
std::vector<const CheatItem*> g_view_lib, g_view_fav;
std::string g_view_key_lib, g_view_key_fav;

const std::vector<const CheatItem*>& library_items(bool favorites) {
    std::string key = favorites ? "F" : "L";
    key += g_search;
    key += '|';
    key += std::to_string(Cheats::all().size());
    if (favorites)
        for (const auto& id : g_profile.favorites) { key += id; key += ','; }
    std::vector<const CheatItem*>& cache = favorites ? g_view_fav : g_view_lib;
    std::string& ckey = favorites ? g_view_key_fav : g_view_key_lib;
    if (key != ckey) {
        ckey = key;
        cache.clear();
        if (favorites) {
            for (const auto& id : g_profile.favorites)
                if (const CheatItem* c = Cheats::find(id)) cache.push_back(c);
        } else {
            cache = Cheats::search(g_search);
        }
    }
    return cache;
}

std::wstring W(const std::string& s) { return io::to_wide(s); }
std::string U(const std::wstring& s) { return io::to_utf8(s); }

void toast(const std::wstring& msg, bool ok = true) {
    if (!ok) sfx::err();
    g_toast = msg;
    g_toast_ok = ok;
    g_toast_t = 0.f;
}

bool is_admin_user() { return g_acc.valid && W(g_acc.username) == ADMIN_NAME; }

// ShowYT — владелец: только он может выдавать значки
bool is_owner() {
    if (!g_acc.valid) return false;
    std::wstring me = W(g_acc.username);
    std::wstring owner = ADMIN_NAME;
    if (me.size() != owner.size()) return false;
    for (size_t i = 0; i < me.size(); ++i)
        if (towlower(me[i]) != towlower(owner[i])) return false;
    return true;
}

std::wstring now_relative(const Presence::Peer& p) {
    if (Presence::is_online(p)) return L"в сети";
    if (p.last_seen_epoch <= 0) return L"оффлайн";
    long long diff = (long long)time(nullptr) - p.last_seen_epoch;
    if (diff < 60) return L"только что";
    if (diff < 3600) return std::to_wstring(diff / 60) + L" мин назад";
    if (diff < 86400) return std::to_wstring(diff / 3600) + L" ч назад";
    return std::to_wstring(diff / 86400) + L" дн назад";
}

// ============================== темы на диске ==============================

std::wstring theme_path() { return io::appdata_dir() + L"\\theme.txt"; }

void load_theme() {
    std::string text = io::trim(io::read_text(theme_path()));
    if (!text.empty()) {
        int v = atoi(text.c_str());
        if (v >= 0 && v < th::THEME_COUNT) g_theme = v;
    }
    g_prev_theme = g_theme;
    g_theme_blend = 1.f;
    g_T = th::base(g_theme);
}

void save_theme() { io::write_all(theme_path(), std::to_string(g_theme)); }

// --- своя тема: custom_theme.txt (цвета в формате RRGGBB) ---
std::wstring custom_path() { return io::appdata_dir() + L"\\custom_theme.txt"; }

std::string hex_of(Color c) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%02X%02X%02X", c.GetR(), c.GetG(), c.GetB());
    return buf;
}

Color color_of(const std::string& hex, Color fallback) {
    if (hex.size() != 6) return fallback;
    unsigned v = (unsigned)strtoul(hex.c_str(), nullptr, 16);
    return th::rgb((v >> 16) & 255, (v >> 8) & 255, v & 255);
}

void load_custom() {
    std::map<std::string, std::string> kv;
    for (const std::string& line : io::lines(io::read_text(custom_path()))) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[io::trim(line.substr(0, eq))] = io::trim(line.substr(eq + 1));
    }
    const th::CustomCfg& cur = th::custom_cfg();
    auto col = [&](const char* k, Color fb) {
        auto it = kv.find(k);
        return it == kv.end() ? fb : color_of(it->second, fb);
    };
    // старые файлы (5 базовых цветов) разворачиваются в полный набор, новые ключи перекрывают
    const bool light = kv.count("light") ? (kv["light"] == "1") : cur.light;
    th::CustomCfg c = th::from_basics(col("accent", cur.accent), col("accent2", cur.accent2),
                                      col("bgTop", cur.bgTop), col("bgBottom", cur.bgBottom),
                                      col("panel", cur.panel), light);
    for (const auto& r : th::roles()) {
        auto it = kv.find(r.key);
        if (it != kv.end()) c.*(r.field) = color_of(it->second, c.*(r.field));
    }
    c.light = light;
    if (kv.count("pattern")) c.pattern = std::min(6, std::max(0, atoi(kv["pattern"].c_str())));
    if (kv.count("glow")) c.glow = std::min(150, std::max(30, atoi(kv["glow"].c_str())));
    th::custom_cfg() = c;
    th::refresh_custom();
}

void save_custom() {
    const th::CustomCfg& c = th::custom_cfg();
    std::string body;
    for (const auto& r : th::roles()) body += std::string(r.key) + "=" + hex_of(c.*(r.field)) + "\n";
    body += std::string("light=") + (c.light ? "1" : "0") + "\n";
    body += "pattern=" + std::to_string(c.pattern) + "\n";
    body += "glow=" + std::to_string(c.glow) + "\n";
    io::write_all(custom_path(), body);
}

// --- заставка (лоадер): loader.txt — режим 0/1/2 ---
std::wstring loader_path() { return io::appdata_dir() + L"\\loader.txt"; }

void apply_intro_mode(int mode) {
    g_intro_mode = std::min(2, std::max(0, mode));
    g_intro_len = (g_intro_mode == 1) ? 4.2f : 10.2f;
    if (g_intro_mode == 2) {
        g_intro_off = true;
        g_intro_t = g_intro_len;
    }
}

void load_loader() {
    std::string text = io::trim(io::read_text(loader_path()));
    apply_intro_mode(text.empty() ? 0 : atoi(text.c_str()));
}

void save_loader() { io::write_all(loader_path(), std::to_string(g_intro_mode)); }

// --- кастомизация GUI: gui.txt ---
std::wstring gui_path() { return io::appdata_dir() + L"\\gui.txt"; }

void load_gui() {
    for (const std::string& line : io::lines(io::read_text(gui_path()))) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = io::trim(line.substr(0, eq));
        std::string v = io::trim(line.substr(eq + 1));
        if (k == "blur") g_gui.blur = std::min(3, std::max(0, atoi(v.c_str())));
        else if (k == "blur_all") g_gui.blur_all = (v == "1");
        else if (k == "opacity") g_gui.opacity = std::min(100, std::max(30, atoi(v.c_str())));
        else if (k == "rainbow") g_gui.rainbow = (v == "1");
        else if (k == "use_accent") g_gui.use_accent = (v == "1");
        else if (k == "accent") g_gui.accent = color_of(v, g_gui.accent);
        else if (k == "bg") g_gui.bg_path = v;
    }
    ++g_gui_ver;
    apply_gui_runtime();
}

void save_gui() {
    std::string body;
    body += "blur=" + std::to_string(g_gui.blur) + "\n";
    body += std::string("blur_all=") + (g_gui.blur_all ? "1" : "0") + "\n";
    body += "opacity=" + std::to_string(g_gui.opacity) + "\n";
    body += std::string("rainbow=") + (g_gui.rainbow ? "1" : "0") + "\n";
    body += std::string("use_accent=") + (g_gui.use_accent ? "1" : "0") + "\n";
    body += "accent=" + hex_of(g_gui.accent) + "\n";
    body += "bg=" + g_gui.bg_path + "\n";
    io::write_all(gui_path(), body);
}

// любая правка GUI: сохранить и пересобрать фон/блюр при следующем кадре
void gui_changed() {
    ++g_gui_ver;
    apply_gui_runtime();
    save_gui();
}

// свой фон-картинка: вписывается «cover» в фон и затемняется, чтобы UI читался
void apply_custom_bg() {
    if (!g_bg || g_gui.bg_path.empty()) return;
    // картинка декодируется с диска один раз и переиспользуется при пересборке фона
    static std::wstring s_path;
    static std::unique_ptr<Bitmap> s_src;
    if (!s_src || s_path != W(g_gui.bg_path)) {
        s_path = W(g_gui.bg_path);
        s_src.reset(Bitmap::FromFile(s_path.c_str()));
        if (!s_src || s_src->GetLastStatus() != Ok) { s_src.reset(); s_path.clear(); return; }
    }
    Bitmap* im = s_src.get();
    const float bw = (float)g_bg->GetWidth(), bh = (float)g_bg->GetHeight();
    const float iw = (float)im->GetWidth(), ih = (float)im->GetHeight();
    if (iw < 1.f || ih < 1.f) return;
    Graphics gb(g_bg);
    gb.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    const float k = std::max(bw / iw, bh / ih);
    const float dw = iw * k, dh = ih * k;
    gb.DrawImage(im, RectF((bw - dw) * 0.5f, (bh - dh) * 0.5f, dw, dh));
    SolidBrush shade(Color((BYTE)(g_T.light ? 60 : 110), 0, 0, 0));
    gb.FillRectangle(&shade, 0.f, 0.f, bw, bh);
}

void switch_theme(int idx) {
    if (idx < 0 || idx >= th::THEME_COUNT || idx == g_theme) return;
    g_prev_theme = g_theme;
    g_theme = idx;
    g_theme_blend = 0.f;
    save_theme();
    toast(std::wstring(L"тема: ") + th::base(idx).name);
}

// ============================== инжектор ==============================

void set_inj_msg(const std::wstring& m) {
    std::lock_guard<std::mutex> lk(g_inj_mx);
    g_inj_msg = m;
}

std::wstring get_inj_msg() {
    std::lock_guard<std::mutex> lk(g_inj_mx);
    return g_inj_msg;
}

std::wstring cheats_dir() {
    std::wstring d = io::appdata_dir() + L"\\cheats";
    io::ensure_dir(d);
    return d;
}

const CheatItem* active_cheat() {
    if (!g_profile.favorite_cheat.empty()) {
        if (const CheatItem* c = Cheats::find(g_profile.favorite_cheat)) return c;
    }
    return nullptr;
}

std::wstring resolve_dll() {
    if (!g_profile.favorite_dll.empty()) {
        std::wstring p = W(g_profile.favorite_dll);
        if (io::exists(p)) return p;
    }
    if (const CheatItem* c = active_cheat()) {
        if (!c->url.empty()) {
            std::wstring p = W(c->url);
            if (io::exists(p)) return p;
        }
    }
    std::wstring def = cheats_dir() + L"\\cheat.dll";
    if (io::exists(def)) return def;
    return L"";
}

void start_injection(bool launch_if_missing) {
    if (g_busy.load()) { toast(L"инжект уже идёт", false); return; }
    std::wstring dll = resolve_dll();
    if (dll.empty()) {
        toast(L"сначала выберите DLL (Библиотека → Установить)", false);
        return;
    }

    g_busy = true;
    g_phase = 1;
    g_prog = 30;
    const InjectMode mode = g_mode;
    set_inj_msg(L"ищем процесс CS2…");

    std::thread([dll, launch_if_missing, mode]() {
        DWORD pid = 0;
        bool wait_ok = Injector::wait_for_process(L"cs2.exe", 1200, pid);
        if (wait_ok) {
            g_phase = 4;
            g_prog = 620;
            set_inj_msg(L"процесс найден, инжектим…");
            // даём игре догрузиться
            for (int i = 0; i < 8 && g_busy.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(90));
                g_prog = 620 + i * 10;
            }
        } else if (launch_if_missing) {
            g_phase = 2;
            g_prog = 180;
            set_inj_msg(L"запускаем CS2 через Steam…");
            bool launched = Injector::launch(L"steam://rungameid/730", L"");
            if (!launched) {
                g_phase = 6;
                g_prog = 0;
                set_inj_msg(L"не удалось запустить Steam");
                g_busy = false;
                return;
            }
            g_phase = 3;
            for (int i = 0; i < 120; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                g_prog = 180 + (i * 420) / 120;
                if (Injector::find_process(L"cs2.exe")) break;
            }
            pid = Injector::find_process(L"cs2.exe");
            if (!pid) {
                g_phase = 6;
                g_prog = 0;
                set_inj_msg(L"CS2 так и не запустилась (таймаут)");
                g_busy = false;
                return;
            }
            g_phase = 4;
            g_prog = 640;
            set_inj_msg(L"ждём окно игры…");
            DWORD wp = 0;
            Injector::wait_for_window(L"cs2.exe", L"Counter-Strike", 45000, wp);
            for (int i = 0; i < 10 && g_busy.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                g_prog = 640 + i * 8;
            }
        } else {
            g_phase = 6;
            g_prog = 0;
            set_inj_msg(L"CS2 не запущена");
            g_busy = false;
            return;
        }

        if (!g_busy.load()) return;

        set_inj_msg(L"загружаем DLL в процесс…");
        g_prog = 760;
        InjectResult r = Injector::inject(L"cs2.exe", dll, pid, mode);
        g_prog = 1000;
        if (r.ok) {
            g_phase = 5;
            set_inj_msg(L"чит загружен — играй аккуратно");
        } else {
            g_phase = 6;
            set_inj_msg(L"ошибка: " + W(r.error));
        }
        g_busy = false;
    }).detach();
}

// ============================== профиль ==============================

// стиль аватарки для присутствия: «цвет.рамка.форма.свечение» (только числа)
std::string avatar_style_string() {
    return std::to_string(g_profile.avatar_color) + "." + std::to_string(g_profile.avatar_frame) + "." +
           std::to_string(g_profile.avatar_shape) + "." + std::to_string(g_profile.avatar_glow);
}

// разбор чужого стиля; при ошибке остаются значения по умолчанию
void parse_avatar_style(const std::string& style, int& col, int& frame, int& shape, int& glow) {
    int v[4] = { col, frame, shape, glow };
    int k = 0;
    size_t pos = 0;
    while (k < 4 && pos <= style.size()) {
        size_t dot = style.find('.', pos);
        std::string part = style.substr(pos, dot == std::string::npos ? std::string::npos : dot - pos);
        if (part.empty() || part.size() > 3 || part.find_first_not_of("0123456789") != std::string::npos) return;
        v[k++] = std::atoi(part.c_str());
        if (dot == std::string::npos) break;
        pos = dot + 1;
    }
    if (k < 4) return;
    col = v[0]; frame = v[1]; shape = v[2]; glow = v[3];
}

// значки на сервер — выдаёт только владелец; подтверждение — хеш его пароля
void push_badges(const std::string& user) {
    if (!is_owner()) return;
    std::vector<std::string> ids;
    for (const auto& w : Badges::for_user(W(user))) ids.push_back(io::to_utf8(w));
    Api::badges_push(g_acc.username, Auth::current_pass_hash(), user, ids);
}

void reload_admin_users();
// ответ сервера по значкам: кэш пишется локально, экраны обновляются
void apply_remote_badges(const std::string& name, int code, const std::string& text) {
    if (code != 200 || name.empty()) return;
    std::vector<std::wstring> ids;
    for (const std::string& line : io::lines(text)) {
        std::string t = io::trim(line);
        if (!t.empty()) ids.push_back(W(t));
    }
    Badges::set_local(W(name), ids);
    if (g_acc.valid && name == g_acc.username) g_my_badges = Badges::for_user(W(name));
    if (g_screen == S_USER && g_view_user == W(name)) g_view_badges = Badges::for_user(W(name));
    if (g_admin_user == W(name)) reload_admin_users();
}

void reload_profile() {
    g_profile = Profile::load(W(g_acc.username));
    g_my_badges = Badges::for_user(W(g_acc.username));
    g_bio_text = g_profile.bio;
    g_yt_text = g_profile.link_yt;
    g_link2_text = g_profile.link_other;
    g_banner_style = g_profile.banner % 4;
    g_accent_pref = g_profile.accent_pref % 7;
    g_bg_intensity = g_profile.bg_intensity % 3;
    g_ui_rad = g_profile.ui_radius % 3;
    g_ui_glass = g_profile.ui_glass % 3;
    g_ui_glow = g_profile.ui_glow % 3;
}

// текст визитки -> в профиль (пишется сразу, «Сохранить» тоже не мешает)
void commit_card() {
    g_profile.bio = g_bio_text;
    g_profile.link_yt = g_yt_text;
    g_profile.link_other = g_link2_text;
    g_profile.banner = g_banner_style;
    g_profile.accent_pref = g_accent_pref;
    g_profile.bg_intensity = g_bg_intensity;
}

// Открыть профиль другого участника (клик по строке в «Онлайн»).
void open_user_profile(const std::wstring& user) {
    if (user.empty()) return;
    g_view_user = user;
    g_view_data = Profile::load(user);
    g_view_badges = Badges::for_user(user);
    Api::request_profile(io::to_utf8(user));   // свежий профиль с сервера придёт в основном цикле
    Api::request_badges(io::to_utf8(user));
    g_screen = S_USER;
    g_page = 0.f;
    g_last_screen = S_USER;
}

void save_profile() {
    if (!g_acc.valid) return;
    commit_card();
    Profile::save(W(g_acc.username), g_profile);
    Api::profile_push(g_acc.username, Profile::to_remote(g_profile));   // на сервер (с картинками)
}

// ответ сервера по профилю: свой — при входе, чужой — на открытом экране профиля
void apply_remote_profile(const std::string& name, int code, const std::string& text) {
    if (name.empty()) return;
    bool own = g_acc.valid && name == g_acc.username;
    if (own) {
        if (code == 200) {
            Profile::Data r = Profile::from_remote(text, W(name));
            // на сервере картинки может не быть (например, она была больше лимита) — оставляем свою локальную
            if (r.avatar_image.empty()) r.avatar_image = g_profile.avatar_image;
            if (r.banner_image.empty()) r.banner_image = g_profile.banner_image;
            g_profile = r;
            Profile::save(W(name), g_profile);
            reload_profile();
        } else if (code == 404) {
            // на сервере профиля ещё нет — отправляем локальный
            Api::profile_push(name, Profile::to_remote(g_profile));
        }
    }
    if (g_screen == S_USER && g_view_user == W(name) && code == 200) {
        Profile::Data r = Profile::from_remote(text, W(name));
        if (r.avatar_image.empty()) r.avatar_image = g_view_data.avatar_image;
        if (r.banner_image.empty()) r.banner_image = g_view_data.banner_image;
        g_view_data = r;
    }
}

void logout() {
    if (g_logged && g_acc.valid) {
        Presence::go_offline(W(g_acc.username));
        save_profile();
    }
    Auth::clear_session();
    Auth::forget_session();
    g_logged = false;
    g_screen = S_HOME;
    g_user.clear(); g_email.clear(); g_pass.clear();
    g_acc = Account{};
    g_profile = Profile::Data{};
    g_peers.clear();
    g_my_badges.clear();
    g_admin_users.clear();
    g_admin_user.clear();
    g_admin_user_badges.clear();
    g_admin_user_counts.clear();
    g_tag_text.clear();
    g_tag_focus = false;
    g_field = 0;
    g_search.clear();
    g_status_focus = false;
    g_login = 0.f;
    g_page = 1.f;
    g_theme_popup = false;
    g_toast = L"вы вышли из аккаунта";
    g_toast_ok = true;
    g_toast_t = 0.f;
}

// Аккаунты живут на сервере проекта; локальный файл — зеркало для офлайна.
// сервер недоступен или ещё не знает про аккаунты -> работаем на локальном зеркале
bool net_fail(const std::string& e) {
    return e.rfind("нет связи", 0) == 0 || e.rfind("сервер устарел", 0) == 0;
}

void finish_login() {
    g_acc = Auth::current();
    if (g_remember) Auth::save_session(g_acc.username);
    else Auth::forget_session();
    g_logged = true;
    g_field = 0;
    reload_profile();
    Api::request_profile(g_acc.username);   // свой профиль с сервера (картинки, визитка, настройки)
    Api::request_badges(g_acc.username);     // свои значки с сервера
    Api::load_config();
    if (Api::has_server() && Api::auto_sync()) Api::request_pull();
    Presence::heartbeat(W(g_acc.username), W(g_profile.favorite_cheat), avatar_style_string());
    g_peers = Presence::fetch();
    g_page = 0.f;
    g_last_screen = g_screen;
    g_screen = S_HOME;
    toast(L"с возвращением, " + W(g_acc.username));
    g_pass.clear();
}

void do_login() {
    const std::string& u8 = g_user;
    const std::string& p8 = g_pass;
    const std::string& e8 = g_email;
    std::string serr;

    if (g_reg) {
        if (Api::server_register(u8, p8, e8, serr)) {
            Auth::register_user(g_user, g_email, g_pass);
            g_reg = false;
            if (Auth::current().valid) {
                // сразу входим: новый пользователь появляется в онлайн-списке, не дожидаясь отдельного входа
                g_pass.clear();
                toast(L"аккаунт создан на сервере проекта");
                finish_login();
                return;
            }
            g_pass.clear();
            toast(L"аккаунт создан на сервере проекта — войдите");
            return;
        }
        if (net_fail(serr) && Auth::register_user(g_user, g_email, g_pass)) {
            g_reg = false;
            if (Auth::current().valid) {
                g_pass.clear();
                toast(L"сервер недоступен — аккаунт создан локально");
                finish_login();
                return;
            }
            g_pass.clear();
            toast(L"сервер недоступен — аккаунт создан локально");
            return;
        }
        toast(net_fail(serr) ? W(Auth::last_error()) : W(serr), false);
        return;
    }

    std::string semail;
    if (Api::server_login(u8, p8, semail, serr)) {
        if (!Auth::login(g_user, g_pass)) {
            Auth::register_user(g_user, semail, g_pass);
            Auth::login(g_user, g_pass);
        }
        if (Auth::current().valid) { finish_login(); return; }
        toast(L"не удалось создать локальную сессию", false);
        return;
    }
    if (net_fail(serr) && Auth::login(g_user, g_pass)) {
        finish_login();
        return;
    }
    // аккаунт есть только на этом компьютере (сервер не принял регистрацию раньше):
    // пароль верный локально — досоздаём аккаунт на сервере, чтобы он попал в списки
    if (serr == "аккаунт не найден на сервере" && Auth::login(g_user, g_pass)) {
        std::string remail = Auth::current().email, rerr;
        if (Api::server_register(u8, p8, remail, rerr)) toast(L"аккаунт отправлен на сервер");
        else toast(L"вход локально: сервер не принял аккаунт (" + W(rerr) + L")", false);
        finish_login();
        return;
    }
    toast(net_fail(serr) ? W(Auth::last_error()) : W(serr), false);
}

// ============================== ввод ==============================

void append_utf8(std::string& s, wchar_t ch) {
    if (ch < 32) return;
    if (ch == 127) return;
    wchar_t buf[2] = { ch, 0 };
    char out[8] = {0};
    int n = WideCharToMultiByte(CP_UTF8, 0, buf, 1, out, sizeof(out), nullptr, nullptr);
    if (n > 0) s.append(out, n);
}

void backspace_utf8(std::string& s) {
    while (!s.empty()) {
        unsigned char c = (unsigned char)s.back();
        s.pop_back();
        if ((c & 0xC0) != 0x80) break;
    }
}

std::wstring masked(const std::string& s) {
    std::wstring w;
    // заменяем каждый символ UTF-8 на «•»
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = (unsigned char)s[i];
        if ((c & 0xC0) != 0x80) w.push_back(L'\u2022');
    }
    return w;
}

std::string clipboard_text() {
    std::string out;
    if (!OpenClipboard(g_hwnd)) return out;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* w = (const wchar_t*)GlobalLock(h);
        if (w) out = io::to_utf8(w);
        GlobalUnlock(h);
    }
    CloseClipboard();
    // убираем переводы строк
    std::string clean;
    for (char c : out) if (c != '\r' && c != '\n') clean.push_back(c);
    return clean;
}

std::wstring browse_file(const wchar_t* filter, const wchar_t* title) {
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

void open_folder(const std::wstring& path) {
    ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void open_url(const std::wstring& url) {
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// ============================== вёрстка: общие части ==============================

void layout_chrome() {
    if (!g_logged) return;
    for (int i = 0; i < NAV_COUNT; ++i) set_spot(SP_NAV + i, R(14.f, NAV_Y0 + i * NAV_STEP, 148.f, 40.f));   // между пунктами 8 px, до статистики 16 px

    int cx = VW - 42;
    set_spot(SP_MIN, R((float)(cx - 76), 12.f, 32.f, 26.f));
    set_spot(SP_CLOSE, R((float)(cx - 34), 12.f, 32.f, 26.f));
    set_spot(SP_THEME_BTN, R(14.f, 588.f, 148.f, 52.f));
    set_spot(SP_TOP_USER, R((float)VW - 42.f - 76.f - 214.f, 9.f, 206.f, 30.f));
}

void layout_login() {
    const float px = 370.f, py = 166.f, pw = 360.f;
    set_spot(SP_LIB_ROW + 0, R(px + 28.f, py + 108.f, pw - 56.f, 42.f));                   // имя
    if (g_reg) set_spot(SP_LIB_ROW + 1, R(px + 28.f, py + 176.f, pw - 56.f, 42.f));        // email
    set_spot(SP_LIB_ROW + 2, R(px + 28.f, py + (g_reg ? 244.f : 176.f), pw - 56.f, 42.f)); // пароль
    if (!g_reg) set_spot(SP_LIB_ROW + 5, R(px + 28.f, py + 238.f, pw - 56.f, 22.f));       // «запомнить меня»
    set_spot(SP_LIB_ROW + 3, R(px + 28.f, py + (g_reg ? 306.f : 270.f), pw - 56.f, 44.f)); // кнопка
    set_spot(SP_LIB_ROW + 4, R(px + 28.f, py + (g_reg ? 364.f : 328.f), pw - 56.f, 22.f)); // ссылка
    set_spot(SP_THEME_BTN, R((float)VW - 74.f, 24.f, 46.f, 40.f));                          // тема до входа
}

void layout_home() {
    set_spot(SP_LAUNCH, R(224.f, 208.f, 232.f, 46.f));
    set_spot(SP_MODE, R(468.f, 208.f, 158.f, 46.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_QUICK + i, R(200.f + i * 191.f, 286.f, 178.f, 104.f));
    set_spot(SP_INJ_MODE + 0, R(796.f, 420.f, 132.f, 34.f));
    set_spot(SP_INJ_MODE + 1, R(934.f, 420.f, 132.f, 34.f));
    set_spot(SP_INJ_START, R(792.f, 552.f, 272.f, 44.f));
    int onlineRows = 0;
    if (g_profile.show_online_list) {
        for (const auto& p : g_peers) {
            if (!Presence::is_online(p)) continue;
            if (onlineRows < (int)SP_ONLINE_N)
                set_spot(SP_ONLINE + onlineRows, R(792.f, 128.f + onlineRows * 50.f, 272.f, 44.f));
            ++onlineRows;
        }
    }
}

void layout_library(bool favorites) {
    set_spot(SP_SEARCH, R(CX, 104.f, 420.f, 40.f));
    const std::vector<const CheatItem*>& items = library_items(favorites);

    g_lib_scroll_max = std::max(0, (int)items.size() - LIB_ROWS);
    int start = std::max(0, std::min(g_lib_scroll, g_lib_scroll_max));
    int shown = std::min((int)items.size() - start, LIB_ROWS);
    for (int i = 0; i < shown; ++i) {
        float ry = 152.f + i * 96.f;
        set_spot(SP_LIB_ROW + i, R(CX, ry, CW, 86.f));
        set_spot(SP_LIB_INSTALL + i, R(CX + CW - 132.f, ry + 24.f, 116.f, 38.f));
        set_spot(SP_LIB_FAV + i, R(CX + CW - 172.f, ry + 24.f, 34.f, 38.f));
        g_lib_ids[i] = items[start + i]->id;
        if (favorites) g_fav_ids[i] = items[start + i]->id;
    }
    for (int i = std::max(shown, 0); i < LIB_ROWS; ++i) {
        g_lib_ids[i].clear();
        if (favorites) g_fav_ids[i].clear();
    }
}

std::vector<R> tag_chips() {
    std::vector<R> v;
    float x = 224.f, y = 536.f;
    for (size_t i = 0; i < g_profile.tags.size() && i < 4; ++i) {
        std::wstring t = W(g_profile.tags[i]);
        float w = 34.f + (float)t.size() * 6.5f;
        if (x + w > 504.f) break;
        v.push_back(R(x, y, w, 22.f));
        x += w + 6.f;
    }
    return v;
}

void layout_profile() {
    // --- левая карточка: личность, теги, визитка ---
    set_spot(SP_PROF_BANNER, R(224.f, 294.f, 296.f, 36.f));      // статус
    set_spot(SP_PROF_BIO, R(224.f, 350.f, 296.f, 40.f));
    set_spot(SP_PROF_YT, R(224.f, 408.f, 296.f, 28.f));
    set_spot(SP_PROF_LINK2, R(224.f, 442.f, 296.f, 28.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PROF_BANNER_STYLE + i, R(224.f + i * 62.f, 488.f, 56.f, 26.f));
    set_spot(SP_PROF_BANNER_IMG, R(406.f, 488.f, 114.f, 26.f));
    set_spot(SP_PROF_TAG_FIELD, R(224.f, 562.f, 244.f, 26.f));
    set_spot(SP_PROF_TAG_ADD, R(476.f, 562.f, 44.f, 26.f));
    auto chips = tag_chips();
    for (size_t i = 0; i < chips.size(); ++i) set_spot(SP_PROF_TAG + (int)i, chips[i]);

    // --- правая карточка: настройки ---
    for (int i = 0; i < 5; ++i) set_spot(SP_PROF_TOGGLE + i, R(1012.f, 100.f + i * 30.f, 44.f, 22.f));
    // ряды выровнены по колонкам: левая 576..800, правая 848..1056
    // кнопки 26 px, между рядами 8 px, между группами 14–16 px
    for (int i = 0; i < 8; ++i) {
        set_spot(SP_PROF_COLOR + i,     R(576.f + i * 28.f, 296.f, 26.f, 26.f));
        set_spot(SP_PROF_COLOR + 8 + i, R(576.f + i * 28.f, 330.f, 26.f, 26.f));
    }
    for (int i = 0; i < 4; ++i) set_spot(SP_PROF_FRAME + i,     R(848.f + i * 53.f, 296.f, 49.f, 26.f));
    for (int i = 0; i < 4; ++i) set_spot(SP_PROF_FRAME + 4 + i, R(848.f + i * 53.f, 330.f, 49.f, 26.f));
    for (int i = 0; i < 4; ++i) set_spot(SP_PROF_NICK + i,     R(576.f + i * 57.f, 392.f, 53.f, 26.f));
    for (int i = 0; i < 4; ++i) set_spot(SP_PROF_NICK + 4 + i, R(576.f + i * 57.f, 426.f, 53.f, 26.f));
    for (int i = 0; i < 4; ++i) set_spot(SP_PROF_NICK + 8 + i, R(576.f + i * 57.f, 460.f, 53.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PROF_BG + i, R(576.f + i * 77.f, 520.f, 70.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PROF_SHAPE + i, R(848.f + i * 72.f, 392.f, 64.f, 24.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PROF_GLOW + i, R(848.f + i * 72.f, 452.f, 64.f, 26.f));
    set_spot(SP_PROF_AVATAR_IMG, R(848.f, 494.f, 208.f, 24.f));
    // нижний ряд действий: общая линия 606..634
    set_spot(SP_PROF_CUST, R(224.f, 606.f, 296.f, 28.f));
    set_spot(SP_PROF_SAVE, R(576.f, 606.f, 232.f, 28.f));
    set_spot(SP_PROF_LOGOUT, R(824.f, 606.f, 232.f, 28.f));
}

// одинаковые прямоугольники для отрисовки и кликов
// только реально существующие значки, в стабильном порядке
std::vector<std::wstring> admin_granted_ids() {
    std::vector<std::wstring> v;
    for (const auto& id : g_admin_user_badges) {
        Badges::Info bi;
        if (Badges::find(id, bi)) v.push_back(id);
    }
    return v;
}

std::vector<R> badge_grant_rects(bool granted, size_t start = 0) {
    std::vector<R> v;
    // чипы компактные (шаг 26 px), строк хватает на все значки: встроенные + свои
    float x = 644.f, y = granted ? 380.f : 470.f;
    float ymax = granted ? 436.f : 606.f;
    if (granted) {
        for (const auto& id : admin_granted_ids()) {
            Badges::Info bi;
            if (!Badges::find(id, bi)) continue;
            if (v.size() >= 20) break;   // SP_ADMIN_GRANTED: 20 слотов
            float w = 30.f + (float)bi.label.size() * 6.8f + 12.f;
            if (x + w > 1056.f) { x = 644.f; y += 26.f; }
            if (y > ymax) break;
            v.push_back(R(x, y, w, 22.f));
            x += w + 5.f;
        }
    } else {
        // start — с какого значка показываем (прокрутка колёсиком); первые start пропускаем
        const auto all = Badges::every();
        for (size_t k = start; k < all.size(); ++k) {
            const auto& bi = all[k];
            if (v.size() >= 60) break;   // SP_ADMIN_GRANT: 60 слотов (видимых строк меньше — см. ymax)
            float w = 30.f + (float)bi.label.size() * 6.8f + 12.f;
            if (x + w > 1056.f) { x = 644.f; y += 26.f; }
            if (y > ymax) break;
            v.push_back(R(x, y, w, 22.f));
            x += w + 5.f;
        }
    }
    return v;
}

void reload_admin_users() {
    // список: локальные аккаунты + все пользователи с сервера (без дублей)
    g_admin_users = Auth::list_users();
    for (const auto& su : Api::server_users())
        if (std::find(g_admin_users.begin(), g_admin_users.end(), su) == g_admin_users.end())
            g_admin_users.push_back(su);
    std::sort(g_admin_users.begin(), g_admin_users.end());
    if (g_admin_user.empty() && !g_admin_users.empty()) g_admin_user = W(g_admin_users[0]);
    bool found = false;
    for (const auto& u : g_admin_users) if (W(u) == g_admin_user) found = true;
    if (!found && !g_admin_users.empty()) g_admin_user = W(g_admin_users[0]);
    if (!g_admin_user.empty()) g_admin_user_badges = Badges::for_user(g_admin_user);
    else g_admin_user_badges.clear();
    g_admin_user_counts.clear();
    for (const auto& u : g_admin_users)
        g_admin_user_counts.push_back((int)Badges::for_user(W(u)).size());
    g_admin_users_dirty = false;
}

void admin_open_badges() {
    g_admin_tab = 1;
    g_admin_field = -1;
    reload_admin_users();
}

void layout_admin() {
    set_spot(SP_ADMIN_TAB + 0, R(CX, 104.f, 140.f, 36.f));
    if (is_owner()) set_spot(SP_ADMIN_TAB + 2, R(CX + 296.f, 104.f, 140.f, 36.f));   // «Пользователи»
    if (is_owner()) set_spot(SP_ADMIN_TAB + 1, R(CX + 148.f, 104.f, 140.f, 36.f));

    if (g_admin_tab == 0) {
        for (int i = 0; i < 3; ++i) set_spot(SP_ADMIN_FIELD + i, R(224.f, 206.f + i * 56.f, 384.f, 36.f));
        set_spot(SP_ADMIN_BROWSE, R(616.f, 318.f, 144.f, 36.f));
        set_spot(SP_ADMIN_PICK, R(576.f, 378.f, 160.f, 36.f));
        set_spot(SP_ADMIN_ADD, R(224.f, 422.f, 180.f, 38.f));
        for (int i = 0; i < 3; ++i) set_spot(SP_ADMIN_DEL + i, R(700.f, 522.f + i * 34.f, 30.f, 26.f));
        set_spot(SP_ADMIN_SERVER, R(800.f, 212.f, 256.f, 36.f));
        set_spot(SP_ADMIN_PULL, R(800.f, 316.f, 256.f, 38.f));
        set_spot(SP_ADMIN_PUSH, R(800.f, 362.f, 256.f, 38.f));
        set_spot(SP_ADMIN_AUTO, R(1012.f, 412.f, 44.f, 22.f));
        return;
    }

    // ---- вкладка значков (только ShowYT) ----
    set_spot(SP_ADMIN_FIELD + 0, R(224.f, 198.f, 244.f, 34.f));   // название
    set_spot(SP_ADMIN_FIELD + 1, R(484.f, 198.f, 96.f, 34.f));    // цвет
    set_spot(SP_ADMIN_SHAPE, R(224.f, 292.f, 120.f, 30.f));       // форма
    set_spot(SP_ADMIN_ADD, R(224.f, 340.f, 356.f, 38.f));

    for (int i = 0; i < kBadgeGlyphN; ++i) {
        int col = i % 8, row = i / 8;
        set_spot(SP_ADMIN_GLYPH + i, R(224.f + col * 44.f, 452.f + row * 36.f, 40.f, 32.f));
    }

    for (int i = 0; i < 8 && g_admin_sel_off + i < (int)g_admin_users.size(); ++i)
        set_spot(SP_ADMIN_USER + i, R(644.f, 180.f + i * 34.f, 412.f, 28.f));   // строки через 34 px

    auto granted = badge_grant_rects(true);
    for (size_t i = 0; i < granted.size(); ++i) set_spot(SP_ADMIN_GRANTED + (int)i, granted[i]);
    auto avail = badge_grant_rects(false, (size_t)g_admin_grant_off);
    for (size_t i = 0; i < avail.size(); ++i) set_spot(SP_ADMIN_GRANT + (int)i, avail[i]);
}

// id сегментов «Стиль интерфейса»: 3 строки — свои споты, 4-я строка — заставка
int ui_seg_spot(int r, int i) { return r == 3 ? SP_LOADER_INTRO + i : SP_SET_UI + r * 3 + i; }
void layout_editor();
void layout_gui();
void layout_pc();
void save_profile_silent();

void layout_settings() {
    for (int i = 0; i < th::BUILTIN_COUNT; ++i)
        set_spot(SP_SET_THEME + i, R(CX + (i % 3) * 284.f, 100.f + (i / 3) * 98.f, 270.f, 88.f));
    set_spot(SP_SET_THEME + th::THEME_CUSTOM, R(CX + 500.f, 58.f, 170.f, 32.f));
    set_spot(SP_THEME_EDIT, R(CX + 684.f, 58.f, 154.f, 32.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_SET_ROW + i, R(568.f, 346.f + i * 38.f, 44.f, 24.f));
    set_spot(SP_SET_MODE + 0, R(672.f, 392.f, 180.f, 38.f));
    set_spot(SP_SET_MODE + 1, R(860.f, 392.f, 180.f, 38.f));
    set_spot(SP_SET_TEST, R(868.f, 456.f, 188.f, 34.f));
    for (int r = 0; r < 4; ++r)
        for (int i = 0; i < 3; ++i)
            set_spot(ui_seg_spot(r, i), R(376.f + i * 62.f, 496.f + r * 26.f, 58.f, 20.f));   // строки через 26 px
    set_spot(SP_SET_LAUNCH, R(672.f, 536.f, 384.f, 44.f));
    set_spot(SP_PERF, R(CX + 432.f - 22.f - 170.f, 310.f, 170.f, 24.f));
    set_spot(SP_SET_FOLDER, R(222.f, 606.f, 122.f, 28.f));   // три кнопки в один ряд
    set_spot(SP_SET_RESET, R(355.f, 606.f, 122.f, 28.f));
    set_spot(SP_GUI_OPEN, R(488.f, 606.f, 122.f, 28.f));
}

void layout_user() {
    set_spot(SP_USER_BACK, R(CX, 64.f, 132.f, 34.f));
    set_spot(SP_USER_LINK + 0, R(552.f, 432.f, 232.f, 36.f));   // YouTube
    set_spot(SP_USER_LINK + 1, R(800.f, 432.f, 232.f, 36.f));   // вторая ссылка
}

void layout_about() {
    set_spot(SP_ABOUT_LINK + 0, R(224.f, 536.f, 200.f, 42.f));
    set_spot(SP_ABOUT_LINK + 1, R(440.f, 536.f, 220.f, 42.f));
}

void layout_popup() {
    if (!g_theme_popup) return;
    for (int i = 0; i < th::BUILTIN_COUNT; ++i)
        set_spot(SP_SET_THEME + i, R(252.f + (i % 3) * 200.f, 220.f + (i / 3) * 106.f, 188.f, 96.f));
    set_spot(SP_SET_THEME + th::THEME_CUSTOM, R(600.f, 172.f, 120.f, 30.f));
    set_spot(SP_THEME_EDIT, R(728.f, 172.f, 120.f, 30.f));
    for (int i = 0; i < 7; ++i) set_spot(SP_SET_ACCENT + i, R(252.f + i * 44.f, 470.f, 34.f, 34.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_SET_INTENSITY + i, R(600.f + i * 82.f, 470.f, 74.f, 34.f));
}

void rebuild_layout() {
    if (!is_owner()) g_admin_tab = 0;
    for (int i = 0; i < SP_COUNT; ++i) g_spot_ok[i] = false;
    layout_chrome();
    if (!g_logged) {
        layout_login();
    } else {
        switch (g_screen) {
            case S_HOME:      layout_home(); break;
            case S_LIBRARY:   layout_library(false); break;
            case S_FAVORITES: layout_library(true); break;
            case S_PROFILE:   layout_profile(); break;
            case S_ADMIN:     if (is_admin_user()) layout_admin(); else layout_home(); break;
            case S_SETTINGS:  layout_settings(); break;
            case S_ABOUT:     layout_about(); break;
            case S_USER:      layout_user(); break;
        }
    }
    layout_popup();
    if (g_editor) layout_editor();
    layout_gui();
    layout_pc();
}

// ============================== анимации ==============================

bool scene_fx_enabled();   // живые частицы сцены (определено ниже)

int g_timer_ms = 16;
float g_frame_ema = 16.f;   // средняя длительность кадра, мс

// 60 fps нужны только пока что-то реально движется; в покое хватает 8–10 fps,
// при выключенных анимациях — 4 fps (только для служебных таймеров).
bool scene_fx_enabled();
int desired_frame_ms() {
    // заставка идёт на 30 кадров в секунду: для загрузчика этого достаточно, нагрузка вдвое ниже
    if (!g_intro_off) return 33;
    const int nav_now = (g_screen == S_USER) ? (int)S_PROFILE : (int)g_screen;
    float nav_target = NAV_Y0 + (g_logged ? (float)nav_now * NAV_STEP : 0.f);
    bool busy = !g_intro_off ||
                std::fabs(g_page - 1.f) > 0.002f ||
                std::fabs(g_login - 1.f) > 0.002f ||
                std::fabs(g_theme_blend - 1.f) > 0.002f ||
                std::fabs(g_nav_ind - nav_target) > 0.3f ||
                std::fabs(g_popup - (g_theme_popup ? 1.f : 0.f)) > 0.003f ||
                std::fabs(g_editor_a - (g_editor ? 1.f : 0.f)) > 0.003f ||
                std::fabs(g_gui_a - (g_gui_open ? 1.f : 0.f)) > 0.003f ||
                std::fabs(g_pc_a - (g_pc_open ? 1.f : 0.f)) > 0.003f ||
                std::fabs(g_bm_a - (g_bm_open ? 1.f : 0.f)) > 0.003f ||
                g_gui.rainbow ||
                g_press > 0.004f || !g_ripples.empty() ||
                g_toast_t >= 0.f || g_phase.load() != 0;
    if (!busy)
        for (int i = 0; i < SP_COUNT; ++i) {
            float want = (g_spot_ok[i] && g_spot[i].has((float)g_mx, (float)g_my)) ? 1.f : 0.f;
            if (std::fabs(g_hot[i] - want) > 0.004f) { busy = true; break; }
        }
    if (busy) return g_frame_ema > 13.f ? 33 : 16;   // кадр дольше ~13 мс — 30 fps, чтобы не забивать процессор
    if (scene_fx_enabled()) return 33;   // живая сцена: 30 fps, но кэш фона не трогаем
    return g_profile.enable_animations ? 110 : 250;
}

void update_spot_hover() {
    for (int i = 0; i < SP_COUNT; ++i) {
        bool inside = g_spot_ok[i] && g_spot[i].has((float)g_mx, (float)g_my);
        g_hot[i] = A(g_hot[i], inside ? 1.f : 0.f, inside ? 24.f : 15.f);
    }
}

void update_animations() {
    // плавный ползунок меню
    int navIdx = (g_screen == S_USER) ? S_PROFILE : (int)g_screen;
    float targetY = NAV_Y0 + (float)navIdx * NAV_STEP;
    if (!g_logged) targetY = NAV_Y0;
    g_nav_ind = A(g_nav_ind, targetY, 14.f);

    // переход страницы
    if (g_screen != g_last_screen) {
        g_last_screen = g_screen;
        g_page = 0.f;
    }
    g_page = A(g_page, 1.f, 9.f);
    g_login = A(g_login, 1.f, 6.f);
    g_popup = A(g_popup, g_theme_popup ? 1.f : 0.f, 16.f);
    g_editor_a = A(g_editor_a, g_editor ? 1.f : 0.f, 12.f);
    g_gui_a = A(g_gui_a, g_gui_open ? 1.f : 0.f, 12.f);
    g_pc_a = A(g_pc_a, g_pc_open ? 1.f : 0.f, 12.f);
    g_bm_a = A(g_bm_a, g_bm_open ? 1.f : 0.f, 12.f);
    g_press = A(g_press, 0.f, 10.f);

    // заставка при запуске: ~5 секунд
    static bool intro_finished = false;
    if (!g_intro_off) {
        g_intro_t += g_dt;
        if (g_intro_t >= g_intro_len) { g_intro_t = g_intro_len; g_intro_off = true; sfx::chime(); }
    }
    if (g_intro_off && !intro_finished) {
        intro_finished = true;
        g_page = 0.f;      // экран входа появляется своим переходом уже после заставки
        g_login = 0.f;
    }

    // параллакс
    float px = clampf(((float)g_mx - VW * 0.5f) / (VW * 0.5f), -1.f, 1.f);
    float py = clampf(((float)g_my - VH * 0.5f) / (VH * 0.5f), -1.f, 1.f);
    if (g_mx < 0) { px = 0.f; py = 0.f; }
    g_par_x = A(g_par_x, px, 3.5f);
    g_par_y = A(g_par_y, py, 3.5f);

    // плавные переключатели
    g_sw[0] = A(g_sw[0], g_profile.enable_animations ? 1.f : 0.f, 14.f);
    g_sw[1] = A(g_sw[1], g_profile.show_online_list ? 1.f : 0.f, 14.f);
    g_sw[4] = A(g_sw[4], g_profile.enable_sound ? 1.f : 0.f, 14.f);
    sfx::enabled() = g_profile.enable_sound && !g_safe_mode;
    g_sw[2] = A(g_sw[2], g_profile.show_badges ? 1.f : 0.f, 14.f);
    g_sw[3] = A(g_sw[3], g_profile.show_stats ? 1.f : 0.f, 14.f);
    g_sw_auto = A(g_sw_auto, Api::auto_sync() ? 1.f : 0.f, 14.f);

    // тема
    g_theme_blend = A(g_theme_blend, 1.f, 7.f);
    g_T = th::blend(g_prev_theme, g_theme, anim::ease_in_out_cubic(g_theme_blend));

    // свой акцент (7 вариантов) поверх темы
    if (g_accent_pref > 0 && g_accent_pref < 7) {
        static const Color kPick[7] = {
            Color(255, 20, 184, 166), Color(255, 56, 150, 230), Color(255, 186, 82, 255),
            Color(255, 240, 140, 30),  Color(255, 226, 42, 54),  Color(255, 74, 222, 128),
            Color(255, 250, 204, 21)
        };
        Color a = kPick[g_accent_pref];
        g_T.accent = a;
        g_T.accent2 = th::tone(a, 0.42f);
    }
    // кастомизация GUI: радужный или свой фиксированный акцент (поверх темы)
    if (g_gui.rainbow) {
        float hue = std::fmod(g_time_anim * 0.07f, 1.f);
        g_T.accent = th::hsv(hue, 0.72f, 1.f);
        g_T.accent2 = th::hsv(std::fmod(hue + 0.33f, 1.f), 0.6f, 1.f);
    } else if (g_gui.use_accent) {
        g_T.accent = g_gui.accent;
        g_T.accent2 = th::tone(g_gui.accent, 0.42f);
    }
    // сила свечения интерфейса
    if (g_ui_glow == 0) g_T.glow = std::max(10, g_T.glow - 18);
    else if (g_ui_glow == 2) g_T.glow = std::min(150, g_T.glow + 22);
    // насыщенность фона
    if (g_bg_intensity == 0) {
        g_T.bgTop = th::mix(g_T.bgTop, g_T.bgMid, 0.35f);
        g_T.bgBottom = th::mix(g_T.bgBottom, g_T.bgMid, 0.4f);
        g_T.pattern = 0;
    } else if (g_bg_intensity == 2) {
        g_T.bgBottom = th::mix(g_T.bgBottom, g_T.accent, 0.16f);
        g_T.bgTop = th::mix(g_T.bgTop, g_T.accent, 0.06f);
        g_T.glow = std::min(150, g_T.glow + 25);
    }

    // тост
    if (g_toast_t >= 0.f) g_toast_t += g_dt;

    // ripple
    for (auto& r : g_ripples) r.t += g_dt;
    g_ripples.erase(std::remove_if(g_ripples.begin(), g_ripples.end(),
                                   [](const Ripple& r) { return r.t > 0.78f; }), g_ripples.end());

    // CS2 / presence
    // «запомнить меня»: восстановить сохранённую сессию без ввода пароля
    if (g_restore_pending) {
        g_restore_pending = false;
        if (!g_logged && Auth::current().valid) { g_remember = true; finish_login(); }
    }

    // тяжёлые опросы (снимок процессов, чтение файлов присутствия) идут в фоне:
    // UI-поток только забирает готовый результат, поэтому не подвисает
    static std::future<bool> s_cs2_f;
    static std::future<std::vector<Presence::Peer>> s_peers_f;
    auto ready = [](auto& f) {
        return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    };
    if (ready(s_cs2_f)) g_cs2 = s_cs2_f.get();
    if (ready(s_peers_f)) g_peers = s_peers_f.get();
    static size_t s_users_seen = 0;
    if (g_screen == S_ADMIN || g_screen == S_USER) {
        Api::request_users();
        size_t n = Api::server_users().size();
        if (n != s_users_seen) { s_users_seen = n; reload_admin_users(); }
    }
    if (g_logged) {
        g_cs2_timer += g_dt;
        if (g_cs2_timer > 5.f && !s_cs2_f.valid()) {
            g_cs2_timer = 0.f;
            s_cs2_f = std::async(std::launch::async, []() { return Injector::is_process_running(L"cs2.exe"); });
        }
        g_presence_timer += g_dt;
        if (g_presence_timer > 6.f && !s_peers_f.valid()) {
            g_presence_timer = 0.f;
            s_peers_f = std::async(std::launch::async, []() { return Presence::fetch(); });
        }
        g_heartbeat_timer += g_dt;
        if (g_heartbeat_timer > 20.f) {
            g_heartbeat_timer = 0.f;
            if (g_acc.valid) Presence::heartbeat(W(g_acc.username), W(g_profile.favorite_cheat), avatar_style_string());
        }
    }

    // сервер: результаты фоновых запросов
    int apiEvent = Api::tick();
    if (apiEvent) toast(Api::event_text(), apiEvent != 3);

    // значки с сервера: свои, открытого профиля и выбранного в админке (раз в 6 с)
    {
        static float s_badge_timer = 0.f;
        int bcode = 0;
        std::string btext;
        if (g_acc.valid && Api::take_badges(g_acc.username, bcode, btext)) apply_remote_badges(g_acc.username, bcode, btext);
        if (g_screen == S_USER && !g_view_user.empty()) {
            std::string vn = io::to_utf8(g_view_user);
            if (Api::take_badges(vn, bcode, btext)) apply_remote_badges(vn, bcode, btext);
        }
        if (g_screen == S_ADMIN && !g_admin_user.empty()) {
            std::string an = io::to_utf8(g_admin_user);
            if (Api::take_badges(an, bcode, btext)) apply_remote_badges(an, bcode, btext);
        }
        s_badge_timer += g_dt;
        if (s_badge_timer > 6.f) {
            s_badge_timer = 0.f;
            if (g_acc.valid) Api::request_badges(g_acc.username);
            if (g_screen == S_USER && !g_view_user.empty()) Api::request_badges(io::to_utf8(g_view_user));
            if (g_screen == S_ADMIN && !g_admin_user.empty()) Api::request_badges(io::to_utf8(g_admin_user));
        }
    }

    // профиль с сервера (свой и открытый чужой)
    {
        int pcode = 0;
        std::string ptext;
        if (g_acc.valid && Api::take_profile(g_acc.username, pcode, ptext)) apply_remote_profile(g_acc.username, pcode, ptext);
        if (g_screen == S_USER && !g_view_user.empty()) {
            std::string vname = io::to_utf8(g_view_user);
            if (Api::take_profile(vname, pcode, ptext)) apply_remote_profile(vname, pcode, ptext);
        }
    }

    // результат инжекта
    int ph = g_phase.load();
    if (ph == 5 && g_toast_t < 0.f) {
        toast(get_inj_msg());
        g_phase = 0;
        g_prog = 0;
    } else if (ph == 6 && g_toast_t < 0.f) {
        toast(get_inj_msg(), false);
        g_phase = 0;
        g_prog = 0;
    }
}

// ============================== фон ==============================

SolidBrush* g_star_brush[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };

void init_stars() {
    if (!g_star_brush[0])
        for (int i = 0; i < 5; ++i)
            g_star_brush[i] = new SolidBrush(Color((BYTE)(28 + i * 26), 235, 238, 255));
    if (!g_stars.empty()) return;
    unsigned int seed = 1337u;
    auto rnd = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return (float)((seed >> 8) & 0xFFFF) / 65535.f;
    };
    for (int i = 0; i < 64; ++i) {
        Star s;
        s.x = rnd() * (float)VW;
        s.y = rnd() * (float)VH;
        s.size = 0.8f + rnd() * 1.6f;
        s.phase = rnd() * 6.283f;
        s.speed = 0.4f + rnd() * 1.1f;
        g_stars.push_back(s);
    }
}

void build_orb(Bitmap*& target, float radius, Color center) {
    if (target) { delete target; target = nullptr; }
    int d = (int)(radius * 2.f);
    if (d < 8) d = 8;
    target = new Bitmap(d, d, PixelFormat32bppPARGB);
    Graphics g(target);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    GraphicsPath p;
    p.AddEllipse(0.f, 0.f, (REAL)d, (REAL)d);
    PathGradientBrush pb(&p);
    pb.SetCenterPoint(PointF((REAL)d * 0.5f, (REAL)d * 0.5f));
    pb.SetCenterColor(center);
    Color surround[1] = { th::with_alpha(center, 0) };
    int n = 1;
    pb.SetSurroundColors(surround, &n);
    g.FillPath(&pb, &p);
}

// Узоры фона. Рисуются один раз при сборке кэша (не в кадре).
void bg_pattern(Graphics& g) {
    const int kind = g_T.pattern;
    const Color ov = g_T.overlay;
    (void)ov;

    if (kind == 1) {
        // ЛЕТНЯЯ: реалистичный закат на пляже — слоистое небо, диск солнца,
        // море с бликами, мокрый песок с отражением и силуэты пальм.
        const float horizon = VH * 0.60f;
        const float sunX = VW * 0.70f, sunY = horizon - 34.f;
        const float sunR = 62.f;

        auto soft_ellipse = [&](float x, float y, float w, float h, Color c, int layers) {
            for (int k = layers; k >= 1; --k) {
                float g2 = (float)k / (float)layers;
                SolidBrush b(th::with_alpha(c, (int)(c.GetA() * (0.16f + 0.34f * (1.f - g2)))));
                float e = g2 * 1.4f;
                g.FillEllipse(&b, x - w * e * 0.5f, y - h * e * 0.5f, w * (1.f + e), h * (1.f + e));
            }
            SolidBrush core(c);
            g.FillEllipse(&core, x, y, w, h);
        };

        // --- небо: тёплая дымка у горизонта и холодная высь
        {
            LinearGradientBrush haze(PointF(0.f, horizon - 250.f), PointF(0.f, horizon + 6.f),
                                     Color(0, 0, 0, 0), th::with_alpha(th::rgb(255, 214, 164), 150));
            g.FillRectangle(&haze, -40.f, horizon - 250.f, (REAL)VW + 80.f, 256.f);
            LinearGradientBrush cool(PointF(0.f, -40.f), PointF(0.f, VH * 0.30f),
                                     th::with_alpha(th::rgb(120, 146, 196), 74), Color(0, 0, 0, 0));
            g.FillRectangle(&cool, -40.f, -40.f, (REAL)VW + 80.f, VH * 0.30f + 40.f);
        }

        // --- солнце: ореол, корона, сплюснутый диск
        {
            GraphicsPath halo;
            halo.AddEllipse(sunX - 300.f, sunY - 300.f, 600.f, 600.f);
            PathGradientBrush hb(&halo);
            hb.SetCenterPoint(PointF(sunX, sunY));
            hb.SetCenterColor(th::with_alpha(th::rgb(255, 236, 190), 205));
            Color ring[1] = { th::with_alpha(th::rgb(255, 148, 96), 0) };
            int n = 1;
            hb.SetSurroundColors(ring, &n);
            g.FillPath(&hb, &halo);

            soft_ellipse(sunX - sunR * 1.5f, sunY - sunR * 1.5f, sunR * 3.f, sunR * 3.f,
                         th::with_alpha(th::rgb(255, 216, 150), 120), 4);
            // диск чуть сплюснут — как у горизонта
            float rx = sunR, ry = sunR * 0.9f;
            LinearGradientBrush disc(PointF(sunX, sunY - ry), PointF(sunX, sunY + ry),
                                     th::rgb(255, 254, 232), th::rgb(255, 206, 132));
            g.FillEllipse(&disc, sunX - rx, sunY - ry, rx * 2.f, ry * 2.f);
            SolidBrush hot(th::with_alpha(th::rgb(255, 255, 248), 230));
            g.FillEllipse(&hot, sunX - rx * 0.62f, sunY - ry * 0.66f, rx * 1.24f, ry * 1.3f);
        }

        // --- слоистые облака с подсветкой со стороны солнца
        auto cloud = [&](float cx, float cy, float wide, float thin, int seed, int alpha) {
            unsigned int sd = (unsigned int)seed * 2654435761u + 7u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            const int puffs = 9 + (seed % 4);
            for (int i = 0; i < puffs; ++i) {
                float t = (float)i / (float)(puffs - 1);
                float x = cx + (t - 0.5f) * wide;
                float y = cy + std::sin(t * 3.1f + seed) * thin * 0.35f;
                float w = wide * (0.16f + rnd() * 0.16f) * (1.f - std::fabs(t - 0.5f) * 0.7f);
                float h = thin * (0.7f + rnd() * 0.6f);
                // тело облака
                SolidBrush body(th::with_alpha(th::rgb(255, 214, 206), alpha));
                g.FillEllipse(&body, x - w * 0.5f, y - h * 0.5f, w, h);
                // тень снизу
                SolidBrush under(th::with_alpha(th::rgb(178, 138, 160), (int)(alpha * 0.45f)));
                g.FillEllipse(&under, x - w * 0.45f, y + h * 0.08f, w * 0.9f, h * 0.5f);
                // тёплая кромка со стороны солнца
                SolidBrush lit(th::with_alpha(th::rgb(255, 246, 214), (int)(alpha * 0.7f)));
                g.FillEllipse(&lit, x - w * 0.30f, y - h * 0.42f, w * 0.55f, h * 0.42f);
            }
        };
        cloud(VW * 0.22f, 96.f, 460.f, 46.f, 3, 92);
        cloud(VW * 0.60f, 150.f, 380.f, 34.f, 11, 70);
        cloud(VW * 0.88f, 64.f, 320.f, 30.f, 7, 60);
        cloud(VW * 0.34f, 232.f, 520.f, 26.f, 19, 54);
        cloud(VW * 0.78f, 286.f, 300.f, 20.f, 23, 40);

        // --- море
        {
            LinearGradientBrush sea(PointF(0.f, horizon), PointF(0.f, (REAL)VH),
                                    th::with_alpha(th::rgb(126, 176, 190), 240),
                                    th::with_alpha(th::rgb(10, 38, 62), 252));
            g.FillRectangle(&sea, -40.f, horizon, (REAL)VW + 80.f, (REAL)VH - horizon + 40.f);
            // дымка на горизонте
            LinearGradientBrush hz(PointF(0.f, horizon - 30.f), PointF(0.f, horizon + 26.f),
                                   th::with_alpha(th::rgb(255, 226, 186), 150), Color(0, 0, 0, 0));
            g.FillRectangle(&hz, -40.f, horizon - 30.f, (REAL)VW + 80.f, 56.f);
            Pen hl(th::with_alpha(th::rgb(255, 244, 214), 190), 1.8f);
            g.DrawLine(&hl, -40.f, horizon, (REAL)VW + 40.f, horizon);
        }
        // солнечная дорожка и блики
        {
            for (int i = 0; i < 70; ++i) {
                float t = (float)i / 69.f;
                float y = horizon + 3.f + t * t * (VH - horizon) * 0.95f;
                float spread = 12.f + t * 210.f;
                float wob = std::sin(i * 1.9f) * (6.f + t * 26.f) + std::sin(i * 0.7f) * 4.f;
                float w = 16.f + t * 120.f * (0.4f + 0.6f * std::fabs(std::sin(i * 2.3f)));
                int a = (int)(180 * (1.f - t * 0.55f));
                SolidBrush gl(th::with_alpha(th::rgb(255, 236, 186), a));
                g.FillEllipse(&gl, sunX - w * 0.5f + wob, y, w, 2.f + t * 3.6f);
                if (i % 3 == 0) {
                    SolidBrush bright(th::with_alpha(th::rgb(255, 252, 232), 150));
                    g.FillEllipse(&bright, sunX - w * 0.18f + wob, y, w * 0.36f, 1.8f + t * 2.f);
                }
                (void)spread;
            }
        }
        // волны: гребни и рябь
        for (int k = 0; k < 22; ++k) {
            float t = (float)k / 21.f;
            float y0 = horizon + 8.f + t * t * (VH - horizon);
            int a = (int)(34 + 60 * t);
            for (float x = -30.f; x < (float)VW + 30.f; x += 34.f + t * 40.f) {
                float y = y0 + std::sin((x + k * 57.f) * 0.017f) * (1.4f + t * 3.2f);
                Pen wp(th::with_alpha(th::rgb(232, 248, 255), a), 0.9f + t * 1.3f);
                wp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                g.DrawLine(&wp, x, y, x + 12.f + t * 26.f, y);
            }
        }

        // --- мокрый песок и пена
        {
            GraphicsPath sand;
            sand.AddLine(-40.f, (REAL)VH + 40.f, -40.f, VH * 0.885f);
            for (float x = -40.f; x <= (float)VW + 40.f; x += 18.f) {
                float y = VH * 0.885f + std::sin(x * 0.0085f) * 11.f + std::sin(x * 0.031f) * 3.4f;
                sand.AddLine(x, y, x + 1.f, y);
            }
            sand.AddLine((REAL)VW + 40.f, (REAL)VH + 40.f, (REAL)VW + 40.f, (REAL)VH + 40.f);
            sand.CloseFigure();
            LinearGradientBrush sb(PointF(0.f, VH * 0.87f), PointF(0.f, (REAL)VH + 20.f),
                                   th::with_alpha(th::rgb(250, 222, 176), 246),
                                   th::with_alpha(th::rgb(186, 138, 96), 250));
            g.FillPath(&sb, &sand);
            // влажная кромка: отражение неба
            LinearGradientBrush wet(PointF(0.f, VH * 0.885f), PointF(0.f, VH * 0.93f),
                                    th::with_alpha(th::rgb(255, 196, 150), 130), Color(0, 0, 0, 0));
            g.FillRectangle(&wet, -40.f, VH * 0.885f, (REAL)VW + 80.f, VH * 0.05f);
            // пена
            for (int i = 0; i < 90; ++i) {
                float x = -20.f + (float)((i * 173) % (VW + 40));
                float y = VH * 0.883f + std::sin(x * 0.0085f) * 11.f + std::sin(x * 0.031f) * 3.4f;
                SolidBrush fo(th::with_alpha(th::rgb(255, 255, 255), 110 + (i % 4) * 30));
                g.FillEllipse(&fo, x, y - 2.f + (i % 3), 8.f + (i % 5) * 3.f, 2.4f + (i % 3));
            }
            // отражение солнца в мокром песке
            for (int i = 0; i < 12; ++i) {
                float y = VH * 0.89f + i * 5.f;
                SolidBrush r(th::with_alpha(th::rgb(255, 214, 160), (int)(90 - i * 6)));
                g.FillEllipse(&r, sunX - 40.f - i * 3.f, y, 80.f + i * 6.f, 4.f);
            }
            // крупинки песка
            for (int i = 0; i < 220; ++i) {
                float x = (float)((i * 197) % VW);
                float y = VH * 0.90f + (float)((i * 83) % (int)(VH * 0.10f));
                SolidBrush d(th::with_alpha(i % 2 ? th::rgb(150, 110, 74) : th::rgb(255, 244, 210), 60));
                g.FillEllipse(&d, x, y, 1.8f, 1.4f);
            }
        }

        // тени пальм на мокром песке (тянутся от солнца)
        {
            auto shadow = [&](float bx, float len, float dir, float w) {
                for (int i = 0; i < 9; ++i) {
                    float t = (float)i / 8.f;
                    float x = bx + dir * len * t;
                    float y = VH * 0.905f + t * t * 46.f;
                    float ww = w * (1.f - t * 0.55f);
                    SolidBrush b(th::with_alpha(th::rgb(84, 52, 34), (int)(62 * (1.f - t * 0.7f))));
                    // тень косо уходит от ствола: сдвиг по Y даёт ощущение перспективы
                    g.FillEllipse(&b, x - ww * 0.5f, y + dir * t * 6.f, ww, 7.f + t * 9.f);
                }
            };
            shadow(96.f, 220.f, -1.f, 46.f);
            shadow((float)VW - 92.f, 260.f, 1.f, 54.f);
            shadow((float)VW - 196.f, 150.f, 1.f, 34.f);
        }
        // отражения пальм в мокром песке (вертикальные смазанные силуэты)
        {
            auto refl = [&](float bx, float h, float wid, float alpha) {
                for (int i = 0; i < 10; ++i) {
                    float t = (float)i / 9.f;
                    float y = VH * 0.905f + t * (h * 0.28f);
                    float w = wid * (0.55f + t * 0.75f);
                    SolidBrush b(th::with_alpha(th::rgb(46, 30, 22), (int)(alpha * (1.f - t * 0.85f))));
                    g.FillEllipse(&b, bx - w * 0.5f + std::sin(t * 6.f) * 3.f, y, w, 4.f + t * 5.f);
                }
            };
            refl(96.f, 268.f, 26.f, 110.f);
            refl((float)VW - 92.f, 320.f, 32.f, 120.f);
            refl((float)VW - 196.f, 196.f, 20.f, 90.f);
        }
        // светлые полосы от облаков на воде
        for (int i = 0; i < 7; ++i) {
            float y = horizon + 22.f + i * 26.f;
            float w = 260.f + (float)((i * 137) % 420);
            float x = (float)((i * 211) % (VW - 200));
            SolidBrush b(th::with_alpha(th::rgb(255, 246, 226), 20));
            g.FillEllipse(&b, x, y, w, 5.f + (i % 3) * 2.f);
        }
        // дымка над водой (атмосферная перспектива)
        for (int i = 0; i < 4; ++i) {
            LinearGradientBrush mist(PointF(0.f, horizon - 26.f + i * 12.f),
                                     PointF(0.f, horizon + 30.f + i * 12.f),
                                     Color(0, 0, 0, 0), th::with_alpha(th::rgb(255, 230, 200), 22));
            g.FillRectangle(&mist, -40.f, horizon - 30.f + i * 12.f, (REAL)VW + 80.f, 70.f);
        }

        // --- пальмы-силуэты с листвой и подсветкой
        auto palm = [&](float bx, float by, float h, float lean) {
            Color dark = th::rgb(24, 18, 16);
            Color rim = th::with_alpha(th::rgb(255, 186, 128), 120);
            float tipX = bx + lean, tipY = by - h;
            // ствол: сегменты с сужением
            const int seg = 16;
            PointF prev(bx, by);
            for (int i = 1; i <= seg; ++i) {
                float t = (float)i / (float)seg;
                float x = bx + lean * (t * t * 0.9f + t * 0.1f);
                float y = by - h * t;
                Pen p(dark, (1.f - t) * 6.f + 4.f);
                p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                g.DrawLine(&p, prev.X, prev.Y, x, y);
                // кольца коры + подсветка с освещённой стороны
                if (i % 2 == 0) {
                    Pen ring(th::with_alpha(th::rgb(58, 42, 32), 180), 1.4f);
                    g.DrawLine(&ring, x - 3.f, y, x + 3.f, y);
                }
                Pen glow(rim, 1.f);
                g.DrawLine(&glow, x + 2.f, y, x + 3.f, y - h / (float)seg);
                prev = PointF(x, y);
            }
            // листья: 13 «перьев» с листочками
            for (int i = 0; i < 13; ++i) {
                float ang = -3.05f + i * 0.235f;
                float len = h * (0.40f + 0.10f * std::sin(i * 2.1f));
                float droop = 0.55f + 0.35f * std::fabs(std::cos(ang));
                GraphicsPath spine;
                PointF a(tipX, tipY);
                PointF b(tipX + std::cos(ang) * len * 0.45f, tipY + std::sin(ang) * len * 0.30f - len * 0.12f);
                PointF c2(tipX + std::cos(ang) * len * 0.80f, tipY + std::sin(ang) * len * 0.55f + len * 0.10f * droop);
                PointF d(tipX + std::cos(ang) * len, tipY + std::sin(ang) * len * 0.7f + len * 0.30f * droop);
                spine.AddBezier(a, b, c2, d);
                Pen sp(dark, 2.6f);
                sp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                g.DrawPath(&sp, &spine);
                // листочки вдоль пера
                const int n = 14;
                for (int k = 1; k < n; ++k) {
                    float t = (float)k / (float)n;
                    float mt = 1.f - t;
                    float px = mt * mt * mt * a.X + 3 * mt * mt * t * b.X + 3 * mt * t * t * c2.X + t * t * t * d.X;
                    float py = mt * mt * mt * a.Y + 3 * mt * mt * t * b.Y + 3 * mt * t * t * c2.Y + t * t * t * d.Y;
                    float ll = (1.f - t) * len * 0.20f + 4.f;
                    Pen lp(th::with_alpha(dark, 230), 1.5f);
                    lp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                    g.DrawLine(&lp, px, py, px + std::cos(ang + 1.15f) * ll, py + std::sin(ang + 1.15f) * ll + ll * 0.5f);
                    g.DrawLine(&lp, px, py, px + std::cos(ang - 1.15f) * ll, py + std::sin(ang - 1.15f) * ll + ll * 0.5f);
                }
            }
            // кокосы
            SolidBrush coco(th::rgb(38, 26, 18));
            g.FillEllipse(&coco, tipX - 10.f, tipY + 3.f, 11.f, 11.f);
            g.FillEllipse(&coco, tipX + 2.f, tipY + 7.f, 10.f, 10.f);
            g.FillEllipse(&coco, tipX - 3.f, tipY + 13.f, 9.f, 9.f);
        };
        palm(96.f, (float)VH * 1.0f, 268.f, 44.f);
        palm((float)VW - 92.f, (float)VH * 0.99f, 320.f, -60.f);
        palm((float)VW - 196.f, (float)VH * 1.0f, 196.f, -26.f);

        // трава и камешки на переднем плане
        for (int i = 0; i < 60; ++i) {
            float x = (i < 30) ? -10.f + i * 4.6f : (float)VW - 110.f + (i - 30) * 3.4f;
            float base = (float)VH + 4.f;
            float hh = 22.f + (float)((i * 37) % 42);
            float lean = -10.f + (float)((i * 13) % 20);
            Pen gr(th::with_alpha(th::rgb(30, 44, 28), 210), 1.8f);
            gr.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&gr, x, base, x + lean, base - hh);
        }
        for (int i = 0; i < 9; ++i) {
            float x = 240.f + (float)((i * 233) % (VW - 300));
            float y = VH * 0.955f + (float)((i * 47) % 26);
            SolidBrush sh(th::with_alpha(th::rgb(120, 96, 70), 190));
            g.FillEllipse(&sh, x, y, 7.f + (i % 3) * 3.f, 4.f + (i % 3) * 2.f);
        }

        // световые столбы от солнца (объёмный свет)
        for (int i = 0; i < 6; ++i) {
            float a = 1.35f + i * 0.085f;
            GraphicsPath ray;
            add_poly3(ray,  PointF(sunX, sunY),
                                          PointF(sunX + std::cos(a) * 1500.f - 60.f, sunY + std::sin(a) * 900.f),
                                          PointF(sunX + std::cos(a) * 1500.f + 95.f, sunY + std::sin(a) * 900.f) );
            SolidBrush rb(th::with_alpha(th::rgb(255, 240, 200), 12));
            g.FillPath(&rb, &ray);
        }
        // марево над водой: тонкие дрожащие полосы у горизонта
        for (int i = 0; i < 16; ++i) {
            float y = horizon - 12.f + i * 1.8f;
            float x = 40.f + (float)((i * 173) % (VW - 200));
            Pen hm(th::with_alpha(th::rgb(255, 236, 200), 26), 1.f);
            g.DrawLine(&hm, x, y, x + 90.f + (i % 4) * 40.f, y + 0.6f);
        }
        // боке переднего плана: расфокусированные блики
        {
            unsigned int sd = 6161u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 12; ++i) {
                float x = rnd() * (float)VW;
                float y = VH * 0.72f + rnd() * (VH * 0.30f);
                float r = 10.f + rnd() * 20.f;
                for (int k = 4; k >= 1; --k) {
                    SolidBrush b(th::with_alpha(th::rgb(255, 232, 186), 14 + 8 * (4 - k)));
                    float e = (float)k * 0.16f;
                    g.FillEllipse(&b, x - r * (1.f + e), y - r * (1.f + e),
                                  r * 2.f * (1.f + e), r * 2.f * (1.f + e));
                }
            }
        }

        // солнечная дорожка: блики на воде столбом под солнцем
        {
            float sx = (float)VW * 0.70f;
            unsigned int sd = 9911u;
            auto rnd = [&]() { sd = sd * 1664525u + 1013904223u; return (float)((sd >> 9) & 0xFFFF) / 65535.f; };
            for (int i = 0; i < 90; ++i) {
                float t = rnd();
                float y = horizon + 6.f + t * (VH * 0.50f);
                float spread = 18.f + t * 150.f;
                float x = sx + (rnd() - 0.5f) * spread;
                float w = 6.f + rnd() * (10.f + t * 26.f);
                SolidBrush b(th::with_alpha(th::rgb(255, 250, 226), (int)(40 + rnd() * 90 * (1.f - t * 0.5f))));
                g.FillRectangle(&b, x, y, w, 1.2f + rnd() * 1.8f);
            }
        }
        // парусник у горизонта
        {
            float bx = (float)VW * 0.34f, by = horizon - 2.f;
            SolidBrush hull(th::with_alpha(th::rgb(44, 40, 44), 200));
            g.FillRectangle(&hull, bx - 13.f, by - 3.f, 26.f, 3.2f);
            GraphicsPath sail;
            add_poly3(sail,  PointF(bx - 1.f, by - 22.f), PointF(bx + 11.f, by - 3.f),
                                           PointF(bx - 1.f, by - 3.f) );
            SolidBrush sb(th::with_alpha(th::rgb(250, 246, 236), 225));
            g.FillPath(&sb, &sail);
            GraphicsPath sail2;
            add_poly3(sail2,  PointF(bx - 3.f, by - 17.f), PointF(bx - 12.f, by - 3.f),
                                            PointF(bx - 3.f, by - 3.f) );
            g.FillPath(&sb, &sail2);
        }

        // передний план в расфокусе: листья пальм у верхних углов
        for (int i = 0; i < 7; ++i) {
            float x = (i < 4) ? -30.f + i * 26.f : (float)VW + 20.f - (i - 3) * 30.f;
            float y = (i < 4) ? -18.f + i * 9.f : -14.f + (i - 4) * 8.f;
            float r = 62.f + (float)((i * 37) % 40);
            for (int k = 5; k >= 1; --k) {
                SolidBrush b(th::with_alpha(th::rgb(28, 54, 30), 16 + 9 * (5 - k)));
                float e = (float)k * 0.19f;
                g.FillEllipse(&b, x - r * (1.f + e), y - r * 0.7f * (1.f + e),
                              r * 2.f * (1.f + e), r * 1.4f * (1.f + e));
            }
        }

        // чайки
        for (int i = 0; i < 6; ++i) {
            float x = 130.f + (float)((i * 191) % (VW - 300));
            float y = 84.f + (float)((i * 61) % 180);
            float w = 8.f + (i % 3) * 2.4f;
            Pen bp(th::with_alpha(th::rgb(52, 44, 44), 150), 1.6f);
            bp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&bp, x - w, y, x - w * 0.2f, y - w * 0.55f);
            g.DrawLine(&bp, x - w * 0.2f, y - w * 0.55f, x + w * 0.2f, y - w * 0.2f);
            g.DrawLine(&bp, x + w * 0.2f, y - w * 0.2f, x + w, y);
        }
    } else if (kind == 2) {
        // ЗИМНЯЯ: реалистичная новогодняя ночь — звёздное небо с млечным путём,
        // луна с кратерами, дальний лес в дымке, настоящие ели с иголками,
        // снег с блёстками, избушка с тёплым окном, гирлянда и снег в расфокусе.
        const float ground = VH * 0.78f;

        // --- небо: млечный путь и градиентная дымка
        {
            GraphicsState st = g.Save();
            g.RotateTransform(-18.f);
            LinearGradientBrush mw(PointF(0.f, 150.f), PointF(0.f, 330.f),
                                   Color(0, 0, 0, 0),
                                   th::with_alpha(th::rgb(150, 176, 232), 40));
            g.FillRectangle(&mw, -200.f, 150.f, (REAL)VW + 500.f, 140.f);
            LinearGradientBrush mw2(PointF(0.f, 210.f), PointF(0.f, 300.f),
                                    Color(0, 0, 0, 0),
                                    th::with_alpha(th::rgb(206, 220, 255), 26));
            g.FillRectangle(&mw2, -200.f, 210.f, (REAL)VW + 500.f, 90.f);
            g.Restore(st);
        }

        // --- звёзды разной яркости
        {
            unsigned int sd = 987654321u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 240; ++i) {
                float x = rnd() * (float)VW;
                float y = rnd() * ground * 0.92f;
                float r = 0.6f + rnd() * 1.6f;
                int a = 60 + (int)(rnd() * 150);
                SolidBrush stb(th::with_alpha(th::rgb(226, 240, 255), a));
                g.FillEllipse(&stb, x, y, r, r);
            }
            // яркие звёзды с лучиками
            for (int i = 0; i < 12; ++i) {
                float x = 40.f + rnd() * (float)VW * 0.9f;
                float y = 30.f + rnd() * ground * 0.6f;
                float rr = 1.8f + rnd() * 1.4f;
                SolidBrush core(th::with_alpha(Color(255, 255, 255, 255), 240));
                g.FillEllipse(&core, x - rr, y - rr, rr * 2.f, rr * 2.f);
                Pen fl(th::with_alpha(th::rgb(220, 236, 255), 120), 0.9f);
                g.DrawLine(&fl, x - rr * 5.f, y, x + rr * 5.f, y);
                g.DrawLine(&fl, x, y - rr * 5.f, x, y + rr * 5.f);
            }
        }

        // --- луна
        {
            float mx = VW * 0.815f, my = 96.f, mr = 33.f;
            GraphicsPath halo;
            halo.AddEllipse(mx - mr * 5.f, my - mr * 5.f, mr * 10.f, mr * 10.f);
            PathGradientBrush hb(&halo);
            hb.SetCenterPoint(PointF(mx, my));
            hb.SetCenterColor(th::with_alpha(th::rgb(198, 224, 255), 130));
            Color ring[1] = { th::with_alpha(th::rgb(198, 224, 255), 0) };
            int n = 1;
            hb.SetSurroundColors(ring, &n);
            g.FillPath(&hb, &halo);

            LinearGradientBrush disc(PointF(mx - mr, my - mr), PointF(mx + mr, my + mr),
                                     th::rgb(255, 253, 246), th::rgb(214, 222, 236));
            g.FillEllipse(&disc, mx - mr, my - mr, mr * 2.f, mr * 2.f);
            // кратеры
            struct C { float dx, dy, r, a; };
            const C craters[7] = { { -9, -8, 8, 42 }, { 7, -3, 6, 34 }, { -3, 10, 5, 36 },
                                   { 12, 11, 4, 28 }, { -14, 4, 4, 26 }, { 2, -14, 3.4f, 22 },
                                   { 16, -12, 3, 20 } };
            for (const auto& c : craters) {
                SolidBrush cb(th::with_alpha(th::rgb(186, 198, 218), c.a));
                g.FillEllipse(&cb, mx + c.dx - c.r, my + c.dy - c.r, c.r * 2.f, c.r * 2.f);
                SolidBrush hl(th::with_alpha(Color(255, 255, 255, 255), 90));
                g.FillEllipse(&hl, mx + c.dx - c.r, my + c.dy - c.r, c.r * 1.1f, c.r * 1.1f);
            }
            // лёгкая дымка, проходящая по диску
            SolidBrush veil(th::with_alpha(th::rgb(180, 200, 236), 46));
            g.FillEllipse(&veil, mx - mr * 1.6f, my + mr * 0.1f, mr * 3.2f, mr * 0.7f);
        }

        // --- снежный наст
        auto snow_ground = [&]() {
            GraphicsPath snow;
            snow.AddLine(-40.f, (REAL)VH + 40.f, -40.f, ground);
            for (float x = -40.f; x <= (float)VW + 40.f; x += 16.f) {
                float y = ground + std::sin(x * 0.0075f) * 12.f + std::sin(x * 0.021f) * 4.5f;
                snow.AddLine(x, y, x + 1.f, y);
            }
            snow.AddLine((REAL)VW + 40.f, (REAL)VH + 40.f, (REAL)VW + 40.f, (REAL)VH + 40.f);
            snow.CloseFigure();
            LinearGradientBrush sb(PointF(0.f, ground - 10.f), PointF(0.f, (REAL)VH + 20.f),
                                   th::with_alpha(th::rgb(246, 251, 255), 240),
                                   th::with_alpha(th::rgb(168, 196, 226), 246));
            g.FillPath(&sb, &snow);
        };
        snow_ground();

        // лунные тени ёлок на снегу (луна справа, тени влево)
        {
            auto snow_shadow = [&](float bx, float len, float w, float alpha) {
                for (int i = 0; i < 10; ++i) {
                    float t = (float)i / 9.f;
                    float x = bx - len * t;
                    float y = ground + 34.f + t * 34.f;
                    float ww = w * (1.f - t * 0.55f);
                    SolidBrush b(th::with_alpha(th::rgb(40, 62, 96), (int)(alpha * (1.f - t * 0.6f))));
                    g.FillEllipse(&b, x - ww * 0.5f, y, ww, 8.f + t * 12.f);
                }
            };
            snow_shadow(VW * 0.13f, 260.f, 70.f, 54.f);
            snow_shadow(VW * 0.31f, 190.f, 48.f, 44.f);
            snow_shadow(VW * 0.74f, 280.f, 78.f, 56.f);
            snow_shadow(VW * 0.90f, 200.f, 54.f, 46.f);
        }

        // --- дальний лес в дымке (два слоя)
        auto treeline = [&](float baseY, float hMin, float hMax, int alpha, unsigned int seed,
                            Color col) {
            unsigned int sd = seed;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (float x = -20.f; x < (float)VW + 40.f; x += 16.f + rnd() * 22.f) {
                float h = hMin + rnd() * (hMax - hMin);
                float w = h * (0.20f + rnd() * 0.08f);
                GraphicsPath tri;
                add_poly3(tri,  PointF(x, baseY - h),
                                              PointF(x - w, baseY),
                                              PointF(x + w, baseY) );
                SolidBrush b(th::with_alpha(col, alpha));
                g.FillPath(&b, &tri);
                // снег на кроне
                SolidBrush sn(th::with_alpha(th::rgb(226, 240, 255), (int)(alpha * 0.55f)));
                g.FillEllipse(&sn, x - w * 0.42f, baseY - h * 0.62f, w * 0.84f, h * 0.30f);
            }
        };
        treeline(ground + 6.f, 46.f, 96.f, 62, 13579u, th::rgb(30, 54, 74));
        treeline(ground + 12.f, 60.f, 130.f, 92, 24680u, th::rgb(22, 44, 58));

        // --- дальняя коробочка-избушка с тёплым окном
        {
            float cx = VW * 0.17f, cy = ground + 8.f;
            SolidBrush wood(th::with_alpha(th::rgb(58, 42, 36), 235));
            g.FillRectangle(&wood, cx - 46.f, cy - 56.f, 92.f, 58.f);
            // крыша со снегом
            GraphicsPath roof;
            add_poly3(roof,  PointF(cx - 60.f, cy - 54.f),
                                           PointF(cx, cy - 100.f),
                                           PointF(cx + 60.f, cy - 54.f) );
            SolidBrush rb(th::with_alpha(th::rgb(40, 30, 30), 240));
            g.FillPath(&rb, &roof);
            SolidBrush rsnow(th::with_alpha(th::rgb(240, 248, 255), 236));
            g.FillEllipse(&rsnow, cx - 58.f, cy - 66.f, 116.f, 16.f);
            g.FillEllipse(&rsnow, cx - 22.f, cy - 104.f, 46.f, 13.f);
            // тёплое окно с ореолом
            GraphicsPath wl;
            wl.AddEllipse(cx - 70.f, cy - 78.f, 140.f, 110.f);
            PathGradientBrush wb(&wl);
            wb.SetCenterPoint(PointF(cx, cy - 32.f));
            wb.SetCenterColor(th::with_alpha(th::rgb(255, 196, 96), 120));
            Color wring[1] = { th::with_alpha(th::rgb(255, 196, 96), 0) };
            int wn = 1;
            wb.SetSurroundColors(wring, &wn);
            g.FillPath(&wb, &wl);
            SolidBrush win(th::rgb(255, 214, 130));
            g.FillRectangle(&win, cx - 16.f, cy - 44.f, 32.f, 26.f);
            Pen frame(th::with_alpha(th::rgb(52, 36, 28), 240), 2.4f);
            g.DrawRectangle(&frame, cx - 16.f, cy - 44.f, 32.f, 26.f);
            g.DrawLine(&frame, cx, cy - 44.f, cx, cy - 18.f);
            // свет на снегу
            SolidBrush pool(th::with_alpha(th::rgb(255, 200, 120), 46));
            g.FillEllipse(&pool, cx - 80.f, cy + 6.f, 160.f, 22.f);
        }

        // --- настоящие ели: ветки с иголками и снегом
        auto fir = [&](float bx, float base, float h, bool deco) {
            Color needle = th::rgb(16, 52, 38);
            Color needleLit = th::rgb(30, 86, 58);
            Color snowC = th::rgb(232, 244, 255);
            const float trunkH = h * 0.10f;

            // ствол
            Pen tr(th::with_alpha(th::rgb(44, 34, 28), 220), h * 0.022f + 3.f);
            tr.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&tr, bx, base, bx, base - trunkH - h * 0.02f);

            const int rows = 16;
            for (int r = 0; r < rows; ++r) {
                float t = (float)r / (float)(rows - 1);          // 0 низ … 1 верх
                float y = base - trunkH - h * 0.06f - h * 0.90f * t;
                float span = h * 0.26f * std::pow(1.f - t, 0.92f) + 5.f;
                for (int side = -1; side <= 1; side += 2) {
                    float len = span * (0.82f + 0.18f * std::sin((t + side * 0.3f) * 9.f));
                    float ex = bx + side * len;
                    float ey = y + h * 0.030f * (1.f - t) + 2.f;
                    // ветка
                    GraphicsPath br;
                    br.AddBezier(PointF(bx, y), PointF(bx + side * len * 0.35f, y - 2.f),
                                 PointF(bx + side * len * 0.72f, y + 2.f), PointF(ex, ey));
                    Pen bp(needle, 2.6f - t * 1.4f);
                    bp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                    g.DrawPath(&bp, &br);
                    Pen bl(needleLit, 1.2f);
                    bl.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                    g.DrawPath(&bl, &br);
                    // иголки
                    const int needles = 7;
                    for (int k = 1; k <= needles; ++k) {
                        float u = (float)k / (float)needles;
                        float mt = 1.f - u;
                        float px = mt * mt * mt * bx + 3 * mt * mt * u * (bx + side * len * 0.35f) +
                                   3 * mt * u * u * (bx + side * len * 0.72f) + u * u * u * ex;
                        float py = mt * mt * mt * y + 3 * mt * mt * u * y + 3 * mt * u * u * (y + 2.f) +
                                   u * u * u * ey;
                        float nl = 5.f + (1.f - u) * 7.f;
                        Pen np(th::with_alpha(needle, 235), 1.2f);
                        np.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                        g.DrawLine(&np, px, py, px + side * nl * 0.5f, py - nl * 0.9f);
                        g.DrawLine(&np, px, py, px + side * nl * 0.8f, py + nl * 0.25f);
                        // снег на иголках
                        Pen sp(th::with_alpha(snowC, 200), 1.1f);
                        sp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                        g.DrawLine(&sp, px, py - 3.f, px + side * nl * 0.42f, py - nl * 0.75f);
                    }
                    // снежная шапка на ветке
                    Pen snowLine(th::with_alpha(snowC, 170), 2.2f - t);
                    snowLine.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                    g.DrawPath(&snowLine, &br);
                }
            }
            // макушка
            {
                float ty = base - trunkH - h * 0.99f;
                SolidBrush star(th::with_alpha(th::rgb(255, 226, 130), 250));
                GraphicsPath sp;
                const float R = 9.f;
                PointF pts[10];
                for (int i = 0; i < 10; ++i) {
                    float rr = (i % 2 == 0) ? R : R * 0.44f;
                    float a = -1.5708f + i * 0.6283f;
                    pts[i] = PointF(bx + std::cos(a) * rr, ty + std::sin(a) * rr);
                }
                sp.AddPolygon(pts, 10);
                g.FillPath(&star, &sp);
                GraphicsPath gl;
                gl.AddEllipse(bx - 30.f, ty - 30.f, 60.f, 60.f);
                PathGradientBrush gb(&gl);
                gb.SetCenterPoint(PointF(bx, ty));
                gb.SetCenterColor(th::with_alpha(th::rgb(255, 226, 150), 110));
                Color gr[1] = { th::with_alpha(th::rgb(255, 226, 150), 0) };
                int gn = 1;
                gb.SetSurroundColors(gr, &gn);
                g.FillPath(&gb, &gl);
            }
            // шары игрушек, свисающие с веток
            if (deco) {
                Color bulbs[4] = { th::rgb(240, 64, 72), th::rgb(255, 206, 96),
                                   th::rgb(96, 190, 255), th::rgb(186, 136, 255) };
                for (int i = 0; i < 14; ++i) {
                    float t = 0.12f + 0.72f * ((float)i / 13.f);
                    float y = base - trunkH - h * 0.06f - h * 0.90f * t;
                    float span = h * 0.26f * std::pow(1.f - t, 0.92f);
                    float x = bx + ((i % 2) ? 1.f : -1.f) * span * (0.45f + 0.35f * ((i * 37) % 10) / 10.f);
                    Color c = bulbs[i % 4];
                    SolidBrush glowB(th::with_alpha(c, 60));
                    g.FillEllipse(&glowB, x - 9.f, y - 7.f, 18.f, 18.f);
                    SolidBrush b(c);
                    g.FillEllipse(&b, x - 4.5f, y - 4.f, 9.f, 10.f);
                    SolidBrush shine(th::with_alpha(Color(255, 255, 255, 255), 190));
                    g.FillEllipse(&shine, x - 2.4f, y - 2.6f, 3.f, 3.2f);
                    Pen cap(th::with_alpha(th::rgb(180, 190, 200), 200), 1.2f);
                    g.DrawLine(&cap, x, y - 5.f, x, y - 8.f);
                }
            }
        };
        fir(VW * 0.13f, ground + 30.f, 240.f, true);
        fir(VW * 0.31f, ground + 16.f, 168.f, false);
        fir(VW * 0.74f, ground + 30.f, 276.f, true);
        fir(VW * 0.90f, ground + 16.f, 190.f, false);

        // --- гирлянда между ёлками
        {
            Color bulb[4] = { th::rgb(255, 96, 96), th::rgb(255, 216, 120),
                              th::rgb(130, 255, 176), th::rgb(130, 190, 255) };
            auto garland = [&](float x0, float x1, float y, float sag, int count, float phase) {
                PointF p0(x0, y), p1(x0 + (x1 - x0) * 0.3f, y + sag),
                       p2(x0 + (x1 - x0) * 0.7f, y + sag), p3(x1, y + 6.f);
                GraphicsPath wire;
                wire.AddBezier(p0, p1, p2, p3);
                Pen w(th::with_alpha(th::rgb(12, 26, 24), 220), 1.8f);
                g.DrawPath(&w, &wire);
                for (int i = 0; i < count; ++i) {
                    float t = (float)i / (float)(count - 1);
                    float mt = 1.f - t;
                    float bx = mt * mt * mt * p0.X + 3 * mt * mt * t * p1.X + 3 * mt * t * t * p2.X + t * t * t * p3.X;
                    float by = mt * mt * mt * p0.Y + 3 * mt * mt * t * p1.Y + 3 * mt * t * t * p2.Y + t * t * t * p3.Y;
                    Color c = bulb[(i + (int)phase) % 4];
                    SolidBrush gl(th::with_alpha(c, 80));
                    g.FillEllipse(&gl, bx - 10.f, by - 6.f, 20.f, 20.f);
                    SolidBrush b(c);
                    g.FillEllipse(&b, bx - 4.f, by - 1.f, 8.f, 10.f);
                    SolidBrush shine(th::with_alpha(Color(255, 255, 255, 255), 200));
                    g.FillEllipse(&shine, bx - 2.f, by, 2.6f, 3.2f);
                }
            };
            garland(-30.f, (float)VW + 30.f, 54.f, 60.f, 26, 0.f);
            garland(VW * 0.31f, VW * 0.74f, 210.f, 44.f, 16, 1.f);
            garland(VW * 0.13f, VW * 0.31f, 300.f, 30.f, 10, 2.f);
        }

        // --- сугробы, блёстки и лунный свет на снегу
        {
            for (int i = 0; i < 5; ++i) {
                float x = -80.f + i * 260.f;
                LinearGradientBrush dg(PointF(0.f, ground + 10.f), PointF(0.f, (REAL)VH),
                                       th::with_alpha(th::rgb(252, 255, 255), 90),
                                       th::with_alpha(th::rgb(180, 206, 234), 40));
                g.FillEllipse(&dg, x, ground + 30.f + (i % 2) * 14.f, 340.f, 90.f);
            }
            // лунная дорожка
            LinearGradientBrush path(PointF(VW * 0.815f - 90.f, ground), PointF(VW * 0.815f + 90.f, (REAL)VH),
                                     th::with_alpha(th::rgb(210, 232, 255), 60),
                                     th::with_alpha(th::rgb(210, 232, 255), 10));
            g.FillEllipse(&path, VW * 0.815f - 120.f, ground + 8.f, 240.f, VH - ground);
            // блёстки
            unsigned int sd = 24681357u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 210; ++i) {
                float x = rnd() * (float)VW;
                float y = ground + 6.f + rnd() * (VH - ground);
                float r = 0.8f + rnd() * 1.5f;
                SolidBrush sp(th::with_alpha(Color(255, 255, 255, 255), 90 + (int)(rnd() * 140)));
                g.FillEllipse(&sp, x, y, r, r);
            }
        }

        // --- северное сияние
        {
            auto ribbon = [&](float baseY, float amp, Color c, int alpha, float phase) {
                for (int k = 0; k < 3; ++k) {
                    GraphicsPath rp;
                    rp.StartFigure();
                    for (float x = -40.f; x <= (float)VW + 40.f; x += 24.f) {
                        float y = baseY + std::sin(x * 0.006f + phase + k * 0.4f) * amp +
                                  std::sin(x * 0.017f + phase * 2.f) * amp * 0.35f;
                        if (x < -39.f) rp.AddLine(x, y, x + 1.f, y);
                        else rp.AddLine(x, y, x + 1.f, y);
                    }
                    for (float x = (float)VW + 40.f; x >= -40.f; x -= 24.f) {
                        float y = baseY + 54.f + k * 16.f + std::sin(x * 0.006f + phase + k * 0.4f) * amp;
                        rp.AddLine(x, y, x - 1.f, y);
                    }
                    rp.CloseFigure();
                    LinearGradientBrush rb(PointF(0.f, baseY - amp), PointF(0.f, baseY + 90.f),
                                           th::with_alpha(c, alpha), th::with_alpha(c, 0));
                    g.FillPath(&rb, &rp);
                }
            };
            ribbon(96.f, 26.f, th::rgb(86, 240, 168), 44, 0.4f);
            ribbon(146.f, 34.f, th::rgb(126, 168, 255), 30, 1.7f);
        }
        // --- лунные столбы сквозь лес
        for (int i = 0; i < 7; ++i) {
            float x = VW * 0.86f - i * 46.f;
            GraphicsPath ray;
            add_poly3(ray,  PointF(VW * 0.815f, 96.f),
                                          PointF(x - 44.f, (REAL)VH),
                                          PointF(x + 34.f, (REAL)VH) );
            SolidBrush rb(th::with_alpha(th::rgb(196, 224, 255), 10));
            g.FillPath(&rb, &ray);
        }

        // --- морозные узоры по углам кадра (как наледь на стекле)
        {
            struct Corner { float x, y, sx, sy; };
            const Corner corners[4] = { { 0.f, 0.f, 1.f, 1.f },
                                        { (float)VW, 0.f, -1.f, 1.f },
                                        { 0.f, (float)VH, 1.f, -1.f },
                                        { (float)VW, (float)VH, -1.f, -1.f } };
            for (const auto& c : corners) {
                for (int i = 0; i < 26; ++i) {
                    float len = 40.f + (float)((i * 53) % 170);
                    float ang = (0.12f + (float)((i * 17) % 100) / 100.f * 1.25f);
                    float dx = std::cos(ang) * len * c.sx;
                    float dy = std::sin(ang) * len * c.sy;
                    Pen stem(th::with_alpha(th::rgb(226, 244, 255), 34), 1.2f);
                    stem.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                    g.DrawLine(&stem, c.x, c.y, c.x + dx, c.y + dy);
                    // боковые «веточки» кристалла
                    for (int k = 1; k <= 3; ++k) {
                        float t = (float)k / 4.f;
                        float px = c.x + dx * t, py = c.y + dy * t;
                        float bl = len * 0.16f;
                        Pen br(th::with_alpha(th::rgb(226, 244, 255), 24), 1.f);
                        br.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                        g.DrawLine(&br, px, py, px + std::cos(ang + 0.9f) * bl * c.sx,
                                   py + std::sin(ang + 0.9f) * bl * c.sy);
                        g.DrawLine(&br, px, py, px + std::cos(ang - 0.9f) * bl * c.sx,
                                   py + std::sin(ang - 0.9f) * bl * c.sy);
                    }
                }
            }
        }

        // --- падающий снег: три плана, ближний — в расфокусе
        {
            unsigned int sd = 19283746u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 130; ++i) {
                float x = rnd() * (float)VW, y = rnd() * (float)VH;
                SolidBrush f(th::with_alpha(Color(255, 255, 255, 255), 90 + (int)(rnd() * 90)));
                g.FillEllipse(&f, x, y, 1.3f, 1.3f);
            }
            for (int i = 0; i < 55; ++i) {
                float x = rnd() * (float)VW, y = rnd() * (float)VH;
                SolidBrush f(th::with_alpha(Color(255, 255, 255, 255), 120));
                g.FillEllipse(&f, x, y, 2.4f, 2.4f);
            }
            for (int i = 0; i < 26; ++i) {
                float x = rnd() * (float)VW, y = rnd() * (float)VH;
                float r = 4.f + rnd() * 5.f;
                for (int k = 4; k >= 1; --k) {
                    SolidBrush f(th::with_alpha(Color(255, 255, 255, 255), 22 + 10 * (4 - k)));
                    float e = (float)k * 0.16f;
                    g.FillEllipse(&f, x - r * (1.f + e), y - r * (1.f + e), r * 2.f * (1.f + e), r * 2.f * (1.f + e));
                }
            }
        }
        // гало вокруг луны
        {
            float mx = (float)VW * 0.82f, my = 118.f;
            for (int k = 4; k >= 1; --k) {
                float r = 54.f + (float)k * 26.f;
                Pen hp(th::with_alpha(th::rgb(196, 220, 255), 12 + 6 * (4 - k)), 1.2f * (float)k);
                g.DrawEllipse(&hp, mx - r, my - r, r * 2.f, r * 2.f);
            }
        }
        // следы на снегу, уходящие к горизонту
        {
            unsigned int sd = 31337u;
            auto rnd = [&]() { sd = sd * 1664525u + 1013904223u; return (float)((sd >> 9) & 0xFFFF) / 65535.f; };
            float px = (float)VW * 0.46f;
            for (int i = 0; i < 16; ++i) {
                float t = (float)i / 15.f;
                float y = ground + 60.f + t * (VH * 0.42f);
                float side = (i % 2 == 0) ? -1.f : 1.f;
                float s = 5.f + t * 11.f;
                float x = px + std::sin(t * 2.4f) * 60.f + side * s * 0.8f + (rnd() - 0.5f) * 9.f;
                SolidBrush b(th::with_alpha(th::rgb(150, 178, 214), (int)(70 - t * 26)));
                g.FillEllipse(&b, x - s * 0.5f, y, s, s * 1.5f);
                SolidBrush hi(th::with_alpha(th::rgb(255, 255, 255), (int)(60 - t * 24)));
                g.FillEllipse(&hi, x - s * 0.5f, y, s * 0.55f, s * 0.8f);
            }
        }
        // передний план в расфокусе: снежные комья в углах
        for (int i = 0; i < 6; ++i) {
            float x = (i < 3) ? -20.f + i * 20.f : (float)VW - 10.f - (i - 3) * 24.f;
            float y = (i % 2 == 0) ? (float)VH - 20.f : -14.f;
            float r = 46.f + (float)((i * 29) % 42);
            for (int k = 5; k >= 1; --k) {
                SolidBrush b(th::with_alpha(th::rgb(214, 232, 255), 18 + 10 * (5 - k)));
                float e = (float)k * 0.18f;
                g.FillEllipse(&b, x - r * (1.f + e), y - r * 0.75f * (1.f + e),
                              r * 2.f * (1.f + e), r * 1.5f * (1.f + e));
            }
        }
    } else if (kind == 3) {
        // ОСЕННЯЯ: реалистичный парк золотой осенью — дымка, берёзы и дуб,
        // листопад в три плана, листва на земле, грибы, тыквы, лужи, забор, вороны.
        const float ground = VH * 0.70f;
        const float sunX = VW * 0.26f, sunY = VH * 0.34f;

        auto soft_glow = [&](float x, float y, float r, Color c, int layers) {
            for (int k = layers; k >= 1; --k) {
                float t = (float)k / (float)layers;
                SolidBrush b(th::with_alpha(c, (int)(c.GetA() * (0.10f + 0.30f * (1.f - t)))));
                float rr = r * (1.f + t * 1.6f);
                g.FillEllipse(&b, x - rr, y - rr, rr * 2.f, rr * 2.f);
            }
        };

        // --- небо: тёплая дымка и низкое солнце за деревьями
        {
            LinearGradientBrush haze(PointF(0.f, 0.f), PointF(0.f, ground + 40.f),
                                     th::with_alpha(th::rgb(255, 214, 150), 120),
                                     th::with_alpha(th::rgb(198, 108, 60), 30));
            g.FillRectangle(&haze, -40.f, -40.f, (REAL)VW + 80.f, ground + 80.f);
            soft_glow(sunX, sunY, 90.f, th::with_alpha(th::rgb(255, 232, 176), 150), 5);
            SolidBrush disc(th::with_alpha(th::rgb(255, 248, 216), 210));
            g.FillEllipse(&disc, sunX - 44.f, sunY - 44.f, 88.f, 88.f);
        }
        // лучи света через деревья
        for (int i = 0; i < 7; ++i) {
            float a = 0.42f + i * 0.17f;
            GraphicsPath ray;
            add_poly3(ray,  PointF(sunX, sunY),
                                          PointF(sunX + std::cos(a) * 1400.f - 120.f, sunY + std::sin(a) * 900.f),
                                          PointF(sunX + std::cos(a) * 1400.f + 170.f, sunY + std::sin(a) * 900.f) );
            SolidBrush rb(th::with_alpha(th::rgb(255, 238, 190), 14));
            g.FillPath(&rb, &ray);
        }

        // --- дальние холмы в дымке
        {
            GraphicsPath hills;
            hills.AddLine(-40.f, ground + 30.f, -40.f, ground - 40.f);
            for (float x = -40.f; x <= (float)VW + 40.f; x += 20.f) {
                float y = ground - 46.f + std::sin(x * 0.0045f) * 26.f + std::sin(x * 0.013f) * 9.f;
                hills.AddLine(x, y, x + 1.f, y);
            }
            hills.AddLine((REAL)VW + 40.f, ground + 30.f, (REAL)VW + 40.f, ground + 30.f);
            hills.CloseFigure();
            LinearGradientBrush hb(PointF(0.f, ground - 80.f), PointF(0.f, ground + 30.f),
                                   th::with_alpha(th::rgb(196, 148, 96), 150),
                                   th::with_alpha(th::rgb(140, 96, 60), 120));
            g.FillPath(&hb, &hills);
        }
        // дальние кроны
        {
            unsigned int sd = 424242u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 26; ++i) {
                float x = rnd() * (float)VW;
                float y = ground - 34.f - rnd() * 44.f;
                float r = 16.f + rnd() * 26.f;
                SolidBrush b(th::with_alpha(rnd() > 0.5f ? th::rgb(196, 118, 48) : th::rgb(168, 96, 44), 90));
                g.FillEllipse(&b, x - r, y - r * 0.8f, r * 2.f, r * 1.6f);
            }
        }

        // --- земля: листва, трава
        {
            GraphicsPath gnd;
            gnd.AddLine(-40.f, (REAL)VH + 40.f, -40.f, ground + 10.f);
            for (float x = -40.f; x <= (float)VW + 40.f; x += 16.f) {
                float y = ground + 10.f + std::sin(x * 0.0065f) * 9.f + std::sin(x * 0.02f) * 3.5f;
                gnd.AddLine(x, y, x + 1.f, y);
            }
            gnd.AddLine((REAL)VW + 40.f, (REAL)VH + 40.f, (REAL)VW + 40.f, (REAL)VH + 40.f);
            gnd.CloseFigure();
            LinearGradientBrush gb(PointF(0.f, ground), PointF(0.f, (REAL)VH + 20.f),
                                   th::with_alpha(th::rgb(120, 78, 44), 250),
                                   th::with_alpha(th::rgb(66, 42, 24), 252));
            g.FillPath(&gb, &gnd);
            // листва на земле
            unsigned int sd = 99117u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 420; ++i) {
                float x = rnd() * (float)VW;
                float y = ground + 8.f + rnd() * ((float)VH - ground);
                float r = 3.f + rnd() * 6.f;
                Color c = (i % 5 == 0) ? th::rgb(196, 74, 34)
                                       : ((i % 3 == 0) ? th::rgb(232, 168, 52) : th::rgb(206, 126, 40));
                SolidBrush b(th::with_alpha(c, 130 + (int)(rnd() * 100)));
                GraphicsState st = g.Save();
                g.TranslateTransform(x, y);
                g.RotateTransform(rnd() * 360.f);
                g.FillEllipse(&b, -r, -r * 0.5f, r * 2.f, r);
                g.Restore(st);
            }
            // трава
            for (int i = 0; i < 140; ++i) {
                float x = -10.f + (float)((i * 113) % (VW + 20));
                float y = ground + 12.f + (float)((i * 71) % (int)(VH - ground));
                float hh = 8.f + (float)((i * 29) % 18);
                Pen gp2(th::with_alpha(i % 3 ? th::rgb(150, 118, 54) : th::rgb(112, 86, 42), 200), 1.4f);
                gp2.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                g.DrawLine(&gp2, x, y, x - 3.f, y - hh);
                g.DrawLine(&gp2, x, y, x + 4.f, y - hh * 0.8f);
            }
        }

        // длинные тени деревьев по земле (солнце слева)
        {
            auto tree_shadow = [&](float bx, float len, float w, float alpha) {
                for (int i = 0; i < 12; ++i) {
                    float t = (float)i / 11.f;
                    float x = bx + len * t;
                    float y = ground + 26.f + t * 40.f;
                    float ww = w * (1.f - t * 0.5f);
                    SolidBrush b(th::with_alpha(th::rgb(48, 28, 14), (int)(alpha * (1.f - t * 0.65f))));
                    g.FillEllipse(&b, x - ww * 0.5f, y, ww, 9.f + t * 13.f);
                }
            };
            tree_shadow(VW * 0.10f, 300.f, 60.f, 66.f);
            tree_shadow(VW * 0.28f, 250.f, 48.f, 56.f);
            tree_shadow(VW * 0.52f, 280.f, 52.f, 52.f);
            tree_shadow(VW * 0.845f, 190.f, 78.f, 60.f);
        }
        // туман в низине
        for (int i = 0; i < 3; ++i) {
            LinearGradientBrush fog(PointF(0.f, ground - 30.f + i * 14.f),
                                    PointF(0.f, ground + 40.f + i * 14.f),
                                    Color(0, 0, 0, 0), th::with_alpha(th::rgb(255, 226, 180), 26));
            g.FillRectangle(&fog, -40.f, ground - 34.f + i * 14.f, (REAL)VW + 80.f, 90.f);
        }

        // --- лужи с отражением неба
        auto puddle = [&](float x, float y, float w, float h) {
            GraphicsPath p;
            p.AddEllipse(x, y, w, h);
            PathGradientBrush pb(&p);
            pb.SetCenterPoint(PointF(x + w * 0.5f, y + h * 0.5f));
            pb.SetCenterColor(th::with_alpha(th::rgb(210, 226, 236), 130));
            Color sur[1] = { th::with_alpha(th::rgb(120, 96, 68), 190) };
            int n = 1;
            pb.SetSurroundColors(sur, &n);
            g.FillPath(&pb, &p);
            Pen rim(th::with_alpha(th::rgb(60, 40, 24), 130), 1.2f);
            g.DrawEllipse(&rim, x, y, w, h);
            // блик неба
            Pen hi(th::with_alpha(Color(255, 255, 255, 255), 110), 1.4f);
            g.DrawLine(&hi, x + w * 0.22f, y + h * 0.32f, x + w * 0.62f, y + h * 0.26f);
            Pen hi2(th::with_alpha(Color(255, 255, 255, 255), 70), 1.f);
            g.DrawLine(&hi2, x + w * 0.34f, y + h * 0.62f, x + w * 0.74f, y + h * 0.56f);
        };
        puddle(VW * 0.40f, ground + 62.f, 210.f, 46.f);
        puddle(VW * 0.74f, ground + 118.f, 150.f, 34.f);

        // --- грибы
        auto mushroom = [&](float x, float y, float s) {
            SolidBrush stem(th::with_alpha(th::rgb(238, 228, 206), 240));
            g.FillRectangle(&stem, x - 2.4f * s, y - 10.f * s, 4.8f * s, 10.f * s);
            GraphicsPath cap;
            cap.AddEllipse(x - 9.f * s, y - 16.f * s, 18.f * s, 11.f * s);
            SolidBrush cb(th::with_alpha(th::rgb(196, 62, 40), 245));
            g.FillPath(&cb, &cap);
            SolidBrush dot(th::with_alpha(th::rgb(250, 240, 224), 220));
            g.FillEllipse(&dot, x - 5.f * s, y - 14.f * s, 3.f * s, 2.4f * s);
            g.FillEllipse(&dot, x + 2.f * s, y - 13.f * s, 2.4f * s, 2.f * s);
            Pen shade(th::with_alpha(th::rgb(120, 34, 22), 160), 1.f);
            g.DrawPath(&shade, &cap);
        };
        mushroom(215.f, ground + 96.f, 1.f);
        mushroom(238.f, ground + 104.f, 0.7f);
        mushroom((float)VW - 250.f, ground + 74.f, 0.9f);

        // --- тыквы
        auto pumpkin = [&](float x, float y, float w) {
            float h = w * 0.78f;
            SolidBrush body(th::with_alpha(th::rgb(226, 118, 32), 250));
            g.FillEllipse(&body, x - w * 0.5f, y - h, w, h);
            SolidBrush hi(th::with_alpha(th::rgb(248, 162, 64), 200));
            g.FillEllipse(&hi, x - w * 0.34f, y - h * 0.92f, w * 0.32f, h * 0.72f);
            Pen rib(th::with_alpha(th::rgb(160, 68, 18), 150), 1.4f);
            for (int k = -1; k <= 1; ++k) {
                g.DrawArc(&rib, x - w * 0.5f + k * w * 0.22f, y - h, w * 0.6f, h, -80.f, 160.f);
            }
            Pen stem(th::with_alpha(th::rgb(96, 74, 32), 240), 3.f);
            stem.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&stem, x, y - h, x + 3.f, y - h - 7.f);
        };
        pumpkin((float)VW - 132.f, ground + 152.f, 62.f);
        pumpkin((float)VW - 76.f, ground + 168.f, 40.f);

        // --- забор
        {
            float fx = VW * 0.60f, fy = ground + 34.f;
            Pen post(th::with_alpha(th::rgb(92, 64, 40), 235), 6.f);
            post.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            for (int i = 0; i < 5; ++i) {
                float x = fx + i * 42.f;
                g.DrawLine(&post, x, fy, x, fy - 62.f - (i % 2) * 6.f);
            }
            Pen rail(th::with_alpha(th::rgb(120, 86, 52), 230), 4.f);
            g.DrawLine(&rail, fx - 6.f, fy - 40.f, fx + 5 * 42.f + 6.f, fy - 44.f);
            g.DrawLine(&rail, fx - 6.f, fy - 18.f, fx + 5 * 42.f + 6.f, fy - 22.f);
        }

        // --- деревья: берёзы и дуб
        auto birch = [&](float bx, float by, float h, float lean) {
            GraphicsPath trunk;
            PointF t0(bx, by), t1(bx + lean * 0.3f, by - h * 0.45f),
                   t2(bx + lean * 0.75f, by - h * 0.8f), t3(bx + lean, by - h);
            trunk.AddBezier(t0, t1, t2, t3);
            Pen tp(th::with_alpha(th::rgb(236, 234, 226), 240), 11.f);
            tp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawPath(&tp, &trunk);
            Pen tp2(th::with_alpha(th::rgb(198, 196, 188), 220), 6.f);
            g.DrawPath(&tp2, &trunk);
            // чёрные чёрточки коры
            for (int i = 1; i <= 9; ++i) {
                float t = (float)i / 10.f;
                float mt = 1.f - t;
                float x = mt * mt * mt * t0.X + 3 * mt * mt * t * t1.X + 3 * mt * t * t * t2.X + t * t * t * t3.X;
                float y = mt * mt * mt * t0.Y + 3 * mt * mt * t * t1.Y + 3 * mt * t * t * t2.Y + t * t * t * t3.Y;
                Pen mk(th::with_alpha(th::rgb(42, 38, 34), 210), 2.2f);
                mk.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                g.DrawLine(&mk, x - 5.f, y, x + 4.f, y - 1.6f);
                if (i % 3 == 0) g.DrawLine(&mk, x - 3.f, y + 3.f, x + 5.f, y + 1.4f);
            }
            // ветки
            for (int i = 0; i < 7; ++i) {
                float t = 0.42f + i * 0.075f;
                float mt = 1.f - t;
                float x = mt * mt * mt * t0.X + 3 * mt * mt * t * t1.X + 3 * mt * t * t * t2.X + t * t * t * t3.X;
                float y = mt * mt * mt * t0.Y + 3 * mt * mt * t * t1.Y + 3 * mt * t * t * t2.Y + t * t * t * t3.Y;
                float dir = (i % 2) ? 1.f : -1.f;
                float len = 46.f + i * 7.f;
                Pen bp(th::with_alpha(th::rgb(70, 56, 44), 225), 2.4f);
                bp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
                g.DrawLine(&bp, x, y, x + dir * len, y - len * 0.42f);
                // золотая листва на ветке
                for (int k = 0; k < 5; ++k) {
                    float r = 10.f + k * 2.f;
                    SolidBrush lb(th::with_alpha(k % 2 ? th::rgb(240, 186, 56) : th::rgb(216, 136, 32), 170));
                    g.FillEllipse(&lb, x + dir * (len * (0.5f + k * 0.11f)) - r * 0.5f,
                                  y - len * 0.3f * (0.5f + k * 0.11f) - r * 0.5f, r, r * 0.8f);
                }
            }
        };
        auto oak = [&](float bx, float by, float h) {
            Pen trunk(th::with_alpha(th::rgb(78, 56, 36), 245), 22.f);
            trunk.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&trunk, bx, by, bx + 6.f, by - h * 0.45f);
            Pen trunk2(th::with_alpha(th::rgb(96, 70, 44), 235), 12.f);
            g.DrawLine(&trunk2, bx + 6.f, by - h * 0.35f, bx - 10.f, by - h * 0.62f);
            // крона: плотные кластеры осенних листьев
            unsigned int sd = 777u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            struct Cl { float x, y, r; };
            for (int i = 0; i < 90; ++i) {
                float a = rnd() * 6.283f;
                float rad = std::sqrt(rnd()) * h * 0.34f;
                float x = bx + std::cos(a) * rad * 1.5f;
                float y = by - h * 0.70f + std::sin(a) * rad * 0.75f;
                float r = 12.f + rnd() * 18.f;
                Color c = (i % 4 == 0) ? th::rgb(160, 74, 30)
                                       : ((i % 3 == 0) ? th::rgb(232, 150, 38) : th::rgb(204, 108, 32));
                SolidBrush b(th::with_alpha(c, 150 + (int)(rnd() * 80)));
                g.FillEllipse(&b, x - r, y - r * 0.7f, r * 2.f, r * 1.4f);
                // тень внутри кроны
                if (i % 5 == 0) {
                    SolidBrush sh(th::with_alpha(th::rgb(96, 52, 22), 70));
                    g.FillEllipse(&sh, x - r * 0.5f, y + r * 0.05f, r, r * 0.6f);
                }
            }
        };
        oak(VW * 0.845f, ground + 40.f, 420.f);
        birch(VW * 0.10f, ground + 34.f, 340.f, 26.f);
        birch(VW * 0.28f, ground + 24.f, 270.f, -18.f);
        birch(VW * 0.52f, ground + 44.f, 300.f, 14.f);

        // клён с багряной кроной
        {
            float bx = VW * 0.68f, by = ground + 46.f, h = 300.f;
            Pen trunk(th::with_alpha(th::rgb(72, 50, 34), 240), 16.f);
            trunk.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&trunk, bx, by, bx - 12.f, by - h * 0.55f);
            Pen br1(th::with_alpha(th::rgb(72, 50, 34), 230), 8.f);
            g.DrawLine(&br1, bx - 8.f, by - h * 0.42f, bx + 52.f, by - h * 0.62f);
            g.DrawLine(&br1, bx - 10.f, by - h * 0.50f, bx - 66.f, by - h * 0.68f);
            unsigned int sd = 5150u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            for (int i = 0; i < 68; ++i) {
                float a2 = rnd() * 6.283f;
                float rad = std::sqrt(rnd()) * h * 0.30f;
                float x = bx - 12.f + std::cos(a2) * rad * 1.55f;
                float y = by - h * 0.72f + std::sin(a2) * rad * 0.82f;
                float r = 10.f + rnd() * 17.f;
                Color c = (i % 5 == 0) ? th::rgb(146, 40, 34)
                                       : ((i % 3 == 0) ? th::rgb(198, 62, 44) : th::rgb(226, 104, 46));
                SolidBrush b(th::with_alpha(c, 160 + (int)(rnd() * 80)));
                g.FillEllipse(&b, x - r, y - r * 0.72f, r * 2.f, r * 1.44f);
                if (i % 6 == 0) {
                    SolidBrush sh(th::with_alpha(th::rgb(84, 30, 22), 60));
                    g.FillEllipse(&sh, x - r * 0.5f, y + r * 0.05f, r, r * 0.55f);
                }
            }
        }
        // стая птиц в небе
        for (int i = 0; i < 7; ++i) {
            float x = VW * 0.30f + i * 26.f + (float)((i * 37) % 18);
            float y = 92.f + i * 9.f - (float)((i * 23) % 14);
            float w = 5.f + (i % 2) * 1.6f;
            Pen bp(th::with_alpha(th::rgb(38, 30, 28), 170), 1.3f);
            bp.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
            g.DrawLine(&bp, x - w, y, x, y - w * 0.5f);
            g.DrawLine(&bp, x, y - w * 0.5f, x + w, y);
        }

        // вороны на дубе
        for (int i = 0; i < 3; ++i) {
            float x = VW * 0.845f - 60.f + i * 46.f;
            float y = ground + 40.f - 300.f + i * 34.f;
            SolidBrush cb(th::rgb(26, 22, 22));
            g.FillEllipse(&cb, x - 7.f, y - 4.f, 14.f, 8.f);
            g.FillEllipse(&cb, x + 5.f, y - 7.f, 6.f, 6.f);
            Pen beak(th::rgb(26, 22, 22), 1.6f);
            g.DrawLine(&beak, x + 10.f, y - 5.f, x + 15.f, y - 4.f);
        }

        // --- листопад в три плана
        {
            unsigned int sd = 31415u;
            auto rnd = [&]() {
                sd = sd * 1664525u + 1013904223u;
                return (float)((sd >> 9) & 0xFFFF) / 65535.f;
            };
            auto leaf = [&](float x, float y, float s, float rot, Color c, int a) {
                GraphicsState st = g.Save();
                g.TranslateTransform(x, y);
                g.RotateTransform(rot);
                SolidBrush b(th::with_alpha(c, a));
                g.FillEllipse(&b, -s, -s * 0.45f, s * 2.f, s * 0.9f);
                Pen v(th::with_alpha(th::rgb(120, 72, 28), a / 2), 1.f);
                g.DrawLine(&v, -s, 0.f, s * 0.9f, 0.f);
                g.Restore(st);
            };
            for (int i = 0; i < 90; ++i) {
                float x = rnd() * (float)VW, y = rnd() * ground * 1.05f;
                float s = 3.f + rnd() * 3.f;
                Color c = (i % 4 == 0) ? th::rgb(176, 68, 30)
                                       : ((i % 3 == 0) ? th::rgb(246, 196, 62) : th::rgb(220, 140, 40));
                leaf(x, y, s, rnd() * 360.f, c, 120);
            }
            for (int i = 0; i < 34; ++i) {
                float x = rnd() * (float)VW, y = rnd() * ground;
                float s = 6.f + rnd() * 5.f;
                leaf(x, y, s, rnd() * 360.f, i % 2 ? th::rgb(236, 158, 44) : th::rgb(198, 84, 32), 190);
            }
            for (int i = 0; i < 10; ++i) {
                float x = rnd() * (float)VW, y = rnd() * ground;
                float s = 11.f + rnd() * 7.f;
                for (int k = 3; k >= 1; --k) {
                    leaf(x, y, s * (1.f + k * 0.10f), rnd() * 60.f, th::rgb(230, 150, 40), 26);
                }
                leaf(x, y, s, 24.f + rnd() * 40.f, th::rgb(242, 176, 54), 215);
            }
        }

        // --- листья у кромки кадра (расфокус переднего плана)
        for (int i = 0; i < 9; ++i) {
            float x = (i < 5) ? 12.f + i * 8.f : (float)VW - 30.f - (i - 5) * 7.f;
            float y = (float)VH - 24.f - (i % 4) * 26.f;
            float s = 22.f + (i % 3) * 9.f;
            for (int k = 4; k >= 1; --k) {
                SolidBrush b(th::with_alpha(th::rgb(150, 84, 32), 20 + 8 * (4 - k)));
                float e = (float)k * 0.14f;
                g.FillEllipse(&b, x - s * (1.f + e), y - s * 0.6f * (1.f + e),
                              s * 2.f * (1.f + e), s * 1.2f * (1.f + e));
            }
        }
        // лучи света сквозь кроны (мягкие полосы под углом)
        {
            GraphicsState st = g.Save();
            g.TranslateTransform((float)VW * 0.20f, 40.f);
            g.RotateTransform(24.f);
            for (int i = 0; i < 5; ++i) {
                float w = 34.f + (float)i * 16.f;
                float x = -60.f + (float)i * 92.f;
                LinearGradientBrush ray(PointF(x, 0.f), PointF(x, (float)VH),
                                        th::with_alpha(th::rgb(255, 226, 160), 26),
                                        th::with_alpha(th::rgb(255, 226, 160), 0));
                g.FillRectangle(&ray, x, 0.f, w, (REAL)VH);
            }
            g.Restore(st);
        }
        // тёплая дымка у крон
        for (int i = 0; i < 3; ++i) {
            SolidBrush b(th::with_alpha(th::rgb(255, 214, 150), 14));
            g.FillEllipse(&b, (float)VW * 0.06f + i * 60.f, ground - 210.f + i * 30.f,
                          (float)VW * 0.85f, 240.f);
        }

    } else if (kind == 4) {
        // Неон: сетка, яркие меридианы и пятно свечения
        for (int x = 0; x < VW; x += 44) {
            Pen p(th::with_alpha(g_T.accent2, (x % 176 == 0) ? 26 : 10), 1.f);
            g.DrawLine(&p, (REAL)x, -40.f, (REAL)x, (REAL)VH + 40.f);
        }
        for (int y = 0; y < VH; y += 44) {
            Pen p(th::with_alpha(g_T.accent2, (y % 176 == 0) ? 22 : 8), 1.f);
            g.DrawLine(&p, -40.f, (REAL)y, (REAL)VW + 40.f, (REAL)y);
        }
        GraphicsPath blob;
        blob.AddEllipse(VW * 0.45f, -320.f, 800.f, 700.f);
        PathGradientBrush pb(&blob);
        pb.SetCenterPoint(PointF(VW * 0.72f, 40.f));
        pb.SetCenterColor(th::with_alpha(g_T.accent, 66));
        Color surround[1] = { th::with_alpha(g_T.accent, 0) };
        int n = 1;
        pb.SetSurroundColors(surround, &n);
        g.FillPath(&pb, &blob);
    } else if (kind == 5) {
        // Праздничная: искры-«звёздочки», золотая пыль и гирлянда сверху
        for (int i = 0; i < 34; ++i) {
            float x = (float)((i * 197) % VW);
            float y = (float)((i * 349) % VH);
            float r = 4.f + (i % 4) * 3.f;
            Color c = (i % 2 == 0) ? g_T.accent2 : g_T.accent;
            int a = 46 + (i % 3) * 22;
            Pen p1(th::with_alpha(c, a), 1.4f);
            g.DrawLine(&p1, x - r, y, x + r, y);
            g.DrawLine(&p1, x, y - r, x, y + r);
            Pen p2(th::with_alpha(c, a / 2), 1.f);
            g.DrawLine(&p2, x - r * 0.6f, y - r * 0.6f, x + r * 0.6f, y + r * 0.6f);
            g.DrawLine(&p2, x - r * 0.6f, y + r * 0.6f, x + r * 0.6f, y - r * 0.6f);
        }
        for (int i = 0; i < 30; ++i) {
            float x = 30.f + i * 36.f;
            float y = 26.f + std::sin(i * 0.9f) * 10.f + 10.f;
            SolidBrush d(th::with_alpha(i % 2 ? g_T.accent2 : g_T.accent, 120));
            g.FillEllipse(&d, x, y, 5.f, 5.f);
        }
    }
}

// Виньетка и мелкое зерно: сцена перестаёт выглядеть «нарисованной в редакторе».
void bg_film_fx(Graphics& g) {
    {
        GraphicsPath vp;
        vp.AddEllipse(-VW * 0.30f, -VH * 0.34f, VW * 1.60f, VH * 1.68f);
        PathGradientBrush vb(&vp);
        vb.SetCenterPoint(PointF(VW * 0.5f, VH * 0.46f));
        vb.SetCenterColor(Color(0, 0, 0, 0));
        int edge = g_T.light ? 54 : 96;
        Color sur[1] = { Color((BYTE)edge, 0, 0, 0) };
        int n = 1;
        vb.SetSurroundColors(sur, &n);
        g.FillPath(&vb, &vp);
    }
    {
        unsigned int sd = 20260101u;
        auto rnd = [&]() {
            sd = sd * 1664525u + 1013904223u;
            return (float)((sd >> 9) & 0xFFFF) / 65535.f;
        };
        const int count = g_T.light ? 1500 : 1100;
        for (int i = 0; i < count; ++i) {
            float x = rnd() * (float)VW;
            float y = rnd() * (float)VH;
            bool white = rnd() > 0.45f;
            SolidBrush b(th::with_alpha(white ? Color(255, 255, 255, 255) : Color(255, 0, 0, 0),
                                        (int)(8 + rnd() * 16)));
            g.FillRectangle(&b, x, y, 1.f, 1.f);
        }
    }
}

void build_bg_cache(int cw, int ch, float scale, float ox, float oy) {
    const int bw = cw + BD_PAD * 2, bh = ch + BD_PAD * 2;
    // Сцена рисуется в 2× и уменьшается бикубикой: мягкие края, «фотографичность»
    // вместо плоских фигур. Делается один раз при сборке кэша.
    const int SS = g_safe_mode ? 1 : 2;
    Bitmap* canvas = new Bitmap(bw * SS, bh * SS, PixelFormat32bppPARGB);
    if (!canvas || canvas->GetLastStatus() != Ok) {
        delete canvas;
        // запасной путь: плоский градиент, чтобы окно не осталось без фона
        if (g_bg) { delete g_bg; g_bg = nullptr; }
        g_bg = new Bitmap(bw, bh, PixelFormat32bppPARGB);
        if (g_bg && g_bg->GetLastStatus() == Ok) {
            Graphics gp(g_bg);
            LinearGradientBrush lg(PointF(0.f, 0.f), PointF(0.f, (REAL)bh), g_T.bgTop, g_T.bgBottom);
            gp.FillRectangle(&lg, 0, 0, bw, bh);
        } else {
            delete g_bg;
            g_bg = nullptr;
        }
        g_bg_w = bw;
        g_bg_h = bh;
        g_bg_scale = scale;
        g_bg_blend_built = g_theme_blend;
        g_bg_theme_built = g_theme;
        dbg::mark("bg fallback (no supersample canvas)");
        return;
    }

    Graphics g(canvas);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetCompositingMode(CompositingModeSourceCopy);
    g.Clear(g_T.bgTop);
    g.SetCompositingMode(CompositingModeSourceOver);

    g.TranslateTransform((REAL)((BD_PAD + ox) * SS), (REAL)((BD_PAD + oy) * SS));
    g.ScaleTransform(scale * (float)SS, scale * (float)SS);

    // запас в логических единицах, чтобы параллакс не оголял края
    const float bleed = (float)BD_PAD / (scale > 0.05f ? scale : 1.f) + 6.f;

    // трёхстопный градиент
    {
        float mid = (float)VH * 0.55f;
        LinearGradientBrush top(PointF(0.f, -bleed), PointF(0.f, mid), g_T.bgTop, g_T.bgMid);
        g.FillRectangle(&top, RectF(-bleed, -bleed, (REAL)VW + bleed * 2.f, mid + bleed));
        LinearGradientBrush bot(PointF(0.f, mid), PointF(0.f, (REAL)VH + bleed), g_T.bgMid, g_T.bgBottom);
        g.FillRectangle(&bot, RectF(-bleed, mid, (REAL)VW + bleed * 2.f, (REAL)VH - mid + bleed));
    }

    // мягкие пятна акцента (пересобираются вместе с фоном)
    build_orb(g_orb1, 300.f, th::with_alpha(g_T.accent, g_T.light ? 60 : 52));
    build_orb(g_orb2, 260.f, th::with_alpha(g_T.accent2, g_T.light ? 44 : 38));

    bg_pattern(g);
    bg_film_fx(g);

    // пятна акцента — «воздух» в композиции
    if (g_orb1) {
        g.SetCompositingMode(CompositingModeSourceOver);
        g.DrawImage(g_orb1, VW * 0.78f - 280.f, VH * 0.14f - 280.f, 560.f, 560.f);
    }
    if (g_orb2) {
        g.DrawImage(g_orb2, VW * 0.16f - 250.f, VH * 0.86f - 250.f, 500.f, 500.f);
    }

    // пылинки
    for (const Star& st : g_stars) {
        float tw = anim::breathe(st.phase, 1.f);
        int q = (int)(tw * 4.99f);
        if (q < 0) q = 0;
        if (q > 4) q = 4;
        g.FillRectangle(g_star_brush[q], st.x, st.y, st.size, st.size);
    }

    // нижнее затемнение и верхняя акцентная подсветка
    {
        Color shade = g_T.light ? th::with_alpha(th::tone(g_T.bgBottom, -0.55f), 42)
                                : Color(96, 0, 0, 0);
        LinearGradientBrush bottom(PointF(0.f, (REAL)VH - 170.f), PointF(0.f, (REAL)VH),
                                   Color(0, 0, 0, 0), shade);
        g.FillRectangle(&bottom, RectF(-bleed, (REAL)VH - 170.f, (REAL)VW + bleed * 2.f, 170.f));

        int ga = (int)(26 * (float)g_T.glow / 100.f);
        LinearGradientBrush topglow(PointF(0.f, -bleed), PointF(0.f, 330.f),
                                    th::with_alpha(g_T.accent, ga), Color(0, 0, 0, 0));
        g.FillRectangle(&topglow, RectF(-bleed, -bleed, (REAL)VW + bleed * 2.f, 330.f + bleed));
    }

    // уменьшение в кэш кадра
    if (g_bg) { delete g_bg; g_bg = nullptr; }
    g_bg = new Bitmap(bw, bh, PixelFormat32bppPARGB);
    if (g_bg && g_bg->GetLastStatus() == Ok) {
        Graphics gd(g_bg);
        gd.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        gd.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        gd.SetCompositingMode(CompositingModeSourceCopy);
        gd.DrawImage(canvas, RectF(0.f, 0.f, (REAL)bw, (REAL)bh),
                     0.f, 0.f, (REAL)(bw * SS), (REAL)(bh * SS), UnitPixel);
    } else {
        delete g_bg;
        g_bg = nullptr;
    }
    delete canvas;
    if (!g_bg) return;

    g_bg_w = bw;
    g_bg_h = bh;
    g_bg_scale = scale;
    g_bg_blend_built = g_theme_blend;
    g_bg_theme_built = g_theme;
    g_bg_accent_built = g_accent_pref;
    g_bg_int_built = g_bg_intensity;
}

// Фон кадра: копия готового битмапа со сдвигом под параллакс (1:1, без масштаба).
void draw_background(Graphics& g, int cw, int ch) {
    if (!g_bg) return;
    int sx = BD_PAD - (int)std::lround(g_par_x * 16.f);
    int sy = BD_PAD - (int)std::lround(g_par_y * 11.f);
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    if (sx > g_bg_w - cw) sx = g_bg_w - cw;
    if (sy > g_bg_h - ch) sy = g_bg_h - ch;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    g.DrawImage(g_bg, Rect(0, 0, cw, ch), sx, sy, cw, ch, UnitPixel);
}

// ============================== живые частицы фона ==============================
// Сцена лежит в кэше, а «жизнь» (снег, листья, пыльца, искры) считается в кадре —
// это 100-150 простых фигур, кэш фона при этом не перерисовывается.

struct FxP { float x, y, vx, vy, size, phase, rot, vr, layer; };

namespace {
std::vector<FxP> g_fx;
int   g_fx_kind = -1;
float g_fx_t = 0.f;
}

bool scene_fx_enabled() {
    if (g_safe_mode || !g_profile.enable_animations) return false;
    if (g_profile.perf_level >= 2) return false;   // максимум скорости: без частиц
    int k = g_T.pattern;
    return k == 1 || k == 2 || k == 3 || k == 5 || k == 6;
}

void fx_build(int kind) {
    g_fx.clear();
    g_fx_kind = kind;
    unsigned int sd = 864213u + (unsigned)kind * 7919u;
    auto rnd = [&]() {
        sd = sd * 1664525u + 1013904223u;
        return (float)((sd >> 9) & 0xFFFF) / 65535.f;
    };
    auto add = [&](int n, float vx0, float vx1, float vy0, float vy1,
                   float s0, float s1, float layer) {
        for (int i = 0; i < n; ++i) {
            FxP p;
            p.x = rnd() * (float)VW;
            p.y = rnd() * (float)VH;
            p.vx = vx0 + rnd() * (vx1 - vx0);
            p.vy = vy0 + rnd() * (vy1 - vy0);
            p.size = s0 + rnd() * (s1 - s0);
            p.phase = rnd() * 6.283f;
            p.rot = rnd() * 6.283f;
            p.vr = -1.2f + rnd() * 2.4f;
            p.layer = layer;
            g_fx.push_back(p);
        }
    };
    if (kind == 2) {          // зима: снег в три плана
        add(70, 6.f, 16.f, 14.f, 26.f, 1.2f, 1.9f, 0.f);
        add(34, 10.f, 24.f, 26.f, 44.f, 2.2f, 3.2f, 1.f);
        add(14, 16.f, 30.f, 48.f, 74.f, 4.5f, 7.5f, 2.f);
        g_fx_kind = 2;
    } else if (kind == 1) {   // лето: пыльца и блики на воде
        add(46, 4.f, 14.f, -14.f, -4.f, 1.4f, 2.6f, 0.f);
        add(22, 10.f, 26.f, -8.f, 6.f, 1.6f, 2.6f, 3.f);   // блики на воде
        g_fx_kind = 1;
    } else if (kind == 3) {   // осень: листопад
        add(26, -12.f, 12.f, 22.f, 46.f, 5.f, 9.f, 0.f);
        add(10, -6.f, 16.f, 10.f, 24.f, 9.f, 15.f, 2.f);
        g_fx_kind = 3;
    } else if (kind == 5) {   // праздничная: искры вверх
        add(34, -8.f, 8.f, -30.f, -12.f, 1.4f, 2.8f, 0.f);
        g_fx_kind = 5;
    } else if (kind == 6) {   // дождь: три слоя по глубине, падают наискось
        add(44, -48.f, -36.f, 380.f, 470.f, 2.4f, 3.2f, 0.f);
        add(30, -58.f, -44.f, 520.f, 640.f, 2.8f, 3.8f, 1.f);
        add(16, -70.f, -54.f, 700.f, 820.f, 3.2f, 4.4f, 2.f);
        g_fx_kind = 6;
    }
    // разброс по экрану для искр: пусть начинаются снизу
    if (kind == 5)
        for (auto& p : g_fx) p.y = (float)VH * (0.35f + (p.y / (float)VH) * 0.65f);
}

void draw_scene_fx(Graphics& g, float w, float h) {
    if (!scene_fx_enabled()) return;
    if (g_fx_kind != g_T.pattern) fx_build(g_T.pattern);
    float dt = g_dt;
    if (dt <= 0.f) dt = 0.016f;
    if (dt > 0.12f) dt = 0.12f;
    g_fx_t += dt;
    const int kind = g_T.pattern;

    for (auto& p : g_fx) {
        // ветер: медленная синусоида, у каждого своя фаза
        float wind = std::sin(g_fx_t * 0.55f + p.phase) * (kind == 2 ? 10.f : 16.f);
        p.x += (p.vx + wind) * dt;
        p.y += p.vy * dt;
        p.rot += p.vr * dt;
        if (kind == 5) {
            if (p.y < -20.f) { p.y = (float)VH + 10.f; p.x = (float)((int)(p.x * 7.f) % (int)w); }
        } else {
            if (p.y > h + 24.f) { p.y = -24.f; p.x = (float)((int)(p.x * 13.f) % (int)w); }
        }
        if (p.x > w + 30.f) p.x = -30.f;
        if (p.x < -30.f) p.x = w + 30.f;

        if (kind == 2) {
            // на медленных кадрах ближний «расфокусированный» слой пропускаем — он самый дорогой
            if (p.layer == 2.f && g_frame_ema > 22.f) continue;
            // кисти создаются один раз, а не на каждую снежинку в каждом кадре
            static SolidBrush* snow_b[2] = { nullptr, nullptr };
            if (!snow_b[0]) {
                snow_b[0] = new SolidBrush(th::with_alpha(Color(255, 255, 255, 255), 130));
                snow_b[1] = new SolidBrush(th::with_alpha(Color(255, 255, 255, 255), 165));
            }
            if (p.layer == 2.f) {
                // ближний снег — мягкое пятно (расфокус): три слоя прозрачности (как k=1..3 раньше)
                static SolidBrush* near_b[3] = { nullptr, nullptr, nullptr };
                if (!near_b[0]) {
                    near_b[0] = new SolidBrush(th::with_alpha(Color(255, 255, 255, 255), 60));
                    near_b[1] = new SolidBrush(th::with_alpha(Color(255, 255, 255, 255), 40));
                    near_b[2] = new SolidBrush(th::with_alpha(Color(255, 255, 255, 255), 30));
                }
                for (int k = 3; k >= 1; --k) {
                    float e = p.size * (0.35f * (float)k);
                    g.FillEllipse(near_b[k - 1], p.x - e, p.y - e, e * 2.f, e * 2.f);
                }
            } else {
                g.FillEllipse(snow_b[p.layer == 0.f ? 0 : 1], p.x, p.y, p.size, p.size);
            }
        } else if (kind == 6) {
            // капля: короткий штрих по направлению падения
            const float len = p.size * 4.2f;
            // три пера на слой — создаются один раз, а не для каждой капли в каждом кадре
            static Pen* rain_pen[3] = { nullptr, nullptr, nullptr };
            const int li = (p.layer == 0.f) ? 0 : (p.layer == 1.f ? 1 : 2);
            if (!rain_pen[li]) {
                const int a = (li == 0) ? 70 : (li == 1 ? 110 : 150);
                rain_pen[li] = new Pen(th::with_alpha(th::rgb(196, 218, 255), a), li == 2 ? 1.6f : 1.1f);
            }
            g.DrawLine(rain_pen[li], p.x, p.y, p.x + len * 0.3f, p.y - len);
        } else if (kind == 1) {
            if (p.layer == 3.f) {
                // блик на воде: короткий штрих, вспыхивает
                float tw = 0.5f + 0.5f * std::sin(g_fx_t * 3.4f + p.phase);
                SolidBrush b(th::with_alpha(th::rgb(255, 246, 214), (int)(120 + 110 * tw)));
                g.FillEllipse(&b, p.x, p.y, p.size * (1.6f + tw), 1.8f);
            } else {
                float tw = 0.5f + 0.5f * std::sin(g_fx_t * 1.8f + p.phase);
                SolidBrush b(th::with_alpha(th::rgb(255, 244, 200), (int)(60 + 90 * tw)));
                g.FillEllipse(&b, p.x, p.y, p.size, p.size);
            }
        } else if (kind == 3) {
            GraphicsState st = g.Save();
            g.TranslateTransform(p.x, p.y);
            g.RotateTransform(p.rot * 57.2958f);
            Color c = (p.layer == 2.f) ? th::rgb(232, 148, 42)
                                       : (((int)(p.phase * 10.f) % 3 == 0) ? th::rgb(196, 76, 34)
                                                                          : th::rgb(238, 176, 52));
            SolidBrush b(th::with_alpha(c, p.layer == 2.f ? 225 : 175));
            g.FillEllipse(&b, -p.size, -p.size * 0.42f, p.size * 2.f, p.size * 0.84f);
            Pen v(th::with_alpha(th::rgb(120, 68, 26), 130), 1.f);
            g.DrawLine(&v, -p.size * 0.9f, 0.f, p.size * 0.9f, 0.f);
            g.Restore(st);
        } else if (kind == 5) {
            float tw = 0.5f + 0.5f * std::sin(g_fx_t * 5.f + p.phase);
            SolidBrush b(th::with_alpha(th::mix(g_T.accent2, g_T.accent, tw), (int)(90 + 120 * tw)));
            g.FillEllipse(&b, p.x, p.y, p.size, p.size);
        }
    }
}

// ============================== виджеты ==============================

// настройки «формы» интерфейса из профиля
float ui_rad(float rad) {
    float k = (g_ui_rad == 0) ? 0.45f : (g_ui_rad == 2 ? 1.7f : 1.f);
    float out = rad * k;
    return out > 26.f ? 26.f : out;
}
int ui_alpha(int base, float k) {
    int a = (int)(base * k);
    return a < 30 ? 30 : (a > 255 ? 255 : a);
}

// Размытая копия фона для «стекла»: собирается один раз при пересборке фона,
// в 4 раза меньше кадра и дважды проходит box-blur — дешёвый, но настоящий блюр.
Bitmap* g_blur = nullptr;
int     g_blur_cw = 0, g_blur_ch = 0;
Graphics* g_main_gfx = nullptr;   // основной слой кадра (не слой перехода)

// итоговая сила блюра: из «Кастомизации GUI», но не меньше, чем нужно для «всех поверхностей»
// и для карточек профиля с принудительным блюром
int blur_level() {
    int lv = g_gui.blur;
    if (draw::blur_all_on() && lv < 2) lv = 2;
    if (g_profile.prof_blur == 1 && lv < 2) lv = 2;
    return lv;
}

void build_blur(int cw, int ch) {
    if (!g_bg || g_safe_mode || cw < 8 || ch < 8) return;
    const int lvl = blur_level();
    if (lvl <= 0) {                        // блюр выключен: панели становятся плотнее
        delete g_blur;
        g_blur = nullptr;
        return;
    }
    const int rr = (lvl == 1) ? 2 : (lvl == 2 ? 3 : 6);
    const int div = 4;
    const int bw = std::max(8, cw / div), bh = std::max(8, ch / div);
    Bitmap* blurSrc = new Bitmap(bw, bh, PixelFormat32bppPARGB);
    if (!blurSrc || blurSrc->GetLastStatus() != Ok) { delete blurSrc; return; }
    {
        Graphics sg(blurSrc);
        sg.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        sg.DrawImage(g_bg, Rect(0, 0, bw, bh), BD_PAD, BD_PAD, cw, ch, UnitPixel);
    }
    Rect all(0, 0, bw, bh);
    BitmapData bd;
    std::vector<uint32_t> a((size_t)bw * bh), b((size_t)bw * bh);
    if (blurSrc->LockBits(&all, ImageLockModeRead, PixelFormat32bppPARGB, &bd) != Ok) { delete blurSrc; return; }
    for (int y = 0; y < bh; ++y)
        std::memcpy(&a[(size_t)y * bw], (const uint8_t*)bd.Scan0 + (size_t)y * bd.Stride, (size_t)bw * 4);
    blurSrc->UnlockBits(&bd);

    auto pass = [bw, bh](const std::vector<uint32_t>& src, std::vector<uint32_t>& dst, bool horiz, int r) {
        for (int y = 0; y < bh; ++y)
            for (int x = 0; x < bw; ++x) {
                unsigned sum[4] = { 0, 0, 0, 0 };
                unsigned n = 0;
                for (int k = -r; k <= r; ++k) {
                    int xx = horiz ? x + k : x;
                    int yy = horiz ? y : y + k;
                    if (xx < 0 || xx >= bw || yy < 0 || yy >= bh) continue;
                    uint32_t p = src[(size_t)yy * bw + xx];
                    sum[0] += p & 255u;
                    sum[1] += (p >> 8) & 255u;
                    sum[2] += (p >> 16) & 255u;
                    sum[3] += (p >> 24) & 255u;
                    ++n;
                }
                dst[(size_t)y * bw + x] = (sum[0] / n) | ((sum[1] / n) << 8) |
                                          ((sum[2] / n) << 16) | ((sum[3] / n) << 24);
            }
    };
    pass(a, b, true, rr);
    pass(b, a, false, rr);
    pass(a, b, true, rr);
    pass(b, a, false, rr);

    if (blurSrc->LockBits(&all, ImageLockModeWrite, PixelFormat32bppPARGB, &bd) == Ok) {
        for (int y = 0; y < bh; ++y)
            std::memcpy((uint8_t*)bd.Scan0 + (size_t)y * bd.Stride, &b[(size_t)y * bw], (size_t)bw * 4);
        blurSrc->UnlockBits(&bd);
    }
    delete g_blur;
    g_blur = blurSrc;
    g_blur_cw = cw;
    g_blur_ch = ch;
}

// Рисует размытый фон под прямоугольником в физических координатах кадра.
void glass_backdrop(Graphics& g, R r, float rad) {
    if (!g_blur || g_safe_mode || g_main_gfx != &g) return;
    Matrix m;
    g.GetTransform(&m);
    PointF p[2] = { PointF(r.x, r.y), PointF(r.right(), r.bottom()) };
    m.TransformPoints(p, 2);
    float x0 = std::max(0.f, p[0].X), y0 = std::max(0.f, p[0].Y);
    float x1 = std::min((float)g_blur_cw, p[1].X), y1 = std::min((float)g_blur_ch, p[1].Y);
    if (x1 - x0 < 2.f || y1 - y0 < 2.f) return;
    REAL el[6] = { 1, 0, 0, 1, 0, 0 };
    m.GetElements(el);
    float prad = rad * std::fabs((float)el[0]);
    float kx = (float)g_blur->GetWidth() / (float)g_blur_cw;
    float ky = (float)g_blur->GetHeight() / (float)g_blur_ch;
    // Заливка скруглённого контура текстурой размытого фона. Раньше делалось через SetClip:
    // обрезка по пути в GDI+ программная и дорогая, на главной странице это десятки вызовов за кадр.
    GraphicsState st = g.Save();
    g.ResetTransform();
    GraphicsPath shape;
    draw::round_path(shape, R(x0, y0, x1 - x0, y1 - y0), prad);
    const float sx0 = x0 * kx, sy0 = y0 * ky;
    const float sw = (x1 - x0) * kx, sh = (y1 - y0) * ky;
    TextureBrush tb(g_blur, WrapModeClamp);
    Matrix bm((x1 - x0) / sw, 0.f, 0.f, (y1 - y0) / sh, x0 - sx0 * (x1 - x0) / sw, y0 - sy0 * (y1 - y0) / sh);
    tb.SetTransform(&bm);
    g.SetInterpolationMode(InterpolationModeBilinear);
    g.FillPath(&tb, &shape);
    g.Restore(st);
}

// применяет настройки прозрачности и блюра к рисованию; вызывается при загрузке и при каждой правке
void apply_gui_runtime() {
    draw::blur_hook() = [](Graphics& g, R r, float rad) { glass_backdrop(g, r, rad); };
    draw::ui_opacity() = std::min(100, std::max(30, g_gui.opacity)) / 100.f;
    draw::blur_all_on() = g_gui.blur_all;
}

void card(Graphics& g, R r, float rad = 14.f, bool accentBorder = false, float lift = 0.f) {
    R rr = r.offset(0.f, -lift);
    rad = (g_card_rad >= 0.f) ? g_card_rad : ui_rad(rad);
    // «стекло»: чем прозрачнее, тем сильнее видно размытый фон за панелью
    bool direct = (g_main_gfx == &g);
    float tint = (g_safe_mode) ? 0.96f
               : (g_ui_glass == 0 ? 0.94f : (g_ui_glass == 2 ? 0.40f : 0.64f));
    if (!direct && !g_safe_mode) tint = std::max(tint, 0.9f);   // слой перехода: без блюра
    if (!g_blur && !g_safe_mode) tint = std::max(tint, 0.92f);  // блюр выключен в GUI
    tint = std::min(1.f, tint * g_card_k);
    draw::shadow(g, rr, rad, 5.f, 10.f, 70);
    if (g_card_blur) glass_backdrop(g, rr, rad);
    draw::vgrad(g, rr, rad, th::with_alpha(th::tone(g_T.panelHi, 0.04f), ui_alpha(255, tint)),
                th::with_alpha(g_T.panel, ui_alpha(255, tint)));
    if (g_ui_glass != 0 && !g_safe_mode) {
        // лёгкий «ледяной» блик сверху и тонировка по краю
        draw::vgrad(g, rr, rad, th::with_alpha(g_T.overlay, 22), th::with_alpha(g_T.overlay, 0));
    }
    Color border = accentBorder ? th::with_alpha(g_T.accent, 120) : th::with_alpha(g_T.border, 70);
    draw::stroke_round(g, rr, rad, border, 1.f);
    // блик сверху
    Pen hl(th::with_alpha(g_T.overlay, 16), 1.f);
    g.DrawLine(&hl, rr.x + rad * 0.8f, rr.y + 1.f, rr.right() - rad * 0.8f, rr.y + 1.f);
}

void pill(Graphics& g, R r, const std::wstring& text, Color fg, Color bg, int px = 10, bool bold = true) {
    draw::fill_round(g, r, r.h * 0.5f, bg);
    draw::text(g, text, draw::font(px, bold), r, fg, AX::Center, AY::Center);
}

void primary_button(Graphics& g, R r, const std::wstring& label, float hov, bool enabled = true,
                    icons::Id ic = icons::Id::None) {
    float k = enabled ? hov : 0.f;
    R rr = r.offset(0.f, (1.f - k) * 0.5f).inset(g_press * 0.8f);
    if (enabled && k > 0.01f) {
        draw::glow(g, rr, 10.f, g_T.accent, 0.9f * k * g_T.glow / 100.f, 3);
    }
    Color a = enabled ? th::mix(g_T.accent, th::tone(g_T.accent, 0.18f), k) : th::with_alpha(g_T.panelHi, 200);
    Color b = enabled ? th::mix(g_T.accent2, th::tone(g_T.accent2, 0.12f), k) : g_T.panelHi;
    glass_backdrop(g, rr, 10.f);
    if (enabled) { a = th::with_alpha(a, 222); b = th::with_alpha(b, 222); }
    draw::diag_grad(g, rr, 10.f, a, b);
    Pen pen(th::with_alpha(g_T.overlay, (int)(40 + 90 * k)), 1.f);
    GraphicsPath p;
    draw::round_path(p, rr, 10.f);
    g.DrawPath(&pen, &p);

    if (ic != icons::Id::None) {
        float s = 17.f;
        icons::draw(g, ic, R(rr.x + 16.f, rr.cy() - s * 0.5f, s, s), g_T.btnText, 1.9f, true);
        draw::text(g, label, draw::font(12, true),
                   R(rr.x + 38.f, rr.y, rr.w - 48.f, rr.h), g_T.btnText, AX::Near, AY::Center);
    } else {
        draw::text(g, label, draw::font(12, true), rr, g_T.btnText, AX::Center, AY::Center);
    }
}

void ghost_button(Graphics& g, R r, const std::wstring& label, float hov, icons::Id ic = icons::Id::None,
                  Color* fgOverride = nullptr) {
    Color fg = fgOverride ? *fgOverride : th::ghost_of(g_T);
    R body = r.inset(g_press * 0.6f);
    glass_backdrop(g, body, 10.f);
    Color bg = th::with_alpha(g_T.overlay, (int)(10 + 26 * hov));
    draw::fill_round(g, body, 10.f, bg);
    draw::stroke_round(g, body, 10.f, th::with_alpha(hov > 0.5f ? g_T.accent : g_T.border, (int)(80 + 80 * hov)), 1.f);
    if (ic != icons::Id::None) {
        float s = 16.f;
        icons::draw(g, ic, R(body.x + 14.f, body.cy() - s * 0.5f, s, s), fg, 1.8f);
        draw::text(g, label, draw::font(11, true), R(body.x + 34.f, body.y, body.w - 44.f, body.h), fg, AX::Near, AY::Center);
    } else {
        draw::text(g, label, draw::font(11, true), body, fg, AX::Center, AY::Center);
    }
}

void switch_widget(Graphics& g, R r, float v, bool on) {
    Color off = th::with_alpha(g_T.overlay, 36);
    Color onC = g_T.accent;
    Color track = th::mix(off, onC, v);
    draw::fill_round(g, r, r.h * 0.5f, track);
    if (on) draw::glow(g, r, r.h * 0.5f, onC, 0.5f * v * g_T.glow / 100.f, 2);
    float knob = r.h - 6.f;
    float x = r.x + 3.f + (r.w - knob - 6.f) * anim::ease_in_out_cubic(v);
    draw::fill_round(g, R(x, r.y + 3.f, knob, knob), knob * 0.5f, Color(255, 255, 255, 255));
}

void input_box(Graphics& g, R r, const std::wstring& value, const std::wstring& placeholder,
               bool focused, float hover) {
    Color bg = th::with_alpha(g_T.overlay, focused ? 20 : (int)(12 + 6 * hover));
    draw::fill_round(g, r, 10.f, bg);
    if (focused) {
        draw::glow(g, r, 10.f, g_T.accent, 0.85f * g_T.glow / 100.f, 2);
        draw::stroke_round(g, r, 10.f, g_T.accent, 1.6f);
    } else {
        draw::stroke_round(g, r, 10.f, th::with_alpha(g_T.border, (int)(90 + 70 * hover)), 1.f);
    }
    bool empty = value.empty();
    draw::text(g, empty ? placeholder : value, draw::font(12, false),
               R(r.x + 14.f, r.y, r.w - 26.f, r.h),
               empty ? th::with_alpha(g_T.textDim, 190) : g_T.textMain,
               AX::Near, AY::Center);

    if (focused) {
        // курсор
        float caretAlpha = anim::breathe(g_time_anim * 2.2f, 2.f);
        float tw = empty ? 0.f : draw::measure(g, value.c_str(), draw::font(12, false));
        float cx = r.x + 14.f + std::min(tw, r.w - 34.f) + 1.f;
        Pen caret(th::with_alpha(g_T.accent, (int)(90 + 140 * caretAlpha)), 1.6f);
        g.DrawLine(&caret, cx, r.y + 10.f, cx, r.bottom() - 10.f);
    }
}

void section_title(Graphics& g, R r, const std::wstring& text, const std::wstring& hint = L"") {
    draw::text(g, text, draw::font(15, true), R(r.x, r.y, r.w - 200.f, r.h), g_T.textMain, AX::Near, AY::Center);
    if (!hint.empty())
        draw::text(g, hint, draw::font(10), R(r.x, r.y, r.w, r.h), g_T.textDim, AX::Far, AY::Center);
}

const int AVATAR_COLOR_N = 16;
const Color kAvatarColors[AVATAR_COLOR_N] = {
    Color(255, 155, 92, 255),  Color(255, 92, 180, 255),  Color(255, 92, 205, 180),
    Color(255, 255, 154, 92),  Color(255, 100, 200, 255), Color(255, 92, 226, 160),
    Color(255, 255, 138, 180), Color(255, 138, 180, 255), Color(255, 252, 211, 77),
    Color(255, 226, 232, 240), Color(255, 34, 211, 238),  Color(255, 244, 114, 182),
    Color(255, 74, 222, 128),  Color(255, 249, 115, 22),  Color(255, 148, 163, 184),
    Color(255, 129, 140, 248),
};

// Свои картинки профиля: грузим один раз и держим в кэше.
Image* load_img(const std::wstring& path) {
    if (path.empty() || g_safe_mode) return nullptr;
    static std::map<std::wstring, Image*> cache;
    auto it = cache.find(path);
    if (it != cache.end()) return it->second;
    Image* img = new Image(path.c_str());
    if (img->GetLastStatus() != Ok || img->GetWidth() == 0) { delete img; img = nullptr; }
    else {
        // защита от «фото на 100 Мп»: слишком большие не декодируем ради стабильности
        float w = (float)img->GetWidth(), h = (float)img->GetHeight();
        if (w > 6000.f || h > 6000.f || w * h > 24'000'000.f) {
            dbg::mark("image too big, skipped: " + io::to_utf8(path));
            delete img;
            img = nullptr;
        }
    }
    cache[path] = img;
    return img;
}

// Кроп по центру + скругление: картинка заполняет рамку без искажений.
void draw_img_cover(Graphics& g, Image* img, R box, float rad) {
    if (!img || !box.valid()) return;
    float iw = (float)img->GetWidth(), ih = (float)img->GetHeight();
    if (iw <= 0.f || ih <= 0.f) return;
    GraphicsState st = g.Save();
    GraphicsPath clip;
    draw::round_path(clip, box, rad);
    g.SetClip(&clip);
    float sc = std::max(box.w / iw, box.h / ih);
    float w = iw * sc, h = ih * sc;
    g.DrawImage(img, RectF(box.x + (box.w - w) * 0.5f, box.y + (box.h - h) * 0.5f, w, h));
    g.Restore(st);
}

float avatar_radius(R r, int shape) {
    if (shape == 1) return r.w * 0.24f;
    if (shape == 2) return r.w * 0.40f;
    return r.w * 0.5f;
}

void avatar(Graphics& g, R r, const std::wstring& name, int colorIdx, int frame, float pulse,
            const std::string& imgPath = std::string(), int shape = 0, int glow = 0) {
    Color base = kAvatarColors[((colorIdx % AVATAR_COLOR_N) + AVATAR_COLOR_N) % AVATAR_COLOR_N];
    float rad = avatar_radius(r, shape);

    // свечение аватара — настраивается в профиле (0 нет, 1 мягкое, 2 сильное)
    if (glow > 0 && !g_safe_mode) {
        float k = (glow == 2 ? 0.85f : 0.42f) * (0.7f + 0.3f * pulse);
        draw::glow(g, r, rad, th::mix(base, g_T.accent, 0.4f), k, glow == 2 ? 3 : 2);
    }

    if (frame == 2 || frame == 4) {
        draw::glow(g, r, rad, th::mix(base, g_T.accent, 0.5f), (0.5f + 0.5f * pulse) * g_T.glow / 100.f, 3);
    }

    Image* im = load_img(W(imgPath));
    if (im) {
        draw::fill_round(g, r, rad, th::tone(base, -0.2f));
        draw_img_cover(g, im, r, rad);
        // лёгкая внутренняя тень, чтобы фото «сидело» в рамке
        draw::stroke_round(g, r.inset(0.5f), rad, Color(40, 0, 0, 0), 1.f);
    } else {
        draw::fill_round(g, r, rad, th::tone(base, -0.15f));
        draw::diag_grad(g, r, rad, th::tone(base, 0.25f), th::tone(base, -0.25f));
        std::wstring init = name.empty() ? L"?" : name.substr(0, 1);
        for (wchar_t& ch : init) ch = (wchar_t)towupper(ch);
        draw::text(g, init, draw::font((int)(r.w * 0.44f), true), r, Color(255, 255, 255, 255),
                   AX::Center, AY::Center);
    }

    if (frame == 0) {
        draw::stroke_round(g, r, rad, th::with_alpha(g_T.accent, 220), 1.6f);
    } else if (frame == 1) {
        draw::stroke_round(g, r, rad, th::with_alpha(g_T.accent, 240), 2.2f);
        draw::stroke_round(g, r.inset(4.f), rad - 4.f, th::with_alpha(g_T.overlay, 90), 1.f);
    } else if (frame == 3) {
        LinearGradientBrush ringBrush(PointF(r.x, r.y), PointF(r.right(), r.bottom()),
                                      g_T.accent, g_T.accent2);
        if (shape == 0) {
            Pen ring(&ringBrush, 2.4f);
            g.DrawEllipse(&ring, r.x, r.y, r.w, r.h);
        } else {
            Pen ring(&ringBrush, 2.4f);
            GraphicsPath rp;
            draw::round_path(rp, r, rad);
            g.DrawPath(&ring, &rp);
        }
        draw::stroke_round(g, r.inset(5.f), rad - 5.f, th::with_alpha(g_T.overlay, 40), 1.f);
    } else if (frame == 4) {
        // пульсирующее кольцо + искры
        float p = 0.5f + 0.5f * std::sin(g_time_anim * 2.f);
        draw::stroke_round(g, r.grow(2.f + p * 2.f), rad + 2.f + p * 2.f,
                           th::with_alpha(th::mix(g_T.accent, base, 0.4f), (int)(120 + 90 * p)), 1.6f);
        draw::stroke_round(g, r, rad, Color(255, 255, 255, 255), 1.2f);
    } else if (frame == 5) {
        // золото: двойное кольцо с тёплым свечением
        draw::glow(g, r, rad, th::rgb(255, 196, 84), 0.5f * g_T.glow / 100.f, 3);
        draw::stroke_round(g, r, rad, th::rgb(255, 214, 120), 2.2f);
        draw::stroke_round(g, r.inset(3.5f), rad - 3.5f, th::with_alpha(th::rgb(255, 176, 48), 200), 1.2f);
    } else if (frame == 6) {
        // неон: пульсирующая обводка в два цвета
        float p = 0.5f + 0.5f * std::sin(g_time_anim * 3.f);
        draw::glow(g, r, rad, g_T.accent2, (0.35f + 0.45f * p) * g_T.glow / 100.f, 3);
        draw::stroke_round(g, r, rad, th::with_alpha(g_T.accent2, (int)(170 + 70 * p)), 2.f);
        draw::stroke_round(g, r, rad, th::with_alpha(g_T.accent, (int)(120 + 60 * (1.f - p))), 1.f);
    } else if (frame == 7) {
        // хром: металлический градиент по кругу
        LinearGradientBrush br(PointF(r.x, r.y), PointF(r.right(), r.bottom()),
                               th::rgb(240, 244, 250), th::rgb(148, 158, 176));
        Pen p(&br, 2.6f);
        GraphicsPath rp;
        draw::round_path(rp, r, rad);
        g.DrawPath(&p, &rp);
        draw::stroke_round(g, r.inset(3.f), rad - 3.f, th::with_alpha(Color(255, 255, 255, 255), 70), 1.f);
    } else {
        // frame >= 8 — «звезда»: тонкая рамка + блик
        draw::stroke_round(g, r, rad, th::with_alpha(th::tone(base, 0.5f), 230), 1.4f);
        draw::stroke_round(g, r.inset(3.f), rad - 3.f, th::with_alpha(g_T.accent, 90), 1.f);
    }
}

void scrollbar(Graphics& g, R track, float frac, float pos) {
    if (frac >= 0.999f) return;
    draw::fill_round(g, track, track.w * 0.5f, th::with_alpha(g_T.overlay, 18));
    float h = std::max(30.f, track.h * frac);
    float y = track.y + (track.h - h) * clampf(pos, 0.f, 1.f);
    draw::fill_round(g, R(track.x, y, track.w, h), track.w * 0.5f, th::with_alpha(g_T.accent, 150));
}

} // namespace

// ============================== экраны ==============================

namespace {

void draw_sidebar(Graphics& g);
void draw_topbar(Graphics& g);
void draw_home(Graphics& g);
void draw_library(Graphics& g, bool favorites);
void draw_profile(Graphics& g);
void draw_user_profile(Graphics& g);
void draw_admin(Graphics& g);
void draw_settings(Graphics& g);
void draw_custom_chip(Graphics& g, R c, bool sel, float h);
void draw_about(Graphics& g);
void draw_login(Graphics& g);
void draw_toast(Graphics& g);
void draw_theme_popup(Graphics& g);
void draw_intro(Graphics& g);

} // namespace

namespace {

const wchar_t* screen_title(Screen s) {
    switch (s) {
        case S_HOME:      return L"Главная";
        case S_LIBRARY:   return L"Библиотека";
        case S_FAVORITES: return L"Избранное";
        case S_PROFILE:   return L"Профиль";
        case S_ADMIN:     return L"Админ-панель";
        case S_SETTINGS:  return L"Настройки";
        case S_ABOUT:     return L"О лаунчере";
        case S_USER:      return L"Профиль участника";
    }
    return L"Главная";
}

const wchar_t* nav_label(int i) {
    static const wchar_t* labels[NAV_COUNT] = {
        L"Главная", L"Библиотека", L"Избранное", L"Профиль",
        L"Админ-панель", L"Настройки", L"О лаунчере"
    };
    return (i >= 0 && i < NAV_COUNT) ? labels[i] : L"";
}

icons::Id nav_icon(int i) {
    static const icons::Id ids[NAV_COUNT] = {
        icons::Id::Home, icons::Id::Grid, icons::Id::Heart, icons::Id::User,
        icons::Id::Shield, icons::Id::Gear, icons::Id::Info
    };
    return (i >= 0 && i < NAV_COUNT) ? ids[i] : icons::Id::Info;
}

// ============================== сайдбар ==============================

// логотип TW из ресурса RCDATA (IDR_TW_LOGO), грузится один раз
Bitmap* tw_logo() {
    static Bitmap* logo = nullptr;
    static bool tried = false;
    if (tried) return logo;
    tried = true;
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(102), MAKEINTRESOURCEW(10));
    if (!res) return nullptr;
    HGLOBAL mem = LoadResource(mod, res);
    if (!mem) return nullptr;
    void* data = LockResource(mem);
    DWORD size = SizeofResource(mod, res);
    if (!data || !size) return nullptr;
    HGLOBAL copy = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!copy) return nullptr;
    memcpy(GlobalLock(copy), data, size);
    GlobalUnlock(copy);
    IStream* st = nullptr;
    if (CreateStreamOnHGlobal(copy, TRUE, &st) != S_OK || !st) return nullptr;
    Bitmap* b = new Bitmap(st);
    st->Release();
    if (b->GetLastStatus() != Ok) { delete b; return nullptr; }
    logo = b;
    return logo;
}

void draw_sidebar(Graphics& g) {
    // панель: при «блюр везде» — стекло поверх размытого фона
    if (g_gui.blur_all) {
        glass_backdrop(g, R(0.f, 0.f, SIDEBAR, (float)VH), 0.f);
        draw::vgrad(g, R(0.f, 0.f, SIDEBAR, (float)VH), 0.f,
                    th::with_alpha(th::tone(g_T.panel, -0.35f), 150), th::with_alpha(th::tone(g_T.bgTop, 0.10f), 150));
    } else {
        draw::vgrad(g, R(0.f, 0.f, SIDEBAR, (float)VH), 0.f,
                    th::tone(g_T.panel, -0.35f), th::tone(g_T.bgTop, 0.10f));
    }
    // акцентная полоса справа
    LinearGradientBrush edge(PointF(0.f, 0.f), PointF(0.f, (float)VH),
                             th::with_alpha(g_T.accent, 90), th::with_alpha(g_T.accent2, 20));
    Pen ep(&edge, 1.f);
    g.DrawLine(&ep, SIDEBAR - 0.5f, 0.f, SIDEBAR - 0.5f, (float)VH);

    // логотип: TW из ресурса (resources/tw_logo.png); если ресурс не загрузился — прежняя молния
    R mark(16.f, 22.f, 36.f, 36.f);
    if (Bitmap* lg = tw_logo()) {
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(lg, RectF(mark.x, mark.y, mark.w, mark.h));
    } else {
        float pulse = anim::breathe(g_time_anim * 0.9f);
        GraphicsPath mp;
        draw::round_path(mp, mark, 11.f);
        LinearGradientBrush mb(PointF(mark.x, mark.y), PointF(mark.right(), mark.bottom()),
                               g_T.accent, g_T.accent2);
        g.FillPath(&mb, &mp);
        draw::glow(g, mark, 11.f, g_T.accent, (0.35f + 0.25f * pulse) * g_T.glow / 100.f, 3);
        icons::draw(g, icons::Id::Bolt, mark.inset(8.f), Color(255, 255, 255, 255), 2.0f, true);
    }

    draw::text_px(g, L"THE WALL", 14, true, R(60.f, 22.f, 104.f, 22.f), g_T.textMain);
    draw::text_px(g, L"LOADER v3", 8, false, R(60.f, 42.f, 110.f, 16.f),
                  th::with_alpha(g_T.textDim, 200));

    // активный «ползунок»
    R active(14.f, g_nav_ind, 148.f, 40.f);
    GraphicsPath ap;
    draw::round_path(ap, active, 10.f);
    LinearGradientBrush ab(PointF(active.x, active.y), PointF(active.right(), active.bottom()),
                           th::with_alpha(g_T.accent, 60), th::with_alpha(g_T.accent2, 26));
    g.FillPath(&ab, &ap);
    draw::stroke_round(g, active, 10.f, th::with_alpha(g_T.accent, 110), 1.f);
    draw::fill_round(g, R(active.x - 0.5f, active.y + 11.f, 3.f, 18.f), 1.5f, g_T.accent);

    for (int i = 0; i < NAV_COUNT; ++i) {
        R row = spot_rect(SP_NAV + i);
        bool is_active = (g_logged && (int)g_screen == i);
        bool allowed = (i != S_ADMIN) || is_admin_user();
        float h = hot(SP_NAV + i);

        if (!is_active) {
            int a = (int)(6.f + 22.f * h);
            if (a > 0) draw::fill_round(g, row, 10.f, th::with_alpha(g_T.overlay, a));
        }

        Color fg = is_active ? Color(255, 255, 255, 255)
                             : th::mix(g_T.textDim, g_T.textMain, 0.35f + 0.5f * h);
        if (!allowed) fg = th::with_alpha(fg, 110);
        icons::draw(g, nav_icon(i), R(row.x + 13.f, row.cy() - 8.f, 16.f, 16.f), fg, 1.7f);
        draw::text_px(g, nav_label(i), 11, is_active, R(row.x + 40.f, row.y, row.w - 48.f, row.h), fg);

        if (i == S_FAVORITES && !g_profile.favorites.empty()) {
            R badge(row.right() - 34.f, row.cy() - 9.f, 22.f, 18.f);
            pill(g, badge, std::to_wstring(g_profile.favorites.size()), g_T.textDim,
                 th::with_alpha(g_T.overlay, 22), 9, true);
        }
        if (i == S_ADMIN && !allowed) {
            icons::draw(g, icons::Id::Power, R(row.right() - 30.f, row.cy() - 7.f, 14.f, 14.f),
                        th::with_alpha(g_T.textDim, 120), 1.6f);
        }
    }

    // мини-статистика
    if (g_profile.show_stats) {
    R stats(14.f, 444.f, 148.f, 128.f);
    draw::fill_round(g, stats, 12.f, th::with_alpha(g_T.overlay, 6));
    draw::stroke_round(g, stats, 12.f, th::with_alpha(g_T.border, 45), 1.f);
    draw::text_px(g, L"СТАТИСТИКА", 8, true, R(stats.x + 14.f, stats.y + 10.f, 120.f, 14.f),
                  th::with_alpha(g_T.textDim, 190));
    int onlineNow = 0;
    for (const auto& pp : g_peers) if (Presence::is_online(pp)) ++onlineNow;
    struct MiniStat { const wchar_t* label; std::wstring value; icons::Id ic; };
    MiniStat statsRows[3] = {
        { L"читов",     std::to_wstring(Cheats::all().size()), icons::Id::Grid },
        { L"онлайн",    std::to_wstring(onlineNow),            icons::Id::Users },
        { L"избранное", std::to_wstring(g_profile.favorites.size()), icons::Id::Star },
    };
    for (int i = 0; i < 3; ++i) {
        float y = stats.y + 32.f + i * 30.f;
        icons::draw(g, statsRows[i].ic, R(stats.x + 14.f, y + 4.f, 13.f, 13.f),
                    th::with_alpha(g_T.accent, 200), 1.5f);
        draw::text_px(g, statsRows[i].label, 9, false, R(stats.x + 34.f, y, 70.f, 20.f),
                      th::with_alpha(g_T.textDim, 210));
        draw::text_px(g, statsRows[i].value, 10, true, R(stats.x + 34.f, y, 100.f, 20.f),
                      g_T.textMain, AX::Far);
    }
    }

    // кнопка темы
    R tb = spot_rect(SP_THEME_BTN);
    float th_h = hot(SP_THEME_BTN);
    draw::fill_round(g, tb, 12.f, th::with_alpha(g_T.overlay, (int)(10 + 18 * th_h)));
    draw::stroke_round(g, tb, 12.f, th::with_alpha(g_T.border, (int)(80 + 70 * th_h)), 1.f);
    icons::draw(g, icons::Id::Palette, R(tb.x + 12.f, tb.y + 10.f, 18.f, 18.f), g_T.accent, 1.7f);
    // одна надпись: название текущей темы, по центру кнопки
    draw::text_px(g, th::base(g_theme).name, 11, true, R(tb.x + 38.f, tb.y, 100.f, tb.h), g_T.textMain);

    draw::text_px(g, L"v4.3", 9, false, R(20.f, (float)VH - 30.f, 100.f, 16.f),
                  th::with_alpha(g_T.textDim, 150));
    draw::text_px(g, L"build 2026", 9, false, R(20.f, (float)VH - 30.f, 140.f, 16.f),
                  th::with_alpha(g_T.textDim, 110), AX::Far);
}

// ============================== топбар ==============================

void draw_topbar(Graphics& g) {
    if (g_gui.blur_all) {
        glass_backdrop(g, R(SIDEBAR, 0.f, (float)VW - SIDEBAR, TOPBAR), 0.f);
        draw::vgrad(g, R(SIDEBAR, 0.f, (float)VW - SIDEBAR, TOPBAR), 0.f,
                    th::with_alpha(th::tone(g_T.panel, -0.28f), 150), th::with_alpha(th::tone(g_T.bgTop, 0.06f), 150));
    } else {
        draw::vgrad(g, R(SIDEBAR, 0.f, (float)VW - SIDEBAR, TOPBAR), 0.f,
                    th::tone(g_T.panel, -0.28f), th::tone(g_T.bgTop, 0.06f));
    }

    // «хлебные крошки»
    draw::text_px(g, L"THE WALL", 9, false, R(SIDEBAR + 24.f, 0.f, 66.f, TOPBAR),
                  th::with_alpha(g_T.textDim, 170));
    draw::text_px(g, L"//", 9, false, R(SIDEBAR + 70.f, 0.f, 20.f, TOPBAR),
                  th::with_alpha(g_T.textDim, 110));
    draw::text_px(g, screen_title(g_screen), 11, true,
                  R(SIDEBAR + 90.f, 0.f, 220.f, TOPBAR), g_T.textMain);

    // статус игры
    bool online = g_logged && g_cs2;
    R chip(SIDEBAR + 330.f, 13.f, 150.f, 22.f);
    Color dot = online ? g_T.success : th::with_alpha(g_T.textDim, 140);
    draw::fill_round(g, chip, 11.f, th::with_alpha(dot, online ? 34 : 18));
    float p = anim::breathe(g_time_anim * 2.f);
    SolidBrush db(online ? th::with_alpha(g_T.success, (int)(170 + 85 * p)) : dot);
    g.FillEllipse(&db, chip.x + 10.f, chip.cy() - 3.f, 6.f, 6.f);
    draw::text_px(g, online ? L"CS2 запущена" : L"CS2 не запущена", 9, true,
                  R(chip.x + 22.f, chip.y, chip.w - 28.f, chip.h),
                  online ? g_T.success : th::with_alpha(g_T.textDim, 200));

    // пользователь
    if (g_logged && g_acc.valid) {
        R user = spot_rect(SP_TOP_USER);
        float uh = hot(SP_TOP_USER);
        draw::fill_round(g, user, 15.f, th::with_alpha(g_T.overlay, (int)(10 + 16 * uh)));
        avatar(g, R(user.x + 4.f, user.y + 4.f, 22.f, 22.f), W(g_acc.username),
               g_profile.avatar_color, g_profile.avatar_frame, p,
               g_profile.avatar_image, g_profile.avatar_shape, g_profile.avatar_glow);
        // имя слева (с обрезкой), роль — у правого края, с заметным зазором
        const float nameW = 96.f;
        draw::text_px(g, W(g_acc.username), 10, true,
                      R(user.x + 34.f, user.y, nameW, user.h), g_T.textMain);
        if (is_admin_user())
            pill(g, R(user.right() - 62.f, user.cy() - 6.f, 52.f, 12.f), L"ADMIN", g_T.accent,
                 th::with_alpha(g_T.accent, 40), 7, true);
    }

    // кнопки окна
    for (int k = 0; k < 2; ++k) {
        int id = (k == 0) ? SP_MIN : SP_CLOSE;
        R b = spot_rect(id);
        float h = hot(id);
        Color bg = (k == 1)
            ? th::with_alpha(g_T.danger, (int)(40 + 150 * h))
            : th::with_alpha(g_T.overlay, (int)(12 + 50 * h));
        draw::fill_round(g, b, 8.f, bg);
        Color fg = (k == 1 && h > 0.4f) ? Color(255, 255, 255, 255) : th::mix(g_T.textDim, g_T.textMain, h);
        icons::draw(g, k == 0 ? icons::Id::Minus : icons::Id::Close,
                    R(b.x + 9.f, b.cy() - 6.f, 13.f, 13.f), fg, 1.8f);
    }
}

// ============================== главная ==============================

void draw_home(Graphics& g) {
    // ----- hero -----
    R hero(CX, 64.f, 560.f, 206.f);
    card(g, hero, 18.f, true);
    // декоративные дуги
    GraphicsState st = g.Save();
    GraphicsPath clip;
    draw::round_path(clip, hero, 18.f);
    g.SetClip(&clip);
    for (int i = 0; i < 4; ++i) {
        float p = anim::wave(g_time_anim * 0.35f, 1.f, (float)i * 0.9f);
        Pen arc(th::with_alpha(g_T.accent, (int)(18 + 24 * p)), 1.2f);
        g.DrawEllipse(&arc, hero.right() - 210.f - p * 26.f, hero.y - 96.f + p * 12.f, 330.f, 330.f);
    }
    // мягкое свечение в правом верхнем углу
    GraphicsPath hp;
    hp.AddEllipse(hero.right() - 190.f, hero.y - 110.f, 280.f, 280.f);
    PathGradientBrush hb(&hp);
    hb.SetCenterPoint(PointF(hero.right() - 60.f, hero.y + 20.f));
    hb.SetCenterColor(th::with_alpha(g_T.accent, 52));
    Color sc[1] = { th::with_alpha(g_T.accent, 0) };
    int scn = 1;
    hb.SetSurroundColors(sc, &scn);
    g.FillPath(&hb, &hp);
    g.Restore(st);

    // бейдж «версия»
    R ver(hero.x + 24.f, hero.y + 20.f, 128.f, 22.f);
    pill(g, ver, L"NEW · v3.0", g_T.accent, th::with_alpha(g_T.accent, 36), 9, true);

    draw::text_px(g, L"THE WALL LOADER", 28, true, R(hero.x + 24.f, hero.y + 48.f, 460.f, 40.f),
                  g_T.textMain);
    draw::text_px(g, L"Чистая производительность. Только нужное.", 11, false,
                  R(hero.x + 26.f, hero.y + 90.f, 460.f, 20.f), g_T.textDim);

    // статус CS2 в hero справа
    R statusChip(hero.right() - 168.f, hero.y + 22.f, 144.f, 22.f);
    bool running = g_logged && g_cs2;
    draw::fill_round(g, statusChip, 11.f, th::with_alpha(running ? g_T.success : g_T.textDim, 26));
    SolidBrush sb(running ? g_T.success : th::with_alpha(g_T.textDim, 160));
    g.FillEllipse(&sb, statusChip.x + 10.f, statusChip.cy() - 3.f, 6.f, 6.f);
    draw::text_px(g, running ? L"в игре" : L"не запущена", 9, true,
                  R(statusChip.x + 22.f, statusChip.y, statusChip.w - 26.f, statusChip.h),
                  running ? g_T.success : g_T.textDim);

    // кнопка запуска
    float lh = hot(SP_LAUNCH);
    bool busy = g_busy.load();
    primary_button(g, spot_rect(SP_LAUNCH), busy ? L"ЗАГРУЖАЕМ…" : L"ЗАПУСТИТЬ CS2",
                   lh, !busy, icons::Id::Play);

    R modeR = spot_rect(SP_MODE);
    float mh = hot(SP_MODE);
    draw::fill_round(g, modeR, 10.f, th::with_alpha(g_T.overlay, (int)(10 + 18 * mh)));
    draw::stroke_round(g, modeR, 10.f, th::with_alpha(g_T.border, (int)(90 + 60 * mh)), 1.f);
    icons::draw(g, icons::Id::Cpu, R(modeR.x + 12.f, modeR.cy() - 8.f, 16.f, 16.f), g_T.accent, 1.6f);
    draw::text_px(g, g_mode == InjectMode::Auto ? L"Авто" : L"Manual map", 10, true,
                  R(modeR.x + 34.f, modeR.y + 6.f, modeR.w - 40.f, 16.f), g_T.textMain);
    draw::text_px(g, L"режим", 8, false, R(modeR.x + 34.f, modeR.y + 24.f, modeR.w - 40.f, 14.f), g_T.textDim);

    // ----- быстрые карточки -----
    struct Quick { const wchar_t* title; const wchar_t* desc; icons::Id ic; Screen target; };
    const Quick quick[3] = {
        { L"Библиотека", L"все читы в одном месте", icons::Id::Grid, S_LIBRARY },
        { L"Избранное",  L"быстрый доступ",         icons::Id::Star, S_FAVORITES },
        { L"Настройки",  L"темы и параметры",       icons::Id::Gear, S_SETTINGS },
    };
    for (int i = 0; i < 3; ++i) {
        float h = hot(SP_QUICK + i);
        R c = spot_rect(SP_QUICK + i).offset(0.f, -h * 3.f);
        card(g, c, 14.f, h > 0.5f, 0.f);
        R ic(c.x + 16.f, c.y + 16.f, 38.f, 38.f);
        draw::fill_round(g, ic, 11.f, th::with_alpha(g_T.accent, (int)(26 + 30 * h)));
        draw::stroke_round(g, ic, 11.f, th::with_alpha(g_T.accent, (int)(70 + 90 * h)), 1.f);
        icons::draw(g, quick[i].ic, ic.inset(10.f), th::mix(g_T.accent, Color(255, 255, 255, 255), 0.25f * h), 1.8f);
        draw::text_px(g, quick[i].title, 12, true, R(c.x + 16.f, c.y + 62.f, c.w - 32.f, 18.f), g_T.textMain);
        draw::text_px(g, quick[i].desc, 9, false, R(c.x + 16.f, c.y + 80.f, c.w - 32.f, 16.f), g_T.textDim);
        icons::draw(g, icons::Id::Chevron, R(c.right() - 26.f, c.y + 16.f, 12.f, 12.f),
                    th::with_alpha(g_T.accent, (int)(90 + 160 * h)), 1.8f);
    }

    // ----- обновления -----
    R upd(CX, 406.f, 560.f, 234.f);
    card(g, upd, 16.f, false);
    section_title(g, R(upd.x + 22.f, upd.y + 16.f, upd.w - 44.f, 22.f), L"Последние обновления",
                  L"v3.0.0");
    struct Upd { const wchar_t* title; const wchar_t* desc; };
    const Upd upds[3] = {
        { L"Новый движок инжекта", L"Manual map стал стабильнее, добавлен прогресс" },
        { L"Темы и анимации",      L"6 палитр, плавные переходы и живой фон" },
        { L"Исправлены баги",      L"Хитбоксы, Ctrl+V, сохранение профиля" },
    };
    for (int i = 0; i < 3; ++i) {
        float y = upd.y + 54.f + i * 56.f;
        float p = anim::wave(g_time_anim * 0.8f, 1.f, (float)i * 1.3f);
        draw::fill_round(g, R(upd.x + 22.f, y, 3.f, 36.f), 1.5f,
                         th::with_alpha(g_T.accent, (int)(150 + 70 * p)));
        draw::text_px(g, upds[i].title, 11, true, R(upd.x + 38.f, y + 1.f, 460.f, 18.f), g_T.textMain);
        draw::text_px(g, upds[i].desc, 9, false, R(upd.x + 38.f, y + 19.f, 460.f, 16.f), g_T.textDim);
    }

    // ----- онлайн -----
    R on(776.f, 64.f, 304.f, 300.f);
    card(g, on, 16.f, false);
    section_title(g, R(on.x + 20.f, on.y + 16.f, on.w - 40.f, 22.f), L"Онлайн");
    int onlineCount = 0;
    for (const auto& p : g_peers) if (Presence::is_online(p)) ++onlineCount;
    R cnt(on.right() - 56.f, on.y + 17.f, 36.f, 20.f);
    pill(g, cnt, std::to_wstring(onlineCount), g_T.success, th::with_alpha(g_T.success, 36), 10, true);

    if (!g_profile.show_online_list) {
        icons::draw(g, icons::Id::Users, R(on.cx() - 18.f, on.y + 110.f, 36.f, 36.f),
                    th::with_alpha(g_T.textDim, 120), 1.6f);
        draw::text_px(g, L"список отключён", 10, false, R(on.x + 20.f, on.y + 156.f, on.w - 40.f, 18.f),
                      g_T.textDim, AX::Center);
        draw::text_px(g, L"включить в профиле", 9, false, R(on.x + 20.f, on.y + 176.f, on.w - 40.f, 16.f),
                      th::with_alpha(g_T.textDim, 150), AX::Center);
    } else {
        int shown = 0;
        for (size_t i = 0; i < g_peers.size() && shown < SP_ONLINE_N; ++i) {
            const auto& p = g_peers[i];
            if (!Presence::is_online(p)) continue;
            R row = spot_rect(SP_ONLINE + shown);
            float h = hot(SP_ONLINE + shown);
            draw::fill_round(g, row, 10.f, th::with_alpha(g_T.overlay, (int)(8 + 18 * h)));
            bool self = (g_acc.valid && p.username == W(g_acc.username));
            // свой аватар — из профиля (сразу после смены); у других — из присутствия
            int acol = (int)(i % 5), afr = 0, ash = 0, agl = 0;
            std::string aimg;
            if (self) {
                acol = g_profile.avatar_color; afr = g_profile.avatar_frame;
                ash = g_profile.avatar_shape;  agl = g_profile.avatar_glow;
                aimg = g_profile.avatar_image;
            } else {
                parse_avatar_style(p.style, acol, afr, ash, agl);
            }
            avatar(g, R(row.x + 6.f, row.cy() - 15.f, 30.f, 30.f), p.username,
                   acol, afr, 0.f, aimg, ash, agl);
            draw::text_px(g, p.username + (self ? L" (вы)" : L""), 10, true,
                          R(row.x + 44.f, row.y + 6.f, row.w - 90.f, 16.f), g_T.textMain);
            draw::text_px(g, p.favorite.empty() ? L"без любимого чита" : p.favorite, 8, false,
                          R(row.x + 44.f, row.y + 22.f, row.w - 90.f, 14.f), g_T.textDim);
            SolidBrush dot(g_T.success);
            g.FillEllipse(&dot, row.right() - 34.f, row.cy() - 3.f, 6.f, 6.f);
            // стрелка — подсказка, что строка открывает профиль
            icons::draw(g, icons::Id::Chevron, R(row.right() - 20.f, row.cy() - 8.f, 14.f, 16.f),
                        th::with_alpha(g_T.textMain, (int)(120 + 110 * h)), 1.8f);
            ++shown;
        }
        if (shown == 0) {
            icons::draw(g, icons::Id::Users, R(on.cx() - 18.f, on.y + 104.f, 36.f, 36.f),
                        th::with_alpha(g_T.textDim, 110), 1.6f);
            draw::text_px(g, L"пока никого нет", 10, false, R(on.x + 20.f, on.y + 150.f, on.w - 40.f, 18.f),
                          g_T.textDim, AX::Center);
            draw::text_px(g, L"зайди с другого аккаунта", 9, false,
                          R(on.x + 20.f, on.y + 170.f, on.w - 40.f, 16.f),
                          th::with_alpha(g_T.textDim, 140), AX::Center);
        }
    }

    // ----- инжектор -----
    R inj(776.f, 380.f, 304.f, 260.f);
    card(g, inj, 16.f, false);
    section_title(g, R(inj.x + 20.f, inj.y + 16.f, inj.w - 40.f, 22.f), L"Инжектор");

    for (int i = 0; i < 2; ++i) {
        R b = spot_rect(SP_INJ_MODE + i);
        bool active = (i == 0 && g_mode == InjectMode::Auto) || (i == 1 && g_mode == InjectMode::ManualMap);
        float h = hot(SP_INJ_MODE + i);
        draw::fill_round(g, b, 9.f, active ? th::with_alpha(g_T.accent, 60)
                                          : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, b, 9.f, active ? th::with_alpha(g_T.accent, 170)
                                             : th::with_alpha(g_T.border, (int)(70 + 60 * h)), 1.f);
        draw::text_px(g, i == 0 ? L"Авто" : L"Manual map", 9, true, b,
                      active ? Color(255, 255, 255, 255) : th::mix(g_T.textDim, g_T.textMain, h),
                      AX::Center);
    }

    // прогресс
    R bar(inj.x + 20.f, inj.y + 76.f, inj.w - 40.f, 8.f);
    float prog = (float)g_prog.load() / 1000.f;
    if (g_busy.load()) prog = std::max(prog, 0.04f);
    draw::fill_round(g, bar, 4.f, th::with_alpha(g_T.overlay, 20));
    if (prog > 0.f) {
        R fill(bar.x, bar.y, bar.w * clampf(prog, 0.f, 1.f), bar.h);
        GraphicsPath fp;
        draw::round_path(fp, fill, 4.f);
        LinearGradientBrush fb(PointF(fill.x, fill.y), PointF(fill.right(), fill.y),
                               g_T.accent, g_T.accent2);
        g.FillPath(&fb, &fp);
        if (g_busy.load()) {
            // «бегущий» блик
            float sx = bar.x + std::fmod(g_time_anim * 220.f, std::max(bar.w, 1.f));
            R shine(sx - 26.f, bar.y, 52.f, bar.h);
            GraphicsState ls = g.Save();
            GraphicsPath cp;
            draw::round_path(cp, fill, 4.f);
            g.SetClip(&cp);
            LinearGradientBrush sg(PointF(shine.x, shine.y), PointF(shine.right(), shine.y),
                                   Color(0, 255, 255, 255), Color(150, 255, 255, 255));
            g.FillRectangle(&sg, shine.to_rectf());
            g.Restore(ls);
        }
    }

    std::wstring phaseText;
    int ph = g_phase.load();
    switch (ph) {
        case 1: phaseText = L"поиск процесса"; break;
        case 2: phaseText = L"запуск через Steam"; break;
        case 3: phaseText = L"ожидание окна игры"; break;
        case 4: phaseText = L"загрузка DLL"; break;
        case 5: phaseText = L"готово"; break;
        case 6: phaseText = L"ошибка"; break;
        default: phaseText = g_busy.load() ? L"подготовка" : L"ожидание запуска"; break;
    }
    draw::text_px(g, phaseText, 9, false, R(inj.x + 20.f, inj.y + 90.f, 150.f, 16.f), g_T.textDim);
    draw::text_px(g, (std::to_wstring((int)(prog * 100.f)) + L"%").c_str(), 9, true,
                  R(inj.x + 20.f, inj.y + 90.f, inj.w - 40.f, 16.f),
                  g_busy.load() ? g_T.accent : th::with_alpha(g_T.textDim, 150), AX::Far);

    std::wstring dll = resolve_dll();
    std::wstring dllName = dll.empty() ? L"DLL не выбрана" : dll.substr(dll.find_last_of(L'\\') + 1);
    draw::text_px(g, dllName.c_str(), 9, false, R(inj.x + 20.f, inj.y + 118.f, inj.w - 40.f, 16.f),
                  dll.empty() ? th::with_alpha(g_T.danger, 190) : th::with_alpha(g_T.textDim, 200));

    primary_button(g, spot_rect(SP_INJ_START), g_busy.load() ? L"ИНЖЕКТИМ…" : L"ЗАПУСТИТЬ",
                   hot(SP_INJ_START), !g_busy.load(), icons::Id::Bolt);

    draw::text_px(g, L"кнопка в hero запустит игру, если её нет", 8, false,
                  R(inj.x + 20.f, inj.y + 220.f, inj.w - 40.f, 22.f),
                  th::with_alpha(g_T.textDim, 140), AX::Center);
}

// ============================== библиотека ==============================

void draw_cheat_row(Graphics& g, int idx, R rowRaw, const CheatItem& c, float hov, float favHov,
                    float instHov, bool favorite, bool favoritesTab) {
    R row = rowRaw.offset(0.f, -hov * 3.f);
    card(g, row, 14.f, hov > 0.5f, 0.f);

    // превью
    R img(row.x + 14.f, row.y + 11.f, 104.f, 64.f);
    Bitmap* bmp = c.image.empty() ? nullptr : draw::image(W(c.image));
    if (bmp) {
        draw::image_cover(g, bmp, img, 10.f);
    } else {
        draw::fill_round(g, img, 10.f, th::with_alpha(g_T.accent, (int)(28 + 24 * hov)));
        GraphicsState st = g.Save();
        GraphicsPath clip;
        draw::round_path(clip, img, 10.f);
        g.SetClip(&clip);
        for (int i = 0; i < 3; ++i)
            draw::fill_round(g, R(img.x - 10.f + i * 30.f, img.y + 20.f - i * 6.f, 50.f, 50.f), 16.f,
                             th::with_alpha(g_T.accent2, 18));
        g.Restore(st);
        icons::draw(g, icons::Id::Bolt, R(img.cx() - 13.f, img.cy() - 13.f, 26.f, 26.f),
                    th::mix(g_T.accent, Color(255, 255, 255, 255), 0.2f), 1.8f);
    }
    draw::stroke_round(g, img, 10.f, th::with_alpha(g_T.border, 80), 1.f);

    // текст
    draw::text_px(g, W(c.name), 13, true, R(row.x + 134.f, row.y + 14.f, 520.f, 20.f), g_T.textMain);
    draw::text_px(g, W(c.desc.empty() ? "нет описания" : c.desc), 10, false,
                  R(row.x + 134.f, row.y + 36.f, 520.f, 17.f),
                  th::with_alpha(g_T.textDim, 230));
    R author(row.x + 134.f, row.y + 58.f, 260.f, 16.f);
    icons::draw(g, icons::Id::User, R(author.x, author.y + 1.f, 12.f, 12.f),
                th::with_alpha(g_T.textDim, 170), 1.4f);
    draw::text_px(g, W(c.author.empty() ? "неизвестен" : c.author), 9, false,
                  R(author.x + 18.f, author.y, author.w, author.h),
                  th::with_alpha(g_T.textDim, 190));

    // звезда
    R fav = spot_rect(SP_LIB_FAV + idx).offset(0.f, -hov * 3.f);
    draw::fill_round(g, fav, 9.f, th::with_alpha(g_T.overlay, (int)(8 + 16 * favHov)));
    icons::draw(g, icons::Id::Star, R(fav.cx() - 9.f, fav.cy() - 9.f, 18.f, 18.f),
                favorite ? g_T.accent : th::mix(g_T.textDim, g_T.textMain, favHov), 1.7f, favorite);

    // установить
    R inst = spot_rect(SP_LIB_INSTALL + idx).offset(0.f, -hov * 3.f);
    bool isActive = (g_profile.favorite_cheat == c.id);
    if (isActive) {
        draw::fill_round(g, inst, 10.f, th::with_alpha(g_T.success, 40));
        draw::stroke_round(g, inst, 10.f, th::with_alpha(g_T.success, 160), 1.f);
        icons::draw(g, icons::Id::Check, R(inst.x + 12.f, inst.cy() - 7.f, 14.f, 14.f), g_T.success, 1.8f);
        draw::text_px(g, L"выбран", 10, true, R(inst.x + 30.f, inst.y, inst.w - 36.f, inst.h),
                      g_T.success);
    } else {
        primary_button(g, inst, favoritesTab ? L"Выбрать" : L"Выбрать", instHov, true);
    }

}

void draw_library(Graphics& g, bool favorites) {
    const std::vector<const CheatItem*>& items = library_items(favorites);

    // заголовок
    draw::text_px(g, favorites ? L"Избранное" : L"Библиотека", 22, true,
                  R(CX, 64.f, 320.f, 32.f), g_T.textMain);
    draw::text_px(g, favorites
                         ? (std::to_wstring(items.size()) + L" чит(ов) в избранном").c_str()
                         : (L"Читов: " + std::to_wstring(Cheats::all().size())).c_str(),
                  10, false, R(CX, 94.f, 320.f, 16.f), g_T.textDim);

    // поиск
    R sr = spot_rect(SP_SEARCH);
    if (!favorites) {
        input_box(g, sr, W(g_search), L"Поиск по названию, описанию, автору…",
                  g_search_focus, hot(SP_SEARCH));
        icons::draw(g, icons::Id::Search, R(sr.right() - 32.f, sr.cy() - 8.f, 16.f, 16.f),
                    th::with_alpha(g_T.textDim, 200), 1.7f);
    } else {
        draw::text_px(g, L"Отмечайте читы звёздочкой в библиотеке", 10, false,
                      R(CX, 104.f, 520.f, 40.f), th::with_alpha(g_T.textDim, 210));
    }

    int start = std::max(0, std::min(g_lib_scroll, g_lib_scroll_max));
    int shown = std::min((int)items.size() - start, LIB_ROWS);
    if (shown < 0) shown = 0;

    if (items.empty()) {
        R empty(CX, 152.f, CW, 400.f);
        card(g, empty, 18.f, false);
        float p = anim::breathe(g_time_anim * 1.2f);
        GraphicsPath cp;
        cp.AddEllipse(CX + CW * 0.5f - 44.f, empty.y + 96.f, 88.f, 88.f);
        PathGradientBrush pb(&cp);
        pb.SetCenterPoint(PointF(CX + CW * 0.5f, empty.y + 140.f));
        pb.SetCenterColor(th::with_alpha(g_T.accent, 46));
        Color sc[1] = { th::with_alpha(g_T.accent, 0) };
        int n = 1;
        pb.SetSurroundColors(sc, &n);
        g.FillPath(&pb, &cp);
        icons::draw(g, favorites ? icons::Id::Star : icons::Id::Grid,
                    R(CX + CW * 0.5f - 20.f, empty.y + 120.f - 4.f * p, 40.f, 40.f),
                    th::mix(g_T.accent, g_T.textDim, 0.25f), 1.7f);
        draw::text_px(g, favorites ? L"В избранном пусто" : L"Библиотека пуста", 14, true,
                      R(CX, empty.y + 200.f, CW, 24.f), g_T.textMain, AX::Center);
        draw::text_px(g,
                      favorites ? L"нажмите ★ на карточке чита в библиотеке"
                                : L"добавьте чит через админ-панель",
                      10, false, R(CX, empty.y + 228.f, CW, 20.f),
                      th::with_alpha(g_T.textDim, 210), AX::Center);
    } else {
        for (int i = 0; i < shown; ++i) {
            const CheatItem* c = items[start + i];
            R row = spot_rect(SP_LIB_ROW + i);
            bool fav = Profile::is_favorite(g_profile, c->id);
            draw_cheat_row(g, i, row, *c, hot(SP_LIB_ROW + i), hot(SP_LIB_FAV + i),
                           hot(SP_LIB_INSTALL + i), fav, favorites);
        }
        // скроллбар
        if (g_lib_scroll_max > 0) {
            float frac = (float)LIB_ROWS / (float)items.size();
            float pos = (float)start / (float)g_lib_scroll_max;
            scrollbar(g, R((float)VW - 18.f, 152.f, 4.f, 480.f), frac, pos);
        }
    }
}

} // namespace

namespace {

// ============================== профиль ==============================

void draw_nick(Graphics& g, const std::wstring& nick, R box, int effect) {
    Font* f = draw::font(20, true);
    switch (effect) {
    case 0:
        draw::text(g, nick, f, box, g_T.textMain, AX::Near, AY::Center);
        break;
    case 1: {
        LinearGradientBrush br(PointF(box.x, box.y), PointF(box.x + 240.f, box.bottom()),
                               g_T.accent, g_T.accent2);
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &br);
        break;
    }
    case 2: {
        float p = 0.5f + 0.5f * std::sin(g_time_anim * 3.f);
        for (int i = 3; i >= 1; --i) {
            SolidBrush b(th::with_alpha(g_T.accent, (int)(18 + 22 * p)));
            g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &b);
        }
        SolidBrush b(th::tone(g_T.accent, 0.35f));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &b);
        break;
    }
    case 3: {
        float off = 1.6f + 1.4f * anim::breathe(g_time_anim * 6.f);
        R a = box.offset(-off, 0.f), b = box.offset(off, 0.f);
        SolidBrush r(th::with_alpha(g_T.danger, 180));
        g.DrawString(nick.c_str(), -1, f, a.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &r);
        SolidBrush c2(th::with_alpha(g_T.accent2, 180));
        g.DrawString(nick.c_str(), -1, f, b.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &c2);
        SolidBrush w(g_T.light ? g_T.textMain : Color(255, 255, 255, 255));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &w);
        break;
    }
    case 5: {
        // тень
        SolidBrush sh(th::with_alpha(Color(0, 0, 0, 0), 170));
        g.DrawString(nick.c_str(), -1, f, box.offset(1.6f, 2.2f).to_rectf(),
                     draw::fmt(AX::Near, AY::Center, true), &sh);
        SolidBrush b(g_T.textMain);
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &b);
        break;
    }
    case 6: {
        // контур: текст обводится по 4 смещениям
        SolidBrush o(th::with_alpha(g_T.accent, 235));
        for (int dx = -1; dx <= 1; dx += 2)
            for (int dy = -1; dy <= 1; dy += 2)
                g.DrawString(nick.c_str(), -1, f, box.offset((float)dx * 1.4f, (float)dy * 1.4f).to_rectf(),
                             draw::fmt(AX::Near, AY::Center, true), &o);
        SolidBrush w(g_T.light ? g_T.textMain : Color(255, 255, 255, 255));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &w);
        break;
    }
    case 7: {
        // радуга
        Color a = th::mix(g_T.accent, Color(255, 255, 80, 80), 0.5f + 0.5f * std::sin(g_time_anim * 1.2f));
        Color b = th::mix(g_T.accent2, Color(255, 80, 220, 255), 0.5f + 0.5f * std::cos(g_time_anim * 1.5f));
        LinearGradientBrush br(PointF(box.x, box.y), PointF(box.x + 260.f, box.bottom()), a, b);
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &br);
        break;
    }
    case 8: {
        // огонь: тёплый градиент + пульсирующее свечение снизу
        float p = 0.5f + 0.5f * std::sin(g_time_anim * 4.f);
        for (int i = 3; i >= 1; --i) {
            SolidBrush glow(th::with_alpha(th::rgb(255, 140, 40), (int)(10 + 14 * p)));
            g.DrawString(nick.c_str(), -1, f, box.offset(0.f, (float)i * 1.2f).to_rectf(),
                         draw::fmt(AX::Near, AY::Center, true), &glow);
        }
        LinearGradientBrush br(PointF(box.x, box.y), PointF(box.x, box.bottom()),
                               th::rgb(255, 232, 120), th::rgb(255, 96, 24));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &br);
        break;
    }
    case 9: {
        // лёд: голубой градиент + белая кромка
        SolidBrush sh(th::with_alpha(th::rgb(120, 220, 255), 120));
        g.DrawString(nick.c_str(), -1, f, box.offset(0.8f, 1.2f).to_rectf(),
                     draw::fmt(AX::Near, AY::Center, true), &sh);
        LinearGradientBrush br(PointF(box.x, box.y), PointF(box.x + 180.f, box.bottom()),
                               th::rgb(240, 252, 255), th::rgb(96, 190, 255));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &br);
        break;
    }
    case 10: {
        // хром: светлая полоса пробегает по тексту
        float t = 0.5f + 0.5f * std::sin(g_time_anim * 1.6f);
        Color a = th::mix(th::rgb(226, 232, 240), Color(255, 255, 255, 255), t);
        Color b = th::mix(th::rgb(120, 132, 150), th::rgb(200, 210, 226), t);
        LinearGradientBrush br(PointF(box.x, box.y), PointF(box.x + 220.f, box.bottom()), a, b);
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &br);
        break;
    }
    case 11: {
        // пиксель: три «сдвинутых» копии со ступенчатым смещением
        SolidBrush c1(th::with_alpha(g_T.accent2, 150));
        SolidBrush c2(th::with_alpha(g_T.accent, 150));
        g.DrawString(nick.c_str(), -1, f, box.offset(-2.f, 2.f).to_rectf(),
                     draw::fmt(AX::Near, AY::Center, true), &c1);
        g.DrawString(nick.c_str(), -1, f, box.offset(2.f, -2.f).to_rectf(),
                     draw::fmt(AX::Near, AY::Center, true), &c2);
        SolidBrush w(g_T.light ? g_T.textMain : Color(255, 255, 255, 255));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &w);
        break;
    }
    default: {
        LinearGradientBrush br(PointF(box.x, box.y), PointF(box.x + 220.f, box.bottom()),
                               th::rgb(255, 224, 150), th::rgb(255, 168, 64));
        g.DrawString(nick.c_str(), -1, f, box.to_rectf(), draw::fmt(AX::Near, AY::Center, true), &br);
        break;
    }
    }
}

void setting_row(Graphics& g, R row, const std::wstring& title, const std::wstring& desc,
                 R sw, float v, bool on, float hov) {
    draw::text(g, title, draw::font(11, true), R(row.x, row.y + 2.f, sw.x - row.x - 20.f, 18.f),
               g_T.textMain, AX::Near, AY::Near);
    draw::text(g, desc, draw::font(9), R(row.x, row.y + 20.f, sw.x - row.x - 20.f, 16.f),
               th::with_alpha(g_T.textDim, 220), AX::Near, AY::Near);
    switch_widget(g, sw, v, on);
    (void)hov;
}

void profile_card_bg(Graphics& g, R left, int style) {
    GraphicsPath clip;
    draw::round_path(clip, left, 18.f);
    GraphicsState st = g.Save();
    g.SetClip(&clip);
    if (style == 1) {
        for (float x = left.x - left.h; x < left.right(); x += 26.f)
            draw::hairline(g, x, left.y, x + left.h, left.bottom(),
                           th::with_alpha(g_T.accent, 26), 1.f);
    } else if (style == 2) {
        for (float y = left.y + 12.f; y < left.bottom(); y += 18.f)
            for (float x = left.x + 12.f; x < left.right(); x += 18.f) {
                float p = anim::breathe(g_time_anim * 0.6f + (x + y) * 0.01f);
                SolidBrush b(th::with_alpha(g_T.accent, (int)(18 + 26 * p)));
                g.FillRectangle(&b, x, y, 2.f, 2.f);
            }
    } else {
        GraphicsPath blob;
        blob.AddEllipse(left.x - 60.f, left.y - 90.f, left.w * 1.4f, 260.f);
        PathGradientBrush pb(&blob);
        pb.SetCenterPoint(PointF(left.x + left.w * 0.35f, left.y + 40.f));
        pb.SetCenterColor(th::with_alpha(g_T.accent, 46));
        Color surround[1] = { th::with_alpha(g_T.accent, 0) };
        int n = 1;
        pb.SetSurroundColors(surround, &n);
        g.FillPath(&pb, &blob);
    }
    g.Restore(st);
}

// Чип значка: [медаль] Название. Один и тот же вид в профиле и в админке.
R badge_chip_rect(float x, float y, const Badges::Info& bi, float h) {
    float w = 32.f + (float)bi.label.size() * 7.4f;
    return R(x, y, w, h);
}

Color badge_color(unsigned int rgbv) {
    return Color(255, (BYTE)((rgbv >> 16) & 0xFF), (BYTE)((rgbv >> 8) & 0xFF), (BYTE)(rgbv & 0xFF));
}

void draw_badge_chip(Graphics& g, R chip, const Badges::Info& bi, float hov, bool withCross) {
    Color c = badge_color(bi.color);
    bool light = g_T.light;
    // фон: мягкий градиент от цвета значка к панели
    draw::diag_grad(g, chip, chip.h * 0.5f, th::with_alpha(c, (int)(light ? 46 + 26 * hov : 60 + 30 * hov)),
                    th::with_alpha(th::mix(g_T.panel, c, 0.25f), (int)(light ? 190 : 210)));
    draw::stroke_round(g, chip, chip.h * 0.5f, th::with_alpha(c, (int)(165 + 70 * hov)), 1.2f);
    // верхний блик
    {
        GraphicsState st = g.Save();
        GraphicsPath clip;
        draw::round_path(clip, chip, chip.h * 0.5f);
        g.SetClip(&clip);
        SolidBrush hl(th::with_alpha(Color(255, 255, 255, 255), light ? 34 : 22));
        g.FillRectangle(&hl, chip.x, chip.y, chip.w, chip.h * 0.45f);
        g.Restore(st);
    }

    float s = chip.h - 6.f;
    draw::badge(g, R(chip.x + 3.f, chip.cy() - s * 0.5f, s, s), bi.color, bi.shape,
                bi.glyph.c_str(), 0.2f + 0.22f * hov);
    draw::text_px(g, bi.label, 9, true,
                  R(chip.x + 3.f + s + 5.f, chip.y, chip.w - s - (withCross ? 24.f : 14.f), chip.h),
                  light ? th::mix(th::tone(c, -0.8f), g_T.textMain, 0.30f)
                        : th::mix(Color(255, 255, 255, 255), c, 0.34f));
    if (withCross)
        draw::text_px(g, L"×", 10, true, R(chip.right() - 17.f, chip.y, 13.f, chip.h),
                      th::with_alpha(g_T.danger, (int)(150 + 90 * hov)), AX::Center);
}

void draw_badge_chips(Graphics& g, float x0, float y0, float maxx, int maxRows, float rowH) {
    float x = x0, y = y0;
    int row = 0, drawn = 0;
    for (const auto& id : g_my_badges) {
        Badges::Info bi;
        if (!Badges::find(id, bi)) continue;
        R chip = badge_chip_rect(x, y, bi, rowH - 3.f);
        if (x + chip.w > maxx) {
            if (++row >= maxRows) break;
            x = x0;
            y += rowH;
            chip = badge_chip_rect(x, y, bi, rowH - 3.f);
        }
        draw_badge_chip(g, chip, bi, 0.f, false);
        x += chip.w + 6.f;
        ++drawn;
    }
    if (drawn == 0)
        draw::text_px(g, L"значков пока нет — их выдаёт ShowYT", 8, false,
                      R(x0, y0, maxx - x0, 18.f), th::with_alpha(g_T.textDim, 150));
}

// Баннер профиля: 4 разных стиля, рисуется в прямоугольник карточки.
// ---- настройки профиля: перевод индексов в размеры ----
float prof_rad_px(int r) {
    static const float v[4] = { 8.f, 14.f, 20.f, 28.f };
    return v[std::min(3, std::max(0, r))];
}
float prof_ava_px(int s) {
    static const float v[3] = { 76.f, 92.f, 108.f };
    return v[std::min(2, std::max(0, s))];
}
float prof_bio_px(int s) {
    static const float v[3] = { 8.f, 9.f, 10.f };
    return v[std::min(2, std::max(0, s))];
}
float prof_banner_k(int s) {
    static const float v[3] = { 0.f, 0.4f, 1.5f };
    return v[std::min(2, std::max(0, s))];
}

// карточка профиля со своими прозрачностью, скруглением, блюром и обводкой
void profile_card(Graphics& g, R r, const Profile::Data& P, float rad) {
    g_card_k = std::min(100, std::max(30, P.prof_opacity)) / 100.f;
    g_card_rad = prof_rad_px(P.prof_radius);
    g_card_blur = (P.prof_blur != 2);
    card(g, r, rad, P.prof_border >= 1, 0.f);
    if (P.prof_border == 2) draw::glow(g, r, g_card_rad, g_T.accent, 0.35f, 2);
    g_card_k = 1.f;
    g_card_rad = -1.f;
    g_card_blur = true;
}

// ник своим цветом (если выбран), иначе по эффекту ника
void draw_nick_p(Graphics& g, const std::wstring& nick, R box, const Profile::Data& P) {
    if (!P.name_color.empty()) {
        draw::text(g, nick, draw::font(20, true), box, color_of(P.name_color, g_T.textMain), AX::Near, AY::Center);
    } else {
        draw_nick(g, nick, box, P.nick_effect);
    }
}

// на время рисования профиля — скорость баннера из его настроек
struct BannerSpeedScope {
    float old;
    explicit BannerSpeedScope(float k) : old(g_banner_k) { g_banner_k = k; }
    ~BannerSpeedScope() { g_banner_k = old; }
};

void draw_banner(Graphics& g, R box, int style, Color c1, Color c2,
                 const std::string& imgPath = std::string()) {
    if (!box.valid()) return;
    GraphicsState st = g.Save();
    GraphicsPath clip;
    draw::round_path(clip, box, 16.f);
    g.SetClip(&clip);

    Image* im = load_img(W(imgPath));
    if (im) {
        draw::fill_round(g, box, 16.f, th::tone(c1, -0.4f));
        draw_img_cover(g, im, box, 16.f);
        LinearGradientBrush sh(PointF(0.f, box.bottom() - box.h * 0.7f), PointF(0.f, box.bottom()),
                               Color(0, 0, 0, 0), Color(130, 0, 0, 0));
        g.FillRectangle(&sh, box.to_rectf());
        // блик по верхней кромке
        SolidBrush hl(Color(30, 255, 255, 255));
        g.FillRectangle(&hl, box.x, box.y, box.w, box.h * 0.22f);
        g.Restore(st);
        return;
    }

    draw::diag_grad(g, box, 0.f, th::fade(c1, 0.55f), th::fade(c2, 0.28f));

    if (style == 0) {
        // мягкие круги
        for (int i = 0; i < 5; ++i) {
            float r = 40.f + i * 34.f;
            SolidBrush b(th::with_alpha(i % 2 ? c2 : c1, 26 - i * 3));
            g.FillEllipse(&b, box.right() - r - 20.f + std::sin((g_time_anim * g_banner_k) * 0.4f + i) * 8.f,
                          box.cy() - r * 0.5f, r, r);
        }
    } else if (style == 1) {
        // диагональные полосы
        for (int i = -6; i < 26; ++i) {
            float x = box.x + i * 26.f + std::fmod((g_time_anim * g_banner_k) * 12.f, 26.f);
            Pen p(th::with_alpha(i % 2 ? c2 : c1, i % 2 ? 22 : 14), 9.f);
            g.DrawLine(&p, x, box.bottom(), x + box.h, box.y);
        }
    } else if (style == 2) {
        // волны
        for (int k = 0; k < 4; ++k) {
            GraphicsPath w;
            float y0 = box.y + box.h * (0.35f + k * 0.16f);
            w.AddLine(box.x - 10.f, y0, box.right() + 10.f, y0);
            for (float x = box.x - 10.f; x <= box.right() + 10.f; x += 6.f) {
                float y = y0 + std::sin(x * 0.035f + (g_time_anim * g_banner_k) * 1.2f + k) * 7.f;
                w.AddLine(x, y, x + 1.f, y);
            }
            Pen p(th::with_alpha(k % 2 ? c2 : c1, 60 - k * 10), 1.6f);
            g.DrawPath(&p, &w);
        }
    } else {
        // «сетка + искры»
        for (int x = 0; x < (int)box.w; x += 22) {
            Pen p(th::with_alpha(c2, 16), 1.f);
            g.DrawLine(&p, box.x + x, box.y, box.x + x, box.bottom());
        }
        for (int i = 0; i < 14; ++i) {
            float x = box.x + std::fmod((float)(i * 97), box.w);
            float y = box.y + std::fmod((float)(i * 53), box.h);
            float r = 2.f + (i % 3) * 2.f;
            SolidBrush b(th::with_alpha(c1, 90));
            g.FillEllipse(&b, x, y, r, r);
        }
    }

    // затемнение снизу, чтобы текст читался
    LinearGradientBrush sh(PointF(0.f, box.bottom() - box.h * 0.6f), PointF(0.f, box.bottom()),
                           Color(0, 0, 0, 0), Color(120, 0, 0, 0));
    g.FillRectangle(&sh, box.to_rectf());
    g.Restore(st);
}

// Чужой профиль: визитка, значки, ссылки — открывается кликом по «Онлайн».
void draw_user_profile(Graphics& g) {
    const std::wstring& user = g_view_user;
    if (user.empty()) { draw_profile(g); return; }
    const Profile::Data& d = g_view_data;
    BannerSpeedScope bss(prof_banner_k(d.banner_speed));

    // --- шапка-визитка ---
    R cardR(CX, 104.f, CW, 300.f);
    profile_card(g, cardR, d, 18.f);
    R ban(cardR.x + 1.f, cardR.y + 1.f, cardR.w - 2.f, 132.f);
    draw_banner(g, ban, d.banner % 4, g_T.accent, g_T.accent2, d.banner_image);

    // аватар поверх баннера
    R av(cardR.x + 28.f, cardR.y + 96.f, 92.f, 92.f);
    draw::fill_round(g, av.grow(4.f), 50.f, g_T.panel);
    avatar(g, av, user, d.avatar_color, d.avatar_frame, anim::breathe(g_time_anim * 1.4f),
           d.avatar_image, d.avatar_shape);

    draw_nick_p(g, user, R(cardR.x + 140.f, cardR.y + 152.f, 380.f, 30.f), d);

    // статус онлайн
    bool online = false;
    std::wstring seen;
    for (const auto& p : g_peers)
        if (p.username == user) { online = Presence::is_online(p); seen = now_relative(p); }
    R st(cardR.right() - 168.f, cardR.y + 146.f, 140.f, 26.f);
    draw::fill_round(g, st, 13.f, th::with_alpha(online ? g_T.success : g_T.textDim, 30));
    SolidBrush dot(online ? g_T.success : th::with_alpha(g_T.textDim, 160));
    g.FillEllipse(&dot, st.x + 12.f, st.cy() - 4.f, 8.f, 8.f);
    draw::text_px(g, online ? L"в сети" : (seen.empty() ? L"не в сети" : seen.c_str()), 9, true,
                  R(st.x + 28.f, st.y, st.w - 36.f, st.h),
                  online ? g_T.success : th::with_alpha(g_T.textDim, 210));

    // «о себе»
    std::wstring bio = W(d.bio);
    draw::text_px(g, L"О СЕБЕ", 8, true, R(cardR.x + 28.f, cardR.y + 200.f, 160.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    if (bio.empty())
        draw::text_px(g, L"участник не заполнил описание", 10, false,
                      R(cardR.x + 28.f, cardR.y + 216.f, cardR.w - 300.f, 18.f),
                      th::with_alpha(g_T.textDim, 140));
    else
        draw::text_px(g, bio, 10, false, R(cardR.x + 28.f, cardR.y + 214.f, cardR.w - 320.f, 40.f),
                      g_T.textMain);

    // статус-строка
    std::wstring status = W(d.status_text);
    if (!status.empty()) {
        R sb(cardR.x + 28.f, cardR.y + 262.f, cardR.w - 320.f, 24.f);
        draw::fill_round(g, sb, 12.f, th::with_alpha(g_T.accent, 22));
        icons::draw(g, icons::Id::Sparkle, R(sb.x + 10.f, sb.cy() - 8.f, 16.f, 16.f),
                    th::with_alpha(g_T.accent, 220), 1.6f);
        draw::text_px(g, status, 9, false, R(sb.x + 34.f, sb.y, sb.w - 44.f, sb.h),
                      th::with_alpha(g_T.textMain, 230));
    }

    // значки участника
    R badgeBox(cardR.right() - 268.f, cardR.y + 190.f, 240.f, 92.f);
    draw::text_px(g, L"ЗНАЧКИ", 8, true, R(badgeBox.x, badgeBox.y, 160.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    float bx = badgeBox.x, by = badgeBox.y + 18.f;
    int row = 0, drawn = 0;
    for (const auto& id : g_view_badges) {
        Badges::Info bi;
        if (!Badges::find(id, bi)) continue;
        R chip = badge_chip_rect(bx, by, bi, 26.f);
        if (bx + chip.w > badgeBox.right()) {
            if (++row >= 3) break;
            bx = badgeBox.x;
            by += 30.f;
            chip = badge_chip_rect(bx, by, bi, 26.f);
        }
        draw_badge_chip(g, chip, bi, 0.f, false);
        bx += chip.w + 6.f;
        ++drawn;
    }
    if (!drawn)
        draw::text_px(g, L"значков нет", 9, false, R(badgeBox.x, badgeBox.y + 20.f, 200.f, 16.f),
                      th::with_alpha(g_T.textDim, 130));

    // --- ссылки и детали ---
    R info(CX, 420.f, CW, 152.f);
    card(g, info, 18.f, false);
    draw::text_px(g, L"ССЫЛКИ И ДЕТАЛИ", 8, true, R(info.x + 24.f, info.y + 16.f, 240.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));

    auto link_button = [&](R b, const wchar_t* label, const wchar_t* url, icons::Id ic, int spot) {
        float h = (spot >= 0) ? hot(spot) : 0.f;
        bool has = url && *url;
        draw::fill_round(g, b, 10.f, has ? th::with_alpha(g_T.accent, (int)(28 + 26 * h))
                                        : th::with_alpha(g_T.overlay, 8));
        draw::stroke_round(g, b, 10.f, has ? th::with_alpha(g_T.accent, (int)(120 + 80 * h))
                                          : th::with_alpha(g_T.border, 60), 1.f);
        icons::draw(g, ic, R(b.x + 12.f, b.cy() - 8.f, 16.f, 16.f),
                    has ? g_T.accent : th::with_alpha(g_T.textDim, 150), 1.7f);
        draw::text_px(g, has ? url : L"не указана", 9, false, R(b.x + 36.f, b.y, b.w - 48.f, b.h),
                      has ? g_T.textMain : th::with_alpha(g_T.textDim, 140));
        (void)label;
    };
    link_button(spot_rect(SP_USER_LINK + 0), L"YouTube", W(d.link_yt).c_str(), icons::Id::Play, SP_USER_LINK + 0);
    link_button(spot_rect(SP_USER_LINK + 1), L"Ссылка",
                W(d.link_other.empty() ? d.link_other_name : d.link_other).c_str(),
                icons::Id::Info, SP_USER_LINK + 1);

    // любимый чит + теги
    draw::text_px(g, L"Любимый чит", 9, false, R(info.x + 24.f, info.y + 66.f, 220.f, 16.f),
                  th::with_alpha(g_T.textDim, 190));
    draw::text_px(g, d.favorite_cheat.empty() ? L"не выбран" : W(d.favorite_cheat), 11, true,
                  R(info.x + 140.f, info.y + 64.f, 280.f, 18.f),
                  d.favorite_cheat.empty() ? th::with_alpha(g_T.textDim, 140) : g_T.textMain);

    float tx = info.x + 470.f;
    draw::text_px(g, L"ТЕГИ", 8, true, R(tx, info.y + 66.f, 80.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    float cx2 = tx;
    for (size_t i = 0; i < d.tags.size() && i < 4; ++i) {
        std::wstring t = W(d.tags[i]);
        float w = 26.f + (float)t.size() * 7.f;
        if (cx2 + w > info.right() - 24.f) break;
        R c(cx2, info.y + 84.f, w, 24.f);
        draw::fill_round(g, c, 12.f, th::with_alpha(g_T.accent, 30));
        draw::stroke_round(g, c, 12.f, th::with_alpha(g_T.accent, 120), 1.f);
        draw::text_px(g, t, 8, true, c, th::tone(g_T.accent, g_T.light ? -0.4f : 0.4f), AX::Center);
        cx2 += w + 6.f;
    }

    // назад
    ghost_button(g, spot_rect(SP_USER_BACK), L"Назад", hot(SP_USER_BACK), icons::Id::Home);
}

// Единая плашка-выбор (рамка, фон, свечение, интенсивность, эффект ника):
// выбранная — заливка акцентом, подпись контрастная к заливке (тёмная на светлом акценте, белая на тёмном).
void draw_chip(Graphics& g, const R& b, const wchar_t* text, bool sel, float h, float rad, float px,
               const R* textRect = nullptr, float a = 1.f) {
    Color acc = g_T.accent;
    float lum = (0.299f * acc.GetR() + 0.587f * acc.GetG() + 0.114f * acc.GetB()) / 255.f;
    if (sel) {
        draw::fill_round(g, b, rad, th::with_alpha(acc, (int)(235 * a)));
        draw::stroke_round(g, b, rad, th::with_alpha(acc, (int)(255 * a)), 1.f);
    } else {
        draw::fill_round(g, b, rad, th::with_alpha(g_T.overlay, (int)((10 + 18 * h) * a)));
        draw::stroke_round(g, b, rad, th::with_alpha(g_T.border, (int)((80 + 60 * h) * a)), 1.f);
    }
    Color txt = sel ? (lum > 0.6f ? Color(255, 22, 16, 12) : Color(255, 255, 255, 255))
                    : th::with_alpha(th::mix(g_T.textDim, g_T.textMain, h), (int)(255 * a));
    draw::text_px(g, text, px, true, textRect ? *textRect : b, txt, AX::Center);
}

void draw_profile(Graphics& g) {
    R left(CX, 64.f, 328.f, 572.f);
    R right(552.f, 64.f, 528.f, 572.f);
    BannerSpeedScope bss(prof_banner_k(g_profile.banner_speed));
    profile_card(g, left, g_profile, 18.f);
    profile_card_bg(g, left, g_profile.bg_style % 3);
    profile_card(g, right, g_profile, 18.f);

    // ---------------- личность ----------------
    float avPulse = anim::breathe(g_time_anim * 1.5f);
    const float avS = prof_ava_px(g_profile.avatar_size);
    avatar(g, R(left.x + 24.f, left.y + 28.f, avS, avS), W(g_acc.username),
           g_profile.avatar_color, g_profile.avatar_frame, avPulse,
           g_profile.avatar_image, g_profile.avatar_shape, g_profile.avatar_glow);

    draw_nick_p(g, W(g_acc.username), R(left.x + 132.f, left.y + 30.f, 172.f, 28.f), g_profile);

    R role(left.x + 132.f, left.y + 64.f, 78.f, 18.f);
    bool adm = is_admin_user();
    pill(g, role, adm ? L"ADMIN" : L"PLAYER", adm ? g_T.accent : g_T.textDim,
         th::with_alpha(adm ? g_T.accent : g_T.textDim, 34), 8, true);
    if (is_owner())
        pill(g, R(role.right() + 6.f, role.y, 74.f, 18.f), L"OWNER", g_T.success,
             th::with_alpha(g_T.success, 34), 8, true);

    draw::text_px(g, W(g_acc.email.empty() ? "email не указан" : g_acc.email), 8, false,
                  R(left.x + 132.f, left.y + 92.f, 172.f, 14.f), th::with_alpha(g_T.textDim, 200));

    draw::hairline(g, left.x + 24.f, left.y + 142.f, left.right() - 24.f, left.y + 142.f,
                   th::with_alpha(g_T.overlay, 24));

    // значки
    draw::text_px(g, L"ЗНАЧКИ", 8, true, R(left.x + 24.f, left.y + 150.f, 120.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    draw::text_px(g, std::to_wstring(g_my_badges.size()) + L" шт.", 7, false,
                  R(left.right() - 124.f, left.y + 150.f, 100.f, 12.f),
                  th::with_alpha(g_T.textDim, 150), AX::Far);
    draw_badge_chips(g, left.x + 24.f, left.y + 162.f, left.right() - 24.f, 1, 28.f);

    // статус
    draw::text_px(g, L"СТАТУС", 8, true, R(left.x + 24.f, 282.f, 100.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    R st = spot_rect(SP_PROF_BANNER);
    float sh = hot(SP_PROF_BANNER);
    draw::fill_round(g, st, 12.f, th::with_alpha(g_T.accent, g_status_focus ? 40 : (int)(18 + 12 * sh)));
    draw::stroke_round(g, st, 12.f, g_status_focus ? g_T.accent
                                                   : th::with_alpha(g_T.accent, (int)(70 + 70 * sh)), 1.f);
    icons::draw(g, icons::Id::Sparkle, R(st.x + 12.f, st.cy() - 8.f, 16.f, 16.f),
                th::with_alpha(g_T.accent, 220), 1.6f);
    std::wstring status = W(g_profile.status_text);
    draw::text_px(g, status.empty() ? L"нажмите, чтобы написать статус" : status.c_str(), 9, false,
                  R(st.x + 36.f, st.y, st.w - 48.f, st.h),
                  status.empty() ? th::with_alpha(g_T.textDim, 180) : g_T.textMain);

    // о себе
    draw::text_px(g, L"О СЕБЕ", 8, true, R(left.x + 24.f, 338.f, 120.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    R bio = spot_rect(SP_PROF_BIO);
    draw::fill_round(g, bio, 12.f, th::with_alpha(g_T.accent, g_bio_focus ? 34 : (int)(12 + 12 * hot(SP_PROF_BIO))));
    draw::stroke_round(g, bio, 12.f, g_bio_focus ? g_T.accent
                                                 : th::with_alpha(g_T.border, (int)(60 + 60 * hot(SP_PROF_BIO))), 1.f);
    {
        std::wstring bt = W(g_bio_text);
        draw::text_px(g, bt.empty() ? L"пара слов о себе — увидят другие" : bt.c_str(), (int)prof_bio_px(g_profile.bio_size), false,
                      R(bio.x + 12.f, bio.y, bio.w - 24.f, bio.h),
                      bt.empty() ? th::with_alpha(g_T.textDim, 170) : g_T.textMain);
    }

    // ссылки
    draw::text_px(g, L"ССЫЛКИ", 8, true, R(left.x + 24.f, 398.f, 120.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    auto link_field = [&](int spot, const std::string& val, const wchar_t* ph, bool focus, icons::Id ic) {
        R f = spot_rect(spot);
        draw::fill_round(g, f, 10.f, th::with_alpha(g_T.accent, focus ? 34 : (int)(10 + 10 * hot(spot))));
        draw::stroke_round(g, f, 10.f, focus ? g_T.accent
                                             : th::with_alpha(g_T.border, (int)(60 + 50 * hot(spot))), 1.f);
        icons::draw(g, ic, R(f.x + 10.f, f.cy() - 7.f, 14.f, 14.f),
                    focus ? g_T.accent : th::with_alpha(g_T.textDim, 190), 1.6f);
        std::wstring v = W(val);
        draw::text_px(g, v.empty() ? ph : v.c_str(), 8, false, R(f.x + 30.f, f.y, f.w - 40.f, f.h),
                      v.empty() ? th::with_alpha(g_T.textDim, 160) : g_T.textMain);
    };
    link_field(SP_PROF_YT, g_yt_text, L"youtube.com/@ник", g_yt_focus, icons::Id::Play);
    link_field(SP_PROF_LINK2, g_link2_text, L"telegram / discord / сайт", g_link2_focus, icons::Id::Info);

    // стиль баннера
    draw::text_px(g, L"БАННЕР ПРОФИЛЯ", 8, true, R(left.x + 24.f, 478.f, 180.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    const wchar_t* bans[3] = { L"Круги", L"Полосы", L"Волны" };
    for (int i = 0; i < 3; ++i) {
        R b = spot_rect(SP_PROF_BANNER_STYLE + i);
        bool sel = (g_banner_style % 4) == i;
        float h = hot(SP_PROF_BANNER_STYLE + i);
        draw::fill_round(g, b, 8.f, sel ? th::with_alpha(g_T.accent, 60)
                                        : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, b, 8.f, sel ? th::with_alpha(g_T.accent, 180)
                                          : th::with_alpha(g_T.border, (int)(70 + 50 * h)), 1.f);
        R prevSw(b.cx() - 15.f, b.cy() - 9.f, 30.f, 18.f);
        draw::diag_grad(g, prevSw, 5.f, th::fade(g_T.accent, 0.9f), th::fade(g_T.accent2, 0.5f));
        if (i == 1) {
            for (int k = 1; k < 4; ++k){
                Pen pp(th::with_alpha(g_T.overlay, 60), 1.f);
                g.DrawLine(&pp, prevSw.x + k * 5.f, prevSw.bottom(), prevSw.x + k * 5.f + 10.f, prevSw.y);
            }
        } else if (i == 2) {
            Pen pp(th::with_alpha(g_T.overlay, 80), 1.f);
            g.DrawLine(&pp, prevSw.x + 2.f, prevSw.cy() + 2.f, prevSw.right() - 2.f, prevSw.cy() - 2.f);
        } else {
            SolidBrush pb(th::with_alpha(g_T.overlay, 90));
            g.FillEllipse(&pb, prevSw.right() - 9.f, prevSw.y - 2.f, 9.f, 9.f);
        }
        draw::stroke_round(g, prevSw, 5.f, th::with_alpha(g_T.overlay, 60), 1.f);
        if (sel) draw::stroke_round(g, b, 8.f, Color(255, 255, 255, 210), 1.4f);
        (void)bans;
    }
    // свой баннер из файла
    {
        R b = spot_rect(SP_PROF_BANNER_IMG);
        float h = hot(SP_PROF_BANNER_IMG);
        bool has = !g_profile.banner_image.empty();
        draw::fill_round(g, b, 8.f, has ? th::with_alpha(g_T.accent, (int)(44 + 20 * h))
                                        : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, b, 8.f, has ? th::with_alpha(g_T.accent, 170)
                                          : th::with_alpha(g_T.border, (int)(70 + 50 * h)), 1.f);
        icons::draw(g, icons::Id::Folder, R(b.x + 7.f, b.cy() - 7.f, 14.f, 14.f),
                    has ? g_T.accent : th::with_alpha(g_T.textDim, 200), 1.6f);
        draw::text_px(g, has ? L"Свой ✓" : L"Свой…", 8, true, R(b.x + 24.f, b.y, b.w - 28.f, b.h),
                      has ? g_T.textMain : th::with_alpha(g_T.textDim, 210));
    }

    // теги
    draw::text_px(g, L"ТЕГИ", 8, true, R(left.x + 24.f, 524.f, 100.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));
    draw::text_px(g, L"клик по тегу — удалить", 7, false,
                  R(left.right() - 200.f, 524.f, 176.f, 12.f),
                  th::with_alpha(g_T.textDim, 130), AX::Far);
    auto chips = tag_chips();
    for (size_t i = 0; i < chips.size(); ++i) {
        R c = chips[i];
        float h = hot(SP_PROF_TAG + (int)i);
        draw::fill_round(g, c, 6.f, th::with_alpha(g_T.accent, (int)(34 + 26 * h)));
        draw::stroke_round(g, c, 6.f, th::with_alpha(g_T.accent, (int)(120 + 90 * h)), 1.f);
        draw::text_px(g, W(g_profile.tags[i]), 8, true,
                      R(c.x + 8.f, c.y, c.w - 22.f, c.h),
                      g_T.light ? th::tone(g_T.accent, -0.5f) : th::tone(g_T.accent, 0.55f));
        draw::text_px(g, L"×", 9, true, R(c.right() - 16.f, c.y, 12.f, c.h),
                      th::with_alpha(g_T.danger, 200), AX::Center);
    }
    input_box(g, spot_rect(SP_PROF_TAG_FIELD), W(g_tag_text), L"новый тег", g_tag_focus,
              hot(SP_PROF_TAG_FIELD));
    R addTag = spot_rect(SP_PROF_TAG_ADD);
    draw::fill_round(g, addTag, 8.f, th::with_alpha(g_T.accent, (int)(36 + 40 * hot(SP_PROF_TAG_ADD))));
    draw::stroke_round(g, addTag, 8.f, th::with_alpha(g_T.accent, (int)(120 + 80 * hot(SP_PROF_TAG_ADD))), 1.f);
    icons::draw(g, icons::Id::Plus, addTag.inset(12.f), g_T.accent, 1.8f);

    draw::text_px(g, L"аккаунт активен · всё сохраняется автоматически", 8, false,
                  R(left.x + 24.f, 604.f, 320.f, 14.f), th::with_alpha(g_T.success, 190));

    // ---------------- настройки ----------------
    draw::text_px(g, L"ИНТЕРФЕЙС", 8, true, R(576.f, 84.f, 200.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));

    struct ToggleDef { const wchar_t* title; const wchar_t* desc; bool* value; };
    ToggleDef toggles[5] = {
        { L"Анимации интерфейса", L"переходы, свечение, живость", &g_profile.enable_animations },
        { L"Онлайн-список",       L"показывать, кто в сети",      &g_profile.show_online_list },
        { L"Значки",              L"значки у ника и в профиле",   &g_profile.show_badges },
        { L"Статистика",          L"блок цифр в сайдбаре",        &g_profile.show_stats },
        { L"Звуки интерфейса",    L"тихий отклик на действия",    &g_profile.enable_sound },
    };
    for (int i = 0; i < 5; ++i) {
        R sw = spot_rect(SP_PROF_TOGGLE + i);
        R row(576.f, sw.y - 3.f, 456.f, 28.f);
        setting_row(g, row, toggles[i].title, toggles[i].desc, sw, g_sw[i],
                    *toggles[i].value, hot(SP_PROF_TOGGLE + i));
    }

    draw::hairline(g, 576.f, 244.f, right.right() - 24.f, 244.f,
                   th::with_alpha(g_T.overlay, 18));
    draw::text_px(g, L"ОФОРМЛЕНИЕ", 8, true, R(576.f, 252.f, 200.f, 12.f),
                  th::with_alpha(g_T.textDim, 200));

    // цвет аватара (10)
    draw::text_px(g, L"Цвет аватара", 10, true, R(576.f, 276.f, 220.f, 14.f), g_T.textMain);
    for (int i = 0; i < AVATAR_COLOR_N; ++i) {
        R c = spot_rect(SP_PROF_COLOR + i);
        if (!c.valid()) continue;
        float h = hot(SP_PROF_COLOR + i);
        bool sel = g_profile.avatar_color == i;
        if (sel || h > 0.05f)
            draw::glow(g, c, c.w * 0.5f, kAvatarColors[i], sel ? 0.6f : 0.35f * h, 3);
        draw::fill_round(g, c, c.w * 0.5f, kAvatarColors[i]);
        if (sel) draw::stroke_round(g, c.grow(3.f), c.w * 0.5f + 3.f, Color(255, 255, 255, 255), 1.8f);
        else draw::stroke_round(g, c, c.w * 0.5f,
                                th::with_alpha(g_T.overlay, (int)(50 + 90 * h)), 1.f);
    }

    // эффект ника (8)
    draw::text_px(g, L"Эффект ника", 10, true, R(576.f, 372.f, 220.f, 14.f), g_T.textMain);
    const wchar_t* effects[12] = { L"Обыч.", L"Град.", L"Неон", L"Глитч",
                                   L"Золото", L"Тень", L"Контур", L"Радуга",
                                   L"Огонь", L"Лёд", L"Хром", L"Пиксель" };
    for (int i = 0; i < 12; ++i) {
        R b = spot_rect(SP_PROF_NICK + i);
        bool sel = g_profile.nick_effect == i;
        float h = hot(SP_PROF_NICK + i);
        draw_chip(g, b, effects[i], sel, h, 8.f, 8.f);
    }

    // фон карточки
    draw::text_px(g, L"Фон профиля", 10, true, R(576.f, 500.f, 220.f, 14.f), g_T.textMain);
    const wchar_t* bgs[3] = { L"Градиент", L"Полосы", L"Точки" };
    for (int i = 0; i < 3; ++i) {
        R b = spot_rect(SP_PROF_BG + i);
        bool sel = (g_profile.bg_style % 3) == i;
        float h = hot(SP_PROF_BG + i);
        draw_chip(g, b, bgs[i], sel, h, 8.f, 8.f);
    }

    // правая колонка
    draw::text_px(g, L"Рамка аватара", 10, true, R(848.f, 276.f, 216.f, 14.f), g_T.textMain);
    const wchar_t* frames[8] = { L"Тонкая", L"Двойная", L"Свечение", L"Градиент",
                                 L"Пульс", L"Золото", L"Неон", L"Хром" };
    for (int i = 0; i < 8; ++i) {
        R b = spot_rect(SP_PROF_FRAME + i);
        bool sel = g_profile.avatar_frame == i;
        float h = hot(SP_PROF_FRAME + i);
        draw_chip(g, b, frames[i], sel, h, 8.f, 7.f);
    }

    // форма аватара
    draw::text_px(g, L"Форма аватара", 10, true, R(848.f, 372.f, 216.f, 14.f), g_T.textMain);
    const wchar_t* shapes[3] = { L"Круг", L"Квадрат", L"Сквиртл" };
    for (int i = 0; i < 3; ++i) {
        R b = spot_rect(SP_PROF_SHAPE + i);
        bool sel = g_profile.avatar_shape == i;
        float h = hot(SP_PROF_SHAPE + i);
        draw::fill_round(g, b, 8.f, sel ? th::with_alpha(g_T.accent, 60)
                                        : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, b, 8.f, sel ? th::with_alpha(g_T.accent, 180)
                                          : th::with_alpha(g_T.border, (int)(70 + 60 * h)), 1.f);
        // мини-иконка формы
        R mini(b.x + 5.f, b.cy() - 7.f, 14.f, 14.f);
        draw::fill_round(g, mini, i == 0 ? 7.f : (i == 1 ? 3.f : 5.f),
                         sel ? Color(255, 255, 255, 230) : th::with_alpha(g_T.textDim, 190));
        draw::text_px(g, shapes[i], 7, true, R(b.x + 22.f, b.y, b.w - 26.f, b.h),
                      sel ? g_T.textMain : th::with_alpha(g_T.textDim, 220));
    }

    // свечение аватара (3 варианта)
    draw::text_px(g, L"Свечение аватара", 10, true, R(848.f, 432.f, 216.f, 14.f), g_T.textMain);
    const wchar_t* glows[3] = { L"Нет", L"Мягкое", L"Сильное" };
    for (int i = 0; i < 3; ++i) {
        R b = spot_rect(SP_PROF_GLOW + i);
        bool sel = g_profile.avatar_glow == i;
        float h = hot(SP_PROF_GLOW + i);
        draw_chip(g, b, glows[i], sel, h, 8.f, 8.f);
    }

    // своя аватарка из файла
    {
        R b = spot_rect(SP_PROF_AVATAR_IMG);
        float h = hot(SP_PROF_AVATAR_IMG);
        bool has = !g_profile.avatar_image.empty();
        draw::fill_round(g, b, 7.f, has ? th::with_alpha(g_T.accent, (int)(44 + 20 * h))
                                        : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, b, 7.f, has ? th::with_alpha(g_T.accent, 170)
                                          : th::with_alpha(g_T.border, (int)(70 + 50 * h)), 1.f);
        icons::draw(g, icons::Id::Folder, R(b.x + 6.f, b.cy() - 6.f, 13.f, 13.f),
                    has ? g_T.accent : th::with_alpha(g_T.textDim, 200), 1.6f);
        draw::text_px(g, has ? L"Фото ✓" : L"Своё фото", 7, true, R(b.x + 22.f, b.y, b.w - 24.f, b.h),
                      has ? g_T.textMain : th::with_alpha(g_T.textDim, 210));
    }

    primary_button(g, spot_rect(SP_PROF_SAVE), L"СОХРАНИТЬ", hot(SP_PROF_SAVE), true, icons::Id::Check);
    ghost_button(g, spot_rect(SP_PROF_CUST), L"Блюр и прозрачность профиля", hot(SP_PROF_CUST), icons::Id::Sparkle);
    R lo = spot_rect(SP_PROF_LOGOUT);
    draw::fill_round(g, lo, 10.f, th::with_alpha(g_T.danger, (int)(30 + 50 * hot(SP_PROF_LOGOUT))));
    draw::stroke_round(g, lo, 10.f, th::with_alpha(g_T.danger, (int)(110 + 100 * hot(SP_PROF_LOGOUT))), 1.f);
    icons::draw(g, icons::Id::Power, R(lo.x + 18.f, lo.cy() - 8.f, 16.f, 16.f), g_T.danger, 1.7f);
    draw::text_px(g, L"Выйти из аккаунта", 11, true, R(lo.x + 42.f, lo.y, lo.w - 52.f, lo.h), g_T.danger);

    if (false) draw::text_px(g, L"изменения сохраняются сразу", 8, false, R(576.f, 580.f, 464.f, 14.f),
                  th::with_alpha(g_T.textDim, 150), AX::Center);
}

// ============================== админка ==============================

// вкладка «Пользователи»: все зарегистрированные (сервер + локальные аккаунты)
void draw_admin_users(Graphics& g) {
    struct Row { std::string name, email; long long created; bool local_only; };
    std::vector<Row> rows;
    for (const auto& su : Api::server_user_list()) rows.push_back({ su.name, su.email, su.created, false });
    for (const auto& ln : Auth::list_users()) {
        bool found = false;
        for (const auto& r : rows) if (r.name == ln) { found = true; break; }
        if (!found) rows.push_back({ ln, "", 0, true });
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.name < b.name; });

    R card_r(CX, 148.f, 800.f, 400.f);
    card(g, card_r, 16.f, true);
    draw::text_px(g, L"Зарегистрированные пользователи", 13, true,
                  R(card_r.x + 24.f, card_r.y + 16.f, 500.f, 20.f), g_T.textMain);
    std::wstring total = std::to_wstring(rows.size()) + L" всего";
    pill(g, R(card_r.right() - 120.f, card_r.y + 16.f, 96.f, 22.f), total, g_T.accent,
         th::with_alpha(g_T.accent, 36), 10, true);

    const float cx0 = card_r.x + 24.f;
    const float yHead = card_r.y + 52.f;
    draw::text_px(g, L"ИМЯ", 8, true, R(cx0, yHead, 200.f, 14.f), th::with_alpha(g_T.textDim, 200));
    draw::text_px(g, L"EMAIL", 8, true, R(cx0 + 220.f, yHead, 240.f, 14.f), th::with_alpha(g_T.textDim, 200));
    draw::text_px(g, L"ДАТА РЕГИСТРАЦИИ", 8, true, R(cx0 + 480.f, yHead, 200.f, 14.f), th::with_alpha(g_T.textDim, 200));
    draw::hairline(g, cx0, yHead + 20.f, card_r.right() - 24.f, yHead + 20.f, th::with_alpha(g_T.overlay, 22));

    if (rows.empty()) {
        draw::text_px(g, Api::has_server() ? L"пока никто не зарегистрировался" : L"сервер не настроен",
                      10, false, R(card_r.x, card_r.cy() - 8.f, card_r.w, 18.f), g_T.textDim, AX::Center);
        return;
    }

    const float y0 = yHead + 30.f, rowH = 26.f;
    const size_t maxRows = 12;
    const size_t maxOff = rows.size() > maxRows ? rows.size() - maxRows : 0;
    if (g_admin_users_off < 0) g_admin_users_off = 0;
    if ((size_t)g_admin_users_off > maxOff) g_admin_users_off = (int)maxOff;
    const size_t off = (size_t)g_admin_users_off;
    for (size_t i = off; i < rows.size() && i < off + maxRows; ++i) {
        const Row& r = rows[i];
        float y = y0 + (float)(i - off) * rowH;
        if (i % 2 == 1) draw::fill_round(g, R(cx0 - 8.f, y, card_r.w - 32.f, rowH - 2.f), 6.f, th::with_alpha(g_T.overlay, 10));
        draw::text_px(g, W(r.name) + (r.local_only ? L"  · локально" : L""), 10, true,
                      R(cx0, y + 4.f, 210.f, 18.f), g_T.textMain);
        draw::text_px(g, r.email.empty() ? L"—" : W(r.email), 9, false,
                      R(cx0 + 220.f, y + 5.f, 250.f, 16.f), g_T.textDim);
        std::wstring date = L"—";
        if (r.created > 0) {
            time_t t = (time_t)r.created;
            struct tm lt {};
            if (localtime_s(&lt, &t) == 0) {
                wchar_t buf[32];
                swprintf(buf, 32, L"%02d.%02d.%04d %02d:%02d", lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900,
                         lt.tm_hour, lt.tm_min);
                date = buf;
            }
        }
        draw::text_px(g, date, 9, false, R(cx0 + 480.f, y + 5.f, 220.f, 16.f), g_T.textDim);
    }
    if (rows.size() > maxRows) {
        draw::text_px(g, L"и ещё " + std::to_wstring(rows.size() - maxRows), 9, false,
                      R(cx0, y0 + (float)maxRows * rowH + 6.f, 300.f, 16.f), g_T.textDim);
    }
}

void draw_admin(Graphics& g) {
    draw::text_px(g, L"Управление контентом", 17, true, R(CX, 64.f, 400.f, 23.f), g_T.textMain);
    draw::text_px(g, L"добавляйте читы и значки, они сразу появятся в библиотеке", 8, false,
                  R(CX, 88.f, 600.f, 12.f), th::with_alpha(g_T.textDim, 220));

    for (int i = 0; i < (is_owner() ? 3 : 2); ++i) {
        R tab = spot_rect(SP_ADMIN_TAB + (i == 2 ? 2 : i));
        bool sel = g_admin_tab == i;
        float h = hot(SP_ADMIN_TAB + (i == 2 ? 2 : i));
        draw::fill_round(g, tab, 10.f, sel ? th::with_alpha(g_T.accent, 60)
                                           : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, tab, 10.f, sel ? th::with_alpha(g_T.accent, 170)
                                             : th::with_alpha(g_T.border, (int)(70 + 50 * h)), 1.f);
        icons::draw(g, i == 0 ? icons::Id::Grid : (i == 1 ? icons::Id::Star : icons::Id::Users),
                    R(tab.x + 14.f, tab.cy() - 8.f, 16.f, 16.f),
                    sel ? Color(255, 255, 255, 255) : g_T.textDim, 1.6f);
        draw::text_px(g, i == 0 ? L"Читы" : (i == 1 ? L"Значки" : L"Пользователи"), 10, true,
                      R(tab.x + 36.f, tab.y, tab.w - 40.f, tab.h),
                      sel ? Color(255, 255, 255, 255) : th::mix(g_T.textDim, g_T.textMain, h));
    }

    if (g_admin_tab == 2) {
        draw_admin_users(g);
    } else if (g_admin_tab == 0) {
        R form(CX, 148.f, 560.f, 320.f);
        card(g, form, 16.f, true);
        draw::text_px(g, L"Добавить чит", 13, true, R(form.x + 24.f, form.y + 14.f, 300.f, 20.f), g_T.textMain);

        struct FieldDef { const wchar_t* label; std::string* value; const wchar_t* ph; };
        FieldDef fields[3] = {
            { L"НАЗВАНИЕ", &g_ch_name, L"например, Wall ESP" },
            { L"ОПИСАНИЕ", &g_ch_desc, L"что делает чит" },
            { L"ПУТЬ К DLL", &g_ch_url, L"C:\\path\\to\\cheat.dll (необязательно)" },
        };
        for (int i = 0; i < 3; ++i) {
            R f = spot_rect(SP_ADMIN_FIELD + i);
            draw::text_px(g, fields[i].label, 8, true, R(f.x, f.y - 16.f, 300.f, 14.f),
                          g_admin_field == i ? g_T.accent : th::with_alpha(g_T.textDim, 200));
            input_box(g, f, W(*fields[i].value), fields[i].ph, g_admin_field == i,
                      hot(SP_ADMIN_FIELD + i));
        }
        // выбор DLL через проводник
        {
            R br = spot_rect(SP_ADMIN_BROWSE);
            float h = hot(SP_ADMIN_BROWSE);
            draw::fill_round(g, br, 10.f, th::with_alpha(g_T.accent, (int)(18 + 30 * h)));
            draw::stroke_round(g, br, 10.f, th::with_alpha(g_T.accent, (int)(110 + 90 * h)), 1.f);
            icons::draw(g, icons::Id::Folder, R(br.x + 12.f, br.cy() - 8.f, 16.f, 16.f),
                        g_T.accent, 1.7f);
            draw::text_px(g, L"Обзор DLL", 9, true, R(br.x + 34.f, br.y, br.w - 44.f, br.h),
                          th::mix(g_T.textDim, g_T.textMain, h));
        }

        R shot = spot_rect(SP_ADMIN_FIELD + 2);
        draw::text_px(g, L"СКРИНШОТ", 8, true, R(form.x + 24.f, shot.bottom() + 8.f, 120.f, 14.f),
                      th::with_alpha(g_T.textDim, 200));
        R imgField(form.x + 24.f, shot.bottom() + 24.f, 340.f, 36.f);
        std::wstring iv = W(g_ch_img);
        draw::fill_round(g, imgField, 10.f, th::with_alpha(g_T.overlay, 10));
        draw::stroke_round(g, imgField, 10.f, th::with_alpha(g_T.border, 80), 1.f);
        draw::text_px(g, iv.empty() ? L"файл не выбран" : iv.substr(iv.find_last_of(L'\\') + 1).c_str(),
                      9, false, R(imgField.x + 12.f, imgField.y, imgField.w - 20.f, imgField.h),
                      iv.empty() ? th::with_alpha(g_T.textDim, 170) : g_T.textMain);
        ghost_button(g, spot_rect(SP_ADMIN_PICK), L"Выбрать файл", hot(SP_ADMIN_PICK), icons::Id::Folder);

        primary_button(g, spot_rect(SP_ADMIN_ADD), L"ДОБАВИТЬ", hot(SP_ADMIN_ADD), true, icons::Id::Plus);

        // список
        R list(CX, 484.f, 560.f, 150.f);
        card(g, list, 16.f, false);
        section_title(g, R(list.x + 24.f, list.y + 12.f, list.w - 48.f, 20.f), L"Существующие читы",
                      std::to_wstring(Cheats::all().size()) + L" шт.");
        int ly = 522;
        int shown = 0;
        for (size_t i = 0; i < Cheats::all().size() && shown < 3; ++i, ++shown) {
            const auto& c = Cheats::all()[i];
            g_admin_ids[shown] = c.id;
            R row(list.x + 24.f, (float)ly, list.w - 48.f, 28.f);
            draw::fill_round(g, row, 8.f, th::with_alpha(g_T.overlay, 8));
            draw::text_px(g, W(c.name), 10, false, R(row.x + 12.f, row.y, row.w - 60.f, row.h),
                          g_T.textMain);
            R del = spot_rect(SP_ADMIN_DEL + (int)std::min<size_t>(i, 2));
            float h = hot(SP_ADMIN_DEL + (int)std::min<size_t>(i, 2));
            draw::fill_round(g, del, 7.f, th::with_alpha(g_T.danger, (int)(40 + 110 * h)));
            icons::draw(g, icons::Id::Trash, R(del.cx() - 7.f, del.cy() - 7.f, 14.f, 14.f),
                        th::mix(g_T.danger, Color(255, 255, 255, 255), h), 1.6f);
            ly += 34;
        }
        if (Cheats::all().empty())
            draw::text_px(g, L"библиотека пуста — добавьте чит выше", 9, false,
                          R(list.x + 24.f, 520.f, 400.f, 20.f), th::with_alpha(g_T.textDim, 150));

        // ---------- сервер (render.com) ----------
        R srv(776.f, 148.f, 304.f, 486.f);
        card(g, srv, 16.f, false);
        draw::text_px(g, L"Сервер", 13, true, R(srv.x + 24.f, srv.y + 14.f, 200.f, 20.f), g_T.textMain);
        draw::text_px(g, L"render.com", 8, false, R(srv.x + 100.f, srv.y + 18.f, 160.f, 14.f),
                      th::with_alpha(g_T.textDim, 190));

        draw::text_px(g, L"АДРЕС", 8, true, R(srv.x + 24.f, 196.f, 200.f, 12.f),
                      g_server_focus ? g_T.accent : th::with_alpha(g_T.textDim, 200));
        R addr = spot_rect(SP_ADMIN_SERVER);
        input_box(g, addr, W(g_server_text), L"https://app.onrender.com", g_server_focus,
                  hot(SP_ADMIN_SERVER));

        int st = Api::state();
        Color sc = st == 2 ? g_T.success : (st == 3 ? g_T.danger : th::with_alpha(g_T.textDim, 200));
        std::wstring statusText = Api::status();
        if (st == 1) statusText = L"синхронизация…";
        draw::fill_round(g, R(srv.x + 24.f, 258.f, srv.w - 48.f, 34.f), 8.f, th::with_alpha(sc, 22));
        SolidBrush sdot(st == 1 ? th::with_alpha(g_T.accent, 230) : sc);
        g.FillEllipse(&sdot, srv.x + 34.f, 273.f, 6.f, 6.f);
        draw::text_px(g, statusText, 8, false, R(srv.x + 48.f, 258.f, srv.w - 72.f, 34.f),
                      st == 0 ? th::with_alpha(g_T.textDim, 210) : sc);

        ghost_button(g, spot_rect(SP_ADMIN_PULL), L"Скачать с сервера", hot(SP_ADMIN_PULL),
                     icons::Id::Refresh);
        ghost_button(g, spot_rect(SP_ADMIN_PUSH), L"Загрузить на сервер", hot(SP_ADMIN_PUSH),
                     icons::Id::Check);

        R asr = spot_rect(SP_ADMIN_AUTO);
        draw::text_px(g, L"Автосинхронизация", 9, true, R(srv.x + 24.f, 404.f, 200.f, 30.f), g_T.textMain);
        switch_widget(g, asr, g_sw_auto, Api::auto_sync());

        const wchar_t* srvHint[4] = {
            L"GET  /api/cheats — скачать список",
            L"POST /api/cheats — сохранить список",
            L"новые читы уходят сами (если включено)",
            L"адрес хранится в %APPDATA%/TheWall2/server.txt",
        };
        for (int i = 0; i < 4; ++i)
            draw::text_px(g, srvHint[i], 8, false, R(srv.x + 24.f, 446.f + i * 16.f, srv.w - 48.f, 16.f),
                          th::with_alpha(g_T.textDim, 150));
    } else {
        // ================= создание значка =================
        R form(CX, 148.f, 404.f, 254.f);
        card(g, form, 16.f, true);
        draw::text_px(g, L"Создать значок", 13, true, R(form.x + 24.f, form.y + 14.f, 300.f, 20.f), g_T.textMain);

        R nf = spot_rect(SP_ADMIN_FIELD + 0);
        draw::text_px(g, L"НАЗВАНИЕ", 8, true, R(nf.x, nf.y - 16.f, 200.f, 14.f),
                      g_admin_field == 0 ? g_T.accent : th::with_alpha(g_T.textDim, 200));
        input_box(g, nf, W(g_ch_name), L"VIP", g_admin_field == 0, hot(SP_ADMIN_FIELD + 0));

        R cf = spot_rect(SP_ADMIN_FIELD + 1);
        draw::text_px(g, L"ЦВЕТ", 8, true, R(cf.x, cf.y - 16.f, 140.f, 14.f),
                      g_admin_field == 1 ? g_T.accent : th::with_alpha(g_T.textDim, 200));
        input_box(g, cf, W(g_ch_desc), L"AA46FF", g_admin_field == 1, hot(SP_ADMIN_FIELD + 1));

        R sf = spot_rect(SP_ADMIN_SHAPE);
        draw::text_px(g, L"ФОРМА (клик — сменить)", 8, true, R(sf.x, sf.y - 16.f, 240.f, 14.f),
                      th::with_alpha(g_T.textDim, 200));
        draw::fill_round(g, sf, 10.f, th::with_alpha(g_T.overlay, 10));
        draw::stroke_round(g, sf, 10.f, th::with_alpha(g_T.border, (int)(80 + 60 * hot(SP_ADMIN_SHAPE))), 1.f);
        const wchar_t* shapes[3] = { L"Круг", L"Ромб", L"Шестиугольник" };
        draw::text_px(g, shapes[g_badge_shape % 3], 9, false,
                      R(sf.x + 12.f, sf.y, sf.w - 24.f, sf.h), g_T.textMain);

        // превью выбранного значка
        unsigned int pc = 0xAA46FF;
        if (!g_ch_desc.empty()) pc = (unsigned int)strtoul(g_ch_desc.c_str(), nullptr, 16);
        std::wstring label = W(g_ch_name.empty() ? "VIP" : g_ch_name);
        std::wstring glyph = W(g_badge_glyph);
        R prev(364.f, 288.f, 216.f, 40.f);
        draw::fill_round(g, prev, 14.f, th::with_alpha(g_T.overlay, 9));
        draw::stroke_round(g, prev, 14.f, th::with_alpha(g_T.border, 64), 1.f);
        Badges::Info pbi;
        pbi.color = pc; pbi.shape = g_badge_shape % 3;
        pbi.glyph = glyph.empty() ? std::wstring(L"★") : glyph;
        pbi.label = label;
        R pchip(prev.x + 10.f, prev.cy() - 13.f, prev.w - 20.f, 26.f);
        draw::badge(g, R(pchip.x, pchip.cy() - 11.f, 22.f, 22.f), pc, pbi.shape, pbi.glyph.c_str(), 0.55f);
        draw::text_px(g, label, 11, true,
                      R(pchip.x + 28.f, pchip.y, pchip.w - 34.f, pchip.h), g_T.textMain);

        primary_button(g, spot_rect(SP_ADMIN_ADD), L"СОЗДАТЬ ЗНАЧОК", hot(SP_ADMIN_ADD), true,
                       icons::Id::Plus);

        // ================= сетка смайлов =================
        R gly(CX, 412.f, 404.f, 222.f);
        card(g, gly, 16.f, false);
        section_title(g, R(gly.x + 24.f, gly.y + 12.f, gly.w - 48.f, 18.f), L"Смайлы",
                      std::to_wstring(kBadgeGlyphN) + L" шт.");
        for (int i = 0; i < kBadgeGlyphN; ++i) {
            R cell = spot_rect(SP_ADMIN_GLYPH + i);
            bool sel = (W(g_badge_glyph) == kBadgeGlyphs[i]);
            float h = hot(SP_ADMIN_GLYPH + i);
            draw::fill_round(g, cell, 8.f, sel ? th::with_alpha(g_T.accent, 90)
                                               : th::with_alpha(g_T.overlay, (int)(6 + 18 * h)));
            draw::stroke_round(g, cell, 8.f, sel ? th::with_alpha(g_T.accent, 220)
                                                 : th::with_alpha(g_T.border, (int)(60 + 60 * h)), 1.f);
            draw::text_px(g, kBadgeGlyphs[i], 14, false, cell,
                          sel ? Color(255, 255, 255, 255) : th::mix(g_T.textDim, g_T.textMain, h), AX::Center);
        }

        // ================= выдача =================
        R issue(620.f, 148.f, 460.f, 486.f);
        card(g, issue, 16.f, true);
        draw::text_px(g, L"Выдача значков", 13, true, R(issue.x + 24.f, issue.y + 14.f, 300.f, 20.f),
                      g_T.textMain);
        draw::text_px(g, L"ПОЛЬЗОВАТЕЛЬ", 8, true, R(issue.x + 24.f, issue.y + 40.f, 200.f, 12.f),
                      th::with_alpha(g_T.textDim, 200));

        for (int i = 0; i < 8 && g_admin_sel_off + i < (int)g_admin_users.size(); ++i) {
            const std::string& uname = g_admin_users[g_admin_sel_off + i];
            R row = spot_rect(SP_ADMIN_USER + i);
            bool sel = (W(uname) == g_admin_user);
            float h = hot(SP_ADMIN_USER + i);
            draw::fill_round(g, row, 8.f, sel ? th::with_alpha(g_T.accent, 55)
                                              : th::with_alpha(g_T.overlay, (int)(6 + 16 * h)));
            draw::stroke_round(g, row, 8.f, sel ? th::with_alpha(g_T.accent, 170)
                                                : th::with_alpha(g_T.border, (int)(50 + 50 * h)), 1.f);
            unsigned hsh = 2166136261u;
            for (char ch2 : uname) hsh = (hsh ^ (unsigned char)ch2) * 16777619u;
            draw::fill_round(g, R(row.x + 4.f, row.cy() - 9.f, 18.f, 18.f), 9.f,
                             kAvatarColors[hsh % AVATAR_COLOR_N]);
            draw::text_px(g, W(uname), 9, sel, R(row.x + 28.f, row.y, row.w - 70.f, row.h),
                          sel ? g_T.textMain : th::with_alpha(g_T.textMain, 210));
            int cnt = (i < (int)g_admin_user_counts.size()) ? g_admin_user_counts[i] : 0;
            draw::text_px(g, std::to_wstring(cnt), 8, false, R(row.right() - 34.f, row.y, 26.f, row.h),
                          th::with_alpha(g_T.textDim, 180), AX::Far);
        }
        if (g_admin_users.empty())
            draw::text_px(g, L"нет аккаунтов", 9, false, R(issue.x + 24.f, 186.f, 300.f, 18.f),
                          th::with_alpha(g_T.textDim, 150));

        draw::text_px(g, L"ВЫДАННЫЕ ЗНАЧКИ (клик — снять)", 8, true,
                      R(issue.x + 24.f, 358.f, 400.f, 12.f), th::with_alpha(g_T.textDim, 200));
        auto granted = badge_grant_rects(true);
        if (granted.empty())
            draw::text_px(g, L"пока ничего не выдано", 8, false,
                          R(issue.x + 24.f, 378.f, 380.f, 20.f), th::with_alpha(g_T.textDim, 140));
        const auto grantedIds = admin_granted_ids();
        for (size_t i = 0; i < granted.size() && i < grantedIds.size(); ++i) {
            Badges::Info bi;
            if (!Badges::find(grantedIds[i], bi)) continue;
            draw_badge_chip(g, granted[i], bi, hot(SP_ADMIN_GRANTED + (int)i), true);
        }

        draw::text_px(g, L"ВЫДАТЬ ЗНАЧОК (клик по чипу)", 8, true,
                      R(issue.x + 24.f, 448.f, 400.f, 12.f), th::with_alpha(g_T.textDim, 200));
        auto avail = badge_grant_rects(false, (size_t)g_admin_grant_off);
        const auto allBadges = Badges::every();
        for (size_t i = 0; i < avail.size() && g_admin_grant_off + i < allBadges.size(); ++i) {
            R chip = avail[i];
            const Badges::Info& bi = allBadges[g_admin_grant_off + i];
            bool have = std::find(g_admin_user_badges.begin(), g_admin_user_badges.end(), bi.id)
                        != g_admin_user_badges.end();
            float h = hot(SP_ADMIN_GRANT + (int)i);
            if (have) draw_badge_chip(g, chip, bi, h, bi.custom);
            else {
                draw::fill_round(g, chip, chip.h * 0.5f, th::with_alpha(g_T.overlay, (int)(8 + 18 * h)));
                draw::stroke_round(g, chip, chip.h * 0.5f,
                                   th::with_alpha(g_T.border, (int)(70 + 70 * h)), 1.f);
                float s2 = chip.h - 6.f;
                draw::badge(g, R(chip.x + 3.f, chip.cy() - s2 * 0.5f, s2, s2), bi.color, bi.shape,
                            bi.glyph.c_str(), 0.12f + 0.18f * h);
                draw::text_px(g, bi.label, 8, true,
                              R(chip.x + 3.f + s2 + 4.f, chip.y, chip.w - s2 - 20.f, chip.h),
                              th::mix(g_T.textDim, g_T.textMain, h));
                if (bi.custom)
                    draw::text_px(g, L"×", 10, true, R(chip.right() - 17.f, chip.y, 13.f, chip.h),
                                  th::with_alpha(g_T.danger, (int)(120 + 80 * h)), AX::Center);
            }
        }
        draw::text_px(g, L"× у своего значка — удалить значок из списка", 8, false,
                      R(issue.x + 24.f, 596.f, 400.f, 16.f), th::with_alpha(g_T.textDim, 130));
    }
}

// ============================== настройки ==============================

void draw_settings(Graphics& g) {
    draw::text_px(g, L"Темы оформления", 18, true, R(CX, 64.f, 400.f, 26.f), g_T.textMain);
    draw::text_px(g, L"палитра применяется сразу и сохраняется", 9, false,
                  R(CX, 90.f, 400.f, 16.f), th::with_alpha(g_T.textDim, 210));

    draw_custom_chip(g, spot_rect(SP_SET_THEME + th::THEME_CUSTOM), g_theme == th::THEME_CUSTOM,
                     hot(SP_SET_THEME + th::THEME_CUSTOM));
    ghost_button(g, spot_rect(SP_THEME_EDIT), L"Настроить", hot(SP_THEME_EDIT), icons::Id::Palette);

    for (int i = 0; i < th::BUILTIN_COUNT; ++i) {
        float h = hot(SP_SET_THEME + i);
        float appear = anim::ease_out_cubic(std::min(1.f, std::max(0.f, g_page * 1.4f - (float)i * 0.06f)));
        R c = spot_rect(SP_SET_THEME + i).offset(0.f, -h * 3.f + (1.f - appear) * 18.f);   // выезд плавнее и дальше
        bool sel = (g_theme == i);
        const th::Theme& t = th::base(i);
        card(g, c, 14.f, sel, 0.f);

        // превью-градиент
        R sw(c.x + 14.f, c.y + 14.f, 62.f, 62.f);
        draw::diag_grad(g, sw, 12.f, t.bgTop, t.bgBottom);
        draw::stroke_round(g, sw, 12.f, th::with_alpha(g_T.overlay, 26), 1.f);
        GraphicsState st = g.Save();
        GraphicsPath clip;
        draw::round_path(clip, sw, 12.f);
        g.SetClip(&clip);
        GraphicsPath orb;
        orb.AddEllipse(sw.right() - 30.f, sw.y - 14.f, 56.f, 56.f);
        PathGradientBrush ob(&orb);
        ob.SetCenterPoint(PointF(sw.right() - 6.f, sw.y + 14.f));
        ob.SetCenterColor(th::with_alpha(t.accent, 160));
        Color sc[1] = { th::with_alpha(t.accent, 0) };
        int n = 1;
        ob.SetSurroundColors(sc, &n);
        g.FillPath(&ob, &orb);
        SolidBrush dot(t.accent2);
        g.FillEllipse(&dot, sw.x + 12.f, sw.bottom() - 24.f, 12.f, 12.f);
        SolidBrush dot2(t.accent);
        g.FillEllipse(&dot2, sw.x + 28.f, sw.bottom() - 20.f, 8.f, 8.f);
        g.Restore(st);

        draw::text_px(g, t.name, 13, true, R(c.x + 88.f, c.y + 22.f, c.w - 130.f, 20.f), g_T.textMain);
        draw::text_px(g, t.hint, 9, false, R(c.x + 88.f, c.y + 44.f, c.w - 130.f, 16.f), g_T.textDim);

        if (sel) {
            R badge(c.right() - 30.f, c.y + 12.f, 18.f, 18.f);
            draw::fill_round(g, badge, 9.f, g_T.accent);
            icons::draw(g, icons::Id::Check, badge.inset(3.f), Color(255, 255, 255, 255), 2.f);
        }
    }

    // интерфейс
    R beh(CX, 302.f, 432.f, 334.f);
    card(g, beh, 16.f, false);
    section_title(g, R(beh.x + 22.f, beh.y + 14.f, beh.w - 44.f, 20.f), L"Интерфейс");

    struct Row { const wchar_t* title; const wchar_t* desc; bool* value; };
    Row rows[3] = {
        { L"Анимации", L"плавные переходы и свечение", &g_profile.enable_animations },
        { L"Онлайн-список", L"показывать участников", &g_profile.show_online_list },
        { L"Бейджи", L"значки в профиле", &g_profile.show_badges },
    };
    for (int i = 0; i < 3; ++i) {
        R sw = spot_rect(SP_SET_ROW + i);
        setting_row(g, R(beh.x + 22.f, sw.y - 4.f, beh.w - 44.f, 30.f), rows[i].title, rows[i].desc,
                    sw, g_sw[i], *rows[i].value, hot(SP_SET_ROW + i));
    }

    {
        // переключатель скорости: полный визуал / быстро / максимум
        static const wchar_t* kPerfNames[3] = { L"Полная", L"Быстро", L"Максимум" };
        R pb = spot_rect(SP_PERF);
        float ph = hot(SP_PERF);
        draw::fill_round(g, pb, 12.f, th::with_alpha(g_T.overlay, (int)(10 + 18 * ph)));
        draw::stroke_round(g, pb, 12.f, th::with_alpha(g_T.border, (int)(80 + 70 * ph)), 1.f);
        std::wstring label = std::wstring(L"Скорость: ") + kPerfNames[g_profile.perf_level % 3];
        draw::text_px(g, label.c_str(), 8, true, pb,
                      th::mix(th::with_alpha(g_T.textMain, 220), g_T.accent, ph), AX::Center);
    }
    draw::hairline(g, beh.x + 22.f, 466.f, beh.right() - 22.f, 466.f,
                   th::with_alpha(g_T.overlay, 16));
    draw::text_px(g, L"СТИЛЬ ИНТЕРФЕЙСА", 8, true, R(beh.x + 22.f, 476.f, 200.f, 12.f),
                  th::with_alpha(g_T.textDim, 190));
    {
        struct UIDef { const wchar_t* title; const wchar_t* opts[3]; int* val; };
        UIDef ui[4] = {
            { L"Скругления", { L"Острые", L"Обычные", L"Круглые" }, &g_ui_rad },
            { L"Стекло",     { L"Плотно", L"Обычно",  L"Прозрачно" }, &g_ui_glass },
            { L"Свечение",   { L"Тихо",   L"Норма",   L"Ярко" }, &g_ui_glow },
            { L"Заставка",   { L"Полная", L"Короткая", L"Выкл." }, &g_intro_mode },
        };
        for (int r = 0; r < 4; ++r) {
            float y = 496.f + r * 26.f;
            draw::text_px(g, ui[r].title, 8, true, R(beh.x + 22.f, y, 140.f, 20.f),
                          th::with_alpha(g_T.textMain, 220));
            for (int i = 0; i < 3; ++i) {
                R b = spot_rect(ui_seg_spot(r, i));
                bool sel = (*ui[r].val % 3) == i;
                float h = hot(ui_seg_spot(r, i));
                draw::fill_round(g, b, 7.f, sel ? th::with_alpha(g_T.accent, 70)
                                                : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
                draw::stroke_round(g, b, 7.f, sel ? th::with_alpha(g_T.accent, 190)
                                                  : th::with_alpha(g_T.border, (int)(60 + 50 * h)), 1.f);
                draw::text_px(g, ui[r].opts[i], 7, true, b,
                              sel ? Color(255, 255, 255, 255)
                                  : th::mix(g_T.textDim, g_T.textMain, h), AX::Center);
            }
        }
    }

    ghost_button(g, spot_rect(SP_SET_FOLDER), L"Папка данных", hot(SP_SET_FOLDER), icons::Id::Folder);
    ghost_button(g, spot_rect(SP_SET_RESET), L"Сброс профиля", hot(SP_SET_RESET), icons::Id::Refresh);
    primary_button(g, spot_rect(SP_GUI_OPEN), L"Кастом. GUI", hot(SP_GUI_OPEN), true, icons::Id::Sparkle);

    // инжектор
    R inj(648.f, 302.f, 432.f, 334.f);
    card(g, inj, 16.f, false);
    section_title(g, R(inj.x + 22.f, inj.y + 14.f, inj.w - 44.f, 20.f), L"Инжектор", L"режим загрузки");

    for (int i = 0; i < 2; ++i) {
        R b = spot_rect(SP_SET_MODE + i);
        bool sel = (i == 0 && g_mode == InjectMode::Auto) || (i == 1 && g_mode == InjectMode::ManualMap);
        float h = hot(SP_SET_MODE + i);
        draw::fill_round(g, b, 10.f, sel ? th::with_alpha(g_T.accent, 60)
                                         : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
        draw::stroke_round(g, b, 10.f, sel ? th::with_alpha(g_T.accent, 180)
                                           : th::with_alpha(g_T.border, (int)(70 + 60 * h)), 1.f);
        icons::draw(g, i == 0 ? icons::Id::Bolt : icons::Id::Cpu,
                    R(b.x + 12.f, b.cy() - 8.f, 16.f, 16.f),
                    sel ? Color(255, 255, 255, 255) : th::with_alpha(g_T.textDim, 200), 1.6f);
        draw::text_px(g, i == 0 ? L"Авто" : L"Manual map", 9, true, R(b.x + 34.f, b.y, b.w - 40.f, b.h),
                      sel ? Color(255, 255, 255, 255) : th::mix(g_T.textDim, g_T.textMain, h));
    }

    // как инжектить: DLL берётся из карточки чита в библиотеке
    draw::text_px(g, L"DLL чита", 8, true, R(inj.x + 24.f, 456.f, 90.f, 18.f),
                  th::with_alpha(g_T.textDim, 200));
    draw::text_px(g, L"берётся из карточки в библиотеке", 8, false,
                  R(inj.x + 24.f, 472.f, 200.f, 16.f), th::with_alpha(g_T.textDim, 150));
    ghost_button(g, spot_rect(SP_SET_TEST), L"Проверить", hot(SP_SET_TEST), icons::Id::Globe);

    bool running = g_cs2;
    R st(inj.x + 22.f, 492.f, inj.w - 44.f, 26.f);
    draw::fill_round(g, st, 8.f, th::with_alpha(running ? g_T.success : g_T.textDim, 20));
    SolidBrush dot(running ? g_T.success : th::with_alpha(g_T.textDim, 150));
    g.FillEllipse(&dot, st.x + 10.f, st.cy() - 3.f, 6.f, 6.f);
    draw::text_px(g, running ? L"CS2 запущена — можно инжектить" : L"CS2 не запущена", 9, false,
                  R(st.x + 24.f, st.y, st.w - 32.f, st.h),
                  running ? g_T.success : th::with_alpha(g_T.textDim, 210));

    primary_button(g, spot_rect(SP_SET_LAUNCH), g_busy.load() ? L"ИНЖЕКТИМ…" : L"ИНЖЕКТ В CS2",
                   hot(SP_SET_LAUNCH), !g_busy.load(), icons::Id::Bolt);

    draw::text_px(g, L"инжект выполняется в фоне, интерфейс не блокируется", 8, false,
                  R(inj.x + 22.f, 592.f, inj.w - 44.f, 16.f), th::with_alpha(g_T.textDim, 150));
    draw::text_px(g, L"Manual map тише, но чуть медленнее", 8, false,
                  R(inj.x + 22.f, 610.f, inj.w - 44.f, 16.f), th::with_alpha(g_T.textDim, 130));
}

// ============================== о лаунчере ==============================

void draw_about(Graphics& g) {
    R c(CX, 64.f, 880.f, 572.f);
    card(g, c, 20.f, true);

    R mark(c.x + 40.f, c.y + 40.f, 64.f, 64.f);
    GraphicsPath mp;
    draw::round_path(mp, mark, 18.f);
    LinearGradientBrush mb(PointF(mark.x, mark.y), PointF(mark.right(), mark.bottom()),
                           g_T.accent, g_T.accent2);
    g.FillPath(&mb, &mp);
    draw::glow(g, mark, 18.f, g_T.accent, 0.45f * g_T.glow / 100.f, 3);
    icons::draw(g, icons::Id::Bolt, mark.inset(15.f), Color(255, 255, 255, 255), 2.f, true);

    draw::text_px(g, L"The Wall Loader", 26, true, R(c.x + 124.f, c.y + 34.f, 400.f, 32.f), g_T.textMain);
    pill(g, R(c.x + 124.f, c.y + 76.f, 78.f, 20.f), L"v3.0.0", g_T.accent,
         th::with_alpha(g_T.accent, 36), 9, true);

    draw::text_px(g, L"Лаунчер с библиотекой читов, профилем и аккуратным инжектором.",
                  11, false, R(c.x + 40.f, c.y + 132.f, 700.f, 20.f), th::with_alpha(g_T.textDim, 230));

    struct Feature { const wchar_t* title; const wchar_t* desc; };
    Feature feats[6] = {
        { L"6 тем", L"плавная смена палитры" },
        { L"Анимации", L"переходы, свечение, ripple" },
        { L"Профиль", L"эффекты ника, рамки, бейджи" },
        { L"Инжектор", L"Auto / Manual map" },
        { L"Библиотека", L"поиск, избранное, скриншоты" },
        { L"Онлайн", L"кто в сети и что запустил" },
    };
    for (int i = 0; i < 6; ++i) {
        int col = i % 2, row = i / 2;
        R f(c.x + 40.f + col * 410.f, c.y + 180.f + row * 92.f, 390.f, 76.f);
        draw::fill_round(g, f, 14.f, th::with_alpha(g_T.overlay, 7));
        draw::stroke_round(g, f, 14.f, th::with_alpha(g_T.border, 45), 1.f);
        R ic(f.x + 14.f, f.y + 16.f, 28.f, 28.f);
        draw::fill_round(g, ic, 9.f, th::with_alpha(g_T.accent, 34));
        icons::draw(g, icons::Id::Check, ic.inset(8.f), g_T.accent, 2.f);
        draw::text_px(g, feats[i].title, 11, true, R(f.x + 54.f, f.y + 14.f, f.w - 68.f, 18.f), g_T.textMain);
        draw::text_px(g, feats[i].desc, 9, false, R(f.x + 54.f, f.y + 34.f, f.w - 68.f, 16.f),
                      th::with_alpha(g_T.textDim, 220));
    }

    ghost_button(g, spot_rect(SP_ABOUT_LINK + 0), L"Сервер проекта", hot(SP_ABOUT_LINK + 0), icons::Id::Globe);
    ghost_button(g, spot_rect(SP_ABOUT_LINK + 1), L"Папка данных", hot(SP_ABOUT_LINK + 1), icons::Id::Folder);

    float p = anim::breathe(g_time_anim * 1.2f);
    draw::text_px(g, L"аккаунты, библиотека и значки — на сервере проекта · " + (Api::base_url().empty() ? std::wstring(L"сервер не выбран") : Api::base_url()), 9, false,
                  R(c.x + 40.f, c.bottom() - 56.f, c.w - 80.f, 18.f),
                  th::with_alpha(g_T.textDim, (int)(150 + 70 * p)));
}

// ============================== логин ==============================

void draw_login(Graphics& g) {
    const float px = 370.f, py = 166.f, pw = 360.f;
    float panelH = g_reg ? 400.f : 368.f;

    // логотип над панелью
    float lp = anim::breathe(g_time_anim * 0.9f);
    R mark(VW * 0.5f - 26.f, 70.f, 52.f, 52.f);
    GraphicsPath mp;
    draw::round_path(mp, mark, 15.f);
    LinearGradientBrush mb(PointF(mark.x, mark.y), PointF(mark.right(), mark.bottom()),
                           g_T.accent, g_T.accent2);
    g.FillPath(&mb, &mp);
    draw::glow(g, mark, 15.f, g_T.accent, (0.35f + 0.3f * lp) * g_T.glow / 100.f, 3);
    icons::draw(g, icons::Id::Bolt, mark.inset(12.f), Color(255, 255, 255, 255), 2.f, true);
    draw::text_px(g, L"THE WALL", 14, true, R(VW * 0.5f - 70.f, 128.f, 140.f, 20.f),
                  g_T.textMain, AX::Center);
    draw::text_px(g, L"LOADER v3", 8, false, R(VW * 0.5f - 70.f, 146.f, 140.f, 14.f),
                  th::with_alpha(g_T.textDim, 200), AX::Center);

    // переключатель темы до входа
    R tb = spot_rect(SP_THEME_BTN);
    float tbh = hot(SP_THEME_BTN);
    draw::fill_round(g, tb, 12.f, th::with_alpha(g_T.overlay, (int)(10 + 20 * tbh)));
    draw::stroke_round(g, tb, 12.f, th::with_alpha(g_T.border, (int)(80 + 70 * tbh)), 1.f);
    icons::draw(g, icons::Id::Palette, tb.inset(12.f), g_T.accent, 1.7f);

    R panel(px, py, pw, panelH);
    card(g, panel, 20.f, true);
    draw::glow(g, panel, 20.f, g_T.accent, (0.18f + 0.08f * lp) * g_T.glow / 100.f, 3);

    draw::text_px(g, g_reg ? L"Регистрация" : L"С возвращением", 20, true,
                  R(px + 28.f, py + 22.f, pw - 56.f, 28.f), g_T.textMain);
    draw::text_px(g, g_reg ? L"создайте локальный аккаунт" : L"войдите, чтобы продолжить",
                  9, false, R(px + 28.f, py + 54.f, pw - 56.f, 16.f), th::with_alpha(g_T.textDim, 220));

    // поле: имя
    R f1 = spot_rect(SP_LIB_ROW + 0);
    draw::text_px(g, L"ИМЯ ПОЛЬЗОВАТЕЛЯ", 8, true, R(f1.x, f1.y - 16.f, 260.f, 14.f),
                  g_field == 0 ? g_T.accent : th::with_alpha(g_T.textDim, 200));
    input_box(g, f1, W(g_user), L"введите имя", g_field == 0, hot(SP_LIB_ROW + 0));

    if (g_reg) {
        R f0 = spot_rect(SP_LIB_ROW + 1);
        draw::text_px(g, L"EMAIL", 8, true, R(f0.x, f0.y - 16.f, 260.f, 14.f),
                      g_field == 2 ? g_T.accent : th::with_alpha(g_T.textDim, 200));
        input_box(g, f0, W(g_email), L"you@mail.ru", g_field == 2, hot(SP_LIB_ROW + 1));
    }

    R f2 = spot_rect(SP_LIB_ROW + 2);
    draw::text_px(g, L"ПАРОЛЬ", 8, true, R(f2.x, f2.y - 16.f, 260.f, 14.f),
                  g_field == 1 ? g_T.accent : th::with_alpha(g_T.textDim, 200));
    input_box(g, f2, g_pass.empty() ? L"" : masked(g_pass), L"минимум 4 символа",
              g_field == 1, hot(SP_LIB_ROW + 2));

    if (!g_reg) {
        // галочка «запомнить меня на 30 дней»
        R cb = spot_rect(SP_LIB_ROW + 5);
        float ch = hot(SP_LIB_ROW + 5);
        R box(cb.x, cb.y + 3.f, 16.f, 16.f);
        draw::fill_round(g, box, 5.f, g_remember ? th::with_alpha(g_T.accent, 235)
                                                 : th::with_alpha(g_T.overlay, (int)(20 + 25 * ch)));
        draw::stroke_round(g, box, 5.f, th::with_alpha(g_T.border, (int)(110 + 80 * ch)), 1.f);
        if (g_remember) icons::draw(g, icons::Id::Check, box.inset(2.f), Color(255, 255, 255, 255), 1.8f);
        draw::text_px(g, L"Запомнить меня на 30 дней", 9, false,
                      R(cb.x + 26.f, cb.y + 3.f, cb.w - 26.f, 16.f),
                      th::mix(th::with_alpha(g_T.textDim, 230), g_T.textMain, ch));
    }

    R btn = spot_rect(SP_LIB_ROW + 3);
    primary_button(g, btn, g_reg ? L"ЗАРЕГИСТРИРОВАТЬСЯ" : L"ВОЙТИ", hot(SP_LIB_ROW + 3), true,
                   g_reg ? icons::Id::Plus : icons::Id::Play);

    R link = spot_rect(SP_LIB_ROW + 4);
    float lh = hot(SP_LIB_ROW + 4);
    draw::text_px(g, g_reg ? L"Уже есть аккаунт? Войти" : L"Нет аккаунта? Создать",
                  9, false, link, th::mix(th::with_alpha(g_T.textDim, 230), g_T.accent, lh),
                  AX::Center);

    draw::text_px(g, L"Enter — войти · Tab — сменить поле · Ctrl+V — вставить",
                  8, false, R(px, panel.bottom() + 14.f, pw, 16.f),
                  th::with_alpha(g_T.textDim, 130), AX::Center);

}

// ============================== тост и поповер ==============================

void draw_toast(Graphics& g) {
    if (g_toast_t < 0.f || g_toast.empty()) return;
    float t = g_toast_t;
    float a = 1.f;
    if (t < 0.18f) a = t / 0.18f;
    else if (t > 2.9f) a = std::max(0.f, 1.f - (t - 2.9f) / 0.45f);
    if (a <= 0.01f) {
        if (t > 3.5f) { g_toast_t = -1.f; g_toast.clear(); }
        return;
    }
    float slide = (1.f - anim::ease_out_cubic(std::min(1.f, t / 0.25f))) * 14.f;

    Font* f = draw::font(10, true);
    float tw = draw::measure(g, g_toast.c_str(), f);
    float w = std::min(tw + 78.f, (float)VW - 80.f);
    float pop = anim::ease_out_cubic(std::min(1.f, t / 0.22f));
    float ww = w * (0.94f + 0.06f * pop);
    R r(VW * 0.5f - ww * 0.5f, (float)VH - 44.f + slide, ww, 34.f * (0.92f + 0.08f * pop));
    Color accent = g_toast_ok ? g_T.success : g_T.danger;

    draw::shadow(g, r, r.h * 0.5f, 4.f, 10.f, 90);
    draw::fill_round(g, r, r.h * 0.5f, th::with_alpha(th::tone(g_T.panel, -0.25f), (int)(240 * a)));
    draw::stroke_round(g, r, r.h * 0.5f, th::with_alpha(accent, (int)(160 * a)), 1.f);
    R ic(r.x + 12.f, r.cy() - 9.f, 18.f, 18.f);
    draw::fill_round(g, ic, 9.f, th::with_alpha(accent, (int)(60 * a)));
    icons::draw(g, g_toast_ok ? icons::Id::Check : icons::Id::Info, ic.inset(4.f),
                th::with_alpha(accent, (int)(255 * a)), 1.8f);
    draw::text(g, g_toast, f, R(r.x + 38.f, r.y, r.w - 50.f, r.h),
               th::with_alpha(g_T.textMain, (int)(255 * a)), AX::Near, AY::Center);
}

// ============================== заставка при запуске ==============================
// ~5 секунд: свет, логотип, «сборка» названия по буквам, кольцо прогресса,
// бегущий блик по полосе и смена статусов. Любой клик/клавиша — пропуск.
// заставка рисуется всегда непрозрачно и без блюра — свои настройки прозрачности не трогают её
struct OpacityGuard {
    float op;
    bool bl;
    OpacityGuard() : op(draw::ui_opacity()), bl(draw::blur_all_on()) {
        draw::ui_opacity() = 1.f;
        draw::blur_all_on() = false;
    }
    ~OpacityGuard() {
        draw::ui_opacity() = op;
        draw::blur_all_on() = bl;
    }
};

// сколько заставка сейчас закрывает экран: 1 — полностью, 0 — ушла
float intro_alpha_now() {
    const float T = g_intro_t * (5.2f / g_intro_len);
    float in = std::min(1.f, T / 0.5f);
    float out = (T > 4.2f) ? std::min(1.f, (T - 4.2f) / 1.0f) : 0.f;
    return anim::ease_out_cubic(in) * (1.f - anim::ease_in_out_cubic(out));
}

void draw_intro(Graphics& g) {
    const float T = g_intro_t * (5.2f / g_intro_len);   // таймлайн растянут на выбранную длину
    // плавное появление и уход
    float in = std::min(1.f, T / 0.5f);
    float out = (T > 4.2f) ? std::min(1.f, (T - 4.2f) / 1.0f) : 0.f;
    float a = anim::ease_out_cubic(in) * (1.f - anim::ease_in_out_cubic(out));
    if (a <= 0.004f) return;
    OpacityGuard og;

    const float cx = VW * 0.5f, cy = VH * 0.44f;

    // затемнение: при полной заставке фон уже залит сплошным цветом в draw_frame,
    // второй полноэкранный слой не нужен — только при переходе
    if (a < 0.97f) {
        SolidBrush dim(Color((BYTE)(232 * a), 6, 9, 16));
        g.FillRectangle(&dim, 0.f, 0.f, (REAL)VW, (REAL)VH);
    }

    // ---------- стена из кирпичей: выстраивается по ходу загрузки ----------
    // кирпичи падают снизу вверх и «садятся» с отскоком; заполнение = прогресс
    const int COLS = 8, ROWS = 5;
    const float BW = 56.f, BH = 22.f, GAP = 4.f;
    const float WW = COLS * BW + (COLS - 1) * GAP;
    const float WH = ROWS * BH + (ROWS - 1) * GAP;
    const float wx = cx - WW * 0.5f, wy = cy - WH * 0.5f - 34.f;

    // подсветка стены по контуру (один слой)
    if (T > 0.3f) {
        R wall(wx - 10.f, wy - 10.f, WW + 20.f, WH + 20.f);
        draw::glow(g, wall, 14.f, g_T.accent, 0.5f * a, 2);
    }

    // момент, когда стена будет «заполнена»: блик пробегает слева направо
    const float sweepT = T - 3.4f;
    const float sweepX = wx - 80.f + std::max(0.f, sweepT) * 360.f;

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            // порядок: снизу вверх, слева направо, с небольшим разбросом
            const int order = (ROWS - 1 - r) * COLS + c;
            const float jitter = 0.07f * (float)((r * 7 + c * 3) % 5) / 4.f;
            const float st = 0.45f + order * 0.075f + jitter;
            const float k = std::min(1.f, std::max(0.f, (T - st) / 0.55f));
            if (k <= 0.f) continue;
            const float e = anim::ease_out_cubic(k);
            // отскок: падает сверху, садится с небольшим проседанием
            const float drop = (1.f - e) * -120.f;          // падает сверху
            const float bx = wx + c * (BW + GAP);
            const float by = wy + r * (BH + GAP) + drop;
            const R b(bx, by, BW, BH);
            const float hue = (float)((r + c) % 3) / 2.f;
            draw::fill_round(g, b, 4.f,
                             th::with_alpha(th::mix(g_T.accent, g_T.accent2, hue), (int)(255 * a * e)));
            // светлая кромка сверху — кирпич выглядит объёмным
            draw::fill_round(g, R(bx + 4.f, by + 3.f, BW - 8.f, 3.f), 1.5f,
                             th::with_alpha(Color(255, 255, 255, 255), (int)(70 * a * e)));
            // блик, когда стена собрана
            if (sweepT > 0.f) {
                float d = std::fabs((bx + BW * 0.5f) - sweepX);
                float s = std::max(0.f, 1.f - d / 90.f);
                if (s > 0.f)
                    draw::fill_round(g, b, 4.f, th::with_alpha(Color(255, 255, 255, 255), (int)(110 * s * a)));
            }
        }
    }

    // иконка над стеной: появляется первой
    {
        float pop = anim::ease_out_cubic(std::min(1.f, T / 0.6f));
        float side = 46.f * (0.75f + 0.25f * pop);
        R box(cx - side * 0.5f, wy - 56.f - (1.f - pop) * 10.f, side, side);
        draw::diag_grad(g, box, 14.f, th::with_alpha(g_T.accent, (int)(255 * a * pop)),
                        th::with_alpha(g_T.accent2, (int)(255 * a * pop)));
        icons::draw(g, icons::Id::Bolt, box.inset(side * 0.28f),
                    th::with_alpha(Color(255, 255, 255, 255), (int)(250 * a * pop)), 2.2f, true);
    }

    // искры: лёгкие, без свечения
    for (int i = 0; i < 18; ++i) {
        float ph = (float)i * 0.9f;
        float t = std::fmod(T * 0.18f + ph, 1.f);
        float x = cx + std::sin(ph * 5.3f + g_time * 0.4f) * (200.f + (float)(i % 4) * 50.f);
        float y = VH * 0.92f - t * VH * 0.85f;
        float s = 1.2f + (float)(i % 3);
        SolidBrush b(th::with_alpha(th::mix(g_T.accent, g_T.accent2, (float)(i % 4) / 3.f),
                                    (int)(120 * a * (1.f - t))));
        g.FillEllipse(&b, x, y, s, s);
    }

    // название: буквы прилетают по очереди под стеной
    {
        const wchar_t* title = L"THE WALL";
        float baseY = wy + WH + 34.f;
        float charW = 30.f;
        float totalW = (float)wcslen(title) * charW;
        float x0 = cx - totalW * 0.5f;
        for (size_t i = 0; i < wcslen(title); ++i) {
            if (title[i] == L' ') continue;
            float st = 1.2f + (float)i * 0.08f;
            float k = anim::ease_out_cubic(std::min(1.f, std::max(0.f, (T - st) / 0.5f)));
            if (k <= 0.f) continue;
            wchar_t one[2] = { title[i], 0 };
            float y = baseY + (1.f - k) * 20.f;
            draw::text_px(g, one, 30, true, R(x0 + (float)i * charW, y - 18.f, charW, 40.f),
                          th::with_alpha(g_T.textMain, (int)(255 * a * k)), AX::Center);
        }
        float subK = anim::ease_out_cubic(std::min(1.f, std::max(0.f, (T - 2.0f) / 0.6f)));
        if (subK > 0.f) {
            draw::text_px(g, L"LOADER v4.1", 10, true, R(cx - 120.f, baseY + 24.f, 240.f, 18.f),
                          th::with_alpha(g_T.textDim, (int)(210 * a * subK)), AX::Center);
        }
    }

    // полоса прогресса: тонкая, с бегущим бликом
    {
        float k = anim::ease_in_out_cubic(std::min(1.f, T / 4.6f));
        R bar(cx - 160.f, cy + 172.f, 320.f, 6.f);
        draw::fill_round(g, bar, 3.f, th::with_alpha(Color(255, 255, 255, 255), (int)(26 * a)));
        if (k > 0.002f) {
            R fill(bar.x, bar.y, bar.w * k, bar.h);
            LinearGradientBrush fb(PointF(fill.x, fill.y), PointF(fill.x + fill.w, fill.bottom()),
                                   th::with_alpha(g_T.accent, (int)(255 * a)),
                                   th::with_alpha(g_T.accent2, (int)(255 * a)));
            g.FillRectangle(&fb, fill.x, fill.y, fill.w, fill.h);
        }
        int pct = (int)(k * 100.f + 0.5f);
        draw::text_px(g, std::to_wstring(pct) + L"%", 8, true, R(bar.right() + 12.f, bar.y - 7.f, 60.f, 20.f),
                      th::with_alpha(g_T.textMain, (int)(190 * a)));
        const wchar_t* steps[9] = { L"проверяем окружение", L"загружаем темы",
                                    L"собираем летнюю сцену", L"собираем зимнюю сцену",
                                    L"собираем осеннюю сцену", L"собираем библиотеку",
                                    L"подключаемся к серверу", L"готовим интерфейс",
                                    L"почти готово" };
        int idx = (int)(k * 8.999f);
        if (idx < 0) idx = 0;
        if (idx > 8) idx = 8;
        float local = k * 8.999f - (float)idx;
        float fadeIn = std::min(1.f, local * 6.f);
        draw::text_px(g, steps[idx], 9, false, R(cx - 160.f, bar.y + 14.f, 320.f, 18.f),
                      th::with_alpha(g_T.textDim, (int)(200 * a * fadeIn)), AX::Near);
    }

    // бегущая строка «технических» слов
    {
        const wchar_t* ticker = L"GDI+  ·  ТЕМЫ  ·  СЦЕНЫ  ·  БИБЛИОТЕКА  ·  ПРОФИЛЬ  ·  "
                                L"СЕРВЕР  ·  АНИМАЦИИ  ·  ЗВУК  ·  THE WALL LOADER  ·  ";
        std::wstring line(ticker);
        for (int i = 0; i < 3; ++i) line += ticker;
        float span = 118.f;
        R box2(0.f, VH - 92.f, (float)VW, 16.f);
        GraphicsState st2 = g.Save();
        g.SetClip(RectF(0.f, box2.y - 2.f, (REAL)VW, 20.f));
        float off = -std::fmod(g_time * 62.f, span);
        draw::text_px(g, line, 8, true, R(off, box2.y, 4200.f, 16.f),
                      th::with_alpha(g_T.textDim, (int)(70 * a)));
        g.Restore(st2);
    }

    // подсказка про пропуск
    float hintK = anim::ease_out_cubic(std::min(1.f, std::max(0.f, (T - 1.0f) / 0.8f)));
    if (hintK > 0.f) {
        float pulse = 0.5f + 0.5f * std::sin(g_time * 2.2f);
        draw::text_px(g, L"клик или любая клавиша — пропустить", 8, false,
                      R(cx - 200.f, VH - 54.f, 400.f, 16.f),
                      th::with_alpha(g_T.textDim, (int)((120 + 70 * pulse) * a * hintK)), AX::Center);
    }
}

// ============================== редактор «Своей» темы ==============================
// Полная настройка всех 15 ролей: фон, панели, границы, текст, текст на кнопках,
// кнопки-призраки, статусы. Роль выбирается слева, цвет крутится в квадрате насыщенности,
// на полосе тона, RGB-ползунками или берётся из 12 готовых. Всё применяется сразу.

const Color kEdPalette[12] = {
    th::rgb(255, 255, 255), th::rgb(10, 10, 14),   th::rgb(246, 132, 62), th::rgb(238, 140, 22),
    th::rgb(226, 42, 54),   th::rgb(240, 96, 160), th::rgb(186, 82, 255), th::rgb(126, 174, 255),
    th::rgb(0, 178, 196),   th::rgb(72, 216, 128), th::rgb(255, 208, 96), th::rgb(26, 42, 68),
};
const wchar_t* kEdPatterns[7] = { L"Точки", L"Лучи", L"Снег", L"Листья", L"Неон", L"Искры", L"Дождь" };
const wchar_t* kEdGlowNames[3] = { L"Тихо", L"Норма", L"Ярко" };
const int kEdGlowVal[3] = { 40, 90, 140 };
const wchar_t* kFeGroups[5] = { L"АКЦЕНТЫ", L"ФОН", L"ПАНЕЛИ", L"ТЕКСТ", L"СТАТУСЫ" };

bool same_rgb(Color a, Color b) {
    return a.GetR() == b.GetR() && a.GetG() == b.GetG() && a.GetB() == b.GetB();
}

int   g_fe_role = 0;                              // выбранная роль (индекс в th::roles())
float g_fe_h = 0.f, g_fe_s = 0.f, g_fe_v = 0.f;   // HSV выбранного цвета (оттенок не прыгает)
int   g_fe_drag = 0;                              // 0 нет, 1 квадрат, 2 полоса тона, 3..5 RGB

Color fe_al(Color c, float k) { return th::with_alpha(c, (int)(255.f * k)); }
float fe_clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

R fe_card() { return R(24.f, 58.f, 1052.f, 630.f); }
R fe_sv() { R c = fe_card(); return R(c.x + 290.f, c.y + 100.f, 260.f, 200.f); }
R fe_hue() { R c = fe_card(); return R(c.x + 562.f, c.y + 100.f, 18.f, 200.f); }
R fe_rgb(int i) { R c = fe_card(); return R(c.x + 316.f, c.y + 318.f + i * 26.f, 226.f, 18.f); }

// y строки роли в левом списке: учитываются заголовки групп (по 20 px) и строки (по 24 px)
float fe_row_y(int i) {
    const auto& roles = th::roles();
    float y = fe_card().y + 76.f;
    for (int k = 0; k <= i; ++k) {
        if (k == 0 || roles[k].grp != roles[k - 1].grp) y += 20.f;
        if (k < i) y += 24.f;
    }
    return y;
}

Color& fe_cur() { return g_ed_cfg.*(th::roles()[g_fe_role].field); }

std::wstring fe_hex(Color c) {
    static const wchar_t* hx = L"0123456789ABCDEF";
    std::wstring s = L"#";
    int v[3] = { c.GetR(), c.GetG(), c.GetB() };
    for (int i = 0; i < 3; ++i) {
        s += hx[(v[i] >> 4) & 15];
        s += hx[v[i] & 15];
    }
    return s;
}

void fe_sync_hsv() { th::to_hsv(fe_cur(), g_fe_h, g_fe_s, g_fe_v); }

// правка применяется сразу; rebuild — пересобрать фон (дорого, поэтому не на каждом движении мыши)
void fe_apply(bool rebuild) {
    th::custom_cfg() = g_ed_cfg;
    th::refresh_custom();
    g_theme = th::THEME_CUSTOM;
    g_prev_theme = g_theme;
    g_theme_blend = 1.f;
    g_T = th::base(g_theme);
    if (rebuild) g_bg_theme_built = -1;
}

void fe_commit(Color c, bool rebuild) {
    fe_cur() = c;
    fe_apply(rebuild);
}

void fe_pick_sv(float x, float y) {
    R sv = fe_sv();
    g_fe_s = fe_clamp01((x - sv.x) / sv.w);
    g_fe_v = fe_clamp01(1.f - (y - sv.y) / sv.h);
    fe_commit(th::hsv(g_fe_h, g_fe_s, g_fe_v), false);
}

void fe_pick_hue(float y) {
    R hb = fe_hue();
    g_fe_h = fe_clamp01((y - hb.y) / hb.h) * 0.9999f;
    fe_commit(th::hsv(g_fe_h, g_fe_s, g_fe_v), false);
}

void fe_pick_rgb(int i, float x) {
    R b = fe_rgb(i);
    int v = (int)(fe_clamp01((x - b.x) / b.w) * 255.f + 0.5f);
    Color c = fe_cur();
    int r = c.GetR(), gg = c.GetG(), bb = c.GetB();
    if (i == 0) r = v;
    else if (i == 1) gg = v;
    else bb = v;
    Color nc = th::rgb(r, gg, bb);
    float h2 = 0.f, s2 = 0.f, v2 = 0.f;
    th::to_hsv(nc, h2, s2, v2);
    if (s2 > 0.001f) g_fe_h = h2;
    g_fe_s = s2;
    g_fe_v = v2;
    fe_commit(nc, false);
}

void fe_drag_move(float x, float y) {
    if (g_fe_drag == 1) fe_pick_sv(x, y);
    else if (g_fe_drag == 2) fe_pick_hue(y);
    else if (g_fe_drag >= 3) fe_pick_rgb(g_fe_drag - 3, x);
}

// конец перетаскивания: теперь можно пересобрать фон
void fe_drag_end() {
    g_fe_drag = 0;
    fe_apply(true);
}

// переключатель светлая/тёмная: меняет подложку, цвет текста и производные
void fe_set_light(bool l) {
    g_ed_cfg.light = l;
    g_ed_cfg.overlay = l ? th::rgb(0, 0, 0) : th::rgb(255, 255, 255);
    g_ed_cfg.textMain = l ? th::rgb(28, 22, 22) : th::rgb(240, 242, 246);
    g_ed_cfg.textDim = th::mix(g_ed_cfg.textMain, g_ed_cfg.panel, 0.45f);
    g_ed_cfg.ghostText = th::mix(g_ed_cfg.textMain, g_ed_cfg.overlay, 0.22f);
    g_ed_cfg.panelHi = th::tone(g_ed_cfg.panel, l ? -0.03f : 0.06f);
    g_ed_cfg.success = l ? th::rgb(28, 158, 84) : th::rgb(74, 222, 128);
    g_ed_cfg.danger = l ? th::rgb(214, 68, 60) : th::rgb(255, 96, 96);
}

th::CustomCfg fe_random_cfg() {
    static std::mt19937 rng((unsigned)GetTickCount());
    std::uniform_real_distribution<float> U(0.f, 1.f);
    const float hue = U(rng);
    const bool light = U(rng) < 0.3f;
    th::CustomCfg c = th::from_basics(
        th::hsv(hue, 0.70f, 1.f),
        th::hsv(std::fmod(hue + 0.30f, 1.f), 0.55f, 0.95f),
        th::hsv(hue, 0.45f, light ? 0.98f : 0.07f),
        th::hsv(hue, 0.45f, light ? 0.92f : 0.13f),
        th::hsv(hue, 0.35f, light ? 0.96f : 0.16f),
        light);
    c.pattern = (int)(U(rng) * 7.f) % 7;
    c.glow = 90;
    return c;
}

void open_editor() {
    g_theme_popup = false;
    g_ed_prev_theme = g_theme;
    g_ed_orig = th::custom_cfg();
    g_ed_cfg = th::custom_cfg();
    g_fe_drag = 0;
    g_fe_role = 0;
    fe_sync_hsv();
    g_editor = true;
    sfx::click();
}

// keep=true — сохранить на диск; false — вернуть всё как было
void close_editor(bool keep) {
    if (!g_editor) return;
    g_editor = false;
    g_fe_drag = 0;
    if (keep) {
        th::custom_cfg() = g_ed_cfg;
        th::refresh_custom();
        save_custom();
        g_theme = th::THEME_CUSTOM;
        save_theme();
        g_prev_theme = g_theme;
        g_theme_blend = 1.f;
        g_T = th::base(g_theme);
        g_bg_theme_built = -1;
        toast(L"своя тема сохранена");
    } else {
        th::custom_cfg() = g_ed_orig;
        th::refresh_custom();
        g_theme = g_ed_prev_theme;
        g_prev_theme = g_theme;
        g_theme_blend = 1.f;
        g_T = th::base(g_theme);
        g_bg_theme_built = -1;
    }
}

// чип «Своя тема» в настройках и попапе
void draw_custom_chip(Graphics& g, R c, bool sel, float h) {
    const th::Theme& t = th::base(th::THEME_CUSTOM);
    draw::fill_round(g, c, c.h * 0.5f, sel ? th::with_alpha(g_T.accent, 70)
                                           : th::with_alpha(g_T.overlay, (int)(8 + 16 * h)));
    draw::stroke_round(g, c, c.h * 0.5f, sel ? th::with_alpha(g_T.accent, 200)
                                             : th::with_alpha(g_T.border, (int)(80 + 60 * h)), 1.f);
    R sw(c.x + 6.f, c.y + 5.f, 20.f, 20.f);
    draw::diag_grad(g, sw, 10.f, t.bgTop, t.bgBottom);
    draw::fill_round(g, R(sw.x + 2.f, sw.y + 2.f, 9.f, 9.f), 4.5f, t.accent);
    draw::fill_round(g, R(sw.x + 10.f, sw.y + 10.f, 8.f, 8.f), 4.f, t.accent2);
    draw::text_px(g, L"Своя тема", 9, true, R(c.x + 32.f, c.y, c.w - 36.f, c.h),
                  sel ? g_T.textMain : th::mix(g_T.textDim, g_T.textMain, h));
}

void ed_chip(Graphics& g, R b, const wchar_t* text, bool sel, float h, float a) {
    draw::fill_round(g, b, b.h * 0.5f, sel ? th::with_alpha(g_T.accent, (int)(70 * a))
                                           : th::with_alpha(g_T.overlay, (int)((8 + 16 * h) * a)));
    draw::stroke_round(g, b, b.h * 0.5f, sel ? th::with_alpha(g_T.accent, (int)(200 * a))
                                             : th::with_alpha(g_T.border, (int)((70 + 50 * h) * a)), 1.f);
    draw::text_px(g, text, 8, true, b,
                  sel ? th::with_alpha(g_T.textMain, (int)(255 * a))
                      : th::with_alpha(th::mix(g_T.textDim, g_T.textMain, h), (int)(255 * a)),
                  AX::Center);
}

void layout_editor() {
    const R c = fe_card();
    const int n = (int)th::roles().size();
    for (int i = 0; i < n; ++i) set_spot(SP_FE_ROLE + i, R(c.x + 20.f, fe_row_y(i), 250.f, 22.f));
    set_spot(SP_FE_SV, fe_sv());
    set_spot(SP_FE_HUE, fe_hue());
    for (int i = 0; i < 3; ++i) set_spot(SP_FE_RGB + i, fe_rgb(i));
    for (int k = 0; k < 12; ++k)
        set_spot(SP_FE_PAL + k, R(c.x + 290.f + (k % 6) * 50.f, c.y + 436.f + (k / 6) * 36.f, 44.f, 28.f));
    for (int i = 0; i < 2; ++i) set_spot(SP_FE_LIGHT + i, R(c.x + 640.f + i * 196.f, c.y + 346.f, 190.f, 26.f));
    for (int i = 0; i < 7; ++i) set_spot(SP_FE_PAT + i, R(c.x + 640.f + i * 56.f, c.y + 384.f, 52.f, 24.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_FE_GLOW + i, R(c.x + 640.f + i * 130.f, c.y + 436.f, 124.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_FE_PRESET + i, R(c.x + 640.f + i * 130.f, c.y + 488.f, 124.f, 26.f));
    set_spot(SP_FE_RESETROLE, R(c.x + 640.f, c.y + 530.f, 200.f, 30.f));
    set_spot(SP_FE_RESETALL, R(c.x + 20.f, c.bottom() - 50.f, 170.f, 34.f));
    set_spot(SP_FE_CANCEL, R(c.right() - 236.f, c.bottom() - 50.f, 110.f, 34.f));
    set_spot(SP_FE_DONE, R(c.right() - 116.f, c.bottom() - 50.f, 96.f, 34.f));
}

void fe_draw_sv(Graphics& g, float a) {
    R sv = fe_sv();
    LinearGradientBrush bh(PointF(sv.x, sv.y), PointF(sv.x + sv.w, sv.y),
                           Color(255, 255, 255, 255), th::hsv(g_fe_h, 1.f, 1.f));
    g.FillRectangle(&bh, RectF(sv.x, sv.y, sv.w, sv.h));
    LinearGradientBrush bv(PointF(sv.x, sv.y), PointF(sv.x, sv.y + sv.h),
                           Color(0, 0, 0, 0), Color(255, 0, 0, 0));
    g.FillRectangle(&bv, RectF(sv.x, sv.y, sv.w, sv.h));
    draw::stroke_round(g, sv, 8.f, fe_al(g_T.overlay, 0.35f * a), 1.f);
    const float mx = sv.x + g_fe_s * sv.w, my = sv.y + (1.f - g_fe_v) * sv.h;
    Pen dark(Color(170, 0, 0, 0), 1.f);
    g.DrawEllipse(&dark, mx - 7.5f, my - 7.5f, 15.f, 15.f);
    Pen ring(Color(255, 255, 255, 255), 2.f);
    g.DrawEllipse(&ring, mx - 6.f, my - 6.f, 12.f, 12.f);
}

void fe_draw_hue(Graphics& g, float a) {
    R hb = fe_hue();
    const int N = 36;
    for (int k = 0; k < N; ++k) {
        SolidBrush br(fe_al(th::hsv((float)k / N, 1.f, 1.f), a));
        g.FillRectangle(&br, hb.x, hb.y + hb.h * k / N, hb.w, hb.h / N + 1.f);
    }
    draw::stroke_round(g, hb, 6.f, fe_al(g_T.overlay, 0.35f * a), 1.f);
    const float my = hb.y + g_fe_h * hb.h;
    draw::fill_round(g, R(hb.x - 3.f, my - 3.f, hb.w + 6.f, 6.f), 3.f, fe_al(th::rgb(255, 255, 255), a));
    draw::stroke_round(g, R(hb.x - 3.f, my - 3.f, hb.w + 6.f, 6.f), 3.f, fe_al(th::rgb(0, 0, 0), 0.5f * a), 1.f);
}

void fe_draw_rgb(Graphics& g, float a) {
    const Color cur = fe_cur();
    const int vals[3] = { cur.GetR(), cur.GetG(), cur.GetB() };
    const wchar_t* names[3] = { L"R", L"G", L"B" };
    for (int i = 0; i < 3; ++i) {
        R b = fe_rgb(i);
        Color lo = th::rgb(i == 0 ? 0 : vals[0], i == 1 ? 0 : vals[1], i == 2 ? 0 : vals[2]);
        Color hi = th::rgb(i == 0 ? 255 : vals[0], i == 1 ? 255 : vals[1], i == 2 ? 255 : vals[2]);
        LinearGradientBrush br(PointF(b.x, b.y), PointF(b.x + b.w, b.y), lo, hi);
        g.FillRectangle(&br, RectF(b.x, b.y, b.w, b.h));
        draw::stroke_round(g, b, 5.f, fe_al(g_T.overlay, 0.3f * a), 1.f);
        const float mx = b.x + b.w * vals[i] / 255.f;
        draw::fill_round(g, R(mx - 3.f, b.y - 3.f, 6.f, b.h + 6.f), 3.f, fe_al(th::rgb(255, 255, 255), a));
        draw::stroke_round(g, R(mx - 3.f, b.y - 3.f, 6.f, b.h + 6.f), 3.f, fe_al(th::rgb(0, 0, 0), 0.5f * a), 1.f);
        draw::text_px(g, names[i], 9, true, R(b.x - 22.f, b.y, 18.f, b.h), fe_al(g_T.textDim, a));
        draw::text_px(g, std::to_wstring(vals[i]), 9, true, R(b.right() + 8.f, b.y, 50.f, b.h), fe_al(g_T.textMain, a));
    }
}

// мини-приложение: живой пример, как выглядят роли вместе
void fe_draw_preview(Graphics& g, float a) {
    const R c = fe_card();
    const th::Theme pt = th::derive_custom(g_ed_cfg);
    const R pv(c.x + 640.f, c.y + 74.f, 390.f, 220.f);
    draw::vgrad(g, pv, 14.f, fe_al(pt.bgTop, a), fe_al(pt.bgBottom, a));
    draw::glow(g, R(pv.right() - 120.f, pv.y + 60.f, 110.f, 110.f), 50.f, pt.accent, 0.6f * a, 2);
    draw::stroke_round(g, pv, 14.f, fe_al(pt.overlay, 0.12f * a), 1.f);

    const R hb(pv.x + 10.f, pv.y + 10.f, pv.w - 20.f, 26.f);
    draw::fill_round(g, hb, 8.f, fe_al(pt.panel, 0.9f * a));
    draw::fill_round(g, R(hb.x + 10.f, hb.cy() - 4.f, 8.f, 8.f), 4.f, fe_al(pt.accent, a));
    draw::text_px(g, L"THE WALL", 9, true, R(hb.x + 24.f, hb.y, 120.f, hb.h), fe_al(pt.textMain, a));

    const R sb(pv.x + 10.f, pv.y + 44.f, 84.f, pv.h - 54.f);
    draw::fill_round(g, sb, 10.f, fe_al(pt.panel, 0.8f * a));
    const wchar_t* items[4] = { L"Главная", L"Библиотека", L"Профиль", L"Настройки" };
    for (int i = 0; i < 4; ++i) {
        R it(sb.x + 8.f, sb.y + 10.f + i * 32.f, sb.w - 16.f, 24.f);
        draw::fill_round(g, it, 8.f, i == 0 ? fe_al(pt.accent, 0.45f * a) : fe_al(pt.overlay, 0.07f * a));
        draw::text_px(g, items[i], 8, true, R(it.x + 8.f, it.y, it.w - 10.f, it.h),
                      i == 0 ? fe_al(pt.btnText, a) : fe_al(pt.textDim, a));
    }

    const R pc(pv.x + 104.f, pv.y + 44.f, pv.w - 114.f, 118.f);
    draw::fill_round(g, pc, 12.f, fe_al(pt.panel, 0.95f * a));
    draw::stroke_round(g, pc, 12.f, fe_al(pt.border, 0.6f * a), 1.f);
    draw::text_px(g, L"Пример панели", 10, true, R(pc.x + 12.f, pc.y + 10.f, pc.w - 24.f, 18.f), fe_al(pt.textMain, a));
    draw::text_px(g, L"так выглядят карточки", 8, false, R(pc.x + 12.f, pc.y + 30.f, pc.w - 24.f, 14.f), fe_al(pt.textDim, a));
    const R btn(pc.x + 12.f, pc.y + 56.f, 96.f, 26.f);
    draw::diag_grad(g, btn, 10.f, fe_al(pt.accent, a), fe_al(pt.accent2, a));
    draw::text_px(g, L"КНОПКА", 8, true, btn, fe_al(pt.btnText, a), AX::Center);
    const R ghost(pc.x + 116.f, pc.y + 56.f, 84.f, 26.f);
    draw::fill_round(g, ghost, 10.f, fe_al(pt.overlay, 0.08f * a));
    draw::stroke_round(g, ghost, 10.f, fe_al(pt.border, 0.8f * a), 1.f);
    draw::text_px(g, L"ОТМЕНА", 8, true, ghost, fe_al(ghost_of(pt), a), AX::Center);
    const R tag(pc.x + 12.f, pc.y + 90.f, 56.f, 18.f);
    draw::fill_round(g, tag, 9.f, fe_al(pt.accent2, a));
    draw::text_px(g, L"тег", 8, true, tag, fe_al(pt.btnText, a), AX::Center);

    const R pc2(pv.x + 104.f, pv.y + 170.f, pv.w - 114.f, 40.f);
    draw::fill_round(g, pc2, 10.f, fe_al(pt.panel, 0.8f * a));
    draw::fill_round(g, R(pc2.x + 12.f, pc2.cy() - 5.f, 10.f, 10.f), 5.f, fe_al(pt.success, a));
    draw::text_px(g, L"успех", 8, true, R(pc2.x + 28.f, pc2.y, 60.f, pc2.h), fe_al(pt.success, a));
    draw::fill_round(g, R(pc2.x + 88.f, pc2.cy() - 5.f, 10.f, 10.f), 5.f, fe_al(pt.danger, a));
    draw::text_px(g, L"ошибка", 8, true, R(pc2.x + 104.f, pc2.y, 70.f, pc2.h), fe_al(pt.danger, a));
    draw::text_px(g, L"текст", 8, false, R(pc2.x + 180.f, pc2.y, 60.f, pc2.h), fe_al(pt.textMain, a));
}

void draw_editor(Graphics& g) {
    if (g_editor_a < 0.01f) return;
    const float a = anim::ease_out_cubic(g_editor_a);
    SolidBrush dim(Color((BYTE)(160 * a), 0, 0, 0));
    g.FillRectangle(&dim, 0, 0, VW, VH);

    const R c = fe_card();
    draw::shadow(g, c, 20.f, 8.f, 20.f, (int)(170 * a));
    glass_backdrop(g, c, 20.f);
    draw::vgrad(g, c, 20.f, fe_al(th::tone(g_T.panelHi, 0.04f), 0.92f * a), fe_al(th::tone(g_T.panel, -0.1f), 0.92f * a));
    draw::stroke_round(g, c, 20.f, fe_al(g_T.accent, 0.5f * a), 1.f);

    draw::text_px(g, L"Своя тема — полная настройка", 16, true, R(c.x + 24.f, c.y + 16.f, 600.f, 24.f), fe_al(g_T.textMain, a));
    draw::text_px(g, L"выбери элемент слева и меняй его цвет · всё применяется сразу · Esc — отмена", 9, false,
                  R(c.x + 24.f, c.y + 40.f, 760.f, 16.f), fe_al(g_T.textDim, 0.85f * a));

    // подложки колонок
    draw::fill_round(g, R(c.x + 14.f, c.y + 70.f, 262.f, c.h - 130.f), 14.f, fe_al(g_T.overlay, 0.025f * a));
    draw::fill_round(g, R(c.x + 282.f, c.y + 70.f, 346.f, c.h - 130.f), 14.f, fe_al(g_T.overlay, 0.025f * a));
    draw::fill_round(g, R(c.x + 632.f, c.y + 70.f, 404.f, c.h - 130.f), 14.f, fe_al(g_T.overlay, 0.025f * a));
    draw::hairline(g, c.x + 20.f, c.bottom() - 58.f, c.right() - 20.f, c.bottom() - 58.f, fe_al(g_T.overlay, 0.08f * a));

    // ---- левая колонка: роли по группам ----
    const auto& roles = th::roles();
    const int nr = (int)roles.size();
    for (int i = 0; i < nr; ++i) {
        const R r = spot_rect(SP_FE_ROLE + i);
        const float h = hot(SP_FE_ROLE + i);
        const bool sel = (i == g_fe_role);
        if (i == 0 || roles[i].grp != roles[i - 1].grp)
            draw::text_px(g, kFeGroups[roles[i].grp], 8, true, R(r.x + 2.f, r.y - 18.f, 200.f, 14.f), fe_al(g_T.textDim, 0.85f * a));
        draw::fill_round(g, r, 7.f, sel ? fe_al(g_T.accent, 0.28f * a) : fe_al(g_T.overlay, (0.03f + 0.05f * h) * a));
        if (sel) draw::stroke_round(g, r, 7.f, fe_al(g_T.accent, 0.8f * a), 1.f);
        const Color col = g_ed_cfg.*(roles[i].field);
        const R sw(r.x + 6.f, r.y + 3.f, 16.f, 16.f);
        draw::fill_round(g, sw, 5.f, fe_al(col, a));
        draw::stroke_round(g, sw, 5.f, fe_al(g_T.overlay, 0.3f * a), 1.f);
        draw::text_px(g, roles[i].name, 9, sel, R(r.x + 30.f, r.y, r.w - 34.f, r.h),
                      sel ? fe_al(g_T.textMain, a) : fe_al(g_T.textMain, (0.75f + 0.25f * h) * a));
    }

    // ---- средняя колонка: выбранный цвет ----
    const R c2 = fe_card();
    draw::text_px(g, roles[g_fe_role].name, 13, true, R(c2.x + 290.f, c2.y + 72.f, 330.f, 22.f), fe_al(g_T.textMain, a));
    fe_draw_sv(g, a);
    fe_draw_hue(g, a);
    fe_draw_rgb(g, a);
    draw::text_px(g, fe_hex(fe_cur()), 13, true, R(c2.x + 290.f, c2.y + 398.f, 330.f, 24.f), fe_al(g_T.textMain, a));
    const Color cur = fe_cur();
    for (int k = 0; k < 12; ++k) {
        const int id = SP_FE_PAL + k;
        const R sw = spot_rect(id);
        const float h = hot(id);
        const bool sel = same_rgb(cur, kEdPalette[k]);
        if (sel || h > 0.05f) draw::glow(g, sw, 7.f, kEdPalette[k], (sel ? 0.5f : 0.25f * h) * a, 2);
        draw::fill_round(g, sw.offset(0.f, -h * 1.5f), 7.f, fe_al(kEdPalette[k], a));
        draw::stroke_round(g, sw.offset(0.f, -h * 1.5f), 7.f,
                           fe_al(g_T.overlay, (sel ? 0.9f : 0.2f + 0.3f * h) * a), sel ? 2.f : 1.f);
    }

    // ---- правая колонка: превью и режимы ----
    fe_draw_preview(g, a);
    draw::text_px(g, L"РЕЖИМ", 8, true, R(c2.x + 640.f, c2.y + 326.f, 200.f, 14.f), fe_al(g_T.textDim, a));
    for (int i = 0; i < 2; ++i)
        ed_chip(g, spot_rect(SP_FE_LIGHT + i), i == 0 ? L"Тёмная" : L"Светлая",
                g_ed_cfg.light == (i == 1), hot(SP_FE_LIGHT + i), a);
    draw::text_px(g, L"УЗОР", 8, true, R(c2.x + 640.f, c2.y + 364.f, 200.f, 14.f), fe_al(g_T.textDim, a));
    for (int i = 0; i < 7; ++i)
        ed_chip(g, spot_rect(SP_FE_PAT + i), kEdPatterns[i], g_ed_cfg.pattern == i, hot(SP_FE_PAT + i), a);
    draw::text_px(g, L"СВЕЧЕНИЕ", 8, true, R(c2.x + 640.f, c2.y + 416.f, 200.f, 14.f), fe_al(g_T.textDim, a));
    const int glowIdx = g_ed_cfg.glow < 65 ? 0 : (g_ed_cfg.glow < 115 ? 1 : 2);
    for (int i = 0; i < 3; ++i)
        ed_chip(g, spot_rect(SP_FE_GLOW + i), kEdGlowNames[i], glowIdx == i, hot(SP_FE_GLOW + i), a);
    draw::text_px(g, L"ПРЕСЕТЫ", 8, true, R(c2.x + 640.f, c2.y + 468.f, 200.f, 14.f), fe_al(g_T.textDim, a));
    const wchar_t* presets[3] = { L"Тёмная", L"Светлая", L"Случайная" };
    for (int i = 0; i < 3; ++i)
        ed_chip(g, spot_rect(SP_FE_PRESET + i), presets[i], false, hot(SP_FE_PRESET + i), a);
    ghost_button(g, spot_rect(SP_FE_RESETROLE), L"Вернуть роль", hot(SP_FE_RESETROLE), icons::Id::Refresh);

    // ---- низ ----
    ghost_button(g, spot_rect(SP_FE_RESETALL), L"Сбросить всё", hot(SP_FE_RESETALL), icons::Id::Refresh);
    ghost_button(g, spot_rect(SP_FE_CANCEL), L"Отмена", hot(SP_FE_CANCEL), icons::Id::Close);
    primary_button(g, spot_rect(SP_FE_DONE), L"ГОТОВО", hot(SP_FE_DONE), true, icons::Id::Check);
}

// ============================== кастомизация GUI ==============================

R gui_card() { return R(150.f, 56.f, 800.f, 590.f); }

void open_gui() {
    g_gui_open = true;
    sfx::click();
}

void close_gui() {
    if (!g_gui_open) return;
    g_gui_open = false;
}

void layout_gui() {
    const R c = gui_card();
    for (int k = 0; k < 12; ++k)
        set_spot(SP_GUI_PAL + k, R(c.x + 24.f + (k % 6) * 50.f, 122.f + (k / 6) * 36.f, 44.f, 30.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_GUI_RAIN + i, R(c.x + 24.f + i * 102.f, 200.f, 96.f, 28.f));
    for (int i = 0; i < 2; ++i) set_spot(SP_GUI_BG + i, R(c.x + 24.f + i * 102.f, 264.f, 96.f, 28.f));
    for (int i = 0; i < 4; ++i) set_spot(SP_GUI_BLUR + i, R(c.x + 350.f + i * 92.f, 120.f, 86.f, 28.f));
    for (int i = 0; i < 2; ++i) set_spot(SP_GUI_BLURALL + i, R(c.x + 350.f + i * 170.f, 180.f, 164.f, 28.f));
    for (int i = 0; i < 5; ++i) set_spot(SP_GUI_OPAC + i, R(c.x + 350.f + i * 80.f, c.y + 428.f, 76.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_GUI_RAD + i, R(c.x + 350.f + i * 124.f, 240.f, 116.f, 28.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_GUI_GLASS + i, R(c.x + 350.f + i * 124.f, 300.f, 116.f, 28.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_GUI_GLOW + i, R(c.x + 350.f + i * 124.f, 360.f, 116.f, 28.f));
    set_spot(SP_GUI_RESET, R(c.x + 24.f, c.bottom() - 46.f, 140.f, 34.f));
    set_spot(SP_GUI_DONE, R(c.right() - 24.f - 130.f, c.bottom() - 46.f, 130.f, 34.f));
}

// маленькая «таблетка»-выбор с подписью
void gui_chip(Graphics& g, R b, const wchar_t* text, bool sel, float h, float a) {
    ed_chip(g, b, text, sel, h, a);
}

void draw_gui(Graphics& g) {
    if (g_gui_a < 0.01f) return;
    const float a = anim::ease_out_cubic(g_gui_a);
    SolidBrush dim(Color((BYTE)(160 * a), 0, 0, 0));
    g.FillRectangle(&dim, 0, 0, VW, VH);

    const R c = gui_card();
    draw::shadow(g, c, 20.f, 8.f, 20.f, (int)(170 * a));
    glass_backdrop(g, c, 20.f);
    draw::vgrad(g, c, 20.f, th::with_alpha(th::tone(g_T.panelHi, 0.04f), (int)(232 * a)),
                th::with_alpha(th::tone(g_T.panel, -0.1f), (int)(232 * a)));
    draw::stroke_round(g, c, 20.f, th::with_alpha(g_T.accent, (int)(120 * a)), 1.f);

    draw::text_px(g, L"Кастомизация GUI", 16, true, R(c.x + 24.f, c.y + 20.f, 400.f, 24.f),
                  th::with_alpha(g_T.textMain, (int)(255 * a)));
    draw::text_px(g, L"всё применяется сразу и сохраняется · Esc — закрыть", 9, false,
                  R(c.x + 24.f, c.y + 46.f, 600.f, 16.f), th::with_alpha(g_T.textDim, (int)(210 * a)));

    // ---- левая колонка: акцент и фон ----
    const float lx = c.x + 24.f;
    draw::text_px(g, L"АКЦЕНТ", 8, true, R(lx, c.y + 90.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    for (int k = 0; k < 12; ++k) {
        const int id = SP_GUI_PAL + k;
        const R sw = spot_rect(id);
        const float h = hot(id);
        const bool sel = g_gui.use_accent && !g_gui.rainbow && same_rgb(g_gui.accent, kEdPalette[k]);
        if (sel || h > 0.05f) draw::glow(g, sw, 9.f, kEdPalette[k], (sel ? 0.5f : 0.25f * h) * a, 2);
        draw::fill_round(g, sw, 9.f, th::with_alpha(kEdPalette[k], (int)(255 * a)));
        draw::stroke_round(g, sw, 9.f, th::with_alpha(g_T.overlay, (int)((sel ? 230 : 50 + 70 * h) * a)),
                           sel ? 2.f : 1.f);
    }
    const int mode = g_gui.rainbow ? 2 : (g_gui.use_accent ? 1 : 0);
    const wchar_t* modes[3] = { L"Как в теме", L"Свой цвет", L"Радуга" };
    for (int i = 0; i < 3; ++i) gui_chip(g, spot_rect(SP_GUI_RAIN + i), modes[i], mode == i, hot(SP_GUI_RAIN + i), a);

    draw::text_px(g, L"ФОН", 8, true, R(lx, c.y + 232.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    gui_chip(g, spot_rect(SP_GUI_BG + 0), L"Фон темы", g_gui.bg_path.empty(), hot(SP_GUI_BG + 0), a);
    gui_chip(g, spot_rect(SP_GUI_BG + 1), L"Свой фон…", !g_gui.bg_path.empty(), hot(SP_GUI_BG + 1), a);
    std::wstring fname = g_gui.bg_path.empty() ? std::wstring(L"используется фон выбранной темы")
                                               : W(g_gui.bg_path);
    draw::text_px(g, fname, 8, false, R(lx, c.y + 300.f, 300.f, 14.f), th::with_alpha(g_T.textDim, (int)(190 * a)));

    // превью стекла: настоящий блюр под панелью и кнопками
    const R pv(lx, c.y + 326.f, 300.f, 232.f);
    glass_backdrop(g, pv, 16.f);
    draw::fill_round(g, pv, 16.f, th::with_alpha(g_T.panel, (int)((g_gui.blur == 0 ? 235 : 120) * a)));
    draw::stroke_round(g, pv, 16.f, th::with_alpha(g_T.overlay, (int)(40 * a)), 1.f);
    draw::text_px(g, L"Пример стекла", 12, true, R(pv.x + 16.f, pv.y + 14.f, pv.w - 32.f, 20.f),
                  th::with_alpha(g_T.textMain, (int)(255 * a)));
    draw::text_px(g, L"панели и кнопки используют блюр", 8, false,
                  R(pv.x + 16.f, pv.y + 38.f, pv.w - 32.f, 14.f), th::with_alpha(g_T.textDim, (int)(220 * a)));
    ghost_button(g, R(pv.x + 16.f, pv.y + 110.f, 130.f, 34.f), L"Кнопка", 0.f);
    primary_button(g, R(pv.x + 154.f, pv.y + 110.f, 130.f, 34.f), L"Основная", 0.f);

    // ---- правая колонка: блюр, скругления, стекло, свечение ----
    const float rx = c.x + 350.f;
    draw::text_px(g, L"БЛЮР ФОНА", 8, true, R(rx, c.y + 90.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    const wchar_t* blurs[4] = { L"Выкл", L"Лёгкий", L"Средний", L"Сильный" };
    for (int i = 0; i < 4; ++i) gui_chip(g, spot_rect(SP_GUI_BLUR + i), blurs[i], g_gui.blur == i, hot(SP_GUI_BLUR + i), a);

    draw::text_px(g, L"ГДЕ БЛЮР", 8, true, R(rx, c.y + 150.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    gui_chip(g, spot_rect(SP_GUI_BLURALL + 0), L"Только панели", !g_gui.blur_all, hot(SP_GUI_BLURALL + 0), a);
    gui_chip(g, spot_rect(SP_GUI_BLURALL + 1), L"Все поверхности", g_gui.blur_all, hot(SP_GUI_BLURALL + 1), a);

    draw::text_px(g, L"СКРУГЛЕНИЯ", 8, true, R(rx, c.y + 210.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    const wchar_t* rads[3] = { L"Острые", L"Обычные", L"Круглые" };
    for (int i = 0; i < 3; ++i) gui_chip(g, spot_rect(SP_GUI_RAD + i), rads[i], g_ui_rad == i, hot(SP_GUI_RAD + i), a);

    draw::text_px(g, L"СТЕКЛО", 8, true, R(rx, c.y + 270.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    const wchar_t* glasses[3] = { L"Плотно", L"Обычно", L"Прозрачно" };
    for (int i = 0; i < 3; ++i) gui_chip(g, spot_rect(SP_GUI_GLASS + i), glasses[i], g_ui_glass == i, hot(SP_GUI_GLASS + i), a);

    draw::text_px(g, L"СВЕЧЕНИЕ", 8, true, R(rx, c.y + 330.f, 300.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    const wchar_t* glows[3] = { L"Тихо", L"Норма", L"Ярко" };
    for (int i = 0; i < 3; ++i) gui_chip(g, spot_rect(SP_GUI_GLOW + i), glows[i], g_ui_glow == i, hot(SP_GUI_GLOW + i), a);

    draw::text_px(g, L"ПРОЗРАЧНОСТЬ ВСЕГО ИНТЕРФЕЙСА", 8, true, R(rx, c.y + 410.f, 400.f, 12.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    for (int i = 0; i < 5; ++i) {
        const int val = 100 - i * 10;
        wchar_t lbl[8];
        swprintf(lbl, 8, L"%d%%", val);
        gui_chip(g, spot_rect(SP_GUI_OPAC + i), lbl, g_gui.opacity == val, hot(SP_GUI_OPAC + i), a);
    }
    draw::text_px(g, L"«Все поверхности» — размытие у всех полупрозрачных панелей, кнопок и плашек.", 8, false,
                  R(rx, c.y + 468.f, 400.f, 20.f), th::with_alpha(g_T.textDim, (int)(200 * a)));
    draw::text_px(g, L"Прозрачность 30–100% действует на фон, панели, кнопки и текст. Заставка не меняется.", 8, false,
                  R(rx, c.y + 490.f, 400.f, 20.f), th::with_alpha(g_T.textDim, (int)(200 * a)));
    draw::text_px(g, L"«Радуга» плавно меняет акцент по кругу, фон при этом не пересобирается.", 8, false,
                  R(rx, c.y + 512.f, 400.f, 20.f), th::with_alpha(g_T.textDim, (int)(200 * a)));

    ghost_button(g, spot_rect(SP_GUI_RESET), L"Сбросить GUI", hot(SP_GUI_RESET), icons::Id::Refresh);
    primary_button(g, spot_rect(SP_GUI_DONE), L"ГОТОВО", hot(SP_GUI_DONE), true, icons::Id::Check);
}

// ============================== окно значков пользователя ==============================
// Бесконечный список: все значки (встроенные и свои), прокрутка колесом.

R bm_card() { return R(200.f, 70.f, 700.f, 570.f); }
R bm_grid() { return R(224.f, 146.f, 652.f, 452.f); }
const float BM_ROW = 44.f;
float bm_col_w() { return (652.f - 2.f * 10.f) / 3.f; }

R bm_item(size_t i, float scroll) {
    const int col = (int)(i % 3), row = (int)(i / 3);
    return R(224.f + col * (bm_col_w() + 10.f), 146.f + row * BM_ROW - scroll, bm_col_w(), 36.f);
}

float bm_max_scroll(size_t n) {
    const float rows = (float)((n + 2) / 3);
    const float content = rows * BM_ROW - 8.f;
    return std::max(0.f, content - bm_grid().h);
}

bool bm_owned(const std::wstring& id) {
    return std::find(g_admin_user_badges.begin(), g_admin_user_badges.end(), id) != g_admin_user_badges.end();
}

void open_badge_modal(const std::wstring& user) {
    if (!user.empty()) g_admin_user = user;
    g_admin_user_badges = Badges::for_user(g_admin_user);
    g_bm_open = true;
    g_bm_scroll = 0.f;
    sfx::click();
}

void close_badge_modal() {
    g_bm_open = false;
}

void draw_badge_modal(Graphics& g) {
    if (g_bm_a < 0.01f) return;
    const float a = anim::ease_out_cubic(g_bm_a);
    SolidBrush dim(Color((BYTE)(160 * a), 0, 0, 0));
    g.FillRectangle(&dim, 0, 0, VW, VH);

    const R c = bm_card();
    draw::shadow(g, c, 20.f, 8.f, 20.f, (int)(170 * a));
    glass_backdrop(g, c, 20.f);
    draw::vgrad(g, c, 20.f, th::with_alpha(th::tone(g_T.panelHi, 0.04f), (int)(232 * a)),
                th::with_alpha(th::tone(g_T.panel, -0.1f), (int)(232 * a)));
    draw::stroke_round(g, c, 20.f, th::with_alpha(g_T.accent, (int)(120 * a)), 1.f);

    const auto every = Badges::every();
    draw::text_px(g, L"Значки · " + g_admin_user, 16, true, R(c.x + 26.f, c.y + 20.f, 460.f, 24.f),
                  th::with_alpha(g_T.textMain, (int)(255 * a)));
    draw::text_px(g, L"клик — выдать или снять · колесо — прокрутка · Esc — закрыть", 9, false,
                  R(c.x + 26.f, c.y + 46.f, 520.f, 16.f), th::with_alpha(g_T.textDim, (int)(210 * a)));
    int owned = 0;
    for (const auto& bi : every) if (bm_owned(bi.id)) ++owned;
    draw::text_px(g, L"выдано " + std::to_wstring(owned) + L" из " + std::to_wstring(every.size()), 9, true,
                  R(c.right() - 226.f, c.y + 46.f, 200.f, 16.f), th::with_alpha(g_T.accent, (int)(255 * a)),
                  AX::Far);

    const R grid = bm_grid();
    g_bm_scroll = std::min(std::max(0.f, g_bm_scroll), bm_max_scroll(every.size()));
    {
        GraphicsState st = g.Save();
        g.SetClip(grid.to_rectf());
        for (size_t i = 0; i < every.size(); ++i) {
            const R it = bm_item(i, g_bm_scroll);
            if (it.bottom() < grid.y || it.y > grid.bottom()) continue;
            const Badges::Info& bi = every[i];
            const bool have = bm_owned(bi.id);
            const float h = (grid.has(g_mx, g_my) && it.has(g_mx, g_my)) ? 1.f : 0.f;
            draw::fill_round(g, it, 10.f, have ? th::with_alpha(g_T.accent, (int)((70 + 20 * h) * a))
                                               : th::with_alpha(g_T.overlay, (int)((10 + 18 * h) * a)));
            draw::stroke_round(g, it, 10.f, have ? th::with_alpha(g_T.accent, (int)(190 * a))
                                                 : th::with_alpha(g_T.border, (int)((70 + 60 * h) * a)), 1.f);
            const float s2 = it.h - 10.f;
            draw::badge(g, R(it.x + 5.f, it.cy() - s2 * 0.5f, s2, s2), bi.color, bi.shape,
                        bi.glyph.c_str(), 0.2f);
            draw::text_px(g, bi.label, 9, true,
                          R(it.x + 10.f + s2, it.y, it.w - s2 - 40.f, it.h),
                          th::with_alpha(have ? g_T.textMain : th::mix(g_T.textDim, g_T.textMain, h), (int)(255 * a)));
            if (have)
                icons::draw(g, icons::Id::Check, R(it.right() - 22.f, it.cy() - 7.f, 14.f, 14.f),
                            th::with_alpha(g_T.accent, (int)(255 * a)), 2.f);
            if (bi.custom)
                draw::text_px(g, L"×", 11, true, R(it.right() - 40.f, it.y, 14.f, it.h),
                              th::with_alpha(g_T.danger, (int)((120 + 80 * h) * a)), AX::Center);
        }
        g.Restore(st);
    }

    // полоса прокрутки
    const float maxS = bm_max_scroll(every.size());
    if (maxS > 0.f) {
        const float content = maxS + grid.h;
        const float th2 = std::max(30.f, grid.h * grid.h / content);
        const float ty = grid.y + (grid.h - th2) * (g_bm_scroll / maxS);
        draw::fill_round(g, R(grid.right() + 6.f, grid.y, 4.f, grid.h), 2.f, th::with_alpha(g_T.overlay, (int)(20 * a)));
        draw::fill_round(g, R(grid.right() + 6.f, ty, 4.f, th2), 2.f, th::with_alpha(g_T.accent, (int)(200 * a)));
    }
}

// клик в окне значков: true — событие поглощено
bool bm_click(float x, float y) {
    if (!bm_card().has(x, y)) { close_badge_modal(); return true; }
    const R grid = bm_grid();
    if (!grid.has(x, y)) return true;
    const auto every = Badges::every();
    for (size_t i = 0; i < every.size(); ++i) {
        const R it = bm_item(i, g_bm_scroll);
        if (!it.has(x, y)) continue;
        const Badges::Info& bi = every[i];
        if (bi.custom && x > it.right() - 46.f) {
            Cheats::remove_badge(U(bi.id));
            toast(L"значок удалён");
            reload_admin_users();
            return true;
        }
        if (g_admin_user.empty()) { toast(L"выберите пользователя", false); return true; }
        if (bm_owned(bi.id)) {
            Badges::revoke(g_admin_user, bi.id); push_badges(io::to_utf8(g_admin_user));
            toast(L"значок снят");
        } else {
            Badges::grant(g_admin_user, bi.id); push_badges(io::to_utf8(g_admin_user));
            toast(L"значок выдан");
        }
        reload_admin_users();
        if (g_admin_user == W(g_acc.username)) g_my_badges = Badges::for_user(g_admin_user);
        return true;
    }
    return true;
}

void gui_set_profile_radius(int r, int i) {
    if (r == 0) { g_profile.ui_radius = i; g_ui_rad = i; }
    else if (r == 1) { g_profile.ui_glass = i; g_ui_glass = i; }
    else { g_profile.ui_glow = i; g_ui_glow = i; }
    save_profile_silent();
}

// клики окна «Кастомизация GUI»
void gui_click(float x, float y) {
    const R c = gui_card();
    if (!c.has(x, y)) { close_gui(); return; }
    if (spot_hit(SP_GUI_DONE, x, y)) { close_gui(); return; }
    if (spot_hit(SP_GUI_RESET, x, y)) {
        g_gui = GuiCfg{};   // включая прозрачность 100% и блюр «выкл»
        gui_set_profile_radius(0, 1);
        gui_set_profile_radius(1, 1);
        gui_set_profile_radius(2, 1);
        gui_changed();
        toast(L"GUI сброшен к стандартному");
        return;
    }
    for (int k = 0; k < 12; ++k)
        if (spot_hit(SP_GUI_PAL + k, x, y)) {
            g_gui.use_accent = true; g_gui.rainbow = false; g_gui.accent = kEdPalette[k];
            gui_changed(); return;
        }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_GUI_RAIN + i, x, y)) {
            g_gui.rainbow = (i == 2);
            g_gui.use_accent = (i == 1);
            gui_changed(); return;
        }
    for (int i = 0; i < 2; ++i)
        if (spot_hit(SP_GUI_BG + i, x, y)) {
            if (i == 0) { g_gui.bg_path.clear(); gui_changed(); toast(L"фон темы"); return; }
            std::wstring f = browse_file(L"Изображения (*.png;*.jpg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0Все файлы\0*.*\0",
                                         L"Выберите фон интерфейса");
            if (!f.empty()) { g_gui.bg_path = U(f); gui_changed(); toast(L"фон применён"); }
            return;
        }
    for (int i = 0; i < 4; ++i)
        if (spot_hit(SP_GUI_BLUR + i, x, y)) { g_gui.blur = i; gui_changed(); return; }
    for (int i = 0; i < 2; ++i)
        if (spot_hit(SP_GUI_BLURALL + i, x, y)) { g_gui.blur_all = (i == 1); gui_changed(); return; }
    for (int i = 0; i < 5; ++i)
        if (spot_hit(SP_GUI_OPAC + i, x, y)) { g_gui.opacity = 100 - i * 10; gui_changed(); return; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_GUI_RAD + i, x, y)) { gui_set_profile_radius(0, i); return; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_GUI_GLASS + i, x, y)) { gui_set_profile_radius(1, i); return; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_GUI_GLOW + i, x, y)) { gui_set_profile_radius(2, i); return; }
}

// ============================== настройка профиля ==============================
// Отдельное окно: прозрачность и блюр карточек, скругления, обводка, аватар,
// цвет ника, скорость баннера, размер текста «о себе». Живое превью справа.

R pc_card() { return R(170.f, 40.f, 760.f, 620.f); }

void open_pc() {
    g_pc_open = true;
    sfx::click();
}

void close_pc() {
    g_pc_open = false;
}

void pc_changed() {
    save_profile_silent();
    ++g_gui_ver;              // блюр карточек профиля мог измениться — пересобрать фон
}

void layout_pc() {
    const R c = pc_card();
    for (int i = 0; i < 5; ++i) set_spot(SP_PC_OPAC + i, R(c.x + 24.f + i * 68.f, c.y + 90.f, 62.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PC_BLUR + i, R(c.x + 24.f + i * 116.f, c.y + 148.f, 110.f, 26.f));
    for (int i = 0; i < 4; ++i) set_spot(SP_PC_RAD + i, R(c.x + 24.f + i * 84.f, c.y + 206.f, 78.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PC_BORDER + i, R(c.x + 24.f + i * 116.f, c.y + 264.f, 110.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PC_AVA + i, R(c.x + 24.f + i * 116.f, c.y + 322.f, 110.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PC_BSPEED + i, R(c.x + 24.f + i * 116.f, c.y + 380.f, 110.f, 26.f));
    for (int i = 0; i < 3; ++i) set_spot(SP_PC_BIO + i, R(c.x + 24.f + i * 116.f, c.y + 438.f, 110.f, 26.f));
    for (int k = 0; k < 12; ++k)
        set_spot(SP_PC_NAME + k, R(c.x + 420.f + (k % 6) * 54.f, c.y + 90.f + (k / 6) * 32.f, 48.f, 26.f));
    set_spot(SP_PC_NAME + 12, R(c.x + 420.f, c.y + 160.f, 312.f, 26.f));
    set_spot(SP_PC_RESET, R(c.x + 24.f, c.bottom() - 50.f, 170.f, 34.f));
    set_spot(SP_PC_DONE, R(c.right() - 120.f, c.bottom() - 50.f, 96.f, 34.f));
}

// живой пример карточки с текущими настройками
void pc_draw_preview(Graphics& g, R pv, float a) {
    const Profile::Data& P = g_profile;
    const float k = std::min(100, std::max(30, P.prof_opacity)) / 100.f;
    const float rad = prof_rad_px(P.prof_radius);
    draw::vgrad(g, pv, rad, th::with_alpha(th::tone(g_T.panelHi, 0.04f), (int)(235 * k * a)),
                th::with_alpha(g_T.panel, (int)(235 * k * a)));
    if (P.prof_border == 2) draw::glow(g, pv, rad, g_T.accent, 0.35f * a, 2);
    draw::stroke_round(g, pv, rad, th::with_alpha(P.prof_border >= 1 ? g_T.accent : g_T.border,
                                                  (int)((P.prof_border >= 1 ? 170 : 90) * a)), 1.f);

    const R ban(pv.x + 1.f, pv.y + 1.f, pv.w - 2.f, 62.f);
    draw::diag_grad(g, ban, rad, th::with_alpha(g_T.accent, (int)(255 * a)),
                    th::with_alpha(g_T.accent2, (int)(255 * a)));

    const float avS = prof_ava_px(P.avatar_size) * 0.62f;
    const R av(pv.x + 18.f, pv.y + 44.f, avS, avS);
    draw::fill_round(g, av.grow(3.f), avS, th::with_alpha(g_T.panel, (int)(255 * a)));
    draw::fill_round(g, av, avS, th::with_alpha(g_T.accent2, (int)(255 * a)));
    draw::text_px(g, L"A", 14, true, av, th::with_alpha(g_T.btnText, (int)(255 * a)), AX::Center);

    const R nick(av.right() + 14.f, pv.y + 80.f, pv.w - avS - 56.f, 26.f);
    std::wstring who = W(g_acc.username);
    if (!P.name_color.empty())
        draw::text(g, who, draw::font(18, true), nick, color_of(P.name_color, g_T.textMain), AX::Near, AY::Center);
    else
        draw_nick(g, who, nick, P.nick_effect);

    draw::text_px(g, L"так будет выглядеть «о себе» и карточка", (int)prof_bio_px(P.bio_size), false,
                  R(pv.x + 18.f, pv.y + 132.f, pv.w - 36.f, 40.f), th::with_alpha(g_T.textDim, (int)(230 * a)));
    draw::fill_round(g, R(pv.x + 18.f, pv.y + 186.f, pv.w - 36.f, 6.f), 3.f, th::with_alpha(g_T.overlay, (int)(30 * a)));
    draw::fill_round(g, R(pv.x + 18.f, pv.y + 186.f, (pv.w - 36.f) * 0.6f, 6.f), 3.f, th::with_alpha(g_T.accent, (int)(255 * a)));
}

void draw_pc(Graphics& g) {
    if (g_pc_a < 0.01f) return;
    const float a = anim::ease_out_cubic(g_pc_a);
    const Profile::Data& P = g_profile;
    SolidBrush dim(Color((BYTE)(160 * a), 0, 0, 0));
    g.FillRectangle(&dim, 0, 0, VW, VH);

    const R c = pc_card();
    draw::shadow(g, c, 20.f, 8.f, 20.f, (int)(170 * a));
    glass_backdrop(g, c, 20.f);
    draw::vgrad(g, c, 20.f, th::with_alpha(th::tone(g_T.panelHi, 0.04f), (int)(232 * a)),
                th::with_alpha(th::tone(g_T.panel, -0.1f), (int)(232 * a)));
    draw::stroke_round(g, c, 20.f, th::with_alpha(g_T.accent, (int)(120 * a)), 1.f);

    const Color lab = th::with_alpha(g_T.textDim, (int)(210 * a));
    draw::text_px(g, L"Настройка профиля", 16, true, R(c.x + 24.f, c.y + 18.f, 500.f, 24.f), th::with_alpha(g_T.textMain, (int)(255 * a)));
    draw::text_px(g, L"стиль карточек и аватара · изменения сохраняются сразу · Esc — закрыть", 9, false,
                  R(c.x + 24.f, c.y + 42.f, 700.f, 16.f), th::with_alpha(g_T.textDim, (int)(210 * a)));

    // ---- левая колонка ----
    draw::text_px(g, L"ПРОЗРАЧНОСТЬ КАРТОЧЕК", 8, true, R(c.x + 24.f, c.y + 74.f, 330.f, 12.f), lab);
    for (int i = 0; i < 5; ++i) {
        const int val = 100 - i * 10;
        wchar_t t[8];
        swprintf(t, 8, L"%d%%", val);
        ed_chip(g, spot_rect(SP_PC_OPAC + i), t, P.prof_opacity == val, hot(SP_PC_OPAC + i), a);
    }
    draw::text_px(g, L"БЛЮР ЗА КАРТОЧКАМИ", 8, true, R(c.x + 24.f, c.y + 132.f, 330.f, 12.f), lab);
    const wchar_t* blurs[3] = { L"Как в GUI", L"Всегда", L"Без блюра" };
    for (int i = 0; i < 3; ++i) ed_chip(g, spot_rect(SP_PC_BLUR + i), blurs[i], P.prof_blur == i, hot(SP_PC_BLUR + i), a);
    draw::text_px(g, L"СКРУГЛЕНИЯ", 8, true, R(c.x + 24.f, c.y + 190.f, 330.f, 12.f), lab);
    const wchar_t* rads[4] = { L"Острые", L"Обычные", L"Круглые", L"Очень" };
    for (int i = 0; i < 4; ++i) ed_chip(g, spot_rect(SP_PC_RAD + i), rads[i], P.prof_radius == i, hot(SP_PC_RAD + i), a);
    draw::text_px(g, L"ОБВОДКА", 8, true, R(c.x + 24.f, c.y + 248.f, 330.f, 12.f), lab);
    const wchar_t* borders[3] = { L"Тонкая", L"Акцентная", L"Свечение" };
    for (int i = 0; i < 3; ++i) ed_chip(g, spot_rect(SP_PC_BORDER + i), borders[i], P.prof_border == i, hot(SP_PC_BORDER + i), a);
    draw::text_px(g, L"РАЗМЕР АВАТАРА", 8, true, R(c.x + 24.f, c.y + 306.f, 330.f, 12.f), lab);
    const wchar_t* avas[3] = { L"Малый", L"Обычный", L"Большой" };
    for (int i = 0; i < 3; ++i) ed_chip(g, spot_rect(SP_PC_AVA + i), avas[i], P.avatar_size == i, hot(SP_PC_AVA + i), a);
    draw::text_px(g, L"СКОРОСТЬ БАННЕРА", 8, true, R(c.x + 24.f, c.y + 364.f, 330.f, 12.f), lab);
    const wchar_t* speeds[3] = { L"Стоп", L"Медленно", L"Быстро" };
    for (int i = 0; i < 3; ++i) ed_chip(g, spot_rect(SP_PC_BSPEED + i), speeds[i], P.banner_speed == i, hot(SP_PC_BSPEED + i), a);
    draw::text_px(g, L"ТЕКСТ «О СЕБЕ»", 8, true, R(c.x + 24.f, c.y + 422.f, 330.f, 12.f), lab);
    const wchar_t* bios[3] = { L"Мелкий", L"Обычный", L"Крупный" };
    for (int i = 0; i < 3; ++i) ed_chip(g, spot_rect(SP_PC_BIO + i), bios[i], P.bio_size == i, hot(SP_PC_BIO + i), a);

    // ---- правая колонка: цвет ника и превью ----
    draw::text_px(g, L"ЦВЕТ НИКА", 8, true, R(c.x + 420.f, c.y + 74.f, 312.f, 12.f), lab);
    for (int k = 0; k < 12; ++k) {
        const int id = SP_PC_NAME + k;
        const R sw = spot_rect(id);
        const float h = hot(id);
        const bool sel = !P.name_color.empty() && same_rgb(color_of(P.name_color, th::rgb(0, 0, 0)), kEdPalette[k]);
        if (sel || h > 0.05f) draw::glow(g, sw, 7.f, kEdPalette[k], (sel ? 0.5f : 0.25f * h) * a, 2);
        draw::fill_round(g, sw.offset(0.f, -h * 1.5f), 7.f, th::with_alpha(kEdPalette[k], (int)(255 * a)));
        draw::stroke_round(g, sw.offset(0.f, -h * 1.5f), 7.f,
                           th::with_alpha(g_T.overlay, (int)((sel ? 230 : 50 + 70 * h) * a)), sel ? 2.f : 1.f);
    }
    ed_chip(g, spot_rect(SP_PC_NAME + 12), L"Авто — по эффекту ника", P.name_color.empty(),
            hot(SP_PC_NAME + 12), a);
    draw::text_px(g, L"ПРЕДПРОСМОТР", 8, true, R(c.x + 420.f, c.y + 196.f, 312.f, 12.f), lab);
    pc_draw_preview(g, R(c.x + 420.f, c.y + 214.f, 312.f, 218.f), a);

    ghost_button(g, spot_rect(SP_PC_RESET), L"Сбросить", hot(SP_PC_RESET), icons::Id::Refresh);
    primary_button(g, spot_rect(SP_PC_DONE), L"ГОТОВО", hot(SP_PC_DONE), true, icons::Id::Check);
}

// клики окна настройки профиля; true — событие поглощено
bool pc_click(float x, float y) {
    if (!pc_card().has(x, y)) { close_pc(); return true; }
    Profile::Data& P = g_profile;
    for (int i = 0; i < 5; ++i)
        if (spot_hit(SP_PC_OPAC + i, x, y)) { P.prof_opacity = 100 - i * 10; pc_changed(); return true; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_PC_BLUR + i, x, y)) { P.prof_blur = i; pc_changed(); return true; }
    for (int i = 0; i < 4; ++i)
        if (spot_hit(SP_PC_RAD + i, x, y)) { P.prof_radius = i; pc_changed(); return true; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_PC_BORDER + i, x, y)) { P.prof_border = i; pc_changed(); return true; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_PC_AVA + i, x, y)) { P.avatar_size = i; pc_changed(); return true; }
    for (int k = 0; k < 12; ++k)
        if (spot_hit(SP_PC_NAME + k, x, y)) { P.name_color = hex_of(kEdPalette[k]); pc_changed(); return true; }
    if (spot_hit(SP_PC_NAME + 12, x, y)) { P.name_color.clear(); pc_changed(); return true; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_PC_BSPEED + i, x, y)) { P.banner_speed = i; pc_changed(); return true; }
    for (int i = 0; i < 3; ++i)
        if (spot_hit(SP_PC_BIO + i, x, y)) { P.bio_size = i; pc_changed(); return true; }
    if (spot_hit(SP_PC_RESET, x, y)) {
        P.prof_opacity = 100;
        P.prof_blur = 0;
        P.prof_radius = 1;
        P.prof_border = 0;
        P.avatar_size = 1;
        P.name_color.clear();
        P.banner_speed = 1;
        P.bio_size = 1;
        pc_changed();
        toast(L"настройки профиля сброшены");
        return true;
    }
    if (spot_hit(SP_PC_DONE, x, y)) { close_pc(); return true; }
    return true;
}

void draw_theme_popup(Graphics& g) {
    if (g_popup < 0.01f) return;
    float a = anim::ease_out_cubic(g_popup);
    // затемнение
    SolidBrush dim(Color((BYTE)(150 * a), 0, 0, 0));
    g.FillRectangle(&dim, 0, 0, VW, VH);

    R card(R(228.f, 156.f + (1.f - a) * 12.f, 644.f, 452.f));
    draw::shadow(g, card, 20.f, 8.f, 20.f, (int)(160 * a));
    draw::vgrad(g, card, 20.f, th::tone(g_T.panelHi, 0.04f), th::tone(g_T.panel, -0.1f));
    draw::stroke_round(g, card, 20.f, th::with_alpha(g_T.accent, (int)(120 * a)), 1.f);

    draw::text_px(g, L"Тема оформления", 16, true, R(card.x + 26.f, card.y + 22.f, 300.f, 24.f),
                  th::with_alpha(g_T.textMain, (int)(255 * a)));
    draw::text_px(g, L"Esc — закрыть", 9, false, R(card.x + 26.f, card.y + 48.f, 300.f, 16.f),
                  th::with_alpha(g_T.textDim, (int)(200 * a)));
    draw_custom_chip(g, spot_rect(SP_SET_THEME + th::THEME_CUSTOM), g_theme == th::THEME_CUSTOM,
                     hot(SP_SET_THEME + th::THEME_CUSTOM));
    ghost_button(g, spot_rect(SP_THEME_EDIT), L"Настроить", hot(SP_THEME_EDIT), icons::Id::Palette);

    for (int i = 0; i < th::BUILTIN_COUNT; ++i) {
        R c = spot_rect(SP_SET_THEME + i);
        float h = hot(SP_SET_THEME + i);
        bool sel = g_theme == i;
        const th::Theme& t = th::base(i);
        draw::fill_round(g, c, 14.f, th::with_alpha(g_T.overlay,
                                                   (int)((8 + 22 * h) * a)));
        draw::stroke_round(g, c, 14.f, sel ? th::with_alpha(g_T.accent, (int)(200 * a))
                                           : th::with_alpha(g_T.border, (int)((80 + 80 * h) * a)), 1.f);
        // превью
        R sw(c.x + 12.f, c.y + 12.f, 52.f, 52.f);
        draw::diag_grad(g, sw, 12.f, t.bgTop, t.bgBottom);
        draw::stroke_round(g, sw, 12.f, th::with_alpha(g_T.overlay, (int)(30 * a)), 1.f);
        SolidBrush d1(t.accent), d2(t.accent2);
        g.FillEllipse(&d1, sw.x + 10.f, sw.bottom() - 22.f, 12.f, 12.f);
        g.FillEllipse(&d2, sw.x + 26.f, sw.bottom() - 27.f, 9.f, 9.f);
        draw::text_px(g, t.name, 11, true, R(c.x + 74.f, c.y + 18.f, c.w - 90.f, 18.f),
                      th::with_alpha(g_T.textMain, (int)(255 * a)));
        draw::text_px(g, t.hint, 8, false, R(c.x + 74.f, c.y + 38.f, c.w - 90.f, 14.f),
                      th::with_alpha(g_T.textDim, (int)(210 * a)));
        if (sel) {
            R b(c.right() - 26.f, c.y + 12.f, 16.f, 16.f);
            draw::fill_round(g, b, 8.f, th::with_alpha(g_T.accent, (int)(240 * a)));
            icons::draw(g, icons::Id::Check, b.inset(3.f), th::with_alpha(g_T.overlay,
                                                                          (int)(255 * a)), 2.f);
        }
    }

    // ---- тонкая настройка ----
    draw::hairline(g, card.x + 26.f, 448.f, card.right() - 26.f, 448.f,
                   th::with_alpha(g_T.overlay, (int)(20 * a)));
    draw::text_px(g, L"АКЦЕНТ", 8, true, R(card.x + 26.f, 456.f, 140.f, 12.f),
                  th::with_alpha(g_T.textDim, (int)(210 * a)));
    static const Color kAcc[7] = {
        Color(255, 20, 184, 166), Color(255, 56, 150, 230), Color(255, 186, 82, 255),
        Color(255, 240, 140, 30),  Color(255, 226, 42, 54),  Color(255, 74, 222, 128),
        Color(255, 250, 204, 21)
    };
    for (int i = 0; i < 7; ++i) {
        R c = spot_rect(SP_SET_ACCENT + i);
        float h = hot(SP_SET_ACCENT + i);
        bool sel = (g_accent_pref == i);
        if (i == 0) {
            // «как в теме»
            draw::fill_round(g, c, 17.f, th::with_alpha(g_T.overlay, (int)((12 + 18 * h) * a)));
            draw::stroke_round(g, c, 17.f, sel ? th::with_alpha(g_T.accent, (int)(220 * a))
                                               : th::with_alpha(g_T.border, (int)((80 + 60 * h) * a)), 1.f);
            icons::draw(g, icons::Id::Palette, c.inset(9.f),
                        th::with_alpha(g_T.textMain, (int)(230 * a)), 1.6f);
        } else {
            if (sel || h > 0.05f) draw::glow(g, c, 17.f, kAcc[i], (sel ? 0.6f : 0.3f * h) * a, 2);
            draw::fill_round(g, c, 17.f, th::with_alpha(kAcc[i], (int)(255 * a)));
            if (sel) draw::stroke_round(g, c.grow(3.f), 20.f,
                                        th::with_alpha(g_T.overlay, (int)(220 * a)), 2.f);
        }
    }

    draw::text_px(g, L"ФОН", 8, true, R(600.f, 456.f, 80.f, 12.f),
                  th::with_alpha(g_T.textDim, (int)(210 * a)));
    const wchar_t* ints[3] = { L"Мягкий", L"Обычный", L"Яркий" };
    for (int i = 0; i < 3; ++i) {
        R b = spot_rect(SP_SET_INTENSITY + i);
        bool sel = (g_bg_intensity == i);
        float h = hot(SP_SET_INTENSITY + i);
        draw_chip(g, b, ints[i], sel, h, 10.f, 8.f, nullptr, a);
    }
}

} // namespace

// ============================== действия ==============================

namespace {

void save_profile_silent() { save_profile(); }

void add_tag_from_input() {
    std::wstring wt = W(io::trim(g_tag_text));
    if (wt.empty()) { toast(L"введите тег", false); return; }
    if (g_profile.tags.size() >= 4) { toast(L"максимум 4 тега", false); return; }
    if (wt.size() > 12) wt = wt.substr(0, 12);
    std::string t = U(wt);
    for (const auto& existing : g_profile.tags)
        if (existing == t) { toast(L"такой тег уже есть", false); return; }
    g_profile.tags.push_back(t);
    g_tag_text.clear();
    save_profile_silent();
    toast(L"тег добавлен");
}


void toggle_anim_state(bool* flag, const std::wstring& onMsg) {
    *flag = !*flag;
    save_profile_silent();
    toast(onMsg);
}

void install_cheat(const std::string& id) {
    const CheatItem* c = Cheats::find(id);
    if (!c) return;

    g_profile.favorite_cheat = id;
    std::wstring dll;
    if (!c->url.empty()) {
        std::wstring p = W(c->url);
        if (io::exists(p)) dll = p;
        else if (c->url.rfind("http", 0) == 0)
            toast(L"ссылки на скачивание не поддержаны — укажите путь к DLL", false);
    }
    if (dll.empty()) {
        dll = browse_file(L"DLL чита (*.dll)\0*.dll\0Все файлы\0*.*\0", L"Выберите DLL чита");
    }
    if (!dll.empty()) {
        std::wstring dst = cheats_dir() + L"\\" + W(io::sanitize_name(c->name)) + L".dll";
        if (CopyFileW(dll.c_str(), dst.c_str(), FALSE)) {
            g_profile.favorite_dll = U(dst);
        } else {
            g_profile.favorite_dll = U(dll);
        }
        toast(L"чит выбран: " + W(c->name));
    } else {
        toast(L"чит выбран, но DLL не указана", false);
    }
    save_profile_silent();
}

void reset_profile_settings() {
    int keepColor = g_profile.avatar_color;
    (void)keepColor;
    g_profile = Profile::Data{};
    save_profile_silent();
    toast(L"настройки профиля сброшены");
}

void set_mode(InjectMode m) {
    g_mode = m;
    toast(m == InjectMode::Auto ? L"режим: авто" : L"режим: manual map");
}

void admin_add_cheat() {
    if (io::trim(g_ch_name).empty()) { toast(L"укажите название чита", false); return; }
    CheatItem c;
    c.id = std::to_string(GetTickCount64()) + "_" + std::to_string(Cheats::all().size());
    c.name = io::trim(g_ch_name);
    c.desc = g_ch_desc;
    c.url = g_ch_url.empty() ? "" : g_ch_url;
    c.image = g_ch_img;
    c.author = g_acc.username;
    Cheats::add(c);
    g_ch_name.clear(); g_ch_desc.clear(); g_ch_url.clear(); g_ch_img.clear();
    if (Api::auto_sync()) Api::upload_cheat(c);   // поштучно: чужие читы не затираем
    toast(L"чит добавлен и отправлен на сервер");
}

void admin_add_badge() {
    if (io::trim(g_ch_name).empty()) { toast(L"укажите название значка", false); return; }
    BadgeItem b;
    b.id = std::to_string(GetTickCount64()) + "_" + std::to_string(Cheats::badges().size());
    b.label = io::trim(g_ch_name);
    b.color = g_ch_desc.empty() ? 0xAA46FF : (unsigned int)strtoul(g_ch_desc.c_str(), nullptr, 16);
    b.shape = g_badge_shape % 3;
    b.glyph = g_badge_glyph.empty() ? "\xE2\x98\x85" : g_badge_glyph;
    {
        std::wstring wl = W(io::trim(b.label));
        if (wl.size() > 14) wl = wl.substr(0, 14);
        b.label = U(wl);
    }
    Cheats::add_badge(b);
    reload_admin_users();
    g_ch_name.clear(); g_ch_desc.clear();
    toast(L"значок добавлен");
}

void on_click(float x, float y) {
    if (!g_intro_off && g_intro_t > 0.45f) { g_intro_t = g_intro_len; g_intro_off = true; sfx::chime(); return; }
    sfx::click();
    g_ripples.push_back(Ripple{ x, y, 0.f });
    g_press = 1.f;

    if (g_bm_open) { bm_click(x, y); return; }
    if (g_gui_open) { gui_click(x, y); return; }
    if (g_pc_open) { pc_click(x, y); return; }

    if (g_editor) {
        if (spot_hit(SP_FE_DONE, x, y)) { close_editor(true); return; }
        if (spot_hit(SP_FE_CANCEL, x, y)) { close_editor(false); return; }
        if (spot_hit(SP_FE_RESETALL, x, y)) {
            g_ed_cfg = th::cfg_from_theme(th::base(4));
            fe_sync_hsv();
            fe_apply(true);
            return;
        }
        if (spot_hit(SP_FE_RESETROLE, x, y)) {
            fe_cur() = g_ed_orig.*(th::roles()[g_fe_role].field);
            fe_sync_hsv();
            fe_apply(true);
            return;
        }
        const int nr = (int)th::roles().size();
        for (int i = 0; i < nr; ++i)
            if (spot_hit(SP_FE_ROLE + i, x, y)) { g_fe_role = i; fe_sync_hsv(); return; }
        if (spot_hit(SP_FE_SV, x, y)) { g_fe_drag = 1; fe_pick_sv(x, y); return; }
        if (spot_hit(SP_FE_HUE, x, y)) { g_fe_drag = 2; fe_pick_hue(y); return; }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_FE_RGB + i, x, y)) { g_fe_drag = 3 + i; fe_pick_rgb(i, x); return; }
        for (int k = 0; k < 12; ++k)
            if (spot_hit(SP_FE_PAL + k, x, y)) { fe_commit(kEdPalette[k], true); fe_sync_hsv(); return; }
        for (int i = 0; i < 2; ++i)
            if (spot_hit(SP_FE_LIGHT + i, x, y)) { fe_set_light(i == 1); fe_apply(true); return; }
        for (int i = 0; i < 7; ++i)
            if (spot_hit(SP_FE_PAT + i, x, y)) { g_ed_cfg.pattern = i; fe_apply(true); return; }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_FE_GLOW + i, x, y)) { g_ed_cfg.glow = kEdGlowVal[i]; fe_apply(true); return; }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_FE_PRESET + i, x, y)) {
                if (i == 0) g_ed_cfg = th::cfg_from_theme(th::base(4));
                else if (i == 1) g_ed_cfg = th::cfg_from_theme(th::base(0));
                else g_ed_cfg = fe_random_cfg();
                fe_sync_hsv();
                fe_apply(true);
                return;
            }
        // клик мимо окна — отмена, как у попапа
        if (!fe_card().has(x, y)) close_editor(false);
        return;
    }

    if (g_theme_popup) {
        for (int i = 0; i < th::THEME_COUNT; ++i) {
            if (spot_hit(SP_SET_THEME + i, x, y)) { switch_theme(i); return; }
        }
        if (spot_hit(SP_THEME_EDIT, x, y)) { open_editor(); return; }
        for (int i = 0; i < 7; ++i)
            if (spot_hit(SP_SET_ACCENT + i, x, y)) {
                g_accent_pref = i;
                g_profile.accent_pref = i;
                save_profile_silent();
                return;
            }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_SET_INTENSITY + i, x, y)) {
                g_bg_intensity = i;
                g_profile.bg_intensity = i;
                save_profile_silent();
                return;
            }
        if (!R(228.f, 156.f, 644.f, 452.f).has(x, y)) g_theme_popup = false;
        return;
    }

    if (!g_logged) {
        g_status_focus = false;
        if (spot_hit(SP_THEME_BTN, x, y)) { g_theme_popup = true; return; }
        for (int i = 0; i < 6; ++i) {
            if (!spot_hit(SP_LIB_ROW + i, x, y)) continue;
            if (i == 5) { g_remember = !g_remember; return; }
            if (i == 0) g_field = 0;
            else if (i == 1) g_field = 2;
            else if (i == 2) g_field = 1;
            else if (i == 3) { do_login(); return; }
            else if (i == 4) { g_reg = !g_reg; g_field = 0; g_pass.clear(); }
            return;
        }
        return;
    }

    if (spot_hit(SP_CLOSE, x, y)) { PostMessageW(g_hwnd, WM_CLOSE, 0, 0); return; }
    if (spot_hit(SP_MIN, x, y)) { ShowWindow(g_hwnd, SW_MINIMIZE); return; }
    if (spot_hit(SP_THEME_BTN, x, y)) { g_theme_popup = true; return; }
    // экран чужого профиля: «Назад» и ссылки (раньше клики по ним не обрабатывались)
    if (g_screen == S_USER) {
        if (spot_hit(SP_USER_BACK, x, y)) { g_screen = S_HOME; g_page = 0.f; g_last_screen = S_HOME; return; }
        for (int li = 0; li < 2; ++li) {
            if (!spot_hit(SP_USER_LINK + li, x, y)) continue;
            std::string raw = li == 0 ? g_view_data.link_yt : g_view_data.link_other;
            raw = io::trim(raw);
            if (raw.empty()) return;
            if (raw.rfind("http://", 0) != 0 && raw.rfind("https://", 0) != 0) raw = "https://" + raw;
            open_url(W(raw));
            return;
        }
    }
    if (g_logged && spot_hit(SP_TOP_USER, x, y)) {
        if (g_screen == S_PROFILE) return;
        if (g_screen == S_USER) g_view_user.clear();
        save_profile_silent();
        g_screen = S_PROFILE;
        g_page = 0.f;
        g_last_screen = g_screen;
        reload_profile();
        return;
    }

    for (int i = 0; i < NAV_COUNT; ++i) {
        if (!spot_hit(SP_NAV + i, x, y)) continue;
        if (i == S_ADMIN && !is_admin_user()) {
            toast(L"админ-панель доступна только администратору", false);
            return;
        }
        if (g_screen == S_PROFILE) save_profile_silent();
        g_screen = (Screen)i;
        g_search_focus = false;
        g_status_focus = false;
        g_admin_field = -1;
        g_page = 0.f;
        g_last_screen = g_screen;
        if (i == S_PROFILE) reload_profile();
        if (i == S_LIBRARY || i == S_FAVORITES) g_lib_scroll = 0;
        return;
    }

    switch (g_screen) {
    case S_HOME: {
        if (spot_hit(SP_LAUNCH, x, y)) { start_injection(true); return; }
        if (spot_hit(SP_INJ_START, x, y)) { start_injection(false); return; }
        if (spot_hit(SP_MODE, x, y)) {
            set_mode(g_mode == InjectMode::Auto ? InjectMode::ManualMap : InjectMode::Auto);
            return;
        }
        for (int i = 0; i < 2; ++i) {
            if (spot_hit(SP_INJ_MODE + i, x, y)) {
                set_mode(i == 0 ? InjectMode::Auto : InjectMode::ManualMap);
                return;
            }
        }
        const Screen targets[3] = { S_LIBRARY, S_FAVORITES, S_SETTINGS };
        for (int i = 0; i < 3; ++i) {
            if (spot_hit(SP_QUICK + i, x, y)) {
                g_screen = targets[i];
                g_page = 0.f;
                g_last_screen = g_screen;
                return;
            }
        }
        for (int i = 0; i < SP_ONLINE_N; ++i) {
            if (!spot_hit(SP_ONLINE + i, x, y)) continue;
            g_selected_peer = i;
            int seen = 0;
            for (const auto& p : g_peers) {
                if (!Presence::is_online(p)) continue;
                if (seen++ == i) {
                    open_user_profile(p.username);
                    break;
                }
            }
            return;
        }
        return;
    }
    case S_LIBRARY:
    case S_FAVORITES: {
        if (spot_hit(SP_SEARCH, x, y)) { g_search_focus = true; g_field = -1; return; }
        g_search_focus = false;
        for (int i = 0; i < LIB_ROWS; ++i) {
            if (spot_hit(SP_LIB_FAV + i, x, y)) {
                const std::string id = (g_screen == S_FAVORITES) ? g_fav_ids[i] : g_lib_ids[i];
                if (id.empty()) return;
                Profile::toggle_favorite(g_profile, id);
                save_profile_silent();
                toast(Profile::is_favorite(g_profile, id) ? L"добавлено в избранное" : L"убрано из избранного");
                return;
            }
            if (spot_hit(SP_LIB_INSTALL + i, x, y)) {
                const std::string id = (g_screen == S_FAVORITES) ? g_fav_ids[i] : g_lib_ids[i];
                if (!id.empty()) install_cheat(id);
                return;
            }
            if (spot_hit(SP_LIB_ROW + i, x, y)) {
                const std::string id = (g_screen == S_FAVORITES) ? g_fav_ids[i] : g_lib_ids[i];
                if (id.empty()) return;
                g_profile.favorite_cheat = id;
                save_profile_silent();
                if (const CheatItem* c = Cheats::find(id)) toast(L"активный чит: " + W(c->name));
                return;
            }
        }
        return;
    }
    case S_PROFILE: {
        const wchar_t* animMsg[5] = { L"анимации переключены", L"онлайн-список переключён",
                                      L"значки переключены", L"статистика переключена",
                                      L"звуки переключены" };
        bool* flags[5] = { &g_profile.enable_animations, &g_profile.show_online_list,
                           &g_profile.show_badges, &g_profile.show_stats, &g_profile.enable_sound };
        for (int i = 0; i < 5; ++i)
            if (spot_hit(SP_PROF_TOGGLE + i, x, y)) {
                g_tag_focus = false;
                g_status_focus = false;
                toggle_anim_state(flags[i], animMsg[i]);
                return;
            }
        for (int i = 0; i < AVATAR_COLOR_N; ++i)
            if (spot_hit(SP_PROF_COLOR + i, x, y)) {
                g_profile.avatar_color = i; save_profile_silent(); return;
            }
        for (int i = 0; i < 8; ++i)
            if (spot_hit(SP_PROF_FRAME + i, x, y)) {
                g_profile.avatar_frame = i; save_profile_silent(); return;
            }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_PROF_GLOW + i, x, y)) {
                g_profile.avatar_glow = i;
                save_profile_silent();
                toast(i == 0 ? L"свечение аватара выключено" : (i == 1 ? L"мягкое свечение" : L"сильное свечение"));
                return;
            }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_PROF_SHAPE + i, x, y)) {
                g_profile.avatar_shape = i;
                save_profile_silent();
                toast(i == 0 ? L"форма аватара: круг" : (i == 1 ? L"форма аватара: квадрат" : L"форма аватара: сквиртл"));
                return;
            }
        if (spot_hit(SP_PROF_AVATAR_IMG, x, y)) {
            std::wstring f = browse_file(
                L"Картинки (*.png;*.jpg;*.jpeg;*.bmp;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0Все файлы (*.*)\0*.*\0",
                L"Выберите свою аватарку");
            if (!f.empty()) {
                g_profile.avatar_image = io::to_utf8(f);
                save_profile_silent();
                toast(L"аватарка обновлена: " + f.substr(f.find_last_of(L'\\') + 1));
            }
            return;
        }
        if (spot_hit(SP_PROF_BANNER_IMG, x, y)) {
            std::wstring f = browse_file(
                L"Картинки (*.png;*.jpg;*.jpeg;*.bmp;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0Все файлы (*.*)\0*.*\0",
                L"Выберите свой баннер профиля");
            if (!f.empty()) {
                g_profile.banner_image = io::to_utf8(f);
                save_profile_silent();
                toast(L"баннер обновлён: " + f.substr(f.find_last_of(L'\\') + 1));
            }
            return;
        }
        for (int i = 0; i < 12; ++i)
            if (spot_hit(SP_PROF_NICK + i, x, y)) {
                g_profile.nick_effect = i; save_profile_silent(); return;
            }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_PROF_BG + i, x, y)) {
                g_profile.bg_style = i; save_profile_silent(); return;
            }
        // теги
        for (int i = 0; i < 4; ++i)
            if (spot_hit(SP_PROF_TAG + i, x, y)) {
                if (i < (int)g_profile.tags.size()) {
                    g_profile.tags.erase(g_profile.tags.begin() + i);
                    save_profile_silent();
                    toast(L"тег удалён");
                }
                return;
            }
        if (spot_hit(SP_PROF_TAG_FIELD, x, y)) {
            g_tag_focus = true;
            g_status_focus = false;
            g_search_focus = false;
            return;
        }
        if (spot_hit(SP_PROF_TAG_ADD, x, y)) { add_tag_from_input(); return; }
        if (spot_hit(SP_PROF_BIO, x, y)) {
            g_bio_focus = true; g_yt_focus = false; g_link2_focus = false;
            g_tag_focus = false; g_status_focus = false; return;
        }
        if (spot_hit(SP_PROF_YT, x, y)) {
            g_yt_focus = true; g_bio_focus = false; g_link2_focus = false;
            g_tag_focus = false; g_status_focus = false; return;
        }
        if (spot_hit(SP_PROF_LINK2, x, y)) {
            g_link2_focus = true; g_bio_focus = false; g_yt_focus = false;
            g_tag_focus = false; g_status_focus = false; return;
        }
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_PROF_BANNER_STYLE + i, x, y)) {
                g_banner_style = i; commit_card(); save_profile(); return;
            }
        if (spot_hit(SP_PROF_BANNER, x, y)) {
            g_status_focus = true;
            g_tag_focus = false;
            g_search_focus = false;
            return;
        }
        if (spot_hit(SP_PROF_SAVE, x, y)) { save_profile_silent(); toast(L"профиль сохранён"); return; }
        if (spot_hit(SP_PROF_CUST, x, y)) { open_pc(); return; }
        if (spot_hit(SP_PROF_LOGOUT, x, y)) { logout(); return; }
        g_status_focus = false;
        g_tag_focus = false;
        return;
    }
    case S_ADMIN: {
        if (!is_admin_user()) return;
        if (spot_hit(SP_ADMIN_TAB + 0, x, y)) { g_admin_tab = 0; g_admin_field = -1; return; }
        if (spot_hit(SP_ADMIN_TAB + 1, x, y) && is_owner()) { admin_open_badges(); return; }
        if (spot_hit(SP_ADMIN_TAB + 2, x, y) && is_owner()) { g_admin_tab = 2; g_admin_field = -1; return; }
        if (g_admin_tab == 0) {
            for (int i = 0; i < 3; ++i)
                if (spot_hit(SP_ADMIN_FIELD + i, x, y)) { g_admin_field = i; return; }
            if (spot_hit(SP_ADMIN_PICK, x, y)) {
                std::wstring p = browse_file(L"Изображения (*.png;*.jpg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0Все файлы\0*.*\0",
                                             L"Выберите скриншот");
                if (!p.empty()) { g_ch_img = U(p); toast(L"скриншот выбран"); }
                return;
            }
            if (spot_hit(SP_ADMIN_BROWSE, x, y)) {
                std::wstring f = browse_file(L"DLL (*.dll)\0*.dll\0Все файлы (*.*)\0*.*\0",
                                             L"Выберите DLL чита");
                if (!f.empty()) {
                    g_ch_url = io::to_utf8(f);
                    toast(L"DLL выбрана: " + f.substr(f.find_last_of(L'\\') + 1));
                }
                return;
            }
            if (spot_hit(SP_ADMIN_ADD, x, y)) { admin_add_cheat(); return; }
            for (int i = 0; i < 3; ++i) {
                if (spot_hit(SP_ADMIN_DEL + i, x, y)) {
                    if (i < (int)Cheats::all().size()) {
                        std::string rid = Cheats::all()[i].id;
                        Cheats::remove(rid);
                        toast(L"чит удалён");
                        if (Api::auto_sync()) Api::remove_cheat(rid);
                    }
                    return;
                }
            }
            // сервер
            if (spot_hit(SP_ADMIN_SERVER, x, y)) {
                g_server_focus = true;
                g_admin_field = -1;
                g_server_text = U(Api::base_url());
                return;
            }
            if (spot_hit(SP_ADMIN_PULL, x, y)) {
                if (!io::trim(g_server_text).empty()) Api::set_base_url(W(io::trim(g_server_text)));
                if (!Api::has_server()) { toast(L"укажите адрес сервера", false); return; }
                Api::request_pull();
                toast(L"запрашиваем список с сервера…");
                return;
            }
            if (spot_hit(SP_ADMIN_PUSH, x, y)) {
                if (!io::trim(g_server_text).empty()) Api::set_base_url(W(io::trim(g_server_text)));
                if (!Api::has_server()) { toast(L"укажите адрес сервера", false); return; }
                Api::request_push();
                toast(L"отправляем список на сервер…");
                return;
            }
            if (spot_hit(SP_ADMIN_AUTO, x, y)) {
                Api::set_auto_sync(!Api::auto_sync());
                toast(Api::auto_sync() ? L"автосинхронизация включена" : L"автосинхронизация выключена");
                return;
            }
        } else {
            if (!is_owner()) { g_admin_tab = 0; return; }
            if (spot_hit(SP_ADMIN_FIELD + 0, x, y)) { g_admin_field = 0; return; }
            if (spot_hit(SP_ADMIN_FIELD + 1, x, y)) { g_admin_field = 1; return; }
            if (spot_hit(SP_ADMIN_SHAPE, x, y)) { g_badge_shape = (g_badge_shape + 1) % 3; return; }
            for (int i = 0; i < kBadgeGlyphN; ++i)
                if (spot_hit(SP_ADMIN_GLYPH + i, x, y)) {
                    g_badge_glyph = U(kBadgeGlyphs[i]);
                    return;
                }
            if (spot_hit(SP_ADMIN_ADD, x, y)) { admin_add_badge(); return; }

            for (int i = 0; i < 8; ++i)
                if (spot_hit(SP_ADMIN_USER + i, x, y)) {
                    if (g_admin_sel_off + i < (int)g_admin_users.size())
                        open_badge_modal(W(g_admin_users[g_admin_sel_off + i]));   // клик по пользователю — окно значков
                    return;
                }

            auto granted = badge_grant_rects(true);
            auto grantedIds = admin_granted_ids();
            for (size_t i = 0; i < granted.size() && i < grantedIds.size(); ++i) {
                if (!granted[i].has(x, y)) continue;
                if (!g_admin_user.empty()) {
                    Badges::revoke(g_admin_user, grantedIds[i]); push_badges(io::to_utf8(g_admin_user));
                    toast(L"значок снят");
                    reload_admin_users();
                    if (g_admin_user == W(g_acc.username)) g_my_badges = Badges::for_user(g_admin_user);
                }
                return;
            }

            auto avail = badge_grant_rects(false, (size_t)g_admin_grant_off);
            const auto every = Badges::every();
            for (size_t i = 0; i < avail.size() && g_admin_grant_off + i < every.size(); ++i) {
                if (!avail[i].has(x, y)) continue;
                const Badges::Info& bi = every[g_admin_grant_off + i];
                if (bi.custom && x > avail[i].right() - 20.f) {
                    Cheats::remove_badge(U(bi.id));
                    toast(L"значок удалён");
                    reload_admin_users();
                    return;
                }
                if (g_admin_user.empty()) { toast(L"выберите пользователя", false); return; }
                Badges::grant(g_admin_user, bi.id); push_badges(io::to_utf8(g_admin_user));
                toast(L"значок выдан");
                reload_admin_users();
                if (g_admin_user == W(g_acc.username)) g_my_badges = Badges::for_user(g_admin_user);
                return;
            }
        }
        g_admin_field = -1;
        return;
    }
    case S_SETTINGS: {
        for (int i = 0; i < th::THEME_COUNT; ++i) {
            if (spot_hit(SP_SET_THEME + i, x, y)) { switch_theme(i); return; }
        }
        if (spot_hit(SP_THEME_EDIT, x, y)) { open_editor(); return; }
        if (spot_hit(SP_GUI_OPEN, x, y)) { open_gui(); return; }
        bool* flags[3] = { &g_profile.enable_animations, &g_profile.show_online_list, &g_profile.show_badges };
        const wchar_t* msgs[3] = { L"анимации переключены", L"онлайн-список переключён", L"бейджи переключены" };
        for (int i = 0; i < 3; ++i) {
            if (spot_hit(SP_SET_ROW + i, x, y)) { toggle_anim_state(flags[i], msgs[i]); return; }
        }
        for (int i = 0; i < 2; ++i) {
            if (spot_hit(SP_SET_MODE + i, x, y)) { set_mode(i == 0 ? InjectMode::Auto : InjectMode::ManualMap); return; }
        }
        if (spot_hit(SP_SET_TEST, x, y)) { Api::probe_server(); return; }
        if (spot_hit(SP_PERF, x, y)) {
            g_profile.perf_level = (g_profile.perf_level + 1) % 3;
            save_profile_silent();
            toast(g_profile.perf_level == 0 ? L"полный визуал" : (g_profile.perf_level == 1
                  ? L"быстрый режим: проще свечения и тени" : L"максимум скорости: без частиц"));
            return;
        }
        for (int r = 0; r < 4; ++r)
            for (int i = 0; i < 3; ++i)
                if (spot_hit(ui_seg_spot(r, i), x, y)) {
                    if (r == 0) { g_profile.ui_radius = i; g_ui_rad = i; save_profile_silent(); }
                    else if (r == 1) { g_profile.ui_glass = i; g_ui_glass = i; save_profile_silent(); }
                    else if (r == 2) { g_profile.ui_glow = i; g_ui_glow = i; save_profile_silent(); }
                    else {
                        apply_intro_mode(i);
                        save_loader();
                        toast(i == 2 ? L"заставка выключена"
                                     : (i == 1 ? L"короткая заставка — со следующего запуска"
                                               : L"полная заставка — со следующего запуска"));
                    }
                    return;
                }
        if (spot_hit(SP_SET_LAUNCH, x, y)) { start_injection(false); return; }
        if (spot_hit(SP_SET_FOLDER, x, y)) { open_folder(io::appdata_dir()); return; }
        if (spot_hit(SP_SET_RESET, x, y)) { reset_profile_settings(); return; }
        return;
    }
    case S_ABOUT: {
        if (spot_hit(SP_ABOUT_LINK + 0, x, y)) {
            std::wstring srv = Api::base_url();
            if (srv.empty()) srv = L"https://thewall-server-5hmm.onrender.com";
            open_url(srv);
            return;
        }
        if (spot_hit(SP_ABOUT_LINK + 1, x, y)) { open_folder(io::appdata_dir()); return; }
        return;
    }
    default:
        return;
    }
}

bool in_drag_zone(float x, float y) {
    if (g_theme_popup || g_editor) return false;
    if (!g_logged) return y < 70.f && !spot_hit(SP_THEME_BTN, x, y);
    if (y < TOPBAR - 6.f && x > SIDEBAR + 6.f &&
        !spot_hit(SP_MIN, x, y) && !spot_hit(SP_CLOSE, x, y) &&
        !spot_hit(SP_TOP_USER, x, y)) return true;   // аватарка в шапке — кнопка, не перетаскивание
    if (x < SIDEBAR && y < 70.f) return true;
    return false;
}

bool any_input_at(float x, float y) {
    if (!g_logged) {
        for (int i = 0; i < 3; ++i)
            if (spot_hit(SP_LIB_ROW + i, x, y)) return true;
        return false;
    }
    if (spot_hit(SP_SEARCH, x, y)) return true;
    if (g_screen == S_PROFILE && spot_hit(SP_PROF_BANNER, x, y)) return true;
    if (g_screen == S_ADMIN && is_admin_user()) {
        if (spot_hit(SP_ADMIN_FIELD + 0, x, y)) return true;
        if (spot_hit(SP_ADMIN_FIELD + 1, x, y)) return true;
        if (spot_hit(SP_ADMIN_FIELD + 2, x, y)) return true;
    }
    return false;
}

bool any_spot_at(float x, float y) {
    for (int i = 0; i < SP_COUNT; ++i)
        if (g_spot_ok[i] && g_spot[i].has(x, y)) return true;
    return false;
}

void on_wheel(int delta) {
    if (!g_logged) return;
    if (g_screen == S_ADMIN && is_admin_user()) {
        int step = (delta > 0) ? -1 : 1;
        if (R(CX, 148.f, 800.f, 400.f).has((float)g_mx, (float)g_my)) {
            g_admin_users_off = std::max(0, g_admin_users_off + step);   // клампится при отрисовке
            return;
        }
        if (R(640.f, 170.f, 420.f, 200.f).has((float)g_mx, (float)g_my)) {
            int maxOff = std::max(0, (int)g_admin_users.size() - 8);
            g_admin_sel_off = std::min(maxOff, std::max(0, g_admin_sel_off + step));
            return;
        }
        if (R(640.f, 460.f, 420.f, 150.f).has((float)g_mx, (float)g_my)) {
            int total = (int)Badges::every().size();
            int shown = (int)badge_grant_rects(false, (size_t)g_admin_grant_off).size();
            int maxOff = std::max(0, total - shown);
            g_admin_grant_off = std::min(maxOff, std::max(0, g_admin_grant_off + step));
            return;
        }
    }
    if (g_bm_open) {
        g_bm_scroll += (delta > 0 ? -1.f : 1.f) * 44.f;
        return;
    }
    if (g_screen == S_LIBRARY || g_screen == S_FAVORITES) {
        int step = (delta > 0) ? -1 : 1;
        int next = g_lib_scroll + step;
        if (next < 0) next = 0;
        if (next > g_lib_scroll_max) next = g_lib_scroll_max;
        g_lib_scroll = next;
    }
}

void on_backspace() {
    if (g_theme_popup || g_editor) return;
    if (!g_logged) {
        if (g_field == 0) backspace_utf8(g_user);
        else if (g_field == 1) backspace_utf8(g_pass);
        else if (g_field == 2) backspace_utf8(g_email);
        return;
    }
    if (g_search_focus) { backspace_utf8(g_search); g_lib_scroll = 0; return; }
    if (g_status_focus) { backspace_utf8(g_profile.status_text); return; }
    if (g_tag_focus) { backspace_utf8(g_tag_text); return; }
    if (g_bio_focus) { backspace_utf8(g_bio_text); commit_card(); return; }
    if (g_yt_focus) { backspace_utf8(g_yt_text); commit_card(); return; }
    if (g_link2_focus) { backspace_utf8(g_link2_text); commit_card(); return; }
    if (g_server_focus) { backspace_utf8(g_server_text); return; }
    if (g_screen == S_ADMIN && is_admin_user() && g_admin_field >= 0) {
        if (g_admin_tab == 0) {
            if (g_admin_field == 0) backspace_utf8(g_ch_name);
            else if (g_admin_field == 1) backspace_utf8(g_ch_desc);
            else backspace_utf8(g_ch_url);
        } else {
            if (g_admin_field == 0) backspace_utf8(g_ch_name);
            else backspace_utf8(g_ch_desc);
        }
    }
}

void on_char(wchar_t ch) {
    if (g_theme_popup || g_editor) return;
    if (ch < 32) return;
    if (!g_logged) {
        if (g_field == 0) append_utf8(g_user, ch);
        else if (g_field == 1) append_utf8(g_pass, ch);
        else if (g_field == 2) append_utf8(g_email, ch);
        return;
    }
    if (g_search_focus) { append_utf8(g_search, ch); g_lib_scroll = 0; return; }
    if (g_status_focus) { append_utf8(g_profile.status_text, ch); return; }
    if (g_tag_focus) { append_utf8(g_tag_text, ch); return; }
    if (g_bio_focus) { if (g_bio_text.size() < 160) append_utf8(g_bio_text, ch); return; }
    if (g_yt_focus) { if (g_yt_text.size() < 120) append_utf8(g_yt_text, ch); return; }
    if (g_link2_focus) { if (g_link2_text.size() < 120) append_utf8(g_link2_text, ch); return; }
    if (g_server_focus) { append_utf8(g_server_text, ch); return; }
    if (g_screen == S_ADMIN && is_admin_user() && g_admin_field >= 0) {
        if (g_admin_tab == 0) {
            if (g_admin_field == 0) append_utf8(g_ch_name, ch);
            else if (g_admin_field == 1) append_utf8(g_ch_desc, ch);
            else append_utf8(g_ch_url, ch);
        } else {
            if (g_admin_field == 0) append_utf8(g_ch_name, ch);
            else append_utf8(g_ch_desc, ch);
        }
    }
}

void paste_clipboard() {
    std::string clip = clipboard_text();
    if (clip.empty()) return;
    if (!g_logged) {
        std::string& target = (g_field == 0) ? g_user : (g_field == 1 ? g_pass : g_email);
        target += clip;
        return;
    }
    if (g_search_focus) { g_search += clip; g_lib_scroll = 0; return; }
    if (g_status_focus) { g_profile.status_text += clip; return; }
    if (g_tag_focus) { g_tag_text += clip; return; }
    if (g_bio_focus) { if (g_bio_text.size() < 160) g_bio_text += clip; return; }
    if (g_yt_focus) { if (g_yt_text.size() < 120) g_yt_text += clip; return; }
    if (g_link2_focus) { if (g_link2_text.size() < 120) g_link2_text += clip; return; }
    if (g_server_focus) { g_server_text += clip; return; }
    if (g_screen == S_ADMIN && is_admin_user() && g_admin_field >= 0) {
        if (g_admin_tab == 0) {
            if (g_admin_field == 0) g_ch_name += clip;
            else if (g_admin_field == 1) g_ch_desc += clip;
            else g_ch_url += clip;
        } else {
            if (g_admin_field == 0) g_ch_name += clip;
            else g_ch_desc += clip;
        }
    }
}

void on_tab() {
    if (!g_logged) {
        if (g_reg) g_field = (g_field == 0) ? 2 : (g_field == 2 ? 1 : 0);
        else g_field = (g_field == 0) ? 1 : 0;
        return;
    }
    if (g_search_focus) { g_search_focus = false; g_status_focus = true; return; }
    if (g_status_focus) { g_status_focus = false; g_tag_focus = true; return; }
    if (g_tag_focus) { g_tag_focus = false; g_search_focus = true; return; }
}

void on_escape() {
    if (g_bm_open) { close_badge_modal(); return; }
    if (g_pc_open) { close_pc(); return; }
    if (g_gui_open) { close_gui(); return; }
    if (g_editor) { close_editor(false); return; }
    if (g_theme_popup) { g_theme_popup = false; return; }
    if (g_screen == S_USER) { g_screen = S_HOME; g_page = 0.f; g_last_screen = S_HOME; return; }
    if (g_bio_focus || g_yt_focus || g_link2_focus) {
        commit_card(); save_profile();
        g_bio_focus = g_yt_focus = g_link2_focus = false;
        return;
    }
    g_search_focus = false;
    g_status_focus = false;
    g_tag_focus = false;
    g_server_focus = false;
    if (g_admin_field >= 0) g_admin_field = -1;
}

} // namespace

// ============================== отрисовка кадра ==============================

// ---- замер производительности: сводка раз в 5 секунд в startup.log ----
namespace {
struct PerfStat {
    LARGE_INTEGER freq{}, last{};
    double sum = 0.0, mx = 0.0, sec_acc = 0.0;
    int frames = 0, bg_rebuilds = 0, slow = 0, layered = 0;
    double sec[5] = { 0, 0, 0, 0, 0 };   // фон+эффекты, шапка, страница, оверлеи, вывод
    bool started = false;
};
PerfStat g_perf;
LARGE_INTEGER g_lap_t{};
void perf_lap(int idx) {          // накапливает время между контрольными точками кадра
    LARGE_INTEGER t{}; QueryPerformanceCounter(&t);
    if (g_lap_t.QuadPart == 0) { g_lap_t = t; return; }
    g_perf.sec[idx] += (double)(t.QuadPart - g_lap_t.QuadPart) * 1000.0 / (double)(g_perf.freq.QuadPart ? g_perf.freq.QuadPart : 1);
    g_lap_t = t;
}
LARGE_INTEGER perf_now() { LARGE_INTEGER t{}; QueryPerformanceCounter(&t); return t; }
double perf_ms(LARGE_INTEGER a, LARGE_INTEGER b) {
    return (double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)g_perf.freq.QuadPart;
}
void perf_frame(LARGE_INTEGER t0, LARGE_INTEGER t1) {
    if (!g_perf.started) { QueryPerformanceFrequency(&g_perf.freq); g_perf.started = true; }
    double ms = perf_ms(t0, t1);
    g_perf.sum += ms;
    if (ms > g_perf.mx) g_perf.mx = ms;
    if (ms > 16.7) ++g_perf.slow;
    ++g_perf.frames;
    g_perf.sec_acc += ms;
    if (g_perf.sec_acc >= 5000.0) {
        char buf[256];
        double avg = g_perf.sum / std::max(1, g_perf.frames);
        const double n = std::max(1, g_perf.frames);
        snprintf(buf, sizeof(buf),
                 "perf: fps=%.1f avg=%.2fms max=%.2fms slow(>16.7ms)=%d bgRebuilds=%d layered=%d textMiss=%lld pattern=%d fx=%d",
                 1000.0 * g_perf.frames / g_perf.sec_acc, avg, g_perf.mx, g_perf.slow,
                 g_perf.bg_rebuilds, g_perf.layered, draw::text_miss_count(), g_T.pattern, scene_fx_enabled() ? 1 : 0);
        dbg::mark(buf);
        char buf2[256];
        snprintf(buf2, sizeof(buf2), "perf-sections(ms/frame): bg=%.2f chrome=%.2f page=%.2f overlays=%.2f blit=%.2f",
                 g_perf.sec[0] / n, g_perf.sec[1] / n, g_perf.sec[2] / n, g_perf.sec[3] / n, g_perf.sec[4] / n);
        dbg::mark(buf2);
        for (double& v : g_perf.sec) v = 0.0;
        g_perf.sum = 0.0; g_perf.mx = 0.0; g_perf.sec_acc = 0.0;
        g_perf.frames = 0; g_perf.slow = 0; g_perf.bg_rebuilds = 0; g_perf.layered = 0;
        draw::text_miss_count() = 0;
    }
}
} // namespace

void UI::render(HDC hdc) {
    const LARGE_INTEGER perf_t0 = perf_now();
    g_lap_t = perf_t0;
    static ULONGLONG last = 0;
    ULONGLONG now = GetTickCount64();
    float dt = (last == 0) ? 0.016f : (float)(now - last) / 1000.f;
    last = now;
    if (dt <= 0.f) dt = 0.016f;
    if (dt > 0.5f) dt = 0.5f;

    g_time += dt;
    g_dt = dt;
    g_frame_ema = g_frame_ema * 0.9f + dt * 1000.f * 0.1f;
    // облегчённый режим выключен: весь визуал сохраняется (свечения и тени — полностью)
    draw::lite_mode() = g_profile.perf_level >= 1;
    bool animations = g_logged ? g_profile.enable_animations : true;
    g_dt_anim = animations ? dt : 0.f;
    g_time_anim = animations ? g_time : 0.f;

    g_T = th::blend(g_prev_theme, g_theme, anim::ease_in_out_cubic(g_theme_blend));
    rebuild_layout();
    update_spot_hover();
    update_animations();

    // кадр рисуем в физическом разрешении окна и масштабируем логическую сетку
    // трансформацией — так текст и иконки остаются резкими на любом DPI
    RECT rcClient{};
    GetClientRect(g_hwnd, &rcClient);
    // окно: размер на экране; кадр рисуется в меньшем разрешении, если окно очень большое
    // (GDI+ считает программно — число пикселей определяет скорость). Лишнее растягивается при выводе.
    const int wcw = std::max<LONG>(1, rcClient.right - rcClient.left);
    const int wch = std::max<LONG>(1, rcClient.bottom - rcClient.top);
    const double wpx = (double)wcw * (double)wch;
    const float rs = 1.f;   // полное разрешение: весь визуал без уменьшения (было: ограничение до ~1.6 Мп)
    (void)wpx;
    int cw = std::max(1, (int)std::lround(wcw * rs));
    int ch = std::max(1, (int)std::lround(wch * rs));
    float scale = std::min((float)cw / (float)VW, (float)ch / (float)VH);
    if (scale <= 0.f) scale = 1.f;
    float ox = std::floor(((float)cw - (float)VW * scale) * 0.5f);
    float oy = std::floor(((float)ch - (float)VH * scale) * 0.5f);

    // Кадр — обычный GDI+ битмап в физическом разрешении, создаётся один раз
    // при изменении размера окна (пересоздание каждый кадр — это и была просадка).
    if (!g_frame || (int)g_frame->GetWidth() != cw || (int)g_frame->GetHeight() != ch) {
        if (g_frame) { delete g_frame; g_frame = nullptr; }
        g_frame = new Bitmap(cw, ch, PixelFormat32bppPARGB);
    }
    if (!g_layer) g_layer = new Bitmap(VW, VH, PixelFormat32bppPARGB);

    draw::set_supersample(scale);

    Graphics g(g_frame);
    g_main_gfx = &g;
    static bool first_frame_logged = false;
    if (!first_frame_logged) { first_frame_logged = true; dbg::mark("first frame"); }
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetCompositingQuality(CompositingQualityHighSpeed);
    g.SetInterpolationMode(InterpolationModeBilinear);
    // фон пересобирается только при смене темы/размера окна
    if (!g_bg || g_bg_w != cw + BD_PAD * 2 || g_bg_h != ch + BD_PAD * 2 ||
        std::fabs(g_bg_scale - scale) > 0.001f ||
        g_bg_accent_built != g_accent_pref || g_bg_int_built != g_bg_intensity ||
        (g_theme_blend >= 0.995f && g_bg_theme_built != g_theme) ||
        g_bg_gui_built != g_gui_ver) {
        build_bg_cache(cw, ch, scale, ox, oy);
        apply_custom_bg();
        build_blur(cw, ch);
        g_bg_gui_built = g_gui_ver;
        ++g_perf.bg_rebuilds;
    }
    // заставка полностью закрывает экран — под ней ни фон, ни интерфейс не рисуем:
    // затемнение заставки почти непрозрачное, поэтому хватает сплошной заливки
    const bool cover = !g_intro_off && intro_alpha_now() > 0.97f;
    if (cover) {
        SolidBrush dark(Color(255, 6, 9, 16));
        g.FillRectangle(&dark, 0, 0, cw, ch);
    } else {
        if (g_bg) draw_background(g, cw, ch);
        else { SolidBrush lb(g_T.bgTop); g.FillRectangle(&lb, 0, 0, cw, ch); }
        draw_scene_fx(g, (float)cw, (float)ch);
    }

    perf_lap(0);
    g.TranslateTransform(ox, oy);
    g.ScaleTransform(scale, scale);

    if (!cover) {
    if (g_logged) {
        draw_sidebar(g);
        draw_topbar(g);
    }
    perf_lap(1);

    float ease = anim::ease_out_cubic(g_page);
    // лёгкий «довыброс» в конце — движение перестаёт быть линейным
    ease = std::min(1.f, ease + 0.02f * std::sin(ease * 3.14159265f));
    float alpha = g_logged ? ease : anim::ease_out_cubic(g_login);
    float slide = g_logged ? (1.f - ease) * 18.f : (1.f - anim::ease_out_cubic(g_login)) * 16.f;

    // когда переход завершён, рисуем напрямую в кадр — так дешевле
    bool direct = (alpha >= 0.999f && slide <= 0.01f);

    if (direct) {
        GraphicsState st = g.Save();
        if (!g_logged) draw_login(g);
        else {
            switch (g_screen) {
                case S_HOME:      draw_home(g); break;
                case S_LIBRARY:   draw_library(g, false); break;
                case S_FAVORITES: draw_library(g, true); break;
                case S_PROFILE:   draw_profile(g); break;
                case S_ADMIN:     if (is_admin_user()) draw_admin(g); else draw_home(g); break;
                case S_SETTINGS:  draw_settings(g); break;
                case S_ABOUT:     draw_about(g); break;
                case S_USER:      draw_user_profile(g); break;
            }
        }
        g.Restore(st);
    } else {
        ++g_perf.layered;
        Graphics lg(g_layer);
        lg.Clear(Color(0, 0, 0, 0));
        lg.SetSmoothingMode(SmoothingModeAntiAlias);
        lg.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        lg.SetPixelOffsetMode(PixelOffsetModeHalf);

        GraphicsState st = lg.Save();
        lg.TranslateTransform(0.f, slide);
        if (!g_logged) draw_login(lg);
        else {
            switch (g_screen) {
                case S_HOME:      draw_home(lg); break;
                case S_LIBRARY:   draw_library(lg, false); break;
                case S_FAVORITES: draw_library(lg, true); break;
                case S_PROFILE:   draw_profile(lg); break;
                case S_ADMIN:     if (is_admin_user()) draw_admin(lg); else draw_home(lg); break;
                case S_SETTINGS:  draw_settings(lg); break;
                case S_ABOUT:     draw_about(lg); break;
                case S_USER:      draw_user_profile(lg); break;
            }
        }
        lg.Restore(st);

        ImageAttributes ia;
        ColorMatrix cm = {};
        cm.m[0][0] = 1.f;
        cm.m[1][1] = 1.f;
        cm.m[2][2] = 1.f;
        cm.m[3][3] = alpha;
        cm.m[4][4] = 1.f;
        ia.SetColorMatrix(&cm);
        g.DrawImage(g_layer, Rect(0, 0, VW, VH), 0, 0, VW, VH, UnitPixel, &ia);
    }

    // отклик на клик: два кольца с задержкой, вспышка и частицы, разлетающиеся по кругу
    for (const Ripple& r : g_ripples) {
        float t = r.t / 0.78f;
        if (t >= 1.f) continue;
        float e = anim::ease_out_cubic(t);
        // внешнее кольцо
        float rad = 6.f + 62.f * e;
        Pen p(th::with_alpha(g_T.accent, (int)(90 * (1.f - t))), 1.6f);
        g.DrawEllipse(&p, r.x - rad, r.y - rad, rad * 2.f, rad * 2.f);
        // внутреннее кольцо, чуть позже
        float t2 = std::max(0.f, (t - 0.18f) / 0.82f);
        float rad_out = 4.f + 40.f * anim::ease_out_cubic(t2);
        Pen p2(th::with_alpha(g_T.accent2, (int)(110 * (1.f - t2))), 2.f);
        g.DrawEllipse(&p2, r.x - rad_out, r.y - rad_out, rad_out * 2.f, rad_out * 2.f);
        // вспышка в центре
        float fl = std::max(0.f, 1.f - t * 2.2f);
        if (fl > 0.f) {
            SolidBrush fb(th::with_alpha(Color(255, 255, 255, 255), (int)(120 * fl)));
            g.FillEllipse(&fb, r.x - 6.f, r.y - 6.f, 12.f, 12.f);
        }
        // частицы: 10 штук, разлетаются с замедлением и гаснут
        for (int i = 0; i < 10; ++i) {
            float ang = (float)i * 0.6283f + std::sin((float)i * 7.1f) * 0.25f;
            float spread = 0.55f + 0.45f * std::fmod((float)i * 0.37f, 1.f);
            float d = (14.f + 58.f * e) * spread;
            float sz = 3.6f * (1.f - t) + 0.8f;
            SolidBrush pb(th::with_alpha(i % 2 ? g_T.accent : g_T.accent2, (int)(220 * (1.f - t))));
            g.FillEllipse(&pb, r.x + std::cos(ang) * d - sz * 0.5f, r.y + std::sin(ang) * d - sz * 0.5f, sz, sz);
        }
    }

    perf_lap(2);
    draw_theme_popup(g);
    draw_editor(g);
    draw_gui(g);
    draw_pc(g);
    draw_badge_modal(g);
    draw_toast(g);
    }
    if (!g_intro_off || g_intro_t < g_intro_len) draw_intro(g);

    perf_lap(3);
    // вывод кадра в окно: 1:1 без фильтрации, а если кадр был уменьшен — растягиваем билинейно
    {
        Graphics screen(hdc);
        screen.SetCompositingMode(CompositingModeSourceCopy);
        screen.SetInterpolationMode(cw == wcw && ch == wch ? InterpolationModeNearestNeighbor
                                                           : InterpolationModeBilinear);
        screen.DrawImage(g_frame, 0, 0, wcw, wch);
    }
    perf_lap(4);

    perf_frame(perf_t0, perf_now());

    int want_ms = desired_frame_ms();
    if (want_ms != g_timer_ms && g_hwnd) {
        g_timer_ms = want_ms;
        SetTimer(g_hwnd, 1, (UINT)want_ms, nullptr);
    }
}

// ============================== окно ==============================

namespace {

void to_logical(int px, int py, float& lx, float& ly) {
    RECT rc{};
    GetClientRect(g_hwnd, &rc);
    float cw = (float)std::max<LONG>(1, rc.right - rc.left);
    float ch = (float)std::max<LONG>(1, rc.bottom - rc.top);
    float scale = std::min(cw / (float)VW, ch / (float)VH);
    if (scale <= 0.f) scale = 1.f;
    float ox = (cw - VW * scale) * 0.5f;
    float oy = (ch - VH * scale) * 0.5f;
    lx = ((float)px - ox) / scale;
    ly = ((float)py - oy) / scale;
}

} // namespace

static LRESULT wnd_proc_impl(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

// Любое исключение в обработчике не должно убивать приложение: ловим, пишем
// в журнал и продолжаем работу.
LRESULT CALLBACK UI::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    try {
        return wnd_proc_impl(hwnd, msg, wp, lp);
    } catch (const std::exception& e) {
        dbg::mark(std::string("WND EXCEPTION: ") + e.what());
        return 0;
    } catch (...) {
        dbg::mark("WND EXCEPTION: unknown");
        return 0;
    }
}

static LRESULT wnd_proc_impl(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCCALCSIZE:
        if (wp == TRUE) {
            if (IsZoomed(hwnd)) {
                // при максимизации компенсируем рамку, иначе края окна уезжают за экран
                auto* p = (NCCALCSIZE_PARAMS*)lp;
                int pad = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                p->rgrc[0].left += pad;
                p->rgrc[0].right -= pad;
                p->rgrc[0].top += pad;
                p->rgrc[0].bottom -= pad;
            }
            return 0;
        }
        break;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        try {
            UI::render(hdc);
        } catch (const std::exception& e) {
            dbg::mark(std::string("PAINT EXCEPTION: ") + e.what());
        } catch (...) {
            dbg::mark("PAINT EXCEPTION: unknown");
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;

    case WM_NCHITTEST: {
        if (!IsZoomed(hwnd)) {
            POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &pt);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int b = (int)(6.f * (g_dpi > 0.f ? g_dpi : 1.f));
            bool left = pt.x >= -b && pt.x < b;
            bool right = pt.x <= rc.right + b && pt.x > rc.right - b;
            bool top = pt.y >= -b && pt.y < b;
            bool bottom = pt.y <= rc.bottom + b && pt.y > rc.bottom - b;
            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;
        }
        return HTCLIENT;
    }

    case WM_MOUSEMOVE: {
        if (!g_mouse_tracking) {
            TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            g_mouse_tracking = TrackMouseEvent(&tme) != FALSE;
        }

        float lx, ly;
        to_logical(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), lx, ly);
        g_mx = (int)lx;
        g_my = (int)ly;
        if (g_fe_drag) fe_drag_move(lx, ly);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        if (g_fe_drag) {
            fe_drag_end();
            ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_mouse_tracking = false;
        g_mx = -999;
        g_my = -999;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_SETCURSOR: {
        if (LOWORD(lp) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            float lx, ly;
            to_logical(pt.x, pt.y, lx, ly);
            if (any_input_at(lx, ly)) {
                SetCursor(LoadCursor(nullptr, IDC_IBEAM));
                return TRUE;
            }
            if (any_spot_at(lx, ly)) {
                SetCursor(LoadCursor(nullptr, IDC_HAND));
                return TRUE;
            }
            if (in_drag_zone(lx, ly)) {
                SetCursor(LoadCursor(nullptr, IDC_ARROW));
                return TRUE;
            }
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
            return TRUE;
        }
        break;
    }

    case WM_MOUSEWHEEL: {
        on_wheel(GET_WHEEL_DELTA_WPARAM(wp));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        float lx, ly;
        to_logical(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), lx, ly);
        g_mx = (int)lx;
        g_my = (int)ly;
        if (in_drag_zone(lx, ly)) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        on_click(lx, ly);
        if (g_fe_drag) SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_LBUTTONDBLCLK:
        return 0;

    case WM_CHAR: {
        on_char((wchar_t)wp);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_KEYDOWN: {
        if (!g_intro_off && g_intro_t > 0.45f) { g_intro_t = g_intro_len; g_intro_off = true; sfx::chime(); return 0; }
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (wp == VK_ESCAPE) on_escape();
        else if (wp == VK_BACK) on_backspace();
        else if (wp == VK_TAB) on_tab();
        else if (wp == VK_RETURN) {
            if (!g_logged) do_login();
            else if (g_search_focus) g_search_focus = false;
            else if (g_status_focus) { g_status_focus = false; save_profile_silent(); }
            else if (g_bio_focus || g_yt_focus || g_link2_focus) {
                g_bio_focus = g_yt_focus = g_link2_focus = false;
                commit_card(); save_profile_silent(); toast(L"визитка сохранена");
            }
            else if (g_tag_focus) { add_tag_from_input(); }
            else if (g_server_focus) {
                g_server_focus = false;
                Api::set_base_url(W(io::trim(g_server_text)));
                toast(L"адрес сервера сохранён");
            }
            else if (g_screen == S_ADMIN && is_admin_user() && g_admin_field >= 0) {
                if (g_admin_tab == 0) admin_add_cheat(); else admin_add_badge();
            }
        } else if (ctrl && (wp == 'V' || wp == 'v')) {
            paste_clipboard();
        } else if (ctrl && (wp == 'A' || wp == 'a')) {
            if (g_search_focus) g_search.clear();
            else if (g_status_focus) g_profile.status_text.clear();
            else if (g_tag_focus) g_tag_text.clear();
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_TIMER:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) KillTimer(hwnd, 1);
        else SetTimer(hwnd, 1, (UINT)g_timer_ms, nullptr);
        return 0;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        return 0;

    case WM_GETMINMAXINFO: {
        DefWindowProcW(hwnd, msg, wp, lp);
        auto* mmi = (MINMAXINFO*)lp;
        float scale = g_dpi > 0.f ? g_dpi : 1.f;
        mmi->ptMinTrackSize.x = (LONG)(880.f * scale);
        mmi->ptMinTrackSize.y = (LONG)(560.f * scale);
        return 0;
    }

    case WM_DPICHANGED: {
        g_dpi = (float)HIWORD(wp) / 96.f;
        auto* sug = (RECT*)lp;
        SetWindowPos(hwnd, nullptr, sug->left, sug->top,
                     sug->right - sug->left, sug->bottom - sug->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int UI::run(HINSTANCE h, int n) {
    (void)n;
    // Если предыдущие запуски падали — стартуем в безопасном режиме:
    // без суперсэмплинга, без своих картинок и без анимаций.
    int crashes = dbg::crash_count();
    if (crashes >= 2) {
        g_safe_mode = true;
        dbg::mark("SAFE MODE: crashes=" + std::to_string(crashes));
    }

    GdiplusStartupInput si;
    if (GdiplusStartup(&g_token, &si, nullptr) != Ok) { dbg::mark("gdi+ failed"); return 1; }
    dbg::mark("gdi+ ok");

    Auth::ensure_admin();
    g_restore_pending = Auth::restore_session();
    dbg::mark("auth ok");
    Cheats::load();
    dbg::mark("cheats ok");
    load_custom();
    load_theme();
    load_loader();
    load_gui();
    if (g_safe_mode) g_profile.enable_animations = false;
    init_stars();
    dbg::mark("theme+stars ok");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = UI::wnd_proc;
    wc.hInstance = h;
    wc.lpszClassName = L"TheWallLoaderUI";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.hIcon = (HICON)LoadImageW(h, MAKEINTRESOURCEW(101), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    g_icon = wc.hIcon;

    // масштаб под DPI, чтобы логическая сетка 1100x700 выглядела одинаково
    HDC dc = GetDC(nullptr);
    int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
    if (dpi <= 0) dpi = 96;
    g_dpi = (float)dpi / 96.f;

    int winW = (int)((float)VW * g_dpi);
    int winH = (int)((float)VH * g_dpi);

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = work.left + ((work.right - work.left) - winW) / 2;
    int y = work.top + ((work.bottom - work.top) - winH) / 2;

    // без WS_CAPTION: системный заголовок с линией не рисуется, рисуем свою шапку
    const DWORD style = WS_POPUP | WS_THICKFRAME | WS_SYSMENU |
                        WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    g_hwnd = CreateWindowExW(0, L"TheWallLoaderUI", L"THE WALL LOADER v3",
                             style, x, y, winW, winH,
                             nullptr, nullptr, h, nullptr);
    if (!g_hwnd) {
        GdiplusShutdown(g_token);
        return 1;
    }

    // тёмная рамка/тень и скругления (Win11)
    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof(dark));
    DWORD corner = 2;
    DwmSetWindowAttribute(g_hwnd, 33, &corner, sizeof(corner));
    MARGINS margins = { 0, 0, 0, 0 };
    DwmExtendFrameIntoClientArea(g_hwnd, &margins);

    dbg::mark("window ok");
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    SetForegroundWindow(g_hwnd);
    SetFocus(g_hwnd);
    SetTimer(g_hwnd, 1, (UINT)g_timer_ms, nullptr);

    dbg::mark("message loop");

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    if (g_busy.load()) g_busy = false;
    if (g_acc.valid && g_logged) Presence::go_offline(W(g_acc.username));

    if (g_frame) { delete g_frame; g_frame = nullptr; }
    if (g_layer) { delete g_layer; g_layer = nullptr; }
    if (g_bg) { delete g_bg; g_bg = nullptr; }
    if (g_orb1) { delete g_orb1; g_orb1 = nullptr; }
    if (g_orb2) { delete g_orb2; g_orb2 = nullptr; }
    if (g_frame) { delete g_frame; g_frame = nullptr; }
    for (int i = 0; i < 5; ++i) { delete g_star_brush[i]; g_star_brush[i] = nullptr; }
    Api::shutdown();
    draw::shutdown();

    GdiplusShutdown(g_token);
    return 0;
}
