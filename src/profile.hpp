#pragma once
#ifndef THEWALL2_PROFILE_HPP
#define THEWALL2_PROFILE_HPP

#include <string>
#include <vector>

namespace Profile {

struct Data {
    std::string favorite_cheat;
    bool show_online_list = true;
    bool show_badges = true;
    bool enable_animations = true;
    bool show_stats = true;

    int avatar_color = 0;
    int avatar_frame = 0;
    int nick_effect = 0;
    int profile_theme = 0;
    int bg_style = 0;
    std::string status_text;
    std::string theme_pref;
    std::vector<std::string> tags;
    std::vector<std::string> favorites;   // id чит-элементов в избранном
    std::string favorite_dll;             // путь к DLL, которую инжектим по кнопке «Запустить»
};

Data load(const std::wstring& user);
bool save(const std::wstring& user, const Data& d);

bool is_favorite(const Data& d, const std::string& id);
void toggle_favorite(Data& d, const std::string& id);

} // namespace Profile

#endif // THEWALL2_PROFILE_HPP
