// canvas_view.cpp — реализация на изгледа на платното (Етап 4: слоеве, селекция).
#include "canvas/canvas_view.hpp"

#include <algorithm>
#include <cmath>

namespace kotopaint {

namespace {
constexpr float kMinZoom = 0.05f;
constexpr float kMaxZoom = 32.0f;
}  // namespace

void CanvasView::setZoom(float z) {
    zoom_ = std::clamp(z, kMinZoom, kMaxZoom);
    centered_ = true;   // запазваме текущото отместване
}

void CanvasView::resetView() {
    zoom_ = 1.0f;
    centered_ = false;   // ще се центрира при следващо чертане
}

CanvasView::Output CanvasView::draw(ImDrawList* dl, ImVec2 regionMin, ImVec2 regionMax,
                                    const PenState& pen, float brushRadiusPx, bool eraser,
                                    bool pixelMode, bool interactive) {
    Output out;
    if (!layers_ || !dl) return out;
    if (regionMax.x <= regionMin.x || regionMax.y <= regionMin.y) return out;
    if (layers_->width() <= 0 || layers_->height() <= 0) return out;

    const float regionW = regionMax.x - regionMin.x;
    const float regionH = regionMax.y - regionMin.y;

    // Фон на работната зона (тъмносив).
    dl->AddRectFilled(regionMin, regionMax, IM_COL32(46, 48, 54, 255));

    // "Побери" — изчислява зум, така че платното да се събере с малко поле.
    if (fitPending_) {
        const float zx = (regionW - 32.0f) / layers_->width();
        const float zy = (regionH - 32.0f) / layers_->height();
        zoom_ = std::clamp(std::min(zx, zy), kMinZoom, kMaxZoom);
        centered_  = false;
        fitPending_ = false;
    }

    // Центриране при първо показване.
    if (!centered_) {
        offset_.x = (regionW - layers_->width()  * zoom_) * 0.5f;
        offset_.y = (regionH - layers_->height() * zoom_) * 0.5f;
        centered_ = true;
    }

    // Зум с колелцето над региона — около позицията на курсора.
    if (interactive && ImGui::IsMouseHoveringRect(regionMin, regionMax)) {
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f) {
            const ImVec2 m = ImGui::GetIO().MousePos;
            const float oldZoom = zoom_;
            const float newZoom = std::clamp(oldZoom * std::pow(1.15f, wheel), kMinZoom, kMaxZoom);
            if (newZoom != oldZoom) {
                const float cx = (m.x - regionMin.x - offset_.x) / oldZoom;
                const float cy = (m.y - regionMin.y - offset_.y) / oldZoom;
                zoom_ = newZoom;
                offset_.x = (m.x - regionMin.x) - cx * newZoom;
                offset_.y = (m.y - regionMin.y) - cy * newZoom;
                centered_ = true;
            }
        }

        // Панорама — влачене със среден бутон на мишката.
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            const ImVec2 d = ImGui::GetIO().MouseDelta;
            offset_.x += d.x;
            offset_.y += d.y;
            centered_ = true;
        }
    }

    // Правоъгълник на платното в екранни координати.
    const ImVec2 p0(regionMin.x + offset_.x, regionMin.y + offset_.y);
    const ImVec2 p1(p0.x + layers_->width() * zoom_, p0.y + layers_->height() * zoom_);

    dl->PushClipRect(regionMin, regionMax, true);

    // Листът (бяла хартия).
    dl->AddRectFilled(p0, p1, IM_COL32(255, 255, 255, 255));

    // Слоеве — отдолу нагоре (последен индекс -> нулев).
    const float tileScreen = kTileSize * zoom_;
    for (int i = layers_->count() - 1; i >= 0; --i) {
        const Layer& layer = layers_->at(i);
        if (!layer.visible || layer.opacity <= 0.0f) continue;

        const int tintA = static_cast<int>(std::clamp(layer.opacity, 0.0f, 1.0f) * 255.0f);
        const ImU32 tint = IM_COL32(255, 255, 255, tintA);

        for (int ty = 0; ty < layer.canvas.tilesY(); ++ty) {
            for (int tx = 0; tx < layer.canvas.tilesX(); ++tx) {
                const Tile& t = layer.canvas.tileAt(tx, ty);
                if (!t.allocated || t.glTexture == 0) continue;

                const ImVec2 t0(p0.x + tx * tileScreen, p0.y + ty * tileScreen);
                const ImVec2 t1(t0.x + tileScreen, t0.y + tileScreen);
                if (t1.x < regionMin.x || t0.x > regionMax.x ||
                    t1.y < regionMin.y || t0.y > regionMax.y) {
                    continue;   // извън видимата зона
                }
                dl->AddImage((ImTextureID)(std::intptr_t)t.glTexture, t0, t1,
                             ImVec2(0, 0), ImVec2(1, 1), tint);
            }
        }
    }

    // Тънка рамка около листа.
    dl->AddRect(p0, p1, IM_COL32(20, 20, 24, 170));

    // Решетка (режим "Пиксел"): основни линии на всеки 8 пиксела, а при силен
    // мащаб — и фини линии на всеки пиксел. Чертаем само видимата част от листа.
    if (pixelMode) {
        const int cw = layers_->width();
        const int ch = layers_->height();

        const float gx0 = std::max(p0.x, regionMin.x);
        const float gx1 = std::min(p1.x, regionMax.x);
        const float gy0 = std::max(p0.y, regionMin.y);
        const float gy1 = std::min(p1.y, regionMax.y);

        if (zoom_ >= 2.0f) {   // основни линии на всеки 8 пиксела
            const ImU32 majorCol = IM_COL32(0, 0, 0, 45);
            for (int x = 0; x <= cw; x += 8) {
                const float sx = p0.x + x * zoom_;
                if (sx < gx0 || sx > gx1) continue;
                dl->AddLine(ImVec2(sx, gy0), ImVec2(sx, gy1), majorCol, 1.0f);
            }
            for (int y = 0; y <= ch; y += 8) {
                const float sy = p0.y + y * zoom_;
                if (sy < gy0 || sy > gy1) continue;
                dl->AddLine(ImVec2(gx0, sy), ImVec2(gx1, sy), majorCol, 1.0f);
            }
        }

        if (zoom_ >= 8.0f) {   // фини линии на всеки пиксел
            const ImU32 minorCol = IM_COL32(0, 0, 0, 22);
            const int xa = std::max(0,  static_cast<int>((gx0 - p0.x) / zoom_));
            const int xb = std::min(cw, static_cast<int>((gx1 - p0.x) / zoom_) + 1);
            for (int x = xa; x <= xb; ++x) {
                if (x % 8 == 0) continue;   // вече нарисувана като основна
                const float sx = p0.x + x * zoom_;
                dl->AddLine(ImVec2(sx, gy0), ImVec2(sx, gy1), minorCol, 1.0f);
            }
            const int ya = std::max(0,  static_cast<int>((gy0 - p0.y) / zoom_));
            const int yb = std::min(ch, static_cast<int>((gy1 - p0.y) / zoom_) + 1);
            for (int y = ya; y <= yb; ++y) {
                if (y % 8 == 0) continue;
                const float sy = p0.y + y * zoom_;
                dl->AddLine(ImVec2(gx0, sy), ImVec2(gx1, sy), minorCol, 1.0f);
            }
        }
    }

    // Маркийка на селекцията.
    int sx0 = 0, sy0 = 0, sx1 = 0, sy1 = 0;
    if (layers_->selectionRect(sx0, sy0, sx1, sy1)) {
        const ImVec2 a(p0.x + sx0 * zoom_, p0.y + sy0 * zoom_);
        const ImVec2 b(p0.x + (sx1 + 1) * zoom_, p0.y + (sy1 + 1) * zoom_);
        dl->AddRectFilled(a, b, IM_COL32(80, 150, 255, 40));
        dl->AddRect(a, b, IM_COL32(120, 185, 255, 230), 0.0f, 0, 1.5f);
    }

    // Координати на писалката в платното.
    out.canvasX = (pen.x - regionMin.x - offset_.x) / zoom_;
    out.canvasY = (pen.y - regionMin.y - offset_.y) / zoom_;
    out.hovered = interactive && (pen.x >= p0.x && pen.x < p1.x && pen.y >= p0.y && pen.y < p1.y);

    // Курсор с реален размер.
    if (out.hovered) {
        const float r = std::max(1.0f, brushRadiusPx * zoom_);
        const ImVec2 c(pen.x, pen.y);
        dl->AddCircle(c, r + 1.0f, IM_COL32(0, 0, 0, 90), 0, 2.0f);
        dl->AddCircle(c, r, eraser ? IM_COL32(230, 90, 90, 230) : IM_COL32(30, 30, 36, 210),
                      0, 1.5f);
    }

    dl->PopClipRect();
    return out;
}

}  // namespace kotopaint
