#pragma once
#ifndef THEWALL2_UI_THEME_HPP
#define THEWALL2_UI_THEME_HPP

#include <windows.h>
#include <gdiplus.h>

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
};

inline Color rgb(int r, int g, int b, int a = 255) {
    return Color((BYTE)a, (BYTE)r, (BYTE)g, (BYTE)b);
}

inline Color with_alpha(Color c, int a) {
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return Color((BYTE)a, c.GetR(), c.GetG(), c.GetB());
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

constexpr int THEME_COUNT = 6;

inline const Theme& base(int i) {
    static const Theme themes[THEME_COUNT] = {
        // 0. Летняя — закат на пляже: тёплое небо, бирюзовое море, пальмы
        { L"Летняя", L"пляж · закат и пальмы",
          rgb(244, 118, 62), rgb(0, 190, 204),
          rgb(255, 216, 170), rgb(255, 168, 142), rgb(94, 176, 196),
          rgb(255, 248, 240), rgb(255, 240, 228), rgb(228, 176, 146),
          rgb(56, 34, 30), rgb(136, 102, 88),
          rgb(28, 158, 84), rgb(214, 68, 60),
          rgb(70, 30, 34), true, 1, 95 },

        // 1. Зимняя — новогодняя ночь: зелёные ёлки, гирлянды, снег
        { L"Зимняя", L"новогодняя · ёлки и гирлянды",
          rgb(64, 214, 124), rgb(255, 206, 84),
          rgb(6, 24, 22), rgb(9, 38, 32), rgb(5, 18, 16),
          rgb(12, 34, 30), rgb(18, 48, 40), rgb(58, 116, 88),
          rgb(240, 252, 244), rgb(148, 188, 168),
          rgb(74, 222, 128), rgb(255, 96, 96),
          rgb(255, 255, 255), false, 2, 110 },

        // 2. Осенняя — тёмная, тёплая: медь, латунь, листья
        { L"Осенняя", L"тёмная · медь и листья",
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
    if (i < 0 || i >= THEME_COUNT) i = 0;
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
    r.glow = (int)(a.glow + (b.glow - a.glow) * t);
    r.light = t < 0.5f ? a.light : b.light;
    return r;
}

} // namespace th

#endif // THEWALL2_UI_THEME_HPP
