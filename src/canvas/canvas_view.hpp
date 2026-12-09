// canvas_view.hpp — модул "canvas": изглед на платното (зум, панорама, вход).
#pragma once

#include <cstdint>

#include "imgui.h"

#include "layers/layers.hpp"
#include "tablet/tablet_input.hpp"

namespace kotopaint {

// Показва слоевете на платното в зададен правоъгълник и връща информация за входа.
class CanvasView {
public:
    void setLayers(LayerStack* layers) { layers_ = layers; }

    struct Output {
        bool  hovered = false;   // курсорът/писалката е над листа
        float canvasX = 0.0f;    // позиция в координати на платното
        float canvasY = 0.0f;
    };

    // Рисува върху подадения draw list в региона [regionMin, regionMax].
    //   brushRadiusPx — радиус на четката в пикселни единици на платното (за курсора)
    //   eraser        — цвят на курсора (гума/молив)
    //   pixelMode     — режим "Пиксел": показва решетка при достатъчен мащаб
    Output draw(ImDrawList* dl, ImVec2 regionMin, ImVec2 regionMax,
                const PenState& pen, float brushRadiusPx, bool eraser,
                bool pixelMode = false, bool interactive = true);

    float zoom() const { return zoom_; }
    void  zoomIn()  { setZoom(zoom_ * 1.25f); }
    void  zoomOut() { setZoom(zoom_ / 1.25f); }
    void  resetView();
    void  requestFit() { fitPending_ = true; centered_ = false; }

private:
    void setZoom(float z);

    LayerStack* layers_ = nullptr;
    float  zoom_ = 1.0f;
    ImVec2 offset_ = ImVec2(0.0f, 0.0f);   // екранна позиция на платно (0,0) спрямо региона
    bool   centered_   = false;
    bool   fitPending_ = false;
};

}  // namespace kotopaint
