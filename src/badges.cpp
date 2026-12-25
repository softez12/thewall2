#include "badges.hpp"
#include "fileio.hpp"

#include <algorithm>

namespace Badges {
static std::wstring dir() {
    std::wstring d = io::appdata_dir() + L"\\badges";
    io::ensure_dir(d);
    return d;
}
static std::wstring file_for(const std::wstring& u) {
    return dir() + L"\\" + io::to_wide(io::sanitize_name(io::to_utf8(u))) + L".txt";
}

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
    for (const std::string& line : io::lines(io::read_text(file_for(u)))) {
        if (line.empty()) continue;
        out.push_back(io::to_wide(line));
    }
    return out;
}
bool grant(const std::wstring& u, const std::wstring& id) {
    if (!find(id)) return false;
    auto cur = for_user(u);
    if (std::find(cur.begin(), cur.end(), id) != cur.end()) return true;
    cur.push_back(id);
    std::string body;
    for (auto& b : cur) body += io::to_utf8(b) + "\n";
    io::write_all(file_for(u), body);
    return true;
}
bool revoke(const std::wstring& u, const std::wstring& id) {
    auto cur = for_user(u);
    cur.erase(std::remove(cur.begin(), cur.end(), id), cur.end());
    std::string body;
    for (auto& b : cur) body += io::to_utf8(b) + "\n";
    io::write_all(file_for(u), body);
    return true;
}
}
