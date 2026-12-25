#include "cheats.hpp"
#include "fileio.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cwctype>
#include <cstdlib>

namespace {

std::vector<CheatItem> g_cheats;
std::vector<BadgeItem> g_badges;

std::wstring ch_file() { return io::appdata_dir() + L"\\cheats.txt"; }
std::wstring bd_file() { return io::appdata_dir() + L"\\badges.txt"; }

std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '|') o += "\\p";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') continue;
        else o += c;
    }
    return o;
}

std::string unesc(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            if (s[i + 1] == 'p') { o += '|'; ++i; }
            else if (s[i + 1] == 'n') { o += '\n'; ++i; }
            else o += s[i];
        } else o += s[i];
    }
    return o;
}

std::vector<std::string> split(const std::string& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == d) { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}

// Демо-читы больше не создаём: библиотеку наполняет владелец вручную
// (и дублирует на сервер). Пустой список — нормальное состояние.
bool is_demo(const std::string& id) { return id.rfind("demo-", 0) == 0; }

} // namespace

void Cheats::load() {
    g_cheats.clear();
    g_badges.clear();

    if (!io::exists(ch_file()) && !io::exists(bd_file())) return;

    for (const std::string& line : io::lines(io::read_text(ch_file()))) {
        if (line.empty()) continue;
        auto p = split(line, '|');
        if (p.size() < 6) continue;
        CheatItem c;
        c.id = unesc(p[0]);
        c.name = unesc(p[1]);
        c.desc = unesc(p[2]);
        c.url = unesc(p[3]);
        c.image = unesc(p[4]);
        c.author = unesc(p[5]);
        if (c.id.empty()) c.id = std::to_string(g_cheats.size() + 1);
        g_cheats.push_back(c);
    }

    // одноразовая уборка демо-записей, которые ставили версии <= 3.1
    std::wstring marker = io::appdata_dir() + L"\\no_demo.txt";
    bool cleaned = false;
    if (!io::exists(marker)) {
        size_t before = g_cheats.size();
        g_cheats.erase(std::remove_if(g_cheats.begin(), g_cheats.end(),
                          [](const CheatItem& c) { return is_demo(c.id); }), g_cheats.end());
        cleaned = g_cheats.size() != before;
        io::write_all(marker, "1\n");
    }

    for (const std::string& line : io::lines(io::read_text(bd_file()))) {
        if (line.empty()) continue;
        auto p = split(line, '|');
        if (p.size() < 4) continue;
        BadgeItem b;
        b.id = unesc(p[0]);
        b.label = unesc(p[1]);
        b.color = (unsigned int)strtoul(p[2].c_str(), nullptr, 16);
        b.shape = atoi(p[3].c_str());
        if (p.size() > 4) b.glyph = unesc(p[4]);
        if (b.id.empty()) b.id = std::to_string(g_badges.size() + 1);
        g_badges.push_back(b);
    }

    if (cleaned) save();
}

void Cheats::save() {
    std::string body;
    for (auto& c : g_cheats) {
        body += esc(c.id) + '|' + esc(c.name) + '|' + esc(c.desc) + '|' +
                esc(c.url) + '|' + esc(c.image) + '|' + esc(c.author) + '\n';
    }
    io::write_all(ch_file(), body);

    std::string bbody;
    char buf[16];
    for (auto& b : g_badges) {
        snprintf(buf, sizeof(buf), "%06X", b.color & 0xFFFFFF);
        bbody += esc(b.id) + '|' + esc(b.label) + '|' + buf + '|' + std::to_string(b.shape) +
                 '|' + esc(b.glyph.empty() ? std::string("\xE2\x98\x85") : b.glyph) + '\n';
    }
    io::write_all(bd_file(), bbody);
}

std::vector<CheatItem>& Cheats::all() { return g_cheats; }
std::vector<BadgeItem>& Cheats::badges() { return g_badges; }

void Cheats::add(const CheatItem& c) { g_cheats.push_back(c); save(); }

void Cheats::replace_all(const std::vector<CheatItem>& items) {
    g_cheats = items;
    save();
}

void Cheats::remove(const std::string& id) {
    g_cheats.erase(std::remove_if(g_cheats.begin(), g_cheats.end(),
        [&](const CheatItem& c) { return c.id == id; }), g_cheats.end());
    save();
}

void Cheats::add_badge(const BadgeItem& b) { g_badges.push_back(b); save(); }

void Cheats::remove_badge(const std::string& id) {
    g_badges.erase(std::remove_if(g_badges.begin(), g_badges.end(),
        [&](const BadgeItem& b) { return b.id == id; }), g_badges.end());
    save();
}

const CheatItem* Cheats::find(const std::string& id) {
    for (auto& c : g_cheats) if (c.id == id) return &c;
    return nullptr;
}

void Cheats::update(const CheatItem& c) {
    for (auto& e : g_cheats) {
        if (e.id == c.id) { e = c; save(); return; }
    }
    add(c);
}

std::vector<const CheatItem*> Cheats::search(const std::string& query) {
    std::vector<const CheatItem*> out;
    // Сравниваем в wide-пространстве: так поиск работает и для кириллицы.
    std::wstring q = io::to_wide(query);
    for (auto& ch : q) ch = (wchar_t)towlower(ch);
    for (auto& c : g_cheats) {
        if (q.empty()) { out.push_back(&c); continue; }
        std::wstring hay = io::to_wide(c.name + " " + c.desc + " " + c.author);
        for (auto& ch : hay) ch = (wchar_t)towlower(ch);
        if (hay.find(q) != std::wstring::npos) out.push_back(&c);
    }
    return out;
}
