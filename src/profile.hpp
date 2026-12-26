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
    bool enable_sound = true;      // звуки интерфейса
    bool show_stats = true;

    int avatar_color = 0;
    int avatar_frame = 0;
    int nick_effect = 0;
    int profile_theme = 0;
    int bg_style = 0;
    std::string status_text;
    std::string bio;            // «о себе» в профиле
    std::string link_yt;        // ссылка на YouTube
    std::string link_other;     // вторая ссылка (Telegram/Discord/что угодно)
    std::string link_other_name;
    int banner = 0;             // стиль баннера профиля
    std::string avatar_image;   // своя аватарка (путь к файлу)
    std::string banner_image;   // свой баннер (путь к файлу)
    int avatar_shape = 0;       // 0 круг, 1 скруглённый квадрат, 2 «суперэллипс»
    int avatar_glow = 1;        // свечение аватара: 0 нет, 1 мягкое, 2 сильное
    int accent_pref = 0;        // 0 — цвет темы, 1..6 — свой акцент
    int bg_intensity = 1;       // 0 мягкий, 1 обычный, 2 насыщенный фон
    int ui_radius = 1;          // скругления интерфейса: 0 острые, 1 обычные, 2 круглые
    int ui_glass = 1;           // «стекло» панелей: 0 плотно, 1 обычно, 2 прозрачно
    int ui_glow = 1;            // сила свечения: 0 тихо, 1 обычно, 2 ярко
    int perf_level = 0;         // производительность: 0 полный визуал, 1 быстро (проще свечения и тени), 2 максимум (без частиц)
    std::string theme_pref;
    std::vector<std::string> tags;
    std::vector<std::string> favorites;   // id чит-элементов в избранном
    std::string favorite_dll;             // путь к DLL, которую инжектим по кнопке «Запустить»
    // настройка профиля (окно «Настроить профиль»)
    int prof_opacity = 100;     // прозрачность карточек профиля, %: 30..100
    int prof_blur = 0;          // блюр карточек: 0 как в интерфейсе, 1 всегда, 2 без блюра
    int prof_radius = 1;        // скругления карточек: 0 острые, 1 обычные, 2 круглые, 3 очень
    int prof_border = 0;        // обводка: 0 тонкая, 1 акцентная, 2 свечение
    int avatar_size = 1;        // размер аватара: 0 малый, 1 обычный, 2 большой
    std::string name_color;     // цвет ника (RRGGBB), пусто — по эффекту ника
    int banner_speed = 1;       // скорость баннера: 0 стоп, 1 медленно, 2 быстро
    int bio_size = 1;           // текст «о себе»: 0 мелкий, 1 обычный, 2 крупный
};

Data load(const std::wstring& user);
bool save(const std::wstring& user, const Data& d);

// текстовый формат (построчно «ключ=значение»), он же идёт на сервер
Data from_text(const std::string& text);
std::string to_text(const Data& d);
// для сервера: картинки внутри текста в base64 (avatar_b64 / banner_b64), пути не передаются
std::string to_remote(const Data& d);
// с сервера: картинки раскладываются в файлы в AppData, пути проставляются
Data from_remote(const std::string& text, const std::wstring& user);

bool is_favorite(const Data& d, const std::string& id);
void toggle_favorite(Data& d, const std::string& id);

} // namespace Profile

#endif // THEWALL2_PROFILE_HPP
