#pragma once
#ifndef THEWALL2_PRESENCE_HPP
#define THEWALL2_PRESENCE_HPP

#include <string>
#include <vector>

namespace Presence {

struct Peer {
    std::wstring username;
    std::wstring status;
    std::wstring favorite;
    std::wstring last_seen;
    long long last_seen_epoch = 0;
    bool online = false;
    long long confirmed_at = 0;   // локальное время, когда сервер подтвердил «онлайн» (не зависит от часов чужого ПК)
    int badges_count = 0;
    std::string style;   // "цвет.рамка.форма.свечение", пусто — неизвестно
};

void heartbeat(const std::wstring& username, const std::wstring& favorite, const std::string& style = std::string());
void go_offline(const std::wstring& username);
std::vector<Peer> fetch();
bool is_online(const Peer& p);

} // namespace Presence

#endif // THEWALL2_PRESENCE_HPP
