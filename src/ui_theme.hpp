#pragma once
#ifndef THEWALL2_UI_THEME_HPP
#define THEWALL2_UI_THEME_HPP

#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace th {

using Gdiplus::Color;

// Палитра + характер оформления. Темы специально сделаны разными не только
// цветом, но и «характером»: светлые и тёмные, с разным узором фона, разной
// силой свечения.
struct Theme {
    const wchar_t* name;
    const wchar_t* hint;
    Color accent;      // основной акцент
    Color accent2;     // второй акцент (градиенты, узоры)
    Color bgTop;
    Color bgMid;
    Color bgBottom;
    Color panel;
    Color panelHi;
    Color border;
    Color textMain;
    Color textDim;
    Color success;
    Color danger;
    Color overlay;     // «плёнка» поверх фона: белая на тёмных, чёрная на светлых
    bool  light;       // светлая тема (текст тёмный, тени мягче)
    int   pattern;     // узор фона: 0 точки, 1 лучи, 2 мороз, 3 листья, 4 неон-сетка, 5 искры
    int   glow;        // сила свечения, %
    // дополнительные роли (добавлены позже, с значениями по умолчанию)
    Color btnText  = Color(0xFFFFFFFFu);  // текст на акцентных кнопках
    Color ghostText = Color(0u);          // текст кнопок-призраков; alpha 0 = авто (ghost_of)
};

inline Color rgb(int r, int g, int b, int a = 255) {
    return Color((BYTE)a, (BYTE)r, (BYTE)g, (BYTE)b);
}

inline Color with_alpha(Color c, int a) {
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return Color((BYTE)a, c.GetR(), c.GetG(), c.GetB());
}

// HSV → RGB, h в долях оборота (0..1). Нужен для радужного акцента.
inline Color hsv(float h, float s, float v) {
    h = h - (float)(int)h;
    if (h < 0.f) h += 1.f;
    float r = 0.f, g = 0.f, b = 0.f;
    int i = (int)(h * 6.f);
    float f = h * 6.f - (float)i;
    float p = v * (1.f - s), q = v * (1.f - f * s), t = v * (1.f - (1.f - f) * s);
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return rgb((int)(r * 255.f + 0.5f), (int)(g * 255.f + 0.5f), (int)(b * 255.f + 0.5f));
}

inline Color fade(Color c, float k) {
    float a = (float)c.GetA() * k;
    return with_alpha(c, (int)(a < 0 ? 0 : (a > 255 ? 255 : a)));
}

inline Color mix(Color a, Color b, float t) {
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    auto L = [&](int x, int y) { return (BYTE)(x + (y - x) * t + 0.5f); };
    return Color(L(a.GetA(), b.GetA()), L(a.GetR(), b.GetR()),
                 L(a.GetG(), b.GetG()), L(a.GetB(), b.GetB()));
}

// Осветлить/затемнить: k>0 — к белому, k<0 — к чёрному.
inline Color tone(Color c, float k) {
    Color white = rgb(255, 255, 255, c.GetA());
    Color black = rgb(0, 0, 0, c.GetA());
    return k >= 0.f ? mix(c, white, k) : mix(c, black, -k);
}

// Текст кнопок-призраков: явный цвет темы или авто (приглушённый основной).
inline Color ghost_of(const Theme& t) {
    return t.ghostText.GetA() ? t.ghostText : mix(t.textMain, t.overlay, 0.22f);
}

// RGB → HSV: h, s, v в диапазоне 0..1.
inline void to_hsv(Color c, float& h, float& s, float& v) {
    float r = c.GetR() / 255.f, g = c.GetG() / 255.f, b = c.GetB() / 255.f;
    float mx = std::max(r, std::max(g, b));
    float mn = std::min(r, std::min(g, b));
    float d = mx - mn;
    v = mx;
    s = mx > 0.f ? d / mx : 0.f;
    if (d < 1e-6f) h = 0.f;
    else if (mx == r) h = std::fmod((g - b) / d, 6.f) / 6.f;
    else if (mx == g) h = ((b - r) / d + 2.f) / 6.f;
    else h = ((r - g) / d + 4.f) / 6.f;
    if (h < 0.f) h += 1.f;
}

// Полная своя тема: каждая роль — отдельный цвет.
struct CustomCfg {
    Color accent, accent2, btnText;                 // акценты и текст на кнопках
    Color bgTop, bgMid, bgBottom;                   // фон
    Color panel, panelHi, border, overlay;          // панели, границы, плёнка
    Color textMain, textDim, ghostText;             // текст
    Color success, danger;                          // статусы
    bool  light;
    int   pattern;   // 0..5, как у встроенных тем
    int   glow;      // %, 40 / 90 / 140
};

// Описание роли для редактора и файла: ключ, подпись, группа, поле.
struct RoleDef {
    const char* key;
    const wchar_t* name;
    int grp;
    Color CustomCfg::*field;
};

inline const std::vector<RoleDef>& roles() {
    static const std::vector<RoleDef> v = {
        { "accent",    L"Акцент",                 0, &CustomCfg::accent },
        { "accent2",   L"Акцент 2",               0, &CustomCfg::accent2 },
        { "btnText",   L"Текст на кнопках",       0, &CustomCfg::btnText },
        { "bgTop",     L"Фон сверху",             1, &CustomCfg::bgTop },
        { "bgMid",     L"Фон середина",           1, &CustomCfg::bgMid },
        { "bgBottom",  L"Фон снизу",              1, &CustomCfg::bgBottom },
        { "panel",     L"Панели",                 2, &CustomCfg::panel },
        { "panelHi",   L"Панели (светлее)",       2, &CustomCfg::panelHi },
        { "border",    L"Границы",                2, &CustomCfg::border },
        { "overlay",   L"Плёнка (подложка)",      2, &CustomCfg::overlay },
        { "textMain",  L"Текст основной",         3, &CustomCfg::textMain },
        { "textDim",   L"Текст второстепенный",   3, &CustomCfg::textDim },
        { "ghostText", L"Текст кнопок-призраков", 3, &CustomCfg::ghostText },
        { "success",   L"Успех",                  4, &CustomCfg::success },
        { "danger",    L"Ошибка",                 4, &CustomCfg::danger },
    };
    return v;
}

// Базовая сборка: по пяти главным цветам выводятся остальные роли.
inline CustomCfg from_basics(Color accent, Color accent2, Color bgTop, Color bgBottom,
                             Color panel, bool light) {
    CustomCfg c{};
    c.accent = accent;
    c.accent2 = accent2;
    c.btnText = rgb(255, 255, 255);
    c.bgTop = bgTop;
    c.bgBottom = bgBottom;
    c.bgMid = mix(bgTop, bgBottom, 0.5f);
    c.panel = panel;
    c.panelHi = tone(panel, light ? -0.03f : 0.06f);
    c.border = mix(panel, accent, 0.35f);
    c.overlay = light ? rgb(0, 0, 0) : rgb(255, 255, 255);
    c.textMain = light ? rgb(28, 22, 22) : rgb(240, 242, 246);
    c.textDim = mix(c.textMain, panel, 0.45f);
    c.ghostText = mix(c.textMain, c.overlay, 0.22f);
    c.success = light ? rgb(28, 158, 84) : rgb(74, 222, 128);
    c.danger = light ? rgb(214, 68, 60) : rgb(255, 96, 96);
    c.light = light;
    c.pattern = 0;
    c.glow = 90;
    return c;
}

// Снимок встроенной темы в виде редактируемой конфигурации.
inline CustomCfg cfg_from_theme(const Theme& t) {
    CustomCfg c{};
    c.accent = t.accent;
    c.accent2 = t.accent2;
    c.btnText = t.btnText;
    c.bgTop = t.bgTop;
    c.bgMid = t.bgMid;
    c.bgBottom = t.bgBottom;
    c.panel = t.panel;
    c.panelHi = t.panelHi;
    c.border = t.border;
    c.overlay = t.overlay;
    c.textMain = t.textMain;
    c.textDim = t.textDim;
    c.ghostText = ghost_of(t);
    c.success = t.success;
    c.danger = t.danger;
    c.light = t.light;
    c.pattern = t.pattern;
    c.glow = t.glow;
    return c;
}

inline CustomCfg& custom_cfg() {
    static CustomCfg c = from_basics(rgb(126, 174, 255), rgb(186, 196, 214),
                                     rgb(9, 9, 11), rgb(20, 20, 25), rgb(28, 28, 33), false);
    return c;
}

inline Theme derive_custom(const CustomCfg& c) {
    Theme t{};
    t.name = L"Своя";
    t.hint = L"твоя палитра";
    t.accent = c.accent;
    t.accent2 = c.accent2;
    t.btnText = c.btnText;
    t.bgTop = c.bgTop;
    t.bgMid = c.bgMid;
    t.bgBottom = c.bgBottom;
    t.panel = c.panel;
    t.panelHi = c.panelHi;
    t.border = c.border;
    t.overlay = c.overlay;
    t.textMain = c.textMain;
    t.textDim = c.textDim;
    t.ghostText = c.ghostText;
    t.success = c.success;
    t.danger = c.danger;
    t.light = c.light;
    t.pattern = c.pattern;
    t.glow = c.glow;
    return t;
}

inline Theme& custom_theme() {
    static Theme t = derive_custom(custom_cfg());
    return t;
}

inline void refresh_custom() { custom_theme() = derive_custom(custom_cfg()); }

constexpr int BUILTIN_COUNT = 6;    // встроенные темы (карточки в настройках)
constexpr int THEME_CUSTOM = 6;     // индекс «Своей» темы
constexpr int THEME_COUNT = 7;

inline const Theme& base(int i) {
    static const Theme themes[BUILTIN_COUNT] = {
        // 0. Летняя — закат на пляже: тёплое небо, бирюзовое море, пальмы
        { L"Летняя", L"пляж · закат и пальмы",
          rgb(246, 132, 62), rgb(0, 178, 196),
          rgb(255, 232, 196), rgb(255, 176, 148), rgb(24, 78, 108),
          rgb(255, 249, 242), rgb(255, 242, 232), rgb(226, 168, 138),
          rgb(52, 32, 28), rgb(128, 96, 84),
          rgb(28, 158, 84), rgb(214, 68, 60),
          rgb(70, 30, 34), true, 1, 95 },

        // 1. Зимняя — новогодняя ночь: зелёные ёлки, гирлянды, снег
        { L"Зимняя", L"новогодняя · ёлки и гирлянды",
          rgb(72, 216, 128), rgb(255, 208, 96),
          rgb(4, 10, 24), rgb(7, 22, 42), rgb(9, 28, 30),
          rgb(9, 18, 32), rgb(14, 28, 48), rgb(52, 88, 118),
          rgb(238, 246, 255), rgb(146, 176, 204),
          rgb(74, 222, 128), rgb(255, 96, 96),
          rgb(255, 255, 255), false, 2, 110 },

        // 2. Осенняя — тёмная, тёплая: медь, латунь, листья
        { L"Осенняя", L"золотой парк · листопад",
          rgb(238, 140, 22), rgb(206, 78, 34),
          rgb(26, 15, 8), rgb(46, 26, 12), rgb(70, 38, 16),
          rgb(50, 30, 16), rgb(64, 38, 20), rgb(120, 74, 34),
          rgb(255, 238, 214), rgb(196, 156, 116),
          rgb(150, 190, 60), rgb(228, 92, 56),
          rgb(255, 255, 255), false, 3, 90 },

        // 3. Неон — почти чёрная, кислотная: сетка и сильное свечение
        { L"Неон", L"тёмная · сетка и неон",
          rgb(186, 82, 255), rgb(0, 232, 255),
          rgb(6, 4, 16), rgb(13, 8, 34), rgb(24, 10, 52),
          rgb(20, 12, 40), rgb(30, 18, 56), rgb(96, 44, 150),
          rgb(238, 236, 255), rgb(158, 142, 210),
          rgb(0, 226, 160), rgb(255, 64, 130),
          rgb(255, 255, 255), false, 4, 130 },

        // 4. Тёмная — минимализм: графит, никаких узоров, слабое свечение
        { L"Тёмная", L"минимализм · графит",
          rgb(126, 174, 255), rgb(186, 196, 214),
          rgb(9, 9, 11), rgb(14, 14, 17), rgb(20, 20, 25),
          rgb(20, 20, 25), rgb(28, 28, 33), rgb(50, 50, 58),
          rgb(236, 238, 242), rgb(138, 142, 150),
          rgb(94, 200, 148), rgb(232, 108, 108),
          rgb(255, 255, 255), false, 0, 35 },

        // 5. Праздничная — тёмно-вишнёвая с золотом и искрами
        { L"Праздничная", L"вишня, золото и искры",
          rgb(226, 42, 54), rgb(240, 196, 64),
          rgb(26, 4, 10), rgb(48, 8, 18), rgb(76, 12, 26),
          rgb(48, 12, 22), rgb(64, 16, 28), rgb(140, 40, 52),
          rgb(255, 246, 232), rgb(226, 178, 150),
          rgb(64, 200, 120), rgb(255, 92, 92),
          rgb(255, 255, 255), false, 5, 100 },
    };
    if (i == THEME_CUSTOM) return custom_theme();
    if (i < 0 || i >= BUILTIN_COUNT) i = 0;
    return themes[i];
}

inline Theme blend(int from, int to, float t) {
    const Theme& a = base(from);
    const Theme& b = base(to);
    Theme r = b;
    r.accent = mix(a.accent, b.accent, t);
    r.accent2 = mix(a.accent2, b.accent2, t);
    r.bgTop = mix(a.bgTop, b.bgTop, t);
    r.bgMid = mix(a.bgMid, b.bgMid, t);
    r.bgBottom = mix(a.bgBottom, b.bgBottom, t);
    r.panel = mix(a.panel, b.panel, t);
    r.panelHi = mix(a.panelHi, b.panelHi, t);
    r.border = mix(a.border, b.border, t);
    r.textMain = mix(a.textMain, b.textMain, t);
    r.textDim = mix(a.textDim, b.textDim, t);
    r.success = mix(a.success, b.success, t);
    r.danger = mix(a.danger, b.danger, t);
    r.overlay = mix(a.overlay, b.overlay, t);
    r.btnText = mix(a.btnText, b.btnText, t);
    r.ghostText = mix(ghost_of(a), ghost_of(b), t);
    r.glow = (int)(a.glow + (b.glow - a.glow) * t);
    r.light = t < 0.5f ? a.light : b.light;
    return r;
}

} // namespace th

#endif // THEWALL2_UI_THEME_HPP
