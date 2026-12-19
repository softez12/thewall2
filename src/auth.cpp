#include "auth.hpp"
#include "crypto.hpp"
#include <fstream>
#include <sstream>
#include <shlobj.h>
#include <windows.h>
#include <vector>

static std::wstring appdata_dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::string wide_to_utf8(const std::wstring& w) {
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string o(sz - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, o.data(), sz, nullptr, nullptr);
    return o;
}

static std::string accounts_path() { return wide_to_utf8(appdata_dir() + L"\\accounts.txt"); }
static std::string session_path()  { return wide_to_utf8(appdata_dir() + L"\\session.txt"); }
static std::string chats_path()    { return wide_to_utf8(appdata_dir() + L"\\chats.txt"); }

Account Auth::register_local(const std::string& u, const std::string& p) {
    Account a;
    if (u.empty() || p.empty()) return a;
    std::string h = sha256(p);
    {
        std::ifstream in(accounts_path());
        std::string line;
        while (std::getline(in, line)) {
            if (line.size() > u.size() + 1 && line.substr(0, u.size()) == u && line[u.size()] == ':')
                return a;
        }
    }
    {
        std::ofstream out(accounts_path(), std::ios::app);
        out << u << ":" << h << "\n";
    }
    a.username = u;
    a.token = sha256(u + h);
    a.valid = true;
    save_session(a);
    return a;
}

Account Auth::login_local(const std::string& u, const std::string& p) {
    Account a;
    std::string h = sha256(p);
    std::ifstream in(accounts_path());
    std::string line;
    while (std::getline(in, line)) {
        if (line == u + ":" + h) {
            a.username = u;
            a.token = sha256(u + h);
            a.valid = true;
            save_session(a);
            return a;
        }
    }
    return a;
}

bool Auth::save_session(const Account& a) {
    std::ofstream f(session_path());
    if (!f) return false;
    f << a.username << "\n" << a.token << "\n";
    return true;
}

Account Auth::load_session() {
    Account a;
    std::ifstream f(session_path());
    if (!f) return a;
    std::string u, t;
    if (!(std::getline(f, u) && std::getline(f, t))) return a;
    a.username = u;
    a.token = t;
    a.valid = !u.empty();
    return a;
}

void Auth::clear_session() {
    std::remove(session_path().c_str());
}

std::vector<ChatItem> Auth::get_chats() {
    std::vector<ChatItem> res;
    std::ifstream f(chats_path());
    std::string name, path;
    while (std::getline(f, name) && std::getline(f, path)) {
        if (!name.empty()) res.push_back({name, path});
    }
    return res;
}

bool Auth::add_chat(const std::string& name, const std::string& filePath) {
    std::ofstream f(chats_path(), std::ios::app);
    if (!f) return false;
    f << name << "\n" << filePath << "\n";
    return true;
}

bool Auth::is_admin(const Account& a) {
    return a.valid && a.username == "admin";
}
