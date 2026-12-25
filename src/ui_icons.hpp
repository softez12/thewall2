#pragma once
#ifndef THEWALL2_UI_ICONS_HPP
#define THEWALL2_UI_ICONS_HPP

#include "ui_geom.hpp"
#include <windows.h>
#include <gdiplus.h>
#include <cmath>

// Векторные иконки рисуются путями GDI+: они всегда резкие, наследуют цвет темы
// и не зависят от того, какие шрифты-глифы установлены в системе.

namespace icons {

using namespace Gdiplus;

enum class Id {
    None,
    Home,
    Grid,
    Heart,
    User,
    Shield,
    Gear,
    Info,
    Star,
    Play,
    Search,
    Plus,
    Trash,
    Palette,
    Check,
    Folder,
    Power,
    Minus,
    Close,
    Sparkle,
    Download,
    Cpu,
    Bolt,
    Chevron,
    Globe,
    Moon,
    Users,
    Refresh
};

namespace detail {

inline void round_rect_units(GraphicsPath& p, float x, float y, float w, float h, float r) {
    float d = r * 2.f;
    if (d > w) d = w;
    if (d > h) d = h;
    p.AddArc(x, y, d, d, 180.f, 90.f);
    p.AddArc(x + w - d, y, d, d, 270.f, 90.f);
    p.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
    p.AddArc(x, y + h - d, d, d, 90.f, 90.f);
    p.CloseFigure();
}

inline PointF P(float x, float y) { return PointF(x, y); }

inline void star(GraphicsPath& p, float cx, float cy, float outer, float inner, int points) {
    PointF pts[24];
    int n = points * 2;
    if (n > 24) n = 24;
    for (int i = 0; i < n; ++i) {
        float a = (float)(-1.5707963 + i * 3.14159265 / points);
        float r = (i % 2 == 0) ? outer : inner;
        pts[i] = PointF(cx + r * std::cos(a), cy + r * std::sin(a));
    }
    p.AddPolygon(pts, n);
}

} // namespace detail

inline void draw(Graphics& g, Id id, R box, Color c, float strokePx = 1.7f, bool filled = false) {
    if (id == Id::None || !box.valid()) return;
    float s = box.w < box.h ? box.w : box.h;
    if (s <= 1.f) return;

    GraphicsState st = g.Save();
    g.TranslateTransform(box.x + (box.w - s) * 0.5f, box.y + (box.h - s) * 0.5f);
    g.ScaleTransform(s, s);

    Pen pen(c, strokePx / s);
    pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    pen.SetLineJoin(LineJoinRound);
    SolidBrush brush(c);

    GraphicsPath p;

    switch (id) {
    case Id::Home: {
        g.DrawLine(&pen, 0.14f, 0.50f, 0.50f, 0.18f);
        g.DrawLine(&pen, 0.50f, 0.18f, 0.86f, 0.50f);
        g.DrawLine(&pen, 0.24f, 0.46f, 0.24f, 0.84f);
        g.DrawLine(&pen, 0.24f, 0.84f, 0.76f, 0.84f);
        g.DrawLine(&pen, 0.76f, 0.84f, 0.76f, 0.46f);
        g.DrawLine(&pen, 0.44f, 0.84f, 0.44f, 0.64f);
        g.DrawLine(&pen, 0.44f, 0.64f, 0.56f, 0.64f);
        g.DrawLine(&pen, 0.56f, 0.64f, 0.56f, 0.84f);
        break;
    }
    case Id::Grid: {
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                GraphicsPath q;
                detail::round_rect_units(q, 0.14f + i * 0.40f, 0.14f + j * 0.40f, 0.32f, 0.32f, 0.08f);
                if (filled) g.FillPath(&brush, &q);
                else g.DrawPath(&pen, &q);
            }
        }
        break;
    }
    case Id::Heart: {
        p.StartFigure();
        p.AddBezier(0.50f, 0.84f, 0.10f, 0.56f, 0.14f, 0.20f, 0.32f, 0.20f);
        p.AddBezier(0.32f, 0.20f, 0.43f, 0.20f, 0.50f, 0.29f, 0.50f, 0.34f);
        p.AddBezier(0.50f, 0.29f, 0.57f, 0.20f, 0.68f, 0.20f, 0.68f, 0.20f);
        p.AddBezier(0.68f, 0.20f, 0.86f, 0.20f, 0.90f, 0.56f, 0.50f, 0.84f);
        p.CloseFigure();
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::User: {
        g.DrawEllipse(&pen, 0.34f, 0.14f, 0.32f, 0.32f);
        p.StartFigure();
        p.AddBezier(0.16f, 0.86f, 0.18f, 0.62f, 0.36f, 0.56f, 0.50f, 0.56f);
        p.AddBezier(0.50f, 0.56f, 0.64f, 0.56f, 0.82f, 0.62f, 0.84f, 0.86f);
        g.DrawPath(&pen, &p);
        break;
    }
    case Id::Shield: {
        p.StartFigure();
        p.AddLine(0.50f, 0.12f, 0.82f, 0.26f);
        p.AddLine(0.82f, 0.26f, 0.82f, 0.50f);
        p.AddBezier(0.82f, 0.50f, 0.80f, 0.70f, 0.64f, 0.82f, 0.50f, 0.88f);
        p.AddBezier(0.50f, 0.88f, 0.36f, 0.82f, 0.20f, 0.70f, 0.18f, 0.50f);
        p.AddLine(0.18f, 0.50f, 0.18f, 0.26f);
        p.CloseFigure();
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::Gear: {
        g.DrawEllipse(&pen, 0.32f, 0.32f, 0.36f, 0.36f);
        for (int i = 0; i < 8; ++i) {
            float a = (float)(i * 3.14159265 / 4.0);
            float x1 = 0.50f + 0.31f * std::cos(a), y1 = 0.50f + 0.31f * std::sin(a);
            float x2 = 0.50f + 0.43f * std::cos(a), y2 = 0.50f + 0.43f * std::sin(a);
            g.DrawLine(&pen, x1, y1, x2, y2);
        }
        break;
    }
    case Id::Info: {
        g.DrawEllipse(&pen, 0.12f, 0.12f, 0.76f, 0.76f);
        g.DrawLine(&pen, 0.50f, 0.44f, 0.50f, 0.70f);
        g.FillEllipse(&brush, 0.46f, 0.28f, 0.08f, 0.08f);
        break;
    }
    case Id::Star: {
        detail::star(p, 0.5f, 0.52f, 0.40f, 0.17f, 5);
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::Play: {
        p.StartFigure();
        p.AddLine(0.30f, 0.16f, 0.84f, 0.50f);
        p.AddLine(0.84f, 0.50f, 0.30f, 0.84f);
        p.CloseFigure();
        g.FillPath(&brush, &p);
        break;
    }
    case Id::Search: {
        g.DrawEllipse(&pen, 0.16f, 0.16f, 0.50f, 0.50f);
        g.DrawLine(&pen, 0.62f, 0.62f, 0.84f, 0.84f);
        break;
    }
    case Id::Plus: {
        g.DrawLine(&pen, 0.50f, 0.20f, 0.50f, 0.80f);
        g.DrawLine(&pen, 0.20f, 0.50f, 0.80f, 0.50f);
        break;
    }
    case Id::Trash: {
        g.DrawLine(&pen, 0.16f, 0.28f, 0.84f, 0.28f);
        g.DrawLine(&pen, 0.38f, 0.28f, 0.40f, 0.16f);
        g.DrawLine(&pen, 0.40f, 0.16f, 0.60f, 0.16f);
        g.DrawLine(&pen, 0.60f, 0.16f, 0.62f, 0.28f);
        p.StartFigure();
        p.AddLine(0.24f, 0.28f, 0.30f, 0.86f);
        p.AddLine(0.30f, 0.86f, 0.70f, 0.86f);
        p.AddLine(0.70f, 0.86f, 0.76f, 0.28f);
        g.DrawPath(&pen, &p);
        g.DrawLine(&pen, 0.42f, 0.42f, 0.44f, 0.72f);
        g.DrawLine(&pen, 0.58f, 0.42f, 0.56f, 0.72f);
        break;
    }
    case Id::Palette: {
        g.DrawEllipse(&pen, 0.12f, 0.12f, 0.76f, 0.76f);
        g.FillEllipse(&brush, 0.33f, 0.33f, 0.10f, 0.10f);
        g.FillEllipse(&brush, 0.56f, 0.30f, 0.10f, 0.10f);
        g.FillEllipse(&brush, 0.40f, 0.58f, 0.10f, 0.10f);
        break;
    }
    case Id::Check: {
        g.DrawLine(&pen, 0.18f, 0.52f, 0.42f, 0.76f);
        g.DrawLine(&pen, 0.42f, 0.76f, 0.82f, 0.26f);
        break;
    }
    case Id::Folder: {
        p.StartFigure();
        p.AddLine(0.12f, 0.32f, 0.40f, 0.32f);
        p.AddLine(0.40f, 0.32f, 0.48f, 0.22f);
        p.AddLine(0.48f, 0.22f, 0.88f, 0.22f);
        p.AddLine(0.88f, 0.22f, 0.88f, 0.80f);
        p.AddLine(0.88f, 0.80f, 0.12f, 0.80f);
        p.CloseFigure();
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::Power: {
        g.DrawArc(&pen, 0.20f, 0.20f, 0.60f, 0.60f, -55.f, 290.f);
        g.DrawLine(&pen, 0.50f, 0.12f, 0.50f, 0.46f);
        break;
    }
    case Id::Minus: {
        g.DrawLine(&pen, 0.22f, 0.50f, 0.78f, 0.50f);
        break;
    }
    case Id::Close: {
        g.DrawLine(&pen, 0.26f, 0.26f, 0.74f, 0.74f);
        g.DrawLine(&pen, 0.74f, 0.26f, 0.26f, 0.74f);
        break;
    }
    case Id::Sparkle: {
        p.StartFigure();
        p.AddBezier(0.50f, 0.10f, 0.56f, 0.38f, 0.62f, 0.44f, 0.90f, 0.50f);
        p.AddBezier(0.90f, 0.50f, 0.62f, 0.56f, 0.56f, 0.62f, 0.50f, 0.90f);
        p.AddBezier(0.50f, 0.90f, 0.44f, 0.62f, 0.38f, 0.56f, 0.10f, 0.50f);
        p.AddBezier(0.10f, 0.50f, 0.38f, 0.44f, 0.44f, 0.38f, 0.50f, 0.10f);
        p.CloseFigure();
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::Download: {
        g.DrawLine(&pen, 0.50f, 0.14f, 0.50f, 0.62f);
        g.DrawLine(&pen, 0.32f, 0.45f, 0.50f, 0.63f);
        g.DrawLine(&pen, 0.50f, 0.63f, 0.68f, 0.45f);
        g.DrawLine(&pen, 0.22f, 0.84f, 0.78f, 0.84f);
        break;
    }
    case Id::Cpu: {
        GraphicsPath q;
        detail::round_rect_units(q, 0.26f, 0.26f, 0.48f, 0.48f, 0.08f);
        g.DrawPath(&pen, &q);
        GraphicsPath q2;
        detail::round_rect_units(q2, 0.40f, 0.40f, 0.20f, 0.20f, 0.04f);
        g.DrawPath(&pen, &q2);
        for (int i = 0; i < 3; ++i) {
            float o = 0.36f + i * 0.14f;
            g.DrawLine(&pen, o, 0.14f, o, 0.26f);
            g.DrawLine(&pen, o, 0.74f, o, 0.86f);
            g.DrawLine(&pen, 0.14f, o, 0.26f, o);
            g.DrawLine(&pen, 0.74f, o, 0.86f, o);
        }
        break;
    }
    case Id::Bolt: {
        p.StartFigure();
        p.AddLine(0.56f, 0.10f, 0.26f, 0.54f);
        p.AddLine(0.26f, 0.54f, 0.46f, 0.54f);
        p.AddLine(0.46f, 0.54f, 0.40f, 0.90f);
        p.AddLine(0.40f, 0.90f, 0.74f, 0.44f);
        p.AddLine(0.74f, 0.44f, 0.52f, 0.44f);
        p.CloseFigure();
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::Chevron: {
        g.DrawLine(&pen, 0.40f, 0.24f, 0.66f, 0.50f);
        g.DrawLine(&pen, 0.66f, 0.50f, 0.40f, 0.76f);
        break;
    }
    case Id::Globe: {
        g.DrawEllipse(&pen, 0.14f, 0.14f, 0.72f, 0.72f);
        g.DrawEllipse(&pen, 0.38f, 0.14f, 0.24f, 0.72f);
        g.DrawLine(&pen, 0.16f, 0.50f, 0.84f, 0.50f);
        break;
    }
    case Id::Moon: {
        p.StartFigure();
        p.AddBezier(0.62f, 0.12f, 0.24f, 0.22f, 0.22f, 0.78f, 0.62f, 0.88f);
        p.AddBezier(0.62f, 0.88f, 0.40f, 0.72f, 0.40f, 0.28f, 0.62f, 0.12f);
        p.CloseFigure();
        if (filled) g.FillPath(&brush, &p);
        else g.DrawPath(&pen, &p);
        break;
    }
    case Id::Users: {
        g.DrawEllipse(&pen, 0.16f, 0.22f, 0.26f, 0.26f);
        p.StartFigure();
        p.AddBezier(0.06f, 0.80f, 0.08f, 0.62f, 0.20f, 0.56f, 0.29f, 0.56f);
        g.DrawPath(&pen, &p);
        g.DrawEllipse(&pen, 0.56f, 0.18f, 0.28f, 0.28f);
        p.Reset();
        p.StartFigure();
        p.AddBezier(0.46f, 0.86f, 0.48f, 0.62f, 0.62f, 0.54f, 0.70f, 0.54f);
        p.AddBezier(0.70f, 0.54f, 0.84f, 0.54f, 0.94f, 0.62f, 0.94f, 0.86f);
        g.DrawPath(&pen, &p);
        break;
    }
    case Id::Refresh: {
        g.DrawArc(&pen, 0.18f, 0.18f, 0.64f, 0.64f, 40.f, 280.f);
        g.DrawLine(&pen, 0.74f, 0.20f, 0.80f, 0.38f);
        g.DrawLine(&pen, 0.80f, 0.38f, 0.62f, 0.42f);
        break;
    }
    default:
        g.DrawEllipse(&pen, 0.2f, 0.2f, 0.6f, 0.6f);
        break;
    }

    g.Restore(st);
}

} // namespace icons

#endif // THEWALL2_UI_ICONS_HPP
