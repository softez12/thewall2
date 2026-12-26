#include "api.hpp"
#include "log.hpp"

#include <ctime>
#include "cheats.hpp"
#include "fileio.hpp"
#include "json.hpp"

#include <windows.h>
#include <winhttp.h>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <functional>
#include <thread>
#include <map>
#include <cctype>

namespace Api {

namespace {

const std::wstring kDefaultServer = L"https://thewall-server-5hmm.onrender.com";
std::atomic<bool> g_api_missing{false};   // на сервере нет /api/* — не долбим его каждым входом

std::mutex g_mx;                  // защищает g_base/g_token/g_status/g_auto/g_pull
std::wstring g_base;
std::wstring g_token;
bool g_auto = true;
bool g_loaded = false;
std::wstring g_status = L"сервер не настроен";
std::atomic<int> g_state{0};
std::atomic<int> g_event{0};
std::wstring g_event_text;
std::string g_pull_body;
bool g_pull_ready = false;
bool g_pull_silent = false;   // ответ на тихий запрос: без уведомления
std::thread g_thr;

std::wstring config_path() { return io::appdata_dir() + L"\\server.txt"; }

void set_status(const std::wstring& s) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_status = s;
}

struct Url {
    std::wstring host;
    std::wstring prefix;   // может быть пустым, без завершающего '/'
    bool https = true;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
};

bool parse_url(const std::wstring& raw, Url& out) {
    std::wstring u = io::to_wide(io::trim(io::to_utf8(raw)));
    if (u.empty()) return false;
    if (u.rfind(L"https://", 0) == 0) { out.https = true; out.port = INTERNET_DEFAULT_HTTPS_PORT; u = u.substr(8); }
    else if (u.rfind(L"http://", 0) == 0) { out.https = false; out.port = INTERNET_DEFAULT_HTTP_PORT; u = u.substr(7); }
    else { out.https = true; out.port = INTERNET_DEFAULT_HTTPS_PORT; }
    while (!u.empty() && u.back() == L'/') u.pop_back();
    size_t slash = u.find(L'/');
    if (slash == std::wstring::npos) { out.host = u; out.prefix.clear(); }
    else { out.host = u.substr(0, slash); out.prefix = u.substr(slash); }
    return !out.host.empty();
}

// Короткий HTTP-запрос с таймаутами (чтобы фоновый поток не висел).
std::string http_call(const std::wstring& method, const std::wstring& path,
                      const std::string& body, DWORD& code, std::wstring& err) {
    std::string result;
    Url u;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        if (!parse_url(g_base, u)) { err = L"неверный адрес сервера"; return result; }
    }
    std::wstring token;
    { std::lock_guard<std::mutex> lk(g_mx); token = g_token; }

    HINTERNET s = WinHttpOpen(L"TheWallLoader/3.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) { err = L"WinHTTP недоступен"; return result; }
    WinHttpSetTimeouts(s, 6000, 6000, 15000, 15000);

    HINTERNET c = WinHttpConnect(s, u.host.c_str(), u.port, 0);
    if (!c) { WinHttpCloseHandle(s); err = L"нет соединения с сервером"; return result; }

    std::wstring full = (u.prefix.empty() ? std::wstring() : u.prefix) + path;
    DWORD flags = u.https ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET q = WinHttpOpenRequest(c, method.c_str(), full.c_str(), nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!q) {
        WinHttpCloseHandle(c);
        WinHttpCloseHandle(s);
        err = L"не удалось создать запрос";
        return result;
    }

    std::wstring hd = L"Content-Type: application/json\r\nAccept: application/json\r\n";
    if (!token.empty()) hd += L"Authorization: Bearer " + token + L"\r\n";
    WinHttpAddRequestHeaders(q, hd.c_str(), (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);

    BOOL ok = WinHttpSendRequest(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                 body.empty() ? nullptr : (LPVOID)body.data(),
                                 (DWORD)body.size(), (DWORD)body.size(), 0);
    if (ok) ok = WinHttpReceiveResponse(q, nullptr);
    if (!ok) {
        err = L"сервер не отвечает";
        WinHttpCloseHandle(q);
        WinHttpCloseHandle(c);
        WinHttpCloseHandle(s);
        return result;
    }

    code = 0;
    DWORD len = sizeof(code);
    WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &code, &len, WINHTTP_NO_HEADER_INDEX);

    DWORD avail = 0;
    do {
        avail = 0;
        if (!WinHttpQueryDataAvailable(q, &avail)) break;
        if (!avail) break;
        std::vector<char> buf(avail);
        DWORD rd = 0;
        if (!WinHttpReadData(q, buf.data(), avail, &rd)) break;
        result.append(buf.data(), rd);
    } while (avail > 0);

    WinHttpCloseHandle(q);
    WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return result;
}

std::string jesc(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': break;
        case '\t': o += "\\t"; break;
        default:
            if ((unsigned char)c < 0x20) o += ' ';
            else o += c;
        }
    }
    return o;
}

std::string cheats_json(const std::vector<CheatItem>& v) {
    std::string b = "{\"cheats\":[";
    for (size_t i = 0; i < v.size(); ++i) {
        const CheatItem& c = v[i];
        if (i) b += ',';
        b += "{\"id\":\"" + jesc(c.id) + "\",\"name\":\"" + jesc(c.name) +
             "\",\"desc\":\"" + jesc(c.desc) + "\",\"url\":\"" + jesc(c.url) +
             "\",\"image\":\"" + jesc(c.image) + "\",\"author\":\"" + jesc(c.author) + "\"}";
    }
    b += "]}";
    return b;
}

bool parse_cheats(const std::string& body, std::vector<CheatItem>& out) {
    if (body.empty()) return false;
    Json j = Json::parse(body);
    const std::vector<Json>* arr = nullptr;
    if (j.type == Json::ARR) arr = &j.a;
    else if (j.type == Json::OBJ) {
        auto it = j.o.find("cheats");
        if (it != j.o.end() && it->second.type == Json::ARR) arr = &it->second.a;
    }
    if (!arr) return false;
    out.clear();
    for (const auto& e : *arr) {
        if (e.type != Json::OBJ) continue;
        CheatItem c;
        c.id = e.str("id");
        c.name = e.str("name");
        c.desc = e.str("desc");
        c.url = e.str("url");
        c.image = e.str("image");
        c.author = e.str("author");
        if (c.id.empty()) c.id = "srv-" + std::to_string(out.size() + 1);
        if (c.name.empty()) continue;
        out.push_back(c);
    }
    return true;
}

void launch(std::function<void()> job) {
    if (g_thr.joinable()) g_thr.join();
    // фоновый поток не должен ронять приложение: всё ловим и пишем в журнал
    g_thr = std::thread([job]() {
        try {
            job();
        } catch (const std::exception& e) {
            dbg::mark(std::string("API thread exception: ") + e.what());
            g_state = 3;
            g_event_text = L"сбой фонового запроса";
            g_event = 3;
        } catch (...) {
            dbg::mark("API thread exception: unknown");
            g_state = 3;
            g_event_text = L"сбой фонового запроса";
            g_event = 3;
        }
    });
}

} // namespace

void save_config_locked();

void load_config() {
    std::lock_guard<std::mutex> lk(g_mx);
    g_loaded = true;
    g_base.clear();
    g_token.clear();
    g_auto = true;
    std::string text = io::read_text(config_path());
    int i = 0;
    for (const std::string& line : io::lines(text)) {
        std::string v = io::trim(line);
        if (i == 0) g_base = io::to_wide(v);
        else if (i == 1) g_token = io::to_wide(v);
        else if (i == 2) g_auto = (v != "0");
        ++i;
    }
    // старый адрес сервера из ранних версий переезжает на текущий сервер проекта
    if (g_base.empty() || g_base == L"https://setting-ixib.onrender.com") {
        g_base = kDefaultServer;   // сервер проекта по умолчанию
        save_config_locked();
    }
    if (g_base.empty()) g_status = L"сервер не настроен";
    else g_status = io::to_wide(io::sanitize_name(io::to_utf8(g_base))) + L" · готов к синхронизации";
}

void save_config_locked() {
    std::string body = io::to_utf8(g_base) + "\n" + io::to_utf8(g_token) + "\n" + (g_auto ? "1" : "0") + "\n";
    io::write_all(config_path(), body);
}

std::wstring base_url() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_base;
}

void set_base_url(const std::wstring& url) {
    {
        std::lock_guard<std::mutex> lk(g_mx);
        g_base = url;
        g_api_missing = false;
        while (!g_base.empty() && g_base.back() == L'/') g_base.pop_back();
        g_status = g_base.empty() ? L"сервер не настроен" : L"адрес сохранён";
        save_config_locked();
    }
    g_state = 0;
}

bool auto_sync() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_auto;
}

void set_auto_sync(bool on) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_auto = on;
    save_config_locked();
}

bool has_server() {
    std::lock_guard<std::mutex> lk(g_mx);
    return !g_base.empty();
}

void upload_cheats(const std::vector<CheatItem>& items) {
    if (items.empty() || !has_server()) return;
    std::vector<CheatItem> copy = items;
    std::thread([copy]() {
        try {
        for (const CheatItem& c : copy) {
            DWORD code = 0;
            std::wstring err;
            std::string body = "{\"cheat\":{\"id\":\"" + jesc(c.id) + "\",\"name\":\"" + jesc(c.name) +
                               "\",\"desc\":\"" + jesc(c.desc) + "\",\"url\":\"" + jesc(c.url) +
                               "\",\"image\":\"" + jesc(c.image) + "\",\"author\":\"" + jesc(c.author) +
                               "\"}}";
            http_call(L"POST", L"/api/cheats/add", body, code, err);
            if (code < 200 || code >= 300) {
                // сервер отказал (чаще 401 — на сервере задан API_TOKEN, а в лаунчере токена нет)
                std::lock_guard<std::mutex> lk(g_mx);
                g_event_text = L"сервер не принял чит (код " + std::to_wstring(code) +
                               (code == 401 ? L": нужен токен" : L"") + L")";
                g_event = 3;
                break;
            }
        }
        } catch (...) { dbg::mark("cheats upload failed"); }
    }).detach();
}

void upload_cheat(const CheatItem& c) {
    std::vector<CheatItem> v{ c };
    upload_cheats(v);
}

void remove_cheat(const std::string& id) {
    if (!has_server()) return;
    std::string body = "{\"id\":\"" + jesc(id) + "\"}";
    std::thread([body]() {
        try {
            DWORD code = 0;
            std::wstring err;
            http_call(L"POST", L"/api/cheats/remove", body, code, err);
        } catch (...) { dbg::mark("cheat remove failed"); }
    }).detach();
}

void request_pull(bool silent) {
    if (!has_server()) return;
    if (g_api_missing.load()) return;
    if (g_state.load() == 1) return;
    g_state = 1;
    if (!silent) set_status(L"скачиваем список с сервера…");
    // отдельный поток: launch() ждёт предыдущий запрос и мог подвесить интерфейс
    std::thread([silent] {
        try {
        DWORD code = 0;
        std::wstring err;
        std::string body = http_call(L"GET", L"/api/cheats", "", code, err);
        std::lock_guard<std::mutex> lk(g_mx);
        if (code >= 200 && code < 300 && !body.empty()) {
            g_pull_body = body;
            g_pull_ready = true;
            g_pull_silent = silent;
            g_state = 2;
            g_status = L"список получен";
        } else {
            g_state = 3;
            if (code == 404) {
                g_api_missing = true;
                g_status = L"на сервере нет /api/cheats — там запущен не server/app.py";
            } else
                g_status = err.empty() ? (L"ошибка сервера: " + std::to_wstring(code)) : err;
            if (!silent) {
                g_event_text = g_status;
                g_event = 3;
            }
        }
        } catch (...) {
            std::lock_guard<std::mutex> lk(g_mx);
            g_state = 3;
        }
    }).detach();
}

void request_push() {
    if (!has_server()) return;
    if (g_state.load() == 1) return;
    g_state = 1;
    set_status(L"отправляем список на сервер…");
    launch([] {
        std::string body = cheats_json(Cheats::all());
        DWORD code = 0;
        std::wstring err;
        std::string resp = http_call(L"POST", L"/api/cheats", body, code, err);
        std::lock_guard<std::mutex> lk(g_mx);
        if (code >= 200 && code < 300) {
            g_state = 2;
            g_status = L"список сохранён на сервере";
            g_event_text = L"синхронизация: список сохранён на сервере";
            g_event = 2;
        } else {
            g_state = 3;
            g_status = err.empty() ? (L"ошибка сервера: " + std::to_wstring(code)) : err;
            g_event_text = L"сервер: " + g_status;
            g_event = 3;
        }
        (void)resp;
    });
}

namespace {

std::string json_escape(const std::string& in) {
    std::string o;
    for (char ch : in) {
        if (ch == '"' || ch == '\\') { o += '\\'; o += ch; }
        else if (ch == '\n' || ch == '\r') o += ' ';
        else o += ch;
    }
    return o;
}

// достаём строковое поле из ответа (простой поиск, формат ответа наш)
bool json_str(const std::string& body, const char* key, std::string& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = body.find(pat);
    if (p == std::string::npos) return false;
    p = body.find(':', p + pat.size());
    if (p == std::string::npos) return false;
    ++p;
    while (p < body.size() && (body[p] == ' ' || body[p] == '\t')) ++p;
    if (p >= body.size() || body[p] != '"') return false;
    ++p;
    std::string v;
    while (p < body.size() && body[p] != '"') {
        if (body[p] == '\\' && p + 1 < body.size()) { v += body[p + 1]; p += 2; continue; }
        v += body[p++];
    }
    out = v;
    return true;
}

bool json_ok(const std::string& body) { return body.find("\"ok\":true") != std::string::npos ||
                                              body.find("\"ok\": true") != std::string::npos; }

} // namespace

bool server_register(const std::string& user, const std::string& pass,
                     const std::string& email, std::string& err) {
    DWORD code = 0;
    std::wstring werr;
    std::string body = "{\"username\":\"" + json_escape(user) + "\",\"password\":\"" +
                       json_escape(pass) + "\",\"email\":\"" + json_escape(email) + "\"}";
    std::string resp = http_call(L"POST", L"/api/register", body, code, werr);
    if (code == 0) { err = "нет связи с сервером (" + io::to_utf8(werr) + ")"; return false; }
    if (json_ok(resp)) return true;
    std::string msg;
    if (json_str(resp, "error", msg)) err = msg;
    else if (code == 404) err = "сервер устарел: нет /api/register (передеплой server/app.py)";
    else err = "сервер отклонил регистрацию (код " + std::to_string(code) + ")";
    return false;
}

bool server_login(const std::string& user, const std::string& pass,
                  std::string& email, std::string& err) {
    DWORD code = 0;
    std::wstring werr;
    std::string body = "{\"username\":\"" + json_escape(user) + "\",\"password\":\"" +
                       json_escape(pass) + "\"}";
    std::string resp = http_call(L"POST", L"/api/login", body, code, werr);
    if (code == 0) { err = "нет связи с сервером (" + io::to_utf8(werr) + ")"; return false; }
    if (json_ok(resp)) {
        json_str(resp, "email", email);
        return true;
    }
    std::string msg;
    if (json_str(resp, "error", msg)) err = msg;
    else if (code == 404) err = "сервер устарел: нет /api/login (передеплой server/app.py)";
    else err = "сервер отклонил вход (код " + std::to_string(code) + ")";
    return false;
}

namespace {
// ---- профиль на сервере ----
// Текст профиля (с картинками в base64) уходит одной очередью: если сохраняли несколько раз,
// уходит самая свежая версия, и старая не перетирает новую.
std::string json_full_escape(const std::string& in) {
    std::string o;
    o.reserve(in.size() + 16);
    for (unsigned char ch : in) {
        if (ch == '"' || ch == '\\') { o += '\\'; o += (char)ch; }
        else if (ch == '\n') o += "\\n";
        else if (ch == '\r') o += "\\r";
        else if (ch == '\t') o += "\\t";
        else if (ch < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", ch);
            o += buf;
        } else o += (char)ch;
    }
    return o;
}

std::string pct_encode(const std::string& in) {
    std::string o;
    char buf[4];
    for (unsigned char ch : in) {
        if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') o += (char)ch;
        else { snprintf(buf, sizeof(buf), "%%%02X", ch); o += buf; }
    }
    return o;
}

std::mutex g_prof_mx;
bool g_prof_pending = false;
bool g_prof_worker = false;
std::string g_prof_pend_user, g_prof_pend_text;
struct FetchedProfile { int code = 0; std::string text; };
std::map<std::string, FetchedProfile> g_prof_fetched;
std::map<std::string, FetchedProfile> g_badge_fetched;

std::mutex g_pres_mx;
std::string g_pres_text;
long long g_pres_last = 0;
} // namespace

void presence_push(const std::string& user, const std::string& fav, long long epoch, const std::string& style) {
    if (user.empty() || !has_server()) return;
    std::string body = "{\"username\":\"" + json_escape(user) + "\",\"favorite\":\"" +
                       json_escape(fav) + "\",\"epoch\":" + std::to_string(epoch) +
                       ",\"style\":\"" + json_escape(style) + "\",\"online\":true}";
    std::thread([body]() {
        try {
            DWORD code = 0;
            std::wstring err;
            http_call(L"POST", L"/api/presence", body, code, err);
        } catch (...) { dbg::mark("presence_push failed"); }
    }).detach();
}

void request_presence() {
    if (!has_server()) return;
    {
        std::lock_guard<std::mutex> lk(g_pres_mx);
        long long now = (long long)time(nullptr);
        if (now - g_pres_last < 5) return;   // не чаще раза в 5 секунд (опрос каждые 6 с)
        g_pres_last = now;
    }
    std::thread([]() {
        try {
            DWORD code = 0;
            std::wstring err;
            std::string body = http_call(L"GET", L"/api/presence?fmt=lines", "", code, err);
            if (code == 200) {
                std::lock_guard<std::mutex> lk(g_pres_mx);
                g_pres_text = body;
            }
        } catch (...) { dbg::mark("presence fetch failed"); }
    }).detach();
}

std::mutex g_users_mx;
std::vector<std::string> g_users_names;
std::vector<ServerUser> g_users_list;
long long g_users_last = 0;

void request_users() {
    if (!has_server()) return;
    {
        std::lock_guard<std::mutex> lk(g_users_mx);
        long long now = (long long)time(nullptr);
        if (now - g_users_last < 10) return;   // не чаще раза в 10 секунд
        g_users_last = now;
    }
    std::thread([]() {
        try {
            DWORD code = 0;
            std::wstring err;
            std::string body = http_call(L"GET", L"/api/users", "", code, err);
            if (code != 200) return;
            // ответ: {"users":[{"username":"...", ...}, ...]} — сервер пишет json с пробелами,
            // поэтому разбираем настоящим парсером, а не поиском подстроки
            std::vector<std::string> names;
            std::vector<ServerUser> list;
            Json root = Json::parse(body);
            if (root.type == Json::OBJ && root.o.count("users") && root.o["users"].type == Json::ARR) {
                for (const Json& u : root.o["users"].a) {
                    if (u.type != Json::OBJ || !u.o.count("username")) continue;
                    ServerUser su;
                    su.name = u.o.at("username").s;
                    if (su.name.empty()) continue;
                    if (u.o.count("email")) su.email = u.o.at("email").s;
                    if (u.o.count("created")) su.created = (long long)u.o.at("created").n;
                    names.push_back(su.name);
                    list.push_back(su);
                }
            }
            std::lock_guard<std::mutex> lk(g_users_mx);
            g_users_names = names;
            g_users_list = list;
        } catch (...) { dbg::mark("users fetch failed"); }
    }).detach();
}

std::vector<ServerUser> server_user_list() {
    std::lock_guard<std::mutex> lk(g_users_mx);
    return g_users_list;
}

std::vector<std::string> server_users() {
    std::lock_guard<std::mutex> lk(g_users_mx);
    return g_users_names;
}

std::string presence_text() {
    std::lock_guard<std::mutex> lk(g_pres_mx);
    return g_pres_text;
}

void probe_server() {
    if (!has_server()) {
        std::lock_guard<std::mutex> lk(g_mx);
        g_event_text = L"адрес сервера не задан";
        g_event = 3;
        return;
    }
    set_status(L"проверяем сервер…");
    std::thread([]() {
        try {
        DWORD code = 0;
        std::wstring err;
        std::string body = http_call(L"GET", L"/api/health", "", code, err);
        DWORD code2 = 0;
        std::wstring err2;
        std::string cheats = http_call(L"GET", L"/api/cheats", "", code2, err2);
        std::wstring msg;
        if (code == 0) msg = L"сервер не отвечает: " + err;
        else {
            msg = L"/api/health → " + std::to_wstring(code);
            msg += L" · /api/cheats → " + (code2 ? std::to_wstring(code2) : std::wstring(L"нет связи"));
            if (code2 == 200) msg += L" · API работает";
            else if (code2 == 404) msg += L" · на сервере не запущен server/app.py";
            else if (code2 == 401) msg += L" · нужен токен (API_TOKEN)";
        }
        std::lock_guard<std::mutex> lk(g_mx);
        g_state = (code2 == 200) ? 2 : 3;
        g_status = msg;
        g_event_text = msg;
        g_event = (code2 == 200) ? 1 : 3;
        } catch (...) { dbg::mark("probe failed"); }
    }).detach();
}

int tick() {
    bool pulled = false;
    bool silent = false;
    std::string body;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        if (g_pull_ready) {
            g_pull_ready = false;
            body = g_pull_body;
            g_pull_body.clear();
            silent = g_pull_silent;
            pulled = true;
        }
    }
    if (pulled) {
        std::vector<CheatItem> items;
        if (parse_cheats(body, items)) {
            // слияние: локальные читы, которых нет на сервере, остаются у нас
            std::vector<CheatItem> local = Cheats::all();
            std::vector<CheatItem> merged = local;
            std::vector<CheatItem> missing;
            for (const CheatItem& s : items) {
                bool found = false;
                for (const CheatItem& l : local)
                    if (l.id == s.id) { found = true; break; }
                if (!found) merged.push_back(s);
            }
            for (const CheatItem& l : local) {
                bool found = false;
                for (const CheatItem& s : items)
                    if (s.id == l.id) { found = true; break; }
                if (!found) missing.push_back(l);
            }
            Cheats::replace_all(merged);
            upload_cheats(missing);   // свои — на сервер, чужое не трогаем
            if (silent) return 0;   // регулярное обновление — без уведомления
            {
                std::lock_guard<std::mutex> lk(g_mx);
                g_event_text = L"библиотека: " + std::to_wstring(merged.size()) +
                               L" читов (с сервера " + std::to_wstring(items.size()) + L")";
            }
            return 1;
        }
        {
            std::lock_guard<std::mutex> lk(g_mx);
            g_state = 3;
            g_status = L"сервер вернул неожиданный ответ";
            g_event_text = g_status;
        }
        return 3;
    }
    return g_event.exchange(0);
}

std::wstring event_text() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_event_text;
}

std::wstring status() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_status;
}

int state() { return g_state.load(); }

void shutdown() {
    if (g_thr.joinable()) g_thr.join();
}

} // namespace Api

namespace Api {

void profile_push(const std::string& user, const std::string& text) {
    if (user.empty() || !has_server()) return;
    std::lock_guard<std::mutex> lk(g_prof_mx);
    g_prof_pend_user = user;
    g_prof_pend_text = text;
    g_prof_pending = true;
    if (g_prof_worker) return;
    g_prof_worker = true;
    std::thread([]() {
        for (;;) {
            std::string u, t;
            {
                std::lock_guard<std::mutex> lk2(g_prof_mx);
                if (!g_prof_pending) { g_prof_worker = false; return; }
                u = g_prof_pend_user;
                t = g_prof_pend_text;
                g_prof_pending = false;
            }
            try {
                std::string body = "{\"username\":\"" + json_escape(u) + "\",\"text\":\"" + json_full_escape(t) + "\"}";
                DWORD code = 0;
                std::wstring err;
                http_call(L"POST", L"/api/profile", body, code, err);
                if (code == 0) dbg::mark("profile push: нет связи");
            } catch (...) { dbg::mark("profile push failed"); }
        }
    }).detach();
}

void request_profile(const std::string& user) {
    if (user.empty() || !has_server()) return;
    std::thread([user]() {
        try {
            DWORD code = 0;
            std::wstring err;
            std::string body = http_call(L"GET", L"/api/profile?username=" + io::to_wide(pct_encode(user)), "", code, err);
            std::lock_guard<std::mutex> lk(g_prof_mx);
            if (code == 200 || code == 404) {
                FetchedProfile fp;
                fp.code = (int)code;
                fp.text = (code == 200) ? body : std::string();
                g_prof_fetched[user] = fp;
            }
        } catch (...) { dbg::mark("profile fetch failed"); }
    }).detach();
}

bool take_profile(const std::string& user, int& code, std::string& text) {
    std::lock_guard<std::mutex> lk(g_prof_mx);
    auto it = g_prof_fetched.find(user);
    if (it == g_prof_fetched.end()) return false;
    code = it->second.code;
    text = it->second.text;
    g_prof_fetched.erase(it);
    return true;
}

} // namespace Api

namespace Api {

// --- значки на сервере: выдаёт только владелец (admin + admin_hash = хеш его пароля) ---
void badges_push(const std::string& admin, const std::string& admin_hash,
                 const std::string& target, const std::vector<std::string>& ids) {
    if (admin.empty() || admin_hash.empty() || target.empty() || !has_server()) return;
    std::string arr = "[";
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i) arr += ",";
        arr += "\"" + json_full_escape(ids[i]) + "\"";
    }
    arr += "]";
    std::string body = "{\"admin\":\"" + json_escape(admin) + "\",\"admin_hash\":\"" + json_escape(admin_hash) +
                       "\",\"target\":\"" + json_escape(target) + "\",\"badges\":" + arr + "}";
    std::thread([body]() {
        try {
            DWORD code = 0;
            std::wstring err;
            http_call(L"POST", L"/api/badges", body, code, err);
            if (code == 0) dbg::mark("badges push: нет связи");
        } catch (...) { dbg::mark("badges push failed"); }
    }).detach();
}

void request_badges(const std::string& user) {
    if (user.empty() || !has_server()) return;
    std::thread([user]() {
        try {
            DWORD code = 0;
            std::wstring err;
            std::string body = http_call(L"GET", L"/api/badges?username=" + io::to_wide(pct_encode(user)), "", code, err);
            std::lock_guard<std::mutex> lk(g_prof_mx);
            if (code == 200 || code == 404) {
                FetchedProfile fp;
                fp.code = (int)code;
                fp.text = (code == 200) ? body : std::string();
                g_badge_fetched[user] = fp;
            }
        } catch (...) { dbg::mark("badges fetch failed"); }
    }).detach();
}

bool take_badges(const std::string& user, int& code, std::string& text) {
    std::lock_guard<std::mutex> lk(g_prof_mx);
    auto it = g_badge_fetched.find(user);
    if (it == g_badge_fetched.end()) return false;
    code = it->second.code;
    text = it->second.text;
    g_badge_fetched.erase(it);
    return true;
}

} // namespace Api
