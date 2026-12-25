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
        // 0. Неон — фиолет/магента
        { L"Неон", L"фиолет и магента",
          rgb(155, 92, 255), rgb(255, 92, 200),
          rgb(10, 7, 20), rgb(21, 12, 36),
          rgb(26, 19, 48), rgb(38, 28, 66),
          rgb(120, 90, 220), rgb(244, 240, 255), rgb(154, 144, 182),
          rgb(110, 240, 180), rgb(255, 90, 120) },
        // 1. Лёд — голубой/циан
        { L"Лёд", L"голубой и циан",
          rgb(100, 200, 255), rgb(124, 231, 255),
          rgb(6, 13, 28), rgb(12, 26, 48),
          rgb(16, 32, 58), rgb(24, 46, 78),
          rgb(90, 160, 230), rgb(234, 244, 255), rgb(143, 166, 196),
          rgb(110, 240, 208), rgb(255, 100, 120) },
        // 2. Закат — оранж/роза
        { L"Закат", L"оранж и роза",
          rgb(255, 154, 92), rgb(255, 92, 138),
          rgb(30, 14, 20), rgb(45, 22, 32),
          rgb(48, 27, 38), rgb(64, 38, 52),
          rgb(220, 130, 110), rgb(255, 243, 234), rgb(201, 169, 156),
          rgb(125, 227, 160), rgb(255, 92, 92) },
        // 3. Изумруд — зелёный/мята
        { L"Изумруд", L"зелень и мята",
          rgb(76, 224, 160), rgb(124, 240, 200),
          rgb(5, 19, 15), rgb(10, 35, 27),
          rgb(14, 42, 34), rgb(20, 58, 46),
          rgb(70, 190, 150), rgb(233, 255, 247), rgb(134, 183, 165),
          rgb(110, 240, 180), rgb(255, 110, 110) },
        // 4. Сакура — роза/лиловый
        { L"Сакура", L"роза и лиловый",
          rgb(255, 143, 200), rgb(192, 140, 255),
          rgb(23, 10, 20), rgb(37, 16, 34),
          rgb(40, 20, 40), rgb(56, 30, 56),
          rgb(220, 130, 190), rgb(255, 240, 248), rgb(198, 156, 184),
          rgb(124, 232, 180), rgb(255, 92, 138) },
        // 5. Графит — монохром/сталь
        { L"Графит", L"сталь и графит",
          rgb(199, 210, 224), rgb(143, 163, 191),
          rgb(11, 13, 18), rgb(20, 24, 33),
          rgb(24, 29, 39), rgb(34, 41, 54),
          rgb(120, 134, 156), rgb(242, 245, 250), rgb(147, 160, 180),
          rgb(143, 227, 176), rgb(255, 107, 107) },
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
