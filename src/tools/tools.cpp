// tools.cpp — реализация на модул "tools" (Етап 4: селекция и симетрия).
#include "tools/tools.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace kotopaint {
namespace {
constexpr float kPi = 3.14159265358979323846f;

Rgba8 rainbowColor(float hue, std::uint8_t alpha) {
    constexpr Rgba8 palette[] = {
        {235, 49, 88, 255}, {243, 145, 31, 255}, {226, 195, 25, 255},
        {28, 173, 101, 255}, {46, 115, 230, 255}, {156, 65, 216, 255},
    };
    const int index = static_cast<int>(hue);
    const auto& from = palette[index];
    const auto& to = palette[(index + 1) % 6];
    const float fraction = hue - index;
    const auto mix = [fraction](int a, int b) {
        return static_cast<std::uint8_t>(std::lround(a + (b - a) * fraction));
    };
    return {mix(from.r, to.r), mix(from.g, to.g), mix(from.b, to.b), alpha};
}
}  // namespace

void StrokeEngine::update(LayerStack& layers, History& history,
                          const ToolSettings& tool, const PenState& pen,
                          bool insideCanvas, float canvasX, float canvasY) {
    // Инструмент "Селекция" не рисува — очертава правоъгълна маркийка.
    if (tool.tool == ToolType::Select) {
        if (active_) finish(history);
        handleSelect(layers, pen, insideCanvas, canvasX, canvasY);
        return;
    }

    const float pressure = pen.pressure > 0.0f ? pen.pressure : 1.0f;

    if (!active_) {
        if (pen.down && insideCanvas) {
            const bool eraser = (tool.tool == ToolType::Eraser) || pen.eraser;
            begin(layers, history, tool, eraser, canvasX, canvasY, pressure,
                  pen.tiltX, pen.tiltY);
        }
        return;
    }

    if (pen.down) {
        move(tool, canvasX, canvasY, pressure, pen.tiltX, pen.tiltY);
    } else {
        finish(history);
    }
}

void StrokeEngine::begin(LayerStack& layers, History& history, const ToolSettings& tool,
                         bool eraser, float x, float y, float pressure,
                         float tiltX, float tiltY) {
    active_ = true;
    eraser_ = eraser;
    target_ = &layers.active().canvas;
    cw_     = layers.width();
    ch_     = layers.height();
    residual_ = 0.0f;
    hue_ = 0.0f;
    previousStampX_ = x;
    previousStampY_ = y;
    lastX_    = x;
    lastY_    = y;
    lastP_    = pressure;
    lastTx_   = tiltX;
    lastTy_   = tiltY;

    history.beginStroke();
    stampAll(tool, x, y, pressure, tiltX, tiltY);
}

void StrokeEngine::move(const ToolSettings& tool,
                        float x, float y, float pressure, float tiltX, float tiltY) {
    if (x == lastX_ && y == lastY_) return;
    stampSegment(tool,
                 lastX_, lastY_, lastP_, lastTx_, lastTy_,
                 x, y, pressure, tiltX, tiltY);
    lastX_  = x;
    lastY_  = y;
    lastP_  = pressure;
    lastTx_ = tiltX;
    lastTy_ = tiltY;
}

void StrokeEngine::finish(History& history) {
    active_ = false;
    target_ = nullptr;
    history.commitStroke();
}

void StrokeEngine::stampAll(const ToolSettings& tool, float x, float y, float pressure,
                            float tiltX, float tiltY) {
    if (!target_) return;

    if (tool.rainbow && !eraser_) {
        const float distance = std::hypot(x - previousStampX_, y - previousStampY_);
        hue_ = std::fmod(hue_ + distance / 42.0f, 6.0f);
    }
    previousStampX_ = x;
    previousStampY_ = y;
    const Rgba8 color = tool.rainbow && !eraser_ ? rainbowColor(hue_, tool.color.a) : tool.color;

    stampBrush(*target_, x, y, pressure, tiltX, tiltY, tool.brush, color, eraser_, tool.pixelMode);
    if (tool.symmetry == Symmetry::None) return;

    const float centerX = (cw_ - 1) * 0.5f;
    const float centerY = (ch_ - 1) * 0.5f;
    const float dx = x - centerX;
    const float dy = y - centerY;

    struct Point { float x; float y; };
    std::array<Point, 2 * kMaxSymmetryCopies> stamped;
    stamped[0] = {x, y};
    int stampCount = 1;

    BrushParams brush = tool.brush;
    float tipAngle = brush.angle;
    if (brush.shape == StampShape::Calligraphy && brush.tiltInfluence > 0.0f) {
        tipAngle += brush.tiltInfluence * (std::atan2(tiltY, tiltX) * 180.0f / kPi - 90.0f);
    }
    brush.tiltInfluence = 0.0f;

    auto copy = [&](float angle, bool mirror) {
        const float radians = angle * kPi / 180.0f;
        const float c = std::cos(radians);
        const float s = angle == 180.0f ? 0.0f : std::sin(radians);
        const float mx = mirror ? -dx : dx;
        const float xx = centerX + c * mx - s * dy;
        const float yy = centerY + s * mx + c * dy;
        for (int i = 0; i < stampCount; ++i) {
            if (std::abs(stamped[i].x - xx) < 0.001f && std::abs(stamped[i].y - yy) < 0.001f) return;
        }
        stamped[stampCount++] = {xx, yy};
        brush.angle = angle + (mirror ? 180.0f - tipAngle : tipAngle);
        const StampTransform transform{x, y, radians, mirror};
        stampBrush(*target_, xx, yy, pressure, 0.0f, 0.0f, brush, color, eraser_, tool.pixelMode, &transform);
    };

    switch (tool.symmetry) {
        case Symmetry::Horizontal:
            copy(0.0f, true);
            break;
        case Symmetry::Vertical:
            copy(180.0f, true);
            break;
        case Symmetry::Quad:
            copy(0.0f, true);
            copy(180.0f, true);
            copy(180.0f, false);
            break;
        case Symmetry::Rotation:
        case Symmetry::Kaleidoscope: {
            const int count = std::clamp(tool.symmetryCopies, 2, kMaxSymmetryCopies);
            for (int i = 0; i < count; ++i) {
                const float angle = 360.0f * i / count;
                if (i != 0) copy(angle, false);
                if (tool.symmetry == Symmetry::Kaleidoscope) copy(angle, true);
            }
            break;
        }
        case Symmetry::None:
            break;
    }
}

void StrokeEngine::stampSegment(const ToolSettings& tool,
                                float x0, float y0, float p0, float tx0, float ty0,
                                float x1, float y1, float p1, float tx1, float ty1) {
    const float dx   = x1 - x0;
    const float dy   = y1 - y0;
    const float dist = std::sqrt(dx * dx + dy * dy);
    if (dist <= 0.0001f) return;

    // Разстояние между отпечатъците — от параметрите на четката (JSON).
    float spacing = tool.brush.spacing * tool.brush.size;
    if (spacing < 1.0f) spacing = 1.0f;

    // Колко още трябва да изминем до следващия отпечатък.
    float toNext = spacing - residual_;
    if (toNext < 0.0f) toNext = 0.0f;

    while (toNext <= dist) {
        const float u = toNext / dist;
        const float x  = x0  + dx  * u;
        const float y  = y0  + dy  * u;
        const float p  = p0  + (p1  - p0)  * u;
        const float tx = tx0 + (tx1 - tx0) * u;
        const float ty = ty0 + (ty1 - ty0) * u;
        stampAll(tool, x, y, p, tx, ty);
        toNext += spacing;
    }

    // Натрупано разстояние от последния сложен отпечатък.
    residual_ = dist - (toNext - spacing);
}

void StrokeEngine::handleSelect(LayerStack& layers, const PenState& pen,
                                bool insideCanvas, float x, float y) {
    const int cw = layers.width();
    const int ch = layers.height();
    const auto clampI = [](float v, int hi) {
        const int i = static_cast<int>(std::lround(v));
        return std::clamp(i, 0, hi > 0 ? hi - 1 : 0);
    };

    if (pen.down && insideCanvas) {
        if (!selecting_) {
            selecting_ = true;
            selStartX_ = x;
            selStartY_ = y;
        }
        layers.setSelection(clampI(selStartX_, cw), clampI(selStartY_, ch),
                            clampI(x, cw), clampI(y, ch));
        return;
    }

    if (selecting_) {
        selecting_ = false;
        const int x0 = clampI(selStartX_, cw);
        const int y0 = clampI(selStartY_, ch);
        const int x1 = clampI(x, cw);
        const int y1 = clampI(y, ch);
        // Много малък правоъгълник = отмяна на селекцията (щракване).
        if (std::abs(x1 - x0) < 2 && std::abs(y1 - y0) < 2) {
            layers.clearSelection();
        } else {
            layers.setSelection(x0, y0, x1, y1);
        }
    }
}

}  // namespace kotopaint
