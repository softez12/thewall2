#include "profile.hpp"
#include <shlobj.h>
#include <fstream>
#include <windows.h>

namespace Profile {
static std::wstring dir() {
    wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring base = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(base.c_str(), nullptr);
    std::wstring d = base + L"\\profiles";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
static std::wstring file_for(const std::wstring& u) { return dir() + L"\\" + u + L".txt"; }

Data load(const std::wstring& u) {
    Data d;
    std::ifstream f(file_for(u));
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('='); if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        std::wstring wv(v.begin(), v.end());
        if (k == "favorite") d.favorite_cheat = wv;
        if (k == "show_online") d.show_online_list = (v == "1");
        if (k == "show_badges") d.show_badges = (v == "1");
        if (k == "animations") d.enable_animations = (v == "1");
        if (k == "theme") d.theme_pref = std::stoi(v);
    }
    return d;
}
void save(const std::wstring& u, const Data& d) {
    std::ofstream f(file_for(u), std::ios::trunc);
    f << "favorite=" << std::string(d.favorite_cheat.begin(), d.favorite_cheat.end()) << "\n";
    f << "show_online=" << (d.show_online_list ? 1 : 0) << "\n";
    f << "show_badges=" << (d.show_badges ? 1 : 0) << "\n";
    f << "animations=" << (d.enable_animations ? 1 : 0) << "\n";
    if (d.theme_pref >= 0) f << "theme=" << d.theme_pref << "\n";
}
}
