#pragma once
#include <string>
namespace Profile {
struct Data {
    std::wstring favorite_cheat;
    bool show_online_list = true;
    bool show_badges = true;
    bool enable_animations = true;
    int theme_pref = -1;
};
Data load(const std::wstring& username);
void save(const std::wstring& username, const Data& d);
}
