#include "auth.hpp"
#include "http.hpp"
#include "crypto.hpp"
#include "json.hpp"
#include <fstream>
#include <sstream>
#include <shlobj.h>

static std::string spath() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring w = std::wstring(p) + L"\\TheWall2\\session.json";
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string o(sz - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, o.data(), sz, nullptr, nullptr);
    return o;
}

Account Auth::register_account(const std::string& u, const std::string& p) {
    Account a;
    std::string b = "{\"username\":\"" + u + "\",\"password\":\"" + sha256(p) + "\"}";
    auto r = http_request(L"POST", HOST, REGISTER_PATH, b);
    Json j = Json::parse(r);
    if (j.has("token")) { a.username = u; a.token = j.str("token"); a.valid = true; save_session(a); }
    return a;
}

Account Auth::login(const std::string& u, const std::string& p) {
    Account a;
    std::string b = "{\"username\":\"" + u + "\",\"password\":\"" + sha256(p) + "\"}";
    auto r = http_request(L"POST", HOST, LOGIN_PATH, b);
    Json j = Json::parse(r);
    if (j.has("token")) { a.username = u; a.token = j.str("token"); a.valid = true; save_session(a); }
    return a;
}

bool Auth::save_session(const Account& a) {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    std::ofstream f(spath());
    if (!f) return false;
    f << "{\"username\":\"" << a.username << "\",\"token\":\"" << a.token << "\"}";
    return true;
}

Account Auth::load_session() {
    Account a;
    std::ifstream f(spath());
    if (!f) return a;
    std::stringstream ss; ss << f.rdbuf();
    Json j = Json::parse(ss.str());
    if (j.has("token") && !j.str("token").empty()) {
        a.username = j.str("username");
        a.token = j.str("token");
        a.valid = true;
    }
    return a;
}

void Auth::clear_session() { std::remove(spath().c_str()); }

bool Auth::is_admin(const Account& a) {
    if (!a.valid) return false;
    auto r = http_request(L"GET", HOST, L"/api/v1/me", "", L"application/json",
        std::wstring(a.token.begin(), a.token.end()));
    Json j = Json::parse(r);
    return j.has("admin") && j.o["admin"].b;
}

bool Auth::upload_chat(const Account& a, const std::string& n,
                       const std::string& f, const std::string& i) {
    if (!a.valid) return false;
    std::string b = "{\"name\":\"" + n + "\",\"file\":\"" + f + "\",\"image\":\"" + i + "\"}";
    auto r = http_request(L"POST", HOST, L"/api/v1/chats/upload", b, L"application/json",
        std::wstring(a.token.begin(), a.token.end()));
    Json j = Json::parse(r);
    return j.has("ok") && j.o["ok"].b;
}
