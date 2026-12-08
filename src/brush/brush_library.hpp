// brush_library.hpp — модул "brush": библиотека с пресети, заредени от JSON.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "brush/brush.hpp"

namespace kotopaint {

// Един именуван пресет (четка).
struct BrushPreset {
    std::string name;
    BrushParams params;
};

// Библиотека с пресети. Зарежда ги от JSON файл; при липса или грешка ползва
// вградени пресети, за да работи програмата и без външен файл.
class BrushLibrary {
public:
    // Опитва да зареди от първия наличен път в списъка. Ако никой не проработи —
    // преминава към вградени пресети.
    void load(const char* const* candidatePaths, int pathCount);

    const std::vector<BrushPreset>& presets() const { return presets_; }
    std::size_t count() const { return presets_.size(); }
    bool empty() const { return presets_.empty(); }
    const BrushPreset& at(std::size_t i) const { return presets_[i]; }

    // Вградени пресети (използват се и като резерва).
    static std::vector<BrushPreset> builtinPresets();

private:
    bool loadFile(const char* path);

    std::vector<BrushPreset> presets_;
};

}  // namespace kotopaint
