// ui.hpp — модул "ui": интерфейс на редактора (Dear ImGui).
#pragma once

#include "brush/brush_library.hpp"
#include "canvas/canvas_view.hpp"
#include "canvas/tile_canvas.hpp"
#include "history/history.hpp"
#include "layers/layers.hpp"
#include "tablet/tablet_input.hpp"
#include "tools/tools.hpp"

namespace kotopaint {

// Зарежда системен шрифт с кирилица (Noto Sans / DejaVu / Inter / Segoe UI).
void loadAppFonts();

// Връзки към моделите, които интерфейсът показва и променя.
struct EditorRefs {
    LayerStack&         layers;
    History&            history;
    CanvasView&         view;
    ToolSettings&       tool;
    const PenState&     pen;
    const BrushLibrary& brushes;   // библиотека с пресети (Етап 3)
};

class Ui {
public:
    Ui() = default;

    void applyTheme(bool dark);

    // Рисува целия интерфейс и връща изхода от изгледа на платното.
    CanvasView::Output drawEditor(const EditorRefs& refs);

    bool quitRequested() const { return quitRequested_; }

    // Дали десният панел (слоеве/история) е отворен.
    bool rightPanelOpen() const { return rightPanelOpen_; }
    void toggleRightPanel() { rightPanelOpen_ = !rightPanelOpen_; }

private:
    void drawMenuBar(const EditorRefs& refs);
    void drawTopBar(const EditorRefs& refs);
    void drawToolStrip(const EditorRefs& refs);
    void drawRightPanel(const EditorRefs& refs);
    void drawBrushGrid(const EditorRefs& refs);
    void drawLayersPanel(const EditorRefs& refs);
    void drawEffects(const EditorRefs& refs);
    void drawStatusBar(const EditorRefs& refs, const CanvasView::Output& out);
    void doExport(const EditorRefs& refs);

    bool  darkTheme_      = true;
    bool  quitRequested_  = false;
    bool  rightPanelOpen_ = true;
    bool  suppressCanvasPress_ = false;
    float colorF_[4]      = { 0.13f, 0.36f, 0.78f, 1.0f };

    bool hasExportStatus_ = false;
    char exportStatus_[256] = { 0 };
};

}  // namespace kotopaint
