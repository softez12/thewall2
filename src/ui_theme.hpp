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
        // 0. Неон — фиолет и циан
        { L"Неон", L"фиолет и циан",
          rgb(168, 85, 247), rgb(34, 211, 238),
          rgb(9, 6, 22), rgb(18, 10, 38), rgb(27, 14, 56),
          rgb(26, 18, 48), rgb(36, 26, 66), rgb(59, 44, 99),
          rgb(243, 239, 255), rgb(169, 155, 204),
          rgb(74, 222, 128), rgb(251, 113, 133) },
        // 1. Лёд — голубой и циан
        { L"Лёд", L"голубой и циан",
          rgb(56, 189, 248), rgb(165, 243, 252),
          rgb(4, 16, 29), rgb(7, 26, 44), rgb(11, 39, 64),
          rgb(14, 36, 54), rgb(20, 51, 73), rgb(35, 81, 110),
          rgb(234, 247, 255), rgb(147, 183, 206),
          rgb(52, 211, 153), rgb(251, 113, 133) },
        // 2. Закат — оранж и роза
        { L"Закат", L"оранж и роза",
          rgb(255, 159, 90), rgb(255, 92, 138),
          rgb(22, 10, 18), rgb(37, 16, 28), rgb(56, 22, 38),
          rgb(42, 18, 32), rgb(58, 26, 44), rgb(94, 42, 68),
          rgb(255, 242, 234), rgb(201, 160, 166),
          rgb(126, 231, 135), rgb(255, 107, 107) },
        // 3. Изумруд — зелень и мята
        { L"Изумруд", L"зелень и мята",
          rgb(52, 211, 153), rgb(167, 243, 208),
          rgb(3, 19, 14), rgb(6, 32, 24), rgb(10, 46, 34),
          rgb(11, 42, 31), rgb(16, 58, 43), rgb(31, 92, 69),
          rgb(233, 255, 246), rgb(140, 192, 171),
          rgb(74, 222, 128), rgb(248, 113, 113) },
        // 4. Сакура — роза и лиловый
        { L"Сакура", L"роза и лиловый",
          rgb(244, 114, 182), rgb(196, 181, 253),
          rgb(23, 10, 20), rgb(37, 16, 31), rgb(52, 22, 44),
          rgb(38, 16, 31), rgb(52, 22, 43), rgb(87, 36, 63),
          rgb(255, 240, 247), rgb(203, 162, 184),
          rgb(110, 231, 183), rgb(251, 113, 133) },
        // 5. Графит — сталь и лёд
        { L"Графит", L"сталь и лёд",
          rgb(203, 213, 225), rgb(147, 197, 253),
          rgb(8, 11, 17), rgb(14, 19, 28), rgb(22, 28, 39),
          rgb(19, 25, 35), rgb(27, 34, 49), rgb(46, 58, 76),
          rgb(248, 250, 252), rgb(148, 163, 184),
          rgb(134, 239, 172), rgb(252, 165, 165) },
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
