#pragma once
#include <string>
#include <vector>

namespace Presence {
struct Peer {
    std::wstring username;
    std::wstring status;    // online / offline
    std::wstring favorite;
    std::wstring last_seen;
    int badges_count = 0;
};
void heartbeat(const std::wstring& username, const std::wstring& favorite);
void go_offline(const std::wstring& username);
std::vector<Peer> fetch();
}