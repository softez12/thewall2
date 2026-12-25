#include "cheats.hpp"
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <windows.h>
#include <cstdio>

static std::vector<CheatItem> g_cheats;
static std::vector<BadgeItem> g_badges;

static std::wstring dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring d = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
static std::wstring cheats_file() { return dir() + L"\\cheats.txt"; }
static std::wstring badges_file() { return dir() + L"\\badges.txt"; }

static std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '|') o += "\\p";
        else if (c == '\n') o += "\\n";
        else o += c;
    }
    return o;
}
static std::string unesc(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            if (s[i+1] == 'p') { o += '|'; ++i; }
            else if (s[i+1] == 'n') { o += '\n'; ++i; }
            else o += s[i];
        } else o += s[i];
    }
    return o;
}
static std::vector<std::string> split(const std::string& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == d) { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}

void Cheats::load() {
    g_cheats.clear();
    g_badges.clear();
    {
        std::ifstream f(cheats_file());
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto p = split(line, '|');
            if (p.size() < 6) continue;
            CheatItem c;
            c.id = unesc(p[0]); c.name = unesc(p[1]); c.desc = unesc(p[2]);
            c.url = unesc(p[3]); c.image = unesc(p[4]); c.author = unesc(p[5]);
            g_cheats.push_back(c);
        }
    }
    {
        std::ifstream f(badges_file());
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto p = split(line, '|');
            if (p.size() < 4) continue;
            BadgeItem b;
            b.id = unesc(p[0]);
            b.label = unesc(p[1]);
            b.color = (unsigned int)strtoul(p[2].c_str(), nullptr, 16);
            b.shape = atoi(p[3].c_str());
            g_badges.push_back(b);
        }
    }
}

void Cheats::save() {
    {
        std::ofstream f(cheats_file(), std::ios::trunc);
        for (auto& c : g_cheats) {
            f << esc(c.id) << '|' << esc(c.name) << '|' << esc(c.desc) << '|'
              << esc(c.url) << '|' << esc(c.image) << '|' << esc(c.author) << '\n';
        }
    }
    {
        std::ofstream f(badges_file(), std::ios::trunc);
        char buf[16];
        for (auto& b : g_badges) {
            snprintf(buf, sizeof(buf), "%06X", b.color & 0xFFFFFF);
            f << esc(b.id) << '|' << esc(b.label) << '|' << buf << '|' << b.shape << '\n';
        }
    }
}

std::vector<CheatItem>& Cheats::all() { return g_cheats; }
std::vector<BadgeItem>& Cheats::badges() { return g_badges; }

void Cheats::add(const CheatItem& c) { g_cheats.push_back(c); save(); }
void Cheats::remove(const std::string& id) {
    g_cheats.erase(std::remove_if(g_cheats.begin(), g_cheats.end(),
        [&](const CheatItem& c){ return c.id == id; }), g_cheats.end());
    save();
}
void Cheats::add_badge(const BadgeItem& b) { g_badges.push_back(b); save(); }
void Cheats::remove_badge(const std::string& id) {
    g_badges.erase(std::remove_if(g_badges.begin(), g_badges.end(),
        [&](const BadgeItem& b){ return b.id == id; }), g_badges.end());
    save();
}
