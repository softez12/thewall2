#pragma once
// Короткие интерфейсные звуки: синтезируются в памяти (WAV) и играются через
// PlaySound(SND_MEMORY). Никаких файлов рядом с exe не нужно.
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace sfx {

constexpr float PI = 3.14159265f;

inline bool& enabled() {
    static bool v = true;
    return v;
}

inline float noise(unsigned& s) {
    s = s * 1664525u + 1013904223u;
    return (float)((s >> 9) & 0xFFFF) / 32768.f - 1.f;
}

inline void put32(std::vector<char>& b, unsigned v) {
    b.push_back((char)(v & 0xFF));
    b.push_back((char)((v >> 8) & 0xFF));
    b.push_back((char)((v >> 16) & 0xFF));
    b.push_back((char)((v >> 24) & 0xFF));
}
inline void put16(std::vector<char>& b, unsigned short v) {
    b.push_back((char)(v & 0xFF));
    b.push_back((char)((v >> 8) & 0xFF));
}

// f(t, dur) -> [-1..1]
template <class F>
inline std::vector<char> make_wav(F f, float dur) {
    const unsigned rate = 44100;
    const unsigned n = (unsigned)(rate * dur);
    std::vector<short> pcm(n, 0);
    for (unsigned i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        float v = f(t, dur);
        if (v > 1.f) v = 1.f;
        if (v < -1.f) v = -1.f;
        pcm[i] = (short)(v * 31000.f);
    }
    std::vector<char> out;
    out.reserve(44 + n * 2);
    const char riff[4] = { 'R', 'I', 'F', 'F' };
    out.insert(out.end(), riff, riff + 4);
    put32(out, 36 + n * 2);
    const char wav[4] = { 'W', 'A', 'V', 'E' };
    out.insert(out.end(), wav, wav + 4);
    const char fmt[4] = { 'f', 'm', 't', ' ' };
    out.insert(out.end(), fmt, fmt + 4);
    put32(out, 16);
    put16(out, 1);              // PCM
    put16(out, 1);              // mono
    put32(out, rate);
    put32(out, rate * 2);
    put16(out, 2);
    put16(out, 16);
    const char data[4] = { 'd', 'a', 't', 'a' };
    out.insert(out.end(), data, data + 4);
    put32(out, n * 2);
    for (unsigned i = 0; i < n; ++i)
        put16(out, (unsigned short)pcm[i]);
    return out;
}

inline std::vector<char> build(int kind) {
    switch (kind) {
    case 0: {   // клик: короткий «тик» с шумовым транзиентом
        return make_wav([](float t, float) {
            unsigned s = 12345u + (unsigned)(t * 44100.f) * 2654435761u;
            float atk = std::min(1.f, t / 0.0018f);
            float env = atk * std::exp(-t * 58.f);
            float v = 0.52f * std::sin(2 * PI * 2650.f * t)
                    + 0.30f * std::sin(2 * PI * 1480.f * t)
                    + 0.26f * noise(s) * std::exp(-t * 150.f);
            return v * env;
        }, 0.065f);
    }
    case 1: {   // успех: две ноты вверх
        return make_wav([](float t, float) {
            float f = (t < 0.10f) ? 784.f : 1174.7f;
            float lt = (t < 0.10f) ? t : t - 0.10f;
            float a = std::min(1.f, lt / 0.006f);
            float env = a * std::exp(-lt * 11.f);
            return 0.34f * env * (std::sin(2 * PI * f * lt) + 0.22f * std::sin(2 * PI * f * 2.f * lt));
        }, 0.30f);
    }
    case 2: {   // ошибка: низкий мягкий «буззер»
        return make_wav([](float t, float) {
            unsigned s = 777u + (unsigned)(t * 44100.f) * 40503u;
            float a = std::min(1.f, t / 0.008f);
            float env = a * std::exp(-t * 9.f);
            float trem = 0.85f + 0.15f * std::sin(2 * PI * 24.f * t);
            float v = 0.40f * std::sin(2 * PI * 174.f * t) + 0.18f * std::sin(2 * PI * 261.f * t)
                    + 0.06f * noise(s);
            return v * env * trem;
        }, 0.28f);
    }
    case 3: {   // переключение / навигация: «вжух»
        return make_wav([](float t, float dur) {
            unsigned s = 999u + (unsigned)(t * 44100.f) * 1103515245u;
            float k = t / dur;
            float env = std::sin(PI * std::min(1.f, k)) ;
            float n1 = noise(s);
            float n2 = noise(s);
            float lp = (n1 + n2) * 0.5f;
            float tone = 0.16f * std::sin(2 * PI * (620.f + 900.f * k) * t);
            return (0.22f * lp + tone) * env;
        }, 0.20f);
    }
    default: {  // финиш заставки: тёплый аккорд
        return make_wav([](float t, float) {
            auto note = [&](float f, float start) {
                if (t < start) return 0.f;
                float lt = t - start;
                float a = std::min(1.f, lt / 0.02f);
                return 0.20f * a * std::exp(-lt * 2.6f)
                     * (std::sin(2 * PI * f * lt) + 0.25f * std::sin(2 * PI * f * 2.f * lt));
            };
            return note(523.25f, 0.f) + note(659.25f, 0.09f) + note(783.99f, 0.18f)
                 + note(1046.5f, 0.27f);
        }, 1.30f);
    }
    }
}

inline void play(int kind) {
    if (!enabled()) return;
    static std::vector<char> cache[5];
    static bool built[5] = { false, false, false, false, false };
    if (kind < 0 || kind > 4) return;
    if (!built[kind]) { cache[kind] = build(kind); built[kind] = true; }
    if (cache[kind].empty()) return;
    PlaySoundA(cache[kind].data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

inline void click()  { play(0); }
inline void ok()     { play(1); }
inline void err()    { play(2); }
inline void whoosh() { play(3); }
inline void chime()  { play(4); }

} // namespace sfx
