#include "auth.hpp"
#include "crypto.hpp"
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <algorithm>

static Account g_current;

static std::wstring auth_dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring base = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(base.c_str(), nullptr);
    std::wstring d = base + L"\\users";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::wstring user_file(const std::string& u) {
    std::wstring w(u.begin(), u.end());
    return auth_dir() + L"\\" + w + L".txt";
}

bool Auth::login(const std::string& user, const std::string& pass) {
    if (user.empty() || pass.empty()) return false;
    std::ifstream f(user_file(user));
    if (!f) return false;
    std::string line, storedPass, email;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "pass") storedPass = v;
        if (k == "email") email = v;
    }
    if (storedPass != pass) return false;
    g_current = { true, user, email };
    return true;
}

bool Auth::register_user(const std::string& user,
                         const std::string& email,
                         const std::string& pass) {
    if (user.empty() || pass.empty()) return false;
    std::wstring path = user_file(user);
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) return false;
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << "pass=" << pass << "\n";
    f << "email=" << email << "\n";
    f.close();
    g_current = { true, user, email };
    return true;
}

void Auth::clear_session() { g_current = Account{}; }
Account Auth::current() { return g_current; }

std::vector<std::string> Auth::list_users() {
    std::vector<std::string> out;
    std::wstring d = auth_dir();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((d + L"\\*.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring w = fd.cFileName;
        if (w.size() > 4) w = w.substr(0, w.size() - 4);
        out.emplace_back(w.begin(), w.end());
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

void Auth::ensure_admin() {
    std::wstring path = user_file("ShowYT");
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) return;
    std::ofstream f(path, std::ios::trunc);
    if (!f) return;
    f << "pass=ghj123\n";
    f << "email=admin@thewall.local\n";
    f.close();
}
