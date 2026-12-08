// layers.hpp — модул "layers": стек от слоеве, всеки със собствени плочки.
//
// Подредбата е като в интерфейса: индекс 0 е НАЙ-ГОРНИЯТ слой. При композиране
// се рисува отдолу нагоре (от последния индекс към нулевия).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "canvas/tile_canvas.hpp"

namespace kotopaint {

// Един слой: име, видимост, непрозрачност и собствено платно с плочки.
struct Layer {
    int         id      = 0;
    std::string name;
    bool        visible = true;
    float       opacity = 1.0f;
    TileCanvas  canvas;
};

// Стек от слоеве. Управлява активния слой, подредбата и селекцията.
class LayerStack {
public:
    // Ново платно с един начален слой (изисква активен GL контекст).
    void reset(int width, int height);

    int width()  const { return width_; }
    int height() const { return height_; }
    int count()  const { return static_cast<int>(layers_.size()); }

    int  activeIndex() const { return active_; }
    void setActiveIndex(int i);

    Layer&       at(int i)       { return *layers_[static_cast<std::size_t>(i)]; }
    const Layer& at(int i) const { return *layers_[static_cast<std::size_t>(i)]; }
    Layer&       active()        { return *layers_[static_cast<std::size_t>(active_)]; }
    const Layer& active() const  { return *layers_[static_cast<std::size_t>(active_)]; }

    Layer*       layerById(int id);
    const Layer* layerById(int id) const;

    // Нов слой над активния; става активен. Връща индекса му.
    int  addLayer();
    // Маха слой (но не последния). Връща дали е успял.
    bool removeLayer(int i);
    // Премества слой от един индекс на друг (подредба).
    bool moveLayer(int from, int to);
    // Изчиства съдържанието на всички слоеве.
    void clearAllLayers();

    // --- Селекция (правоъгълна, в пикселни координати на платното) ---
    void setSelection(int x0, int y0, int x1, int y1);
    void clearSelection();
    bool hasSelection() const { return hasSel_; }
    bool selectionRect(int& x0, int& y0, int& x1, int& y1) const;

    // --- GPU ---
    void uploadDirtyTiles();
    void releaseGpu();

    // Изглаждане на текстурите (виж TileCanvas::setSmoothFilter).
    void setSmoothFilter(bool smooth);

    // Сглобява всички видими слоеве в един RGBA буфер (за експорт).
    std::vector<std::uint8_t> composeRgba() const;

private:
    void applySelectionToActive();

    std::vector<std::unique_ptr<Layer>> layers_;
    int width_  = 0;
    int height_ = 0;
    int active_ = 0;
    int nextId_ = 1;
    int nameCounter_ = 0;
    bool smooth_ = true;   // изглаждане на текстурите (режим "Пиксел" го изключва)

    bool hasSel_ = false;
    int  selX0_ = 0;
    int  selY0_ = 0;
    int  selX1_ = 0;
    int  selY1_ = 0;
};

}  // namespace kotopaint
