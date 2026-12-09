// tools.hpp — модул "tools": инструменти (молив/гума/селекция) и обработка на щрих.
#pragma once

#include "brush/brush.hpp"
#include "canvas/tile_canvas.hpp"
#include "history/history.hpp"
#include "layers/layers.hpp"
#include "tablet/tablet_input.hpp"

namespace kotopaint {

enum class ToolType { Pencil, Eraser, Select };

// Режим на симетрия при рисуване.
enum class Symmetry { None, Horizontal, Vertical, Quad, Rotation, Kaleidoscope };

inline constexpr int kMaxSymmetryCopies = 8;

// Активни настройки на инструмента.
struct ToolSettings {
    ToolType    tool = ToolType::Pencil;
    BrushParams brush;
    Rgba8       color{ 33, 92, 200, 255 };
    int         presetIndex = 0;   // избран пресет от библиотеката (Етап 3)
    Symmetry    symmetry = Symmetry::None;   // симетрия (Етап 4)
    int         symmetryCopies = 4;
    bool        rainbow = false;
    bool        pixelMode = false;           // режим "Пиксел" (Етап 5)
};

// Управлява текущия щрих: интерполира входа по разстояние и нанася отпечатъци.
// Задължително се вика веднъж на кадър.
class StrokeEngine {
public:
    // insideCanvas — дали писалката/курсорът е над платното в този кадър.
    // canvasX/canvasY — позицията в координати на платното (не на екрана).
    void update(LayerStack& layers, History& history,
                const ToolSettings& tool, const PenState& pen,
                bool insideCanvas, float canvasX, float canvasY);

    bool active() const { return active_; }

private:
    void begin(LayerStack& layers, History& history, const ToolSettings& tool,
               bool eraser, float x, float y, float pressure,
               float tiltX, float tiltY);
    void move(const ToolSettings& tool,
              float x, float y, float pressure, float tiltX, float tiltY);
    void stampSegment(const ToolSettings& tool,
                      float x0, float y0, float p0, float tx0, float ty0,
                      float x1, float y1, float p1, float tx1, float ty1);
    void finish(History& history);

    // Нанася отпечатък (и огледалните му при симетрия) върху целевото платно.
    void stampAll(const ToolSettings& tool, float x, float y, float pressure,
                  float tiltX, float tiltY);

    // Обработва инструмента "Селекция" (правоъгълна маркийка).
    void handleSelect(LayerStack& layers, const PenState& pen,
                      bool insideCanvas, float x, float y);

    bool        active_ = false;
    bool        eraser_ = false;
    TileCanvas* target_ = nullptr;   // платното на активния слой по време на щриха
    int         cw_ = 0;             // широчина на платното (за симетрия)
    int         ch_ = 0;             // височина на платното (за симетрия)
    float       lastX_  = 0.0f;
    float       lastY_  = 0.0f;
    float       lastP_  = 1.0f;
    float       lastTx_ = 0.0f;      // наклон X (за калиграфия)
    float       lastTy_ = 0.0f;      // наклон Y
    float       hue_ = 0.0f;
    float       previousStampX_ = 0.0f;
    float       previousStampY_ = 0.0f;
    float       residual_ = 0.0f;    // натрупано разстояние от последния отпечатък

    // Състояние на инструмента "Селекция".
    bool  selecting_ = false;
    float selStartX_ = 0.0f;
    float selStartY_ = 0.0f;
};

}  // namespace kotopaint
