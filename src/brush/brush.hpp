// brush.hpp — модул "brush": параметри на четката и нанасяне на отпечатък.
#pragma once

#include "canvas/tile_canvas.hpp"

namespace kotopaint {

// Форма на отпечатъка (dab).
enum class StampShape {
    Round,        // кръгъл отпечатък
    Spray,        // аерограф/спрей — разпръснати точки
    Calligraphy,  // калиграфичен плосък връх (елипса, зависи от наклона)
};

// Параметри на четката. Описват се в JSON (виж brush_library.hpp).
struct BrushParams {
    float size            = 24.0f;   // диаметър в пиксели
    float hardness        = 0.85f;   // 0 = много мека, 1 = твърда
    float opacity         = 1.0f;    // максимална непрозрачност 0..1
    bool  pressureSize    = true;    // натискът влияе на размера
    bool  pressureOpacity = false;   // натискът влияе на непрозрачността

    // --- Етап 3: поведение, описано в JSON ---
    StampShape shape     = StampShape::Round;
    float spacing        = 0.25f;  // разстояние между отпечатъците (дял от размера)
    float jitter         = 0.0f;   // случайно отместване на отпечатъка (дял от размера)
    float angle          = 0.0f;   // ъгъл на върха в градуси (за калиграфия)
    float tiltInfluence  = 0.0f;   // 0..1 доколко наклонът завърта върха
    float aspect         = 1.0f;   // съотношение на върха (1 = кръгъл, <1 = плосък)
    float sprayRadius    = 1.0f;   // за спрей: радиус на разпръскване (дял от размера)
    float sprayDensity   = 1.0f;   // за спрей: брой точки (спрямо размера)
};

// Изходна позиция и преобразуване на шарката за симетрично копие.
struct StampTransform {
    float sourceX;
    float sourceY;
    float rotation;  // радиани
    bool mirrorX;
};

// Нанася един отпечатък върху платното.
//   cx, cy   — център в пикселни координати на платното
//   pressure — натиск 0..1
//   tiltX/Y  — наклон на писалката в градуси (-90..90) — за калиграфия/спрей
//   eraser   — true: изтрива (гума), false: рисува с color
//   pixelMode— режим "Пиксел": твърд ръб без изглаждане, център върху цял пиксел
void stampBrush(TileCanvas& canvas, float cx, float cy, float pressure,
                float tiltX, float tiltY,
                const BrushParams& brush, Rgba8 color, bool eraser,
                bool pixelMode = false, const StampTransform* transform = nullptr);

}  // namespace kotopaint
