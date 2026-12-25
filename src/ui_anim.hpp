#pragma once
#ifndef THEWALL2_UI_ANIM_HPP
#define THEWALL2_UI_ANIM_HPP

#include <cmath>
#include <algorithm>

namespace anim {

inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

inline float ease_out_cubic(float t) {
    t = clamp01(t);
    float u = 1.f - t;
    return 1.f - u * u * u;
}
inline float ease_in_out_cubic(float t) {
    t = clamp01(t);
    return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f;
}
inline float ease_out_back(float t) {
    t = clamp01(t);
    const float c1 = 1.70158f, c3 = c1 + 1.f;
    return 1.f + c3 * std::pow(t - 1.f, 3.f) + c1 * std::pow(t - 1.f, 2.f);
}
inline float smoothstep(float t) {
    t = clamp01(t);
    return t * t * (3.f - 2.f * t);
}

// Кадро-независимое сглаживание: dt в секундах, speed — «скорость реакции».
// dt <= 0 => мгновенный переход (режим «без анимаций»).
inline float approach(float cur, float target, float speed, float dt) {
    if (dt <= 0.f) return target;
    float k = 1.f - std::exp(-speed * dt);
    float v = cur + (target - cur) * k;
    if (std::fabs(target - v) < 0.0008f) v = target;
    return v;
}

inline float wave(float time, float speed = 1.f, float phase = 0.f) {
    return 0.5f + 0.5f * std::sin(time * speed + phase);
}

// Пульсация 0..1 с плавным «дыханием».
inline float breathe(float time, float speed = 1.4f) {
    return 0.5f + 0.5f * std::sin(time * speed);
}

} // namespace anim

#endif // THEWALL2_UI_ANIM_HPP
