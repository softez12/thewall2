#pragma once
#ifndef THEWALL2_UI_DRAW_HPP
#define THEWALL2_UI_DRAW_HPP

#include "ui_geom.hpp"
#include "ui_theme.hpp"
#include "ui_icons.hpp"

#include <windows.h>
#include <gdiplus.h>
#include <map>
#include <cstdint>
#include <set>
#include <string>
#include <cmath>
#include <cstdio>

namespace draw {

using namespace Gdiplus;
using th::Color;

enum class AX { Near, Center, Far };
enum class AY { Near, Center, Far };

// ---------- шрифты ----------

inline std::map<int, Font*>& font_cache() {
    static std::map<int, Font*> cache;
    return cache;
}

// Какие шрифты созданы как полужирные (запрашивать у GDI+ это дорого — храним флаг)
inline std::map<Font*, bool>& semibold_map() {
    static std::map<Font*, bool> m;
    return m;
}

// Точный размер без поправок (используется при растеризации текста в кэш).
inline Font* font_raw(int px, bool bold = false, bool italic = false) {
    std::map<int, Font*>& cache = font_cache();
    if (px < 6) px = 6;
    int key = px * 4 + (bold ? 1 : 0) + (italic ? 2 : 0);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    // жирный — настоящее полужирное начертание Segoe UI Semibold, а не синтетическое Bold:
    // оно чище и не «расплывается» на мелком размере
    const wchar_t* family = (bold && !italic) ? L"Segoe UI Semibold" : L"Segoe UI";
    INT style = italic ? FontStyleItalic : FontStyleRegular;
    Font* f = new Font(family, (REAL)px, style, UnitPixel);
    if (!f || f->GetLastStatus() != Ok) { delete f; f = new Font(L"Segoe UI", (REAL)px, style, UnitPixel); }
    cache[key] = f;
    semibold_map()[f] = (!italic && bold);
    return f;
}

// Шрифт для интерфейса: мелкий текст (≤11 px) на 1 px крупнее — на 8–9 px
// Segoe UI выглядит рваным, на 9–10 px он читается ровно.
inline Font* font(int px, bool bold = false, bool italic = false) {
    if (px < 6) px = 6;
    if (px <= 11) px += 1;
    return font_raw(px, bold, italic);
}

inline bool font_is_semibold(Font* f) {
    auto it = semibold_map().find(f);
    return it != semibold_map().end() && it->second;
}



// ---------- форматы ----------

inline std::map<int, StringFormat*>& fmt_cache() {
    static std::map<int, StringFormat*> cache;
    return cache;
}

inline StringFormat* fmt(AX ax, AY ay, bool ellipsis = false) {
    std::map<int, StringFormat*>& cache = fmt_cache();
    int a = (int)ax, b = (int)ay;
    if (a < 0 || a > 2 || b < 0 || b > 2) { a = 0; b = 0; }
    int e = ellipsis ? 1 : 0;
    int key = a * 100 + b * 10 + e;
    auto found = cache.find(key);
    if (found != cache.end()) return found->second;
    StringFormat* f = new StringFormat();
    f->SetAlignment(ax == AX::Near ? StringAlignmentNear
                   : ax == AX::Center ? StringAlignmentCenter : StringAlignmentFar);
    f->SetLineAlignment(ay == AY::Near ? StringAlignmentNear
                        : ay == AY::Center ? StringAlignmentCenter : StringAlignmentFar);
    f->SetFormatFlags(StringFormatFlagsNoWrap);
    if (ellipsis) f->SetTrimming(StringTrimmingEllipsisCharacter);
    cache[key] = f;
    return f;
}

// ---------- примитивы ----------

inline void round_path(GraphicsPath& p, R r, float rad) {
    float d = rad * 2.f;
    if (d > r.w) d = r.w;
    if (d > r.h) d = r.h;
    if (d < 0.5f) {
        p.AddRectangle(r.to_rectf());
        return;
    }
    p.AddArc(r.x, r.y, d, d, 180.f, 90.f);
    p.AddArc(r.x + r.w - d, r.y, d, d, 270.f, 90.f);
    p.AddArc(r.x + r.w - d, r.y + r.h - d, d, d, 0.f, 90.f);
    p.AddArc(r.x, r.y + r.h - d, d, d, 90.f, 90.f);
    p.CloseFigure();
}

// ---- глобальная прозрачность и блюр поверхностей (настраивается в «Кастомизация GUI») ----
inline float& ui_opacity() { static float v = 1.f; return v; }
inline bool& blur_all_on() { static bool v = false; return v; }
using BlurFn = void (*)(Graphics&, R, float);
inline BlurFn& blur_hook() { static BlurFn h = nullptr; return h; }

// все цвета проходят через множитель прозрачности
inline Color fx(Color c) {
    float o = ui_opacity();
    if (o >= 0.999f) return c;
    return th::with_alpha(c, (int)(c.GetA() * o));
}

// полупрозрачная поверхность получает размытие фона под собой (если включено)
inline void surface_blur(Graphics& g, R r, float rad, Color c) {
    if (blur_all_on() && blur_hook() && c.GetA() > 8) blur_hook()(g, r, rad);
}

inline void fill_round(Graphics& g, R r, float rad, Color c) {
    if (!r.valid()) return;
    if (r.w < 1.f || r.h < 1.f) return;
    c = fx(c);
    surface_blur(g, r, rad, c);
    GraphicsPath p;
    round_path(p, r, rad);
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

inline void stroke_round(Graphics& g, R r, float rad, Color c, float width = 1.f) {
    if (!r.valid() || r.w < 1.f || r.h < 1.f) return;   // обводка непрозрачная: не сливается с фоном
    GraphicsPath p;
    round_path(p, r, rad);
    Pen pen(c, width);
    g.DrawPath(&pen, &p);
}

inline void hairline(Graphics& g, float x1, float y1, float x2, float y2, Color c, float w = 1.f) {
    Pen pen(c, w);
    g.DrawLine(&pen, x1, y1, x2, y2);
}

inline void vgrad(Graphics& g, R r, float rad, Color top, Color bottom) {
    if (!r.valid() || r.w < 1.f || r.h < 1.f) return;
    top = fx(top);
    bottom = fx(bottom);
    surface_blur(g, r, rad, top);
    GraphicsPath p;
    round_path(p, r, rad);
    LinearGradientBrush b(PointF(r.x, r.y), PointF(r.x, r.bottom() + 0.01f), top, bottom);
    g.FillPath(&b, &p);
}

inline void diag_grad(Graphics& g, R r, float rad, Color a, Color b) {
    if (!r.valid() || r.w < 1.f || r.h < 1.f) return;
    a = fx(a);
    b = fx(b);
    surface_blur(g, r, rad, a);
    GraphicsPath p;
    round_path(p, r, rad);
    LinearGradientBrush br(PointF(r.x, r.y), PointF(r.right(), r.bottom()), a, b);
    g.FillPath(&br, &p);
}

inline void bg_gradient(Graphics& g, R r, Color top, Color bottom) {
    LinearGradientBrush b(PointF(r.x, r.y), PointF(r.x, r.bottom()), top, bottom);
    g.FillRectangle(&b, r.to_rectf());
}

// Мягкое свечение вокруг прямоугольника (несколько расширяющихся контуров).
// облегчённый режим: на медленных кадрах свечения и тени упрощаются (включается из кадра)
inline bool& lite_mode() { static bool v = false; return v; }

// ---- кэш слоёв: статичное свечение рисуется один раз в битмап, дальше — перенос ----
// Ключ — размер, цвет и сила (с округлением), масштаб. Позиция не входит: битмап
// переносится в нужное место. Общий объём ограничен, при переполнении кэш сбрасывается.
inline std::map<std::string, Bitmap*>& layer_cache() { static std::map<std::string, Bitmap*> c; return c; }
inline long long& layer_cache_px() { static long long v = 0; return v; }
inline void layer_cache_clear() {
    for (auto& kv : layer_cache()) delete kv.second;
    layer_cache().clear();
    layer_cache_px() = 0;
}

inline float& supersample();   // определяется ниже

template <class F>
inline void cached_layer(Graphics& g, R r, float pad, const std::string& key, F draw_fn) {
    const float s = supersample();
    const int W = (int)std::ceil(r.w + pad * 2.f);
    const int H = (int)std::ceil(r.h + pad * 2.f);
    if (W <= 0 || H <= 0 || W > 2048 || H > 2048) { draw_fn(g, r); return; }
    char kb[64];
    snprintf(kb, sizeof(kb), "|%dx%d|%d", W, H, (int)std::lround(s * 100.f));
    const std::string k = key + kb;
    auto& c = layer_cache();
    auto it = c.find(k);
    if (it == c.end()) {
        const long long px = (long long)(W * s) * (long long)(H * s);
        if (layer_cache_px() + px > 16000000LL || c.size() > 400) layer_cache_clear();
        Bitmap* bm = new Bitmap((INT)std::lround(W * s), (INT)std::lround(H * s), PixelFormat32bppPARGB);
        if (!bm || bm->GetLastStatus() != Ok) { delete bm; draw_fn(g, r); return; }
        {
            Graphics gb(bm);
            gb.SetSmoothingMode(SmoothingModeAntiAlias);
            gb.SetPixelOffsetMode(PixelOffsetModeHalf);
            gb.Clear(Color(0, 0, 0, 0));
            gb.ScaleTransform(s, s);
            gb.TranslateTransform(pad - r.x, pad - r.y);
            draw_fn(gb, r);
        }
        layer_cache_px() += px;
        it = c.emplace(k, bm).first;
    }
    g.DrawImage(it->second, RectF(r.x - pad, r.y - pad, (REAL)W, (REAL)H));
}

inline void glow_direct(Graphics& g, R r, float rad, Color c, float strength, int layers) {
    for (int i = layers; i >= 1; --i) {
        float spread = (float)i * 1.8f + 1.f;
        int a = (int)((float)(layers - i + 1) * (2.2f * strength) * 255.f / (layers * 8.f));
        if (a <= 0) continue;
        if (a > 90) a = 90;
        stroke_round(g, r.grow(spread), rad + spread, th::with_alpha(c, (int)(a * strength)), 1.f + spread * 0.5f);
    }
}

inline void glow(Graphics& g, R r, float rad, Color c, float strength = 1.f, int layers = 3) {
    if (strength <= 0.01f) return;
    if (lite_mode()) { layers = 1; strength *= 0.6f; }
    const float pad = ((float)layers * 1.8f + 1.f) * 1.3f + 4.f;
    // сила квантуется до 0.05, чтобы плавно меняющееся свечение не создавало новый битмап каждый кадр
    const int sq = (int)std::lround(strength * 20.f);
    char key[160];
    snprintf(key, sizeof(key), "glow|%.1f|%.1f|%.1f|%08X|%d|%d", r.w, r.h, rad,
             (unsigned)c.GetValue(), sq, layers);
    const float qs = (float)sq / 20.f;
    cached_layer(g, r, pad, key, [=](Graphics& gg, R rr) { glow_direct(gg, rr, rad, c, qs, layers); });
}

// Мягкая тень «под» элементом.
inline void shadow(Graphics& g, R r, float rad, float offsetY = 4.f, float spread = 8.f, int alpha = 60) {
    if (lite_mode()) return;
    for (int i = 2; i >= 1; --i) {
        float s = spread * (float)i / 3.f;
        R rr = r.grow(s).offset(0.f, offsetY);
        int a = alpha / (i * 2);
        fill_round(g, rr, rad + s, Color((BYTE)a, 0, 0, 0));
    }
}

// ---------- текст ----------
//
// GDI+ DrawString — самая дорогая операция кадра: на экран приходится
// 100+ строк, и каждая заново растеризует глифы (это и было причиной лагов).
// Поэтому строка один раз рисуется в маленький битмап в физическом
// разрешении (supersample = текущий масштаб окна) и дальше просто блитится.
// Ключ кэша включает текст, размер, начертание, цвет, размер бокса и
// выравнивание — то есть результат всегда совпадает с прямой отрисовкой.

inline float& supersample() { static float v = 1.f; return v; }
inline void set_supersample(float s) { supersample() = (s > 0.25f && s < 8.f) ? s : 1.f; }

struct TextEntry { Bitmap* bmp = nullptr; int w = 0, h = 0; };

inline std::map<std::wstring, TextEntry>& text_cache() {
    static std::map<std::wstring, TextEntry> c;
    return c;
}
inline size_t& text_cache_px() { static size_t v = 0; return v; }
inline long long& text_miss_count() { static long long v = 0; return v; }   // для диагностики

inline void text_cache_clear() {
    for (auto& kv : text_cache()) delete kv.second.bmp;
    text_cache().clear();
    text_cache_px() = 0;
}

inline void text_direct(Graphics& g, const wchar_t* s, Font* f, R box, Color c,
                        AX ax, AY ay, bool ellipsis) {
    SolidBrush b(c);
    g.DrawString(s, -1, f, box.to_rectf(), fmt(ax, ay, ellipsis), &b);
}

inline void text(Graphics& g, const wchar_t* s, Font* f, R box, Color c,
                 AX ax = AX::Near, AY ay = AY::Center, bool ellipsis = true) {
    if (!s || !*s || !f || !box.valid()) return;   // текст всегда контрастный, без просвечивания
    if (c.GetA() == 0) return;

    const float ss = supersample();
    const int pad = (int)std::lround(6.f * ss);          // запас, чтобы не срезать выносные
    int bw = (int)std::lround(box.w * ss);
    int bh = (int)std::lround(box.h * ss);
    if (bw < 2 || bh < 2 || bw + pad * 2 > 2000 || bh + pad * 2 > 320) {
        text_direct(g, s, f, box, c, ax, ay, ellipsis);
        return;
    }

    const int px = (int)std::lround(f->GetSize());
    const INT style = f->GetStyle();
    const int bold = font_is_semibold(f) ? 1 : 0;
    const int italic = (style & FontStyleItalic) ? 1 : 0;

    // Цвет квантуем: анимированные цвета (hover, затухание) иначе создавали
    // новую растеризацию каждый кадр и раздували кэш.
    auto qc = [](BYTE v) { int q = ((v + 2) / 4) * 4; return (BYTE)(q > 255 ? 252 : q); };
    Color cq(qc(c.GetA()), qc(c.GetR()), qc(c.GetG()), qc(c.GetB()));
    c = cq;

    wchar_t kb[96];
    swprintf(kb, 96, L"\x1%08X|%d|%d|%d|%d|%d|%d|%d|%d|%d",
             (unsigned)c.GetValue(), px, bold, italic, bw, bh,
             (int)ax, (int)ay, ellipsis ? 1 : 0, (int)std::lround(ss * 100.f));
    std::wstring key = s;
    key += kb;

    auto it = text_cache().find(key);
    if (it == text_cache().end()) {
        ++text_miss_count();
        const int full_w = bw + pad * 2, full_h = bh + pad * 2;
        if (text_cache_px() + (size_t)full_w * (size_t)full_h > 24000000u || text_cache().size() > 3000)
            text_cache_clear();
        Bitmap* bmp = new Bitmap(full_w, full_h, PixelFormat32bppPARGB);
        if (!bmp || bmp->GetLastStatus() != Ok) { delete bmp; text_direct(g, s, f, box, c, ax, ay, ellipsis); return; }
        {
            Graphics bg(bmp);
            // мелкий текст — с хинтингом (ровные вертикали), крупный — чистое сглаживание
            bg.SetTextRenderingHint(px * ss <= 13.f ? TextRenderingHintAntiAliasGridFit
                                                    : TextRenderingHintAntiAlias);
            bg.SetSmoothingMode(SmoothingModeNone);
            bg.SetPixelOffsetMode(PixelOffsetModeHalf);
            SolidBrush brush(c);
            const int bpx = (int)std::lround(px * ss);
            bg.DrawString(s, -1, font_raw(bpx, bold != 0, italic != 0),
                          RectF((REAL)pad, (REAL)pad, (REAL)bw, (REAL)bh),
                          fmt(ax, ay, ellipsis), &brush);
        }
        TextEntry e;
        e.bmp = bmp;
        e.w = full_w;
        e.h = full_h;
        text_cache_px() += (size_t)full_w * (size_t)full_h;
        it = text_cache().insert(std::make_pair(key, e)).first;
    }

    const TextEntry& e = it->second;
    const float inv = 1.f / ss;
    // Привязываем позицию к физической пиксельной сетке: pad — целое число
    // пикселей битмапа, поэтому после сдвига текст ложится точно на пиксели
    // без билинейного размытия (из-за него шрифт и выглядел «неровным»).
    float dx = box.x - (REAL)pad * inv;
    float dy = box.y - (REAL)pad * inv;
    dx = std::floor(dx * ss + 0.5f) * inv;
    dy = std::floor(dy * ss + 0.5f) * inv;
    RectF dst(dx, dy, (REAL)e.w * inv, (REAL)e.h * inv);
    g.DrawImage(e.bmp, dst, 0.f, 0.f, (REAL)e.w, (REAL)e.h, UnitPixel);
}

inline void text(Graphics& g, const std::wstring& s, Font* f, R box, Color c,
                 AX ax = AX::Near, AY ay = AY::Center, bool ellipsis = true) {
    text(g, s.c_str(), f, box, c, ax, ay, ellipsis);
}

inline void text_px(Graphics& g, const wchar_t* s, int px, bool bold, R box, Color c,
                    AX ax = AX::Near, AY ay = AY::Center, bool ellipsis = true) {
    text(g, s, font(px, bold), box, c, ax, ay, ellipsis);
}

inline void text_px(Graphics& g, const std::wstring& s, int px, bool bold, R box, Color c,
                    AX ax = AX::Near, AY ay = AY::Center, bool ellipsis = true) {
    text_px(g, s.c_str(), px, bold, box, c, ax, ay, ellipsis);
}

inline float measure(Graphics& g, const wchar_t* s, Font* f) {
    if (!s || !*s || !f) return 0.f;
    RectF out;
    g.MeasureString(s, -1, f, PointF(0, 0), &out);
    return out.Width;
}

// ---------- изображения ----------

inline std::map<std::wstring, Bitmap*>& image_cache() {
    static std::map<std::wstring, Bitmap*> cache;
    return cache;
}

inline std::set<std::wstring>& image_failed() {
    static std::set<std::wstring> failed;
    return failed;
}

// Отпечаток файла (время изменения + размер): если картинку перезаписали, кэш не отдаёт старую.
// 0 — файла нет: тогда ничего не кэшируем, позже файл появится и загрузится.
inline unsigned long long image_stamp(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa)) return 0;
    unsigned long long t = ((unsigned long long)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
    return t ^ ((unsigned long long)fa.nFileSizeLow << 7) ^ 1ull;
}

inline Bitmap* image(const std::wstring& path) {
    std::map<std::wstring, Bitmap*>& cache = image_cache();
    std::set<std::wstring>& failed = image_failed();
    if (path.empty()) return nullptr;
    unsigned long long stamp = image_stamp(path);
    if (stamp == 0) return nullptr;
    std::wstring key = path + L"|" + std::to_wstring(stamp);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    if (failed.count(key)) return nullptr;
    Bitmap* bmp = new Bitmap(path.c_str());
    if (bmp->GetLastStatus() != Ok || bmp->GetWidth() == 0 || bmp->GetHeight() == 0) {
        delete bmp;
        failed.insert(key);
        return nullptr;
    }
    cache[key] = bmp;
    return bmp;
}



// Вписать изображение в прямоугольник с обрезкой «cover».
inline void image_cover(Graphics& g, Bitmap* bmp, R dst, float rad) {
    if (!bmp || !dst.valid()) return;
    float bw = (float)bmp->GetWidth(), bh = (float)bmp->GetHeight();
    if (bw <= 0.f || bh <= 0.f) return;
    float scale = (dst.w / bw > dst.h / bh) ? dst.w / bw : dst.h / bh;
    float sw = dst.w / scale, sh = dst.h / scale;
    float sx = (bw - sw) * 0.5f, sy = (bh - sh) * 0.5f;

    GraphicsState st = g.Save();
    GraphicsPath clip;
    round_path(clip, dst, rad);
    g.SetClip(&clip);
    g.DrawImage(bmp, dst.to_rectf(), sx, sy, sw, sh, UnitPixel);
    g.Restore(st);
}


// Значок-чип произвольной формы (для админки и профиля).
inline Color with_alpha_c(Color base, int a) {
    return Color((BYTE)a, base.GetR(), base.GetG(), base.GetB());
}

// ---------- значки ----------
//
// Значок = «медаль»: градиентная плитка нужной формы с обводкой, блик сверху,
// тень снизу и глиф по центру. Плитка растеризуется один раз в физическом
// разрешении и кэшируется (ключ: цвет + форма + размер), глиф рисуется уже
// кэшем текста — в кадре остаются только две копии битмапа.

inline std::map<unsigned long long, Bitmap*>& badge_cache() {
    static std::map<unsigned long long, Bitmap*> c;
    return c;
}
inline float& badge_cache_ss() { static float v = -1.f; return v; }

inline void badge_cache_clear() {
    for (auto& kv : badge_cache()) delete kv.second;
    badge_cache().clear();
    badge_cache_ss() = -1.f;
}

inline void badge_path(GraphicsPath& p, R r, int shape) {
    if (shape == 1) {
        // ромб с чуть скошенными углами
        float k = r.w * 0.12f;
        PointF pts[8] = {
            PointF(r.cx(), r.y), PointF(r.right() - k, r.y + k * 1.4f),
            PointF(r.right(), r.cy()), PointF(r.right() - k, r.bottom() - k * 1.4f),
            PointF(r.cx(), r.bottom()), PointF(r.x + k, r.bottom() - k * 1.4f),
            PointF(r.x, r.cy()), PointF(r.x + k, r.y + k * 1.4f)
        };
        p.AddPolygon(pts, 8);
    } else if (shape == 2) {
        // шестиугольник
        PointF pts[6];
        for (int i = 0; i < 6; ++i) {
            float a = -1.5707963f + (float)i * 1.0471976f;
            pts[i] = PointF(r.cx() + r.w * 0.5f * std::cos(a), r.cy() + r.h * 0.5f * std::sin(a));
        }
        p.AddPolygon(pts, 6);
    } else {
        round_path(p, r, r.h * 0.5f);
    }
}

inline Bitmap* badge_plate(unsigned int color, int shape, int px) {
    if (px < 6) px = 6;
    const float ss = supersample();
    if (std::fabs(badge_cache_ss() - ss) > 0.001f) badge_cache_clear();
    badge_cache_ss() = ss;

    unsigned long long key = ((unsigned long long)color << 20) |
                             ((unsigned long long)(shape & 7) << 16) | (unsigned)px;
    auto& cache = badge_cache();
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;

    Color c(255, (BYTE)((color >> 16) & 0xFF), (BYTE)((color >> 8) & 0xFF), (BYTE)(color & 0xFF));
    const int pad = 2;
    const int full = px + pad * 2;
    Bitmap* bmp = new Bitmap(full, full, PixelFormat32bppPARGB);
    if (!bmp || bmp->GetLastStatus() != Ok) { delete bmp; return nullptr; }

    {
        Graphics g(bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetCompositingMode(CompositingModeSourceCopy);
        g.Clear(Color(0, 0, 0, 0));
        g.SetCompositingMode(CompositingModeSourceOver);

        R box((REAL)pad, (REAL)pad, (REAL)px, (REAL)px);
        GraphicsPath p;
        badge_path(p, box, shape);

        // тело: диагональный градиент от светлого к тёмному
        LinearGradientBrush body(PointF(box.x, box.y), PointF(box.right(), box.bottom()),
                                 th::tone(c, 0.42f), th::tone(c, -0.34f));
        g.FillPath(&body, &p);

        // блик сверху
        {
            GraphicsState st = g.Save();
            g.SetClip(&p);
            RectF gl(box.x - box.w * 0.1f, box.y - box.h * 0.35f, box.w * 1.2f, box.h * 0.72f);
            LinearGradientBrush gloss(PointF(0.f, gl.Y), PointF(0.f, gl.Y + gl.Height),
                                      Color(115, 255, 255, 255), Color(0, 255, 255, 255));
            g.FillEllipse(&gloss, gl);
            // затемнение снизу
            RectF dn(box.x, box.y + box.h * 0.55f, box.w, box.h * 0.6f);
            LinearGradientBrush dark(PointF(0.f, dn.Y), PointF(0.f, dn.Y + dn.Height),
                                     Color(0, 0, 0, 0), Color(58, 0, 0, 0));
            g.FillEllipse(&dark, dn);
            g.Restore(st);
        }

        // обводка + внутренний контур
        float w = px * 0.06f;
        if (w < 1.f) w = 1.f;
        Pen rim(th::with_alpha(th::tone(c, 0.72f), 240), w);
        g.DrawPath(&rim, &p);
        Pen inner(th::with_alpha(th::tone(c, -0.45f), 90), std::max(1.f, w * 0.7f));
        GraphicsPath innerP;
        badge_path(innerP, box.inset(w * 1.9f), shape);
        g.DrawPath(&inner, &innerP);
    }
    cache[key] = bmp;
    return bmp;
}

// Значок в кадре: ореол + плитка + глиф. Размер задаётся прямоугольником (квадрат).
inline void badge(Graphics& g, R box, unsigned int color, int shape, const wchar_t* glyph,
                  float glowK = 0.35f) {
    if (!box.valid() || box.w < 4.f) return;
    Color c(255, (BYTE)((color >> 16) & 0xFF), (BYTE)((color >> 8) & 0xFF), (BYTE)(color & 0xFF));
    const float ss = supersample();
    const int px = (int)std::lround(box.w * ss);
    if (glowK > 0.02f) glow(g, box, box.h * 0.5f, c, glowK, 2);

    Bitmap* plate = badge_plate(color, shape, px);
    if (plate) {
        const float inv = 1.f / ss;
        float dx = std::floor(box.x * ss + 0.5f) * inv - 2.f * inv;
        float dy = std::floor(box.y * ss + 0.5f) * inv - 2.f * inv;
        g.DrawImage(plate, RectF(dx, dy, (REAL)px * inv + 4.f * inv, (REAL)px * inv + 4.f * inv),
                    0.f, 0.f, (REAL)plate->GetWidth(), (REAL)plate->GetHeight(), UnitPixel);
    }
    if (glyph && *glyph) {
        int gp = (int)std::lround(box.h * 0.62f);
        if (gp < 8) gp = 8;
        // тень + светлый глиф: читается и на золоте, и на тёмном
        text_px(g, glyph, gp, true, R(box.x, box.y + box.h * 0.09f, box.w, box.h),
                Color(110, 0, 0, 0), AX::Center, AY::Center, false);
        text_px(g, glyph, gp, true, box, Color(255, 255, 255, 252), AX::Center, AY::Center, false);
    }
}

inline void badge_stub(Graphics& g, R r, unsigned int color, int shape, const wchar_t* label) {
    badge(g, r, color, shape, label, 0.f);
}

// Освобождает все кэшированные GDI+-объекты (вызывать до GdiplusShutdown).
inline void shutdown() {
    text_cache_clear();
    badge_cache_clear();
    for (auto& kv : font_cache()) delete kv.second;
    font_cache().clear();
    for (auto& kv : fmt_cache()) delete kv.second;
    fmt_cache().clear();
    for (auto& kv : image_cache()) delete kv.second;
    image_cache().clear();
    image_failed().clear();
}

} // namespace draw

#endif // THEWALL2_UI_DRAW_HPP
