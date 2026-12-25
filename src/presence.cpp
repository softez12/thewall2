#include "presence.hpp"
#include "badges.hpp"
#include <shlobj.h>
#include <fstream>
#include <ctime>
#include <windows.h>

namespace Presence {

static std::wstring dir() {
    wchar_t p[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p);
    std::wstring base = std::wstring(p) + L"\\TheWall2";
    CreateDirectoryW(base.c_str(), nullptr);
    std::wstring d = base + L"\\presence";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

static std::wstring now_iso() {
    time_t t = time(nullptr);
    struct tm g;
    gmtime_s(&g, &t);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &g);
    std::wstring w;
    for (int i = 0; buf[i] && i < 31; ++i) w.push_back((wchar_t)buf[i]);
    return w;
}

static std::wstring file_for(const std::wstring& u) {
    return dir() + L"\\" + u + L".txt";
}

void heartbeat(const std::wstring& u, const std::wstring& fav) {
    std::ofstream f(file_for(u), std::ios::trunc);
    f << "status=online\n";
    f << "favorite=" << std::string(fav.begin(), fav.end()) << "\n";
    f << "last_seen=" << std::string(now_iso().begin(), now_iso().end()) << "\n";
    f << "pid=" << GetCurrentProcessId() << "\n";
}

void go_offline(const std::wstring& u) {
    std::ofstream f(file_for(u), std::ios::trunc);
    f << "status=offline\n";
    f << "last_seen=" << std::string(now_iso().begin(), now_iso().end()) << "\n";
}

std::vector<Peer> fetch() {
    std::vector<Peer> out;
    std::wstring d = dir();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((d + L"\\*.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring name = fd.cFileName;
        if (name.size() > 4) name = name.substr(0, name.size() - 4);
        Peer p;
        p.username = name;
        std::ifstream f((d + L"\\" + fd.cFileName).c_str());
        std::string line;
        while (std::getline(f, line)) {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            std::wstring wv(v.begin(), v.end());
            if (k == "status") p.status = wv;
            if (k == "favorite") p.favorite = wv;
            if (k == "last_seen") p.last_seen = wv;
        }
        p.badges_count = (int)Badges::for_user(name).size();
        out.push_back(p);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

} // namespace Presence
