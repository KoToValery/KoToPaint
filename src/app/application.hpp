// application.hpp — модул "app": жизнен цикъл на SDL3 + Dear ImGui.
#pragma once

#include <SDL3/SDL.h>

#include "brush/brush_library.hpp"
#include "canvas/canvas_view.hpp"
#include "canvas/tile_canvas.hpp"
#include "history/history.hpp"
#include "layers/layers.hpp"
#include "tablet/tablet_input.hpp"
#include "tools/tools.hpp"
#include "ui/ui.hpp"

namespace kotopaint {

class Application {
public:
    bool init();      // създава прозорец, GL контекст, ImGui и моделите
    void run();       // главен цикъл
    void shutdown();  // освобождава ресурси

private:
    void processEvent(const SDL_Event& event);
    bool eraserActive() const;

    SDL_Window*   window_    = nullptr;
    SDL_GLContext glContext_ = nullptr;
    const char*   glslVersion_ = "#version 130";

    bool running_    = false;
    bool showUi_     = true;   // Tab
    bool fullscreen_ = false;  // F11
    bool lastPixelMode_ = false;   // предишно състояние на режим "Пиксел"

    // Модели на редактора.
    LayerStack   layers_;
    History      history_;
    CanvasView   view_;
    ToolSettings tool_;
    StrokeEngine stroke_;
    BrushLibrary brushes_;   // пресети, заредени от JSON (Етап 3)

    PenTracker pen_;
    Ui         ui_;
};

}  // namespace kotopaint
