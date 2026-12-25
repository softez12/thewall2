#pragma once
#ifndef THEWALL2_UI_GEOM_HPP
#define THEWALL2_UI_GEOM_HPP

#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>

// Прямоугольник в float-координатах: вся вёрстка считается в них,
// и одни и те же функции используются и для отрисовки, и для хит-тестов.
struct R {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;

    R() = default;
    R(float X, float Y, float W, float H) : x(X), y(Y), w(W), h(H) {}

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }

    bool valid() const { return w > 0.f && h > 0.f; }

    bool has(float px, float py) const {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    R inset(float d) const { return R(x + d, y + d, w - 2 * d, h - 2 * d); }
    R inset(float dx, float dy) const { return R(x + dx, y + dy, w - 2 * dx, h - 2 * dy); }
    R pad(float l, float t, float r, float b) const { return R(x + l, y + t, w - l - r, h - t - b); }
    R offset(float dx, float dy) const { return R(x + dx, y + dy, w, h); }
    R grow(float d) const { return R(x - d, y - d, w + 2 * d, h + 2 * d); }
    R left_half() const { return R(x, y, w * 0.5f, h); }
    R right_half() const { return R(x + w * 0.5f, y, w * 0.5f, h); }

    Gdiplus::Rect to_rect() const {
        return Gdiplus::Rect((INT)std::lround(x), (INT)std::lround(y),
                             (INT)std::lround(w), (INT)std::lround(h));
    }
    Gdiplus::RectF to_rectf() const {
        return Gdiplus::RectF(x, y, w, h);
    }
};

inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

#endif // THEWALL2_UI_GEOM_HPP
