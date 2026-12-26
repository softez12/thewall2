#include "presence.hpp"
#include "badges.hpp"
#include "api.hpp"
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
    // подтверждено сервером: окно считаем по нашим часам от момента ответа — часы чужого ПК не влияют
    if (p.confirmed_at > 0) return (now_epoch() - p.confirmed_at) < kOnlineWindowSec;
    if (p.last_seen_epoch <= 0) return true;
    return (now_epoch() - p.last_seen_epoch) < kOnlineWindowSec;
}

void heartbeat(const std::wstring& u, const std::wstring& fav, const std::string& style) {
    if (io::sanitize_name(io::to_utf8(u)).empty()) return;
    std::string body;
    body += "status=online\n";
    body += "favorite=" + io::to_utf8(fav) + "\n";
    body += "style=" + style + "\n";
    body += "last_seen=" + io::to_utf8(iso_now()) + "\n";
    body += "epoch=" + std::to_string(now_epoch()) + "\n";
    body += "pid=" + std::to_string((unsigned long)GetCurrentProcessId()) + "\n";
    io::write_all(file_for(u), body);
    Api::presence_push(io::to_utf8(u), io::to_utf8(fav), now_epoch(), style);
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
    Api::request_presence();
    std::wstring d = dir();
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((d + L"\\*.txt").c_str(), &fd);
    // если локальных файлов нет, всё равно берём список с сервера (раньше здесь был выход без слияния)
    if (h != INVALID_HANDLE_VALUE) {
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
            else if (k == "style") p.style = v;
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
    }

    // слияние со списком сервера: "user|online|favorite|epoch"
    {
        std::string srv = Api::presence_text();
        size_t pos = 0;
        while (pos < srv.size()) {
            size_t nl = srv.find('\n', pos);
            std::string line = srv.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
            pos = (nl == std::string::npos) ? srv.size() : nl + 1;
            if (line.empty()) continue;
            std::vector<std::string> parts;
            size_t p0 = 0;
            while (true) {
                size_t bar = line.find('|', p0);
                parts.push_back(line.substr(p0, bar == std::string::npos ? std::string::npos : bar - p0));
                if (bar == std::string::npos) break;
                p0 = bar + 1;
            }
            if (parts.size() < 4 || parts[0].empty()) continue;
            const std::string srv_style = parts.size() >= 5 ? parts[4] : std::string();
            std::wstring name = io::to_wide(parts[0]);
            bool online = (parts[1] == "online");
            long long ep = strtoll(parts[3].c_str(), nullptr, 10);
            auto it = std::find_if(out.begin(), out.end(),
                                   [&](const Peer& q) { return q.username == name; });
            if (it == out.end()) {
                Peer q;
                q.username = name;
                q.status = online ? L"online" : L"offline";
                q.favorite = io::to_wide(parts[2]);
                q.last_seen_epoch = ep;
                q.online = online;
                q.confirmed_at = online ? now_epoch() : 0;
                q.style = srv_style;
                out.push_back(q);
            } else if (online || ep >= it->last_seen_epoch) {   // «онлайн» с сервера принимаем всегда
                it->last_seen_epoch = ep;
                if (!parts[2].empty()) it->favorite = io::to_wide(parts[2]);
                if (!srv_style.empty()) it->style = srv_style;
                it->status = online ? L"online" : L"offline";
                it->online = online;
                it->confirmed_at = online ? now_epoch() : 0;
            }
        }
    }

    std::sort(out.begin(), out.end(), [](const Peer& a, const Peer& b) {
        if (a.online != b.online) return a.online;
        return a.username < b.username;
    });
    return out;
}

} // namespace Presence
