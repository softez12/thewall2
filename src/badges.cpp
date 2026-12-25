#include "badges.hpp"
#include <shlobj.h>
#include <fstream>
#include <algorithm>

namespace Badges {
static std::wstring dir() {
    wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring base = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(base.c_str(), nullptr);
    std::wstring d = base + L"\\badges";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
static std::wstring file_for(const std::wstring& u) { return dir() + L"\\" + u + L".txt"; }

const std::vector<BadgeDef>& all() {
    static const std::vector<BadgeDef> v = {
        { L"founder", L"Основатель",    RGB(255,200,60),  L"\u2605" },
        { L"admin",   L"Админ",         RGB(255,80,80),   L"\u2691" },
        { L"mod",     L"Модератор",     RGB(120,200,255), L"\u2694" },
        { L"vip",     L"VIP",           RGB(255,120,220), L"\u2666" },
        { L"tester",  L"Тестер",        RGB(120,255,180), L"\u2699" },
        { L"contrib", L"Контрибьютор",  RGB(180,140,255), L"\u2726" },
        { L"verified",L"Проверен",      RGB(90,200,255),  L"\u2714" },
        { L"early",   L"Ранний доступ", RGB(255,160,90),  L"\u25c6" },
        { L"legend",  L"Легенда",       RGB(255,70,200),  L"\u2620" },
        { L"og",      L"OG",            RGB(255,220,140), L"\u265b" },
    };
    return v;
}
const BadgeDef* find(const std::wstring& id) {
    for (auto& b : all()) if (id == b.id) return &b;
    return nullptr;
}
std::vector<std::wstring> for_user(const std::wstring& u) {
    std::vector<std::wstring> out;
    std::ifstream f(file_for(u));
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        out.emplace_back(line.begin(), line.end());
    }
    return out;
}
bool grant(const std::wstring& u, const std::wstring& id) {
    if (!find(id)) return false;
    auto cur = for_user(u);
    if (std::find(cur.begin(), cur.end(), id) != cur.end()) return true;
    cur.push_back(id);
    std::ofstream f(file_for(u), std::ios::trunc);
    for (auto& b : cur) f << std::string(b.begin(), b.end()) << "\n";
    return true;
}
bool revoke(const std::wstring& u, const std::wstring& id) {
    auto cur = for_user(u);
    cur.erase(std::remove(cur.begin(), cur.end(), id), cur.end());
    std::ofstream f(file_for(u), std::ios::trunc);
    for (auto& b : cur) f << std::string(b.begin(), b.end()) << "\n";
    return true;
}
}
