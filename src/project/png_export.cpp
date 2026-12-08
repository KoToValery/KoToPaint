// png_export.cpp — реализация на записа на PNG (stb_image_write).
#include "project/png_export.hpp"

#include <cstdint>
#include <vector>

#include "stb_image_write.h"

namespace kotopaint {

bool exportPng(const LayerStack& layers, const char* path, bool transparentBg, Rgba8 bg) {
    const int w = layers.width();
    const int h = layers.height();
    if (w <= 0 || h <= 0 || path == nullptr) return false;

    std::vector<std::uint8_t> px = layers.composeRgba();
    if (px.empty()) return false;

    if (!transparentBg) {
        // Композиране върху едноцветен фон.
        for (std::size_t i = 0; i + 3 < px.size(); i += 4) {
            const float a = px[i + 3] / 255.0f;
            const float ia = 1.0f - a;
            px[i + 0] = static_cast<std::uint8_t>(px[i + 0] * a + bg.r * ia + 0.5f);
            px[i + 1] = static_cast<std::uint8_t>(px[i + 1] * a + bg.g * ia + 0.5f);
            px[i + 2] = static_cast<std::uint8_t>(px[i + 2] * a + bg.b * ia + 0.5f);
            px[i + 3] = 255;
        }
    }

    return stbi_write_png(path, w, h, 4, px.data(), w * 4) != 0;
}

}  // namespace kotopaint
