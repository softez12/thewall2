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

        // Кастомизация
        int avatar_color = 0;        // индекс палитры
        int avatar_frame = 0;        // 0 тонкая, 1 двойная, 2 свечение
        int nick_effect = 0;         // 0 обычный, 1 градиент, 2 неон, 3 глитч, 4 золото
        int profile_theme = 0;       // 0 тёмный, 1 неон, 2 лёд, 3 закат
        int bg_style = 0;            // 0 сетка, 1 градиент, 2 точки
        std::string status_text;     // строка-статус под ником
        std::vector<std::string> tags; // до 3 тегов
    };

    Data load(const std::wstring& user);
    void save(const std::wstring& user, const Data& d);
}

#endif
