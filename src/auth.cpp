#include "auth.hpp"
#include "crypto.hpp"
#include "injector.hpp"
#include "json.hpp"

#include <fstream>
#include <sstream>
#include <shlobj.h>
#include <windows.h>
#include <winhttp.h>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>

#pragma comment(lib, "winhttp.lib")

static const wchar_t* API_HOST = L"setting-ixib.onrender.com";
static const char* ADMIN_NAME = "ShowYT";

static std::vector<std::string> g_users_list;
static std::vector<ChatItem> g_chats_cache;
static std::mutex g_cache_mutex;
static std::atomic<bool> g_refreshing_chats{ false };
static std::atomic<bool> g_refreshing_users{ false };

static std::wstring appdata_dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::string wide_to_utf8(const std::wstring& w) {
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (sz <= 1) return {};
    std::string o(sz - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, o.data(), sz, nullptr, nullptr);
    return o;
}

static std::string accounts_path() { return wide_to_utf8(appdata_dir() + L"\\accounts.txt"); }
static std::string session_path()  { return wide_to_utf8(appdata_dir() + L"\\session.txt"); }
static std::string chats_path()    { return wide_to_utf8(appdata_dir() + L"\\chats.txt"); }

static std::string json_escape(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else o += c;
    }
    return o;
}

static void set_timeouts(HINTERNET h) {
    DWORD resolve = 3000, connect = 4000, send = 5000, receive = 8000;
    WinHttpSetOption(h, WINHTTP_OPTION_RESOLVE_TIMEOUT, &resolve, sizeof(resolve));
    WinHttpSetOption(h, WINHTTP_OPTION_CONNECT_TIMEOUT, &connect, sizeof(connect));
    WinHttpSetOption(h, WINHTTP_OPTION_SEND_TIMEOUT, &send, sizeof(send));
    WinHttpSetOption(h, WINHTTP_OPTION_RECEIVE_TIMEOUT, &receive, sizeof(receive));
}

static std::string http_request(const wchar_t* method, const std::wstring& path,
                                const std::string& body = "") {
    std::string result;
    HINTERNET hSession = WinHttpOpen(L"TheWallLoader/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return result;
    set_timeouts(hSession);

    HINTERNET hConnect = WinHttpConnect(hSession, API_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return result; }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, method, path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return result; }

    WinHttpAddRequestHeaders(hRequest, L"Content-Type: application/json\r\n", -1L, WINHTTP_ADDREQ_FLAG_ADD);
    WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0);
    WinHttpReceiveResponse(hRequest, nullptr);

    DWORD sz = 0;
    do {
        WinHttpQueryDataAvailable(hRequest, &sz);
        if (!sz) break;
        std::vector<char> buf(sz);
        DWORD rd = 0;
        WinHttpReadData(hRequest, buf.data(), sz, &rd);
        result.append(buf.data(), rd);
    } while (sz > 0);

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return result;
}

// === локальный кэш ===
static std::vector<ChatItem> load_local_chats() {
    std::vector<ChatItem> res;
    std::ifstream f(chats_path());
    if (!f) return res;

    std::string line;
    std::vector<std::string> buf;
    while (std::getline(f, line)) {
        buf.push_back(line);
        if (buf.size() == 5) {
            ChatItem it;
            it.name = buf[0];
            it.filePath = buf[1];
            it.desc = buf[2];
            it.imagePath = buf[3];
            it.url = buf[4];
            if (!it.name.empty()) res.push_back(it);
            buf.clear();
        }
    }
    return res;
}

static void save_local_chats(const std::vector<ChatItem>& items) {
    std::ofstream out(chats_path(), std::ios::trunc);
    if (!out) return;
    for (const auto& it : items) {
        out << it.name << "\n" << it.filePath << "\n" << it.desc << "\n"
            << it.imagePath << "\n" << it.url << "\n";
    }
}

// === парсинг ответа сервера ===
static std::vector<ChatItem> parse_remote_chats(const std::string& resp) {
    std::vector<ChatItem> remote;
    if (resp.empty() || resp.find('[') == std::string::npos) return remote;

    size_t pos = 0;
    while (true) {
        size_t b = resp.find('{', pos);
        if (b == std::string::npos) break;
        size_t e = resp.find('}', b);
        if (e == std::string::npos) break;
        std::string obj = resp.substr(b + 1, e - b - 1);
        auto field = [&](const std::string& key) -> std::string {
            std::string pat = "\"" + key + "\":\"";
            size_t f = obj.find(pat);
            if (f == std::string::npos) return "";
            size_t vs = f + pat.size();
            size_t ve = obj.find('"', vs);
            return ve == std::string::npos ? "" : obj.substr(vs, ve - vs);
        };
        ChatItem it;
        it.name = field("name");
        it.filePath = field("file");
        it.desc = field("desc");
        it.imagePath = field("img");
        it.url = field("url");
        if (!it.name.empty() && !it.filePath.empty()) remote.push_back(it);
        pos = e + 1;
    }
    return remote;
}

// === аккаунты ===
Account Auth::register_account(const std::string& u, const std::string& email, const std::string& p) {
    Account a;
    if (u.empty() || p.empty() || email.empty()) return a;
    std::string h = sha256(p);

    {
        std::ifstream in(accounts_path());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto pos = line.find('|');
            std::string name = pos == std::string::npos ? line : line.substr(0, pos);
            if (name == u) return a;
        }
    }

    bool is_adm = (u == ADMIN_NAME);
    {
        std::ofstream out(accounts_path(), std::ios::app);
        out << u << "|" << email << "|" << h << "|" << (is_adm ? "1" : "0") << "\n";
    }

    std::string body = "{\"username\":\"" + json_escape(u) + "\",\"email\":\"" +
                       json_escape(email) + "\",\"hash\":\"" + h + "\"}";
    http_request(L"POST", L"/api/register", body);

    a.username = u;
    a.email = email;
    a.is_admin = is_adm;
    a.valid = true;
    a.token = sha256(u + h);
    save_session(a);
    refresh_users(false);
    return a;
}

Account Auth::login(const std::string& u, const std::string& p) {
    Account a;
    std::string h = sha256(p);

    std::ifstream in(accounts_path());
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '|')) parts.push_back(part);
        if (parts.size() >= 4 && parts[0] == u && parts[2] == h) {
            a.username = parts[0];
            a.email = parts[1];
            a.is_admin = (parts[0] == ADMIN_NAME);
            a.valid = true;
            a.token = sha256(u + h);
            save_session(a);
            refresh_chats(false);
            return a;
        }
    }

    std::string body = "{\"username\":\"" + json_escape(u) + "\",\"hash\":\"" + h + "\"}";
    std::string resp = http_request(L"POST", L"/api/login", body);
    if (resp.find("\"ok\":true") != std::string::npos) {
        a.username = u;
        a.email = "";
        a.is_admin = (u == ADMIN_NAME);
        a.valid = true;
        a.token = sha256(u + h);
        save_session(a);
        refresh_chats(false);
    }
    return a;
}

bool Auth::save_session(const Account& a) {
    std::ofstream f(session_path());
    if (!f) return false;
    f << a.username << "\n" << a.email << "\n" << (a.is_admin ? "1" : "0") << "\n" << a.token << "\n";
    return true;
}

Account Auth::load_session() {
    Account a;
    std::ifstream f(session_path());
    if (!f) return a;
    std::string u, e, adm, tok;
    if (!(std::getline(f, u) && std::getline(f, e) && std::getline(f, adm))) return a;
    std::getline(f, tok);
    a.username = u;
    a.email = e;
    a.is_admin = (u == ADMIN_NAME);
    a.token = tok;
    a.valid = !u.empty();
    return a;
}

void Auth::clear_session() { std::remove(session_path().c_str()); }

// === библиотека читов ===
std::vector<ChatItem> Auth::get_chats() {
    std::string resp = http_request(L"GET", L"/api/chats", "");
    std::vector<ChatItem> remote = parse_remote_chats(resp);

    if (!remote.empty()) {
        save_local_chats(remote);
        std::lock_guard<std::mutex> lk(g_cache_mutex);
        g_chats_cache = remote;
        return remote;
    }

    std::lock_guard<std::mutex> lk(g_cache_mutex);
    if (!g_chats_cache.empty()) return g_chats_cache;

    g_chats_cache = load_local_chats();
    return g_chats_cache;
}

bool Auth::add_chat(const std::string& name, const std::string& filePath,
                    const std::string& desc, const std::string& imagePath,
                    const std::string& url) {
    if (name.empty() || filePath.empty()) return false;

    std::string body = "{";
    body += "\"name\":\"" + json_escape(name) + "\",";
    body += "\"file\":\"" + json_escape(filePath) + "\",";
    body += "\"desc\":\"" + json_escape(desc) + "\",";
    body += "\"img\":\"" + json_escape(imagePath) + "\",";
    body += "\"url\":\"" + json_escape(url) + "\"";
    body += "}";

    bool server_ok = false;
    for (int i = 0; i < 3 && !server_ok; ++i) {
        std::string resp = http_request(L"POST", L"/api/chats/add", body);
        if (resp.find("\"ok\":true") != std::string::npos) server_ok = true;
        else std::this_thread::sleep_for(std::chrono::milliseconds(800));
    }

    {
        std::vector<ChatItem> items = load_local_chats();
        bool exists = false;
        for (auto& it : items) {
            if (it.name == name) {
                it.filePath = filePath;
                it.desc = desc;
                it.imagePath = imagePath;
                it.url = url;
                exists = true;
                break;
            }
        }
        if (!exists) {
            ChatItem ni;
            ni.name = name;
            ni.filePath = filePath;
            ni.desc = desc;
            ni.imagePath = imagePath;
            ni.url = url;
            items.push_back(ni);
        }
        save_local_chats(items);

        std::lock_guard<std::mutex> lk(g_cache_mutex);
        g_chats_cache = items;
    }

    return server_ok;
}

bool Auth::remove_chat(const std::string& name) {
    if (name.empty()) return false;

    std::vector<ChatItem> items = load_local_chats();
    std::vector<ChatItem> kept;
    bool removed = false;
    for (const auto& it : items) {
        if (it.name == name) { removed = true; continue; }
        kept.push_back(it);
    }
    save_local_chats(kept);
    {
        std::lock_guard<std::mutex> lk(g_cache_mutex);
        g_chats_cache = kept;
    }

    std::string body = "{\"name\":\"" + json_escape(name) + "\"}";
    std::string resp = http_request(L"POST", L"/api/chats/remove", body);
    return removed || (resp.find("\"ok\":true") != std::string::npos);
}

static void refresh_chats_impl() {
    std::string resp = http_request(L"GET", L"/api/chats", "");
    std::vector<ChatItem> remote = parse_remote_chats(resp);
    if (remote.empty()) return;

    save_local_chats(remote);
    std::lock_guard<std::mutex> lk(g_cache_mutex);
    g_chats_cache = remote;
}

void Auth::refresh_chats(bool blocking) {
    if (g_refreshing_chats.exchange(true)) return;
    if (blocking) {
        refresh_chats_impl();
        g_refreshing_chats.store(false);
    } else {
        std::thread([] {
            refresh_chats_impl();
            g_refreshing_chats.store(false);
        }).detach();
    }
}

static void refresh_users_impl() {
    std::vector<std::string> list;
    std::string resp = http_request(L"GET", L"/api/users", "");
    if (resp.empty() || resp.find('[') == std::string::npos) {
        std::ifstream in(accounts_path());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::vector<std::string> parts;
            std::stringstream ss(line);
            std::string part;
            while (std::getline(ss, part, '|')) parts.push_back(part);
            if (parts.size() >= 4) {
                std::string tag = (parts[0] == ADMIN_NAME) ? " [ADMIN]" : "";
                list.push_back(parts[0] + " | " + parts[1] + tag);
            }
        }
    } else {
        size_t pos = 0;
        while (true) {
            size_t b = resp.find('{', pos);
            if (b == std::string::npos) break;
            size_t e = resp.find('}', b);
            if (e == std::string::npos) break;
            std::string obj = resp.substr(b + 1, e - b - 1);
            auto field = [&](const std::string& key) -> std::string {
                std::string pat = "\"" + key + "\":\"";
                size_t f = obj.find(pat);
                if (f == std::string::npos) return "";
                size_t vs = f + pat.size();
                size_t ve = obj.find('"', vs);
                return ve == std::string::npos ? "" : obj.substr(vs, ve - vs);
            };
            std::string u = field("username"), em = field("email");
            if (!u.empty()) {
                std::string tag = (u == ADMIN_NAME) ? " [ADMIN]" : "";
                list.push_back(u + " | " + em + tag);
            }
            pos = e + 1;
        }
    }
    std::lock_guard<std::mutex> lk(g_cache_mutex);
    g_users_list = list;
}

void Auth::refresh_users(bool blocking) {
    if (g_refreshing_users.exchange(true)) return;
    if (blocking) {
        refresh_users_impl();
        g_refreshing_users.store(false);
    } else {
        std::thread([] {
            refresh_users_impl();
            g_refreshing_users.store(false);
        }).detach();
    }
}

std::vector<std::string> Auth::list_users() {
    std::lock_guard<std::mutex> lk(g_cache_mutex);
    return g_users_list;
}

bool Auth::set_admin_by_email(const Account& actor, const std::string& email, bool admin) {
    (void)actor; (void)email; (void)admin;
    return false;
}
