// history.hpp — модул "history": отмяна/възстановяване по променени плочки.
//
// Всеки запис пази само плочките, докоснати в рамките на един щрих, като
// състоянието "преди" и "след" се компресира с LZ4 (пести памет). Записът
// помни и слоя (по стабилен идентификатор), в който е направена промяната.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "canvas/tile_canvas.hpp"
#include "layers/layers.hpp"

namespace kotopaint {

class History {
public:
    void setLayers(LayerStack* layers) { layers_ = layers; }

    // Започва запис на нов щрих (при натискане на писалката).
    void beginStroke();

    // Завършва щриха и го добавя в стека за отмяна.
    void commitStroke();

    // Отказва текущия запис без промени по историята.
    void cancelStroke();

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    void undo();
    void redo();

    // Изчиства цялата история (напр. при ново/изчистено платно).
    void clear();

    std::size_t undoCount() const { return undo_.size(); }
    std::size_t redoCount() const { return redo_.size(); }

private:
    struct Patch {
        int tx = 0;
        int ty = 0;
        bool beforeAllocated = false;
        bool afterAllocated  = false;
        std::vector<std::uint8_t> before;   // компресирано
        std::vector<std::uint8_t> after;    // компресирано
    };
    struct Entry {
        int layerId = -1;
        std::vector<Patch> patches;
    };

    void applyEntry(const Entry& entry, bool useBefore);

    static constexpr std::size_t kMaxEntries = 100;

    std::vector<Entry> undo_;
    std::vector<Entry> redo_;
    LayerStack* layers_ = nullptr;
    int currentLayerId_ = -1;   // слоят, в който записваме текущия щрих
};

}  // namespace kotopaint
