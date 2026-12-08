// png_export.hpp — модул "project": запис на платното като PNG.
#pragma once

#include "layers/layers.hpp"

namespace kotopaint {

// Записва композицията на всички видими слоеве като PNG файл.
//   transparentBg == false: резултатът се композира върху непрозрачен цвят bg.
// Връща true при успех.
bool exportPng(const LayerStack& layers, const char* path, bool transparentBg, Rgba8 bg);

}  // namespace kotopaint
