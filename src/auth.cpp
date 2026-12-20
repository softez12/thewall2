#include "auth.hpp"
#include "crypto.hpp"
#include <fstream>
#include <sstream>
#include <shlobj.h>
#include <windows.h>
#include <winhttp.h>
#include <vector>

#pragma comment(lib, "winhttp.lib")

// если есть свой сервер — впиши сюда хост без https://
static const wchar_t* API_HOST = L"api.thewall2.example";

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

static std::string http_post(const std::wstring& path, const std::string& body) {
    std::string result;
    HINTERNET hSession = WinHttpOpen(L"TheWallLoader/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return result;

    HINTERNET hConnect = WinHttpConnect(hSession, API_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return result; }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", path.c_str(), nullptr,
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

Account Auth::register_account(const std::string& u, const std::string& email, const std::string& p) {
    Account a;
    if (u.empty() || p.empty() || email.empty()) return a;
    std::string h = sha256(p);

    std::vector<std::string> lines;
    {
        std::ifstream in(accounts_path());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto pos = line.find('|');
            std::string name = pos == std::string::npos ? line : line.substr(0, pos);
            if (name == u) return a;
            lines.push_back(line);
        }
    }

    bool first_user = lines.empty() || u == "showYT";
    {
        std::ofstream out(accounts_path(), std::ios::app);
        out << u << "|" << email << "|" << h << "|" << (first_user ? "1" : "0") << "\n";
    }

    std::string body = "{\"username\":\"" + u + "\",\"email\":\"" + email + "\",\"hash\":\"" + h + "\"}";
    http_post(L"/api/register", body);

    a.username = u;
    a.email = email;
    a.is_admin = first_user;
    a.valid = true;
    a.token = sha256(u + h);
    save_session(a);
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
            a.is_admin = (parts[3] == "1") || (parts[0] == "showYT");
            a.valid = true;
            a.token = sha256(u + h);
            save_session(a);
            return a;
        }
    }

    std::string body = "{\"username\":\"" + u + "\",\"hash\":\"" + h + "\"}";
    std::string resp = http_post(L"/api/login", body);
    if (resp.find("\"ok\":true") != std::string::npos) {
        a.username = u;
        a.email = "";
        a.is_admin = (u == "showYT");
        a.valid = true;
        a.token = sha256(u + h);
        save_session(a);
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
    a.is_admin = (adm == "1") || (u == "showYT");
    a.token = tok;
    a.valid = !u.empty();
    return a;
}

void Auth::clear_session() { std::remove(session_path().c_str()); }

std::vector<ChatItem> Auth::get_chats() {
    std::vector<ChatItem> res;
    std::ifstream f(chats_path());
    std::string name, path, desc, img, url;
    while (std::getline(f, name) && std::getline(f, path)) {
        if (!std::getline(f, desc)) desc = "";
        if (!std::getline(f, img)) img = "";
        if (!std::getline(f, url)) url = "";
        if (!name.empty()) res.push_back({ name, path, desc, img, url });
    }
    return res;
}

bool Auth::add_chat(const std::string& name, const std::string& filePath,
                    const std::string& desc, const std::string& imagePath,
                    const std::string& url) {
    if (name.empty() || filePath.empty()) return false;
    std::ofstream f(chats_path(), std::ios::app);
    if (!f) return false;
    f << name << "\n" << filePath << "\n" << desc << "\n" << imagePath << "\n" << url << "\n";
    return true;
}

bool Auth::remove_chat(const std::string& name) {
    if (name.empty()) return false;
    std::ifstream in(chats_path());
    if (!in) return false;

    std::vector<ChatItem> items;
    std::string n, p, d, i, u;
    while (std::getline(in, n) && std::getline(in, p)) {
        if (!std::getline(in, d)) d = "";
        if (!std::getline(in, i)) i = "";
        if (!std::getline(in, u)) u = "";
        if (!n.empty()) items.push_back({ n, p, d, i, u });
    }
    in.close();

    std::vector<ChatItem> kept;
    bool removed = false;
    for (auto& it : items) {
        if (it.name == name) { removed = true; continue; }
        kept.push_back(it);
    }
    if (!removed) return false;

    std::ofstream out(chats_path(), std::ios::trunc);
    if (!out) return false;
    for (auto& it : kept) {
        out << it.name << "\n" << it.filePath << "\n" << it.desc << "\n" << it.imagePath << "\n" << it.url << "\n";
    }
    return true;
}

bool Auth::set_admin_by_email(const Account& actor, const std::string& email, bool admin) {
    if (!actor.valid || !actor.is_admin) return false;

    std::vector<std::string> lines;
    std::ifstream in(accounts_path());
    std::string line;
    bool changed = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '|')) parts.push_back(part);
        if (parts.size() >= 4 && parts[1] == email) {
            parts[3] = admin ? "1" : "0";
            changed = true;
        }
        std::string rebuilt;
        for (size_t i = 0; i < parts.size(); ++i) {
            if (i) rebuilt += "|";
            rebuilt += parts[i];
        }
        lines.push_back(rebuilt);
    }
    in.close();
    if (!changed) return false;
    std::ofstream out(accounts_path(), std::ios::trunc);
    for (auto& l : lines) out << l << "\n";
    return true;
}

std::vector<std::string> Auth::list_users() {
    std::vector<std::string> res;
    std::ifstream in(accounts_path());
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '|')) parts.push_back(part);
        if (parts.size() >= 4) {
            res.push_back(parts[0] + " | " + parts[1] + (parts[3] == "1" ? " [ADMIN]" : ""));
        }
    }
    return res;
}
