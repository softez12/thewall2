#include "badges.hpp"
#include "cheats.hpp"
#include "fileio.hpp"

#include <algorithm>

namespace Badges {

namespace {

std::wstring dir() {
    std::wstring d = io::appdata_dir() + L"\\badges";
    io::ensure_dir(d);
    return d;
}

std::wstring file_for(const std::wstring& u) {
    return dir() + L"\\" + io::to_wide(io::sanitize_name(io::to_utf8(u))) + L".txt";
}

} // namespace

const std::vector<Info>& builtin() {
    static const std::vector<Info> v = {
        { L"founder", L"Основатель",     L"\u2605", 0xFFC83C, 0 },
        { L"admin",   L"Админ",          L"\u2691", 0xFF5050, 0 },
        { L"mod",     L"Модератор",      L"\u2694", 0x78C8FF, 1 },
        { L"vip",     L"VIP",            L"\u2666", 0xFF78DC, 1 },
        { L"tester",  L"Тестер",         L"\u2699", 0x78FFB4, 0 },
        { L"contrib", L"Контрибьютор",   L"\u2726", 0xB48CFF, 1 },
        { L"verified",L"Проверен",       L"\u2714", 0x5AC8FF, 0 },
        { L"early",   L"Ранний доступ",  L"\u25C6", 0xFFA05A, 2 },
        { L"legend",  L"Легенда",        L"\u2620", 0xFF46C8, 2 },
        { L"og",      L"OG",             L"\u265B", 0xFFDC8C, 1 },
        // ещё 10 встроенных значков — выдаются из админки
        { L"beta",    L"Бета-тестер",    L"\u2736", 0x7FD6FF, 1 },
        { L"donor",   L"Донатер",        L"\u2764", 0xFF5C7A, 2 },
        { L"stream",  L"Стример",        L"\u25B6", 0xFF4B4B, 0 },
        { L"elite",   L"Элита",          L"\u269C", 0xF0C040, 0 },
        { L"guard",   L"Страж",          L"\u25C8", 0x46E0C8, 1 },
        { L"veteran", L"Ветеран",        L"\u2756", 0xA0B4FF, 2 },
        { L"pioneer", L"Первопроходец",  L"\u27A4", 0xFF9A4A, 1 },
        { L"lucky",   L"Везунчик",       L"\u2618", 0x8CFF8C, 0 },
        { L"gift",    L"Щедрый",         L"\u273F", 0xFF8AD8, 1 },
        { L"crown",   L"Корона",         L"\u2654", 0xFFD700, 0 },
    };
    return v;
}

std::vector<Info> every() {
    std::vector<Info> out = builtin();
    for (const auto& b : Cheats::badges()) {
        Info i;
        i.id = io::to_wide(b.id);
        i.label = io::to_wide(b.label);
        i.glyph = io::to_wide(b.glyph);
        i.color = b.color;
        i.shape = b.shape;
        i.custom = true;
        out.push_back(i);
    }
    return out;
}

bool find(const std::wstring& id, Info& out) {
    for (const auto& b : builtin())
        if (b.id == id) { out = b; return true; }
    for (const auto& b : Cheats::badges()) {
        if (io::to_wide(b.id) == id) {
            out.id = io::to_wide(b.id);
            out.label = io::to_wide(b.label);
            out.glyph = io::to_wide(b.glyph);
            out.color = b.color;
            out.shape = b.shape;
            out.custom = true;
            return true;
        }
    }
    return false;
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
    if (u.empty() || id.empty()) return false;
    Info tmp;
    if (!find(id, tmp)) return false;
    auto cur = for_user(u);
    if (std::find(cur.begin(), cur.end(), id) != cur.end()) return true;
    cur.push_back(id);
    std::string body;
    for (auto& b : cur) body += io::to_utf8(b) + "\n";
    io::write_all(file_for(u), body);
    return true;
}

bool set_local(const std::wstring& u, const std::vector<std::wstring>& ids) {
    if (u.empty()) return false;
    std::string body;
    for (const auto& b : ids) body += io::to_utf8(b) + "\n";
    return io::write_all(file_for(u), body);
}

bool revoke(const std::wstring& u, const std::wstring& id) {
    auto cur = for_user(u);
    auto it = std::remove(cur.begin(), cur.end(), id);
    if (it == cur.end()) return true;
    cur.erase(it, cur.end());
    std::string body;
    for (auto& b : cur) body += io::to_utf8(b) + "\n";
    io::write_all(file_for(u), body);
    return true;
}

} // namespace Badges
