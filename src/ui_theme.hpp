#pragma once
#ifndef THEWALL2_UI_THEME_HPP
#define THEWALL2_UI_THEME_HPP

#include <windows.h>
#include <gdiplus.h>

namespace th {

using Gdiplus::Color;

struct Theme {
    const wchar_t* name;
    const wchar_t* hint;
    Color accent;      // основной акцент
    Color accent2;     // второй акцент (градиенты)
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
        // 0. Летняя — бирюза и солнце
        { L"Летняя", L"бирюза и солнце",
          rgb(20, 184, 166), rgb(253, 224, 71),
          rgb(4, 26, 22), rgb(6, 39, 31), rgb(10, 54, 40),
          rgb(12, 43, 34), rgb(17, 58, 45), rgb(30, 92, 72),
          rgb(239, 255, 247), rgb(143, 199, 178),
          rgb(74, 222, 128), rgb(251, 113, 133) },
        // 1. Зимняя — лёд и снег
        { L"Зимняя", L"лёд и снег",
          rgb(125, 211, 252), rgb(224, 242, 254),
          rgb(6, 21, 36), rgb(10, 33, 53), rgb(15, 48, 73),
          rgb(14, 42, 64), rgb(19, 58, 85), rgb(36, 86, 117),
          rgb(242, 250, 255), rgb(157, 191, 212),
          rgb(103, 232, 249), rgb(248, 113, 113) },
        // 2. Осенняя — янтарь и медь
        { L"Осенняя", L"янтарь и медь",
          rgb(245, 158, 11), rgb(251, 146, 60),
          rgb(26, 15, 7), rgb(43, 24, 11), rgb(61, 33, 16),
          rgb(44, 26, 14), rgb(59, 36, 20), rgb(107, 63, 30),
          rgb(255, 244, 230), rgb(203, 169, 138),
          rgb(132, 204, 22), rgb(239, 68, 68) },
        // 3. Неон — фиолет и циан
        { L"Неон", L"фиолет и циан",
          rgb(168, 85, 247), rgb(34, 211, 238),
          rgb(9, 6, 22), rgb(18, 10, 38), rgb(27, 14, 56),
          rgb(26, 18, 48), rgb(36, 26, 66), rgb(59, 44, 99),
          rgb(243, 239, 255), rgb(169, 155, 204),
          rgb(74, 222, 128), rgb(251, 113, 133) },
        // 4. Тёмная — почти чёрный и стальной синий
        { L"Тёмная", L"чёрный и сталь",
          rgb(96, 165, 250), rgb(165, 180, 252),
          rgb(5, 7, 10), rgb(10, 13, 19), rgb(16, 21, 29),
          rgb(15, 19, 25), rgb(22, 28, 37), rgb(38, 47, 60),
          rgb(232, 237, 245), rgb(139, 152, 169),
          rgb(74, 222, 128), rgb(248, 113, 113) },
        // 5. Праздничная — красный, зелёный, золото
        { L"Праздничная", L"красный, зелёный и золото",
          rgb(255, 77, 77), rgb(74, 222, 128),
          rgb(20, 6, 10), rgb(34, 10, 18), rgb(47, 15, 27),
          rgb(37, 16, 26), rgb(51, 21, 35), rgb(92, 33, 64),
          rgb(255, 247, 230), rgb(207, 160, 174),
          rgb(74, 222, 128), rgb(255, 107, 107) },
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
    return r;
}

} // namespace th

#endif // THEWALL2_UI_THEME_HPP
