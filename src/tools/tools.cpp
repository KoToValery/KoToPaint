// tools.cpp — реализация на модул "tools" (Етап 4: селекция и симетрия).
#include "tools/tools.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace kotopaint {

void StrokeEngine::update(LayerStack& layers, History& history,
                          const ToolSettings& tool, const PenState& pen,
                          bool insideCanvas, float canvasX, float canvasY) {
    // Инструмент "Селекция" не рисува — очертава правоъгълна маркийка.
    if (tool.tool == ToolType::Select) {
        active_ = false;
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

    const float px = static_cast<float>(cw_ - 1) - x;   // огледално по X
    const float py = static_cast<float>(ch_ - 1) - y;   // огледално по Y

    stampBrush(*target_, x, y, pressure, tiltX, tiltY, tool.brush, tool.color, eraser_, tool.pixelMode);

    switch (tool.symmetry) {
        case Symmetry::Horizontal:   // огледало ляво-дясно
            stampBrush(*target_, px, y, pressure, -tiltX, tiltY,
                       tool.brush, tool.color, eraser_, tool.pixelMode);
            break;
        case Symmetry::Vertical:     // огледало горе-долу
            stampBrush(*target_, x, py, pressure, tiltX, -tiltY,
                       tool.brush, tool.color, eraser_, tool.pixelMode);
            break;
        case Symmetry::Quad:         // четири квадранта
            stampBrush(*target_, px, y, pressure, -tiltX, tiltY,
                       tool.brush, tool.color, eraser_, tool.pixelMode);
            stampBrush(*target_, x, py, pressure, tiltX, -tiltY,
                       tool.brush, tool.color, eraser_, tool.pixelMode);
            stampBrush(*target_, px, py, pressure, -tiltX, -tiltY,
                       tool.brush, tool.color, eraser_, tool.pixelMode);
            break;
        case Symmetry::None:
        default:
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
