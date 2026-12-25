#include "presence.hpp"
#include "badges.hpp"
#include "fileio.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>

namespace Presence {

namespace {

const long long kOnlineWindowSec = 150; // heartbeat раз в ~20 с, считаем онлайн при свежести < 2.5 мин

std::wstring dir() {
    std::wstring d = io::appdata_dir() + L"\\presence";
    io::ensure_dir(d);
    return d;
}

std::wstring file_for(const std::wstring& u) {
    return dir() + L"\\" + io::to_wide(io::sanitize_name(io::to_utf8(u))) + L".txt";
}

std::wstring iso_now() {
    time_t t = time(nullptr);
    struct tm g {};
    gmtime_s(&g, &t);
    char buf[32] = {0};
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &g);
    return io::to_wide(buf);
}

long long now_epoch() { return (long long)time(nullptr); }

// Резервный источник времени для старых файлов без поля epoch.
long long file_write_epoch(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER ul{};
    ul.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    ul.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    const unsigned long long epoch1601to1970 = 11644473600ULL;
    unsigned long long secs = ul.QuadPart / 10000000ULL;
    if (secs < epoch1601to1970) return 0;
    return (long long)(secs - epoch1601to1970);
}

} // namespace

bool is_online(const Peer& p) {
    if (!p.online) return false;
    if (p.last_seen_epoch <= 0) return true;
    return (now_epoch() - p.last_seen_epoch) < kOnlineWindowSec;
}

void heartbeat(const std::wstring& u, const std::wstring& fav) {
    if (io::sanitize_name(io::to_utf8(u)).empty()) return;
    std::string body;
    body += "status=online\n";
    body += "favorite=" + io::to_utf8(fav) + "\n";
    body += "last_seen=" + io::to_utf8(iso_now()) + "\n";
    body += "epoch=" + std::to_string(now_epoch()) + "\n";
    body += "pid=" + std::to_string((unsigned long)GetCurrentProcessId()) + "\n";
    io::write_all(file_for(u), body);
}

void go_offline(const std::wstring& u) {
    std::string body;
    body += "status=offline\n";
    body += "last_seen=" + io::to_utf8(iso_now()) + "\n";
    body += "epoch=" + std::to_string(now_epoch()) + "\n";
    io::write_all(file_for(u), body);
}

std::vector<Peer> fetch() {
    std::vector<Peer> out;
    std::wstring d = dir();
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((d + L"\\*.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring name = fd.cFileName;
        if (name.size() > 4 && name.compare(name.size() - 4, 4, L".txt") == 0)
            name = name.substr(0, name.size() - 4);
        if (name.empty()) continue;

        Peer p;
        p.username = name;
        std::string text = io::read_text(d + L"\\" + fd.cFileName);
        for (const std::string& line : io::lines(text)) {
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = io::trim(line.substr(0, eq));
            std::string v = line.substr(eq + 1);
            if (k == "status") p.status = io::to_wide(v);
            else if (k == "favorite") p.favorite = io::to_wide(v);
            else if (k == "last_seen") p.last_seen = io::to_wide(v);
            else if (k == "epoch") p.last_seen_epoch = strtoll(v.c_str(), nullptr, 10);
        }
        if (p.last_seen_epoch <= 0)
            p.last_seen_epoch = file_write_epoch(d + L"\\" + fd.cFileName);
        p.badges_count = (int)Badges::for_user(name).size();
        p.online = (p.status == L"online");
        if (!is_online(p)) p.online = false;
        out.push_back(p);
    } while (FindNextFileW(h, &fd));
    FindClose(h);

    std::sort(out.begin(), out.end(), [](const Peer& a, const Peer& b) {
        if (a.online != b.online) return a.online;
        return a.username < b.username;
    });
    return out;
}

} // namespace Presence
