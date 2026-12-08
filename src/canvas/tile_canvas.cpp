// tile_canvas.cpp — реализация на модул "canvas" (платно на плочки).
#include "canvas/tile_canvas.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <SDL3/SDL_opengl.h>

namespace kotopaint {

namespace {
constexpr std::size_t kTileBytes = static_cast<std::size_t>(kTileSize) * kTileSize * 4;

inline std::uint8_t toU8(float v) {
    if (v <= 0.0f) return 0;
    if (v >= 255.0f) return 255;
    return static_cast<std::uint8_t>(v + 0.5f);
}
}  // namespace

TileCanvas::~TileCanvas() {
    // ВАЖНО: тук НЕ пипаме GL (контекстът може вече да е унищожен).
    // Текстурите се изтриват изрично чрез releaseGpu() преди shutdown.
}

void TileCanvas::reset(int width, int height) {
    releaseGpu();

    width_  = std::max(1, width);
    height_ = std::max(1, height);
    tilesX_ = (width_  + kTileSize - 1) / kTileSize;
    tilesY_ = (height_ + kTileSize - 1) / kTileSize;

    tiles_.assign(static_cast<std::size_t>(tilesX_) * tilesY_, Tile{});
    recordedMask_.assign(static_cast<std::size_t>(tilesX_) * tilesY_, 0);
    recorded_.clear();
    recording_ = false;
    hasSel_ = false;
}

void TileCanvas::clear() {
    for (Tile& t : tiles_) {
        t.px.clear();
        t.px.shrink_to_fit();
        t.allocated = false;
        t.gpuDirty  = true;   // кара uploadDirtyTiles да изтрие текстурата
    }
    recorded_.clear();
    recording_ = false;
    std::fill(recordedMask_.begin(), recordedMask_.end(), static_cast<char>(0));
}

void TileCanvas::ensureAllocated(Tile& t) {
    if (t.allocated) return;
    t.px.assign(kTileBytes, 0);   // прозрачно
    t.allocated = true;
    t.gpuDirty  = true;
}

void TileCanvas::recordBeforeIfNeeded(Tile& t, int tx, int ty) {
    if (!recording_) return;
    const std::size_t idx = static_cast<std::size_t>(ty) * tilesX_ + tx;
    if (recordedMask_[idx]) return;
    recordedMask_[idx] = 1;

    TileSnapshot s;
    s.tx = tx;
    s.ty = ty;
    s.wasAllocated = t.allocated;
    if (t.allocated) s.before = t.px;      // копие на "преди"
    recorded_.push_back(std::move(s));
}

void TileCanvas::paintPixel(int x, int y, Rgba8 color, float coverage) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    if (hasSel_ && (x < selX0_ || x > selX1_ || y < selY0_ || y > selY1_)) return;
    if (coverage <= 0.0f) return;

    const int tx = x / kTileSize;
    const int ty = y / kTileSize;
    Tile& t = tileAt(tx, ty);
    recordBeforeIfNeeded(t, tx, ty);
    ensureAllocated(t);

    const float sa = (color.a / 255.0f) * (coverage > 1.0f ? 1.0f : coverage);
    if (sa <= 0.0f) return;

    const std::size_t o = (static_cast<std::size_t>(y % kTileSize) * kTileSize + (x % kTileSize)) * 4;
    std::uint8_t* d = t.px.data() + o;

    const float da = d[3] / 255.0f;
    const float oa = sa + da * (1.0f - sa);
    if (oa <= 0.0f) {
        d[0] = d[1] = d[2] = d[3] = 0;
        t.gpuDirty = true;
        return;
    }
    const float inv = 1.0f / oa;
    d[0] = toU8((color.r * sa + d[0] * da * (1.0f - sa)) * inv);
    d[1] = toU8((color.g * sa + d[1] * da * (1.0f - sa)) * inv);
    d[2] = toU8((color.b * sa + d[2] * da * (1.0f - sa)) * inv);
    d[3] = toU8(oa * 255.0f);
    t.gpuDirty = true;
}

void TileCanvas::erasePixel(int x, int y, float coverage) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    if (hasSel_ && (x < selX0_ || x > selX1_ || y < selY0_ || y > selY1_)) return;
    if (coverage <= 0.0f) return;

    const int tx = x / kTileSize;
    const int ty = y / kTileSize;
    Tile& t = tileAt(tx, ty);
    if (!t.allocated) return;   // няма какво да изтриваме — вече е прозрачно

    const std::size_t o = (static_cast<std::size_t>(y % kTileSize) * kTileSize + (x % kTileSize)) * 4;
    std::uint8_t* d = t.px.data() + o;

    float a = d[3] / 255.0f;
    a *= (1.0f - (coverage > 1.0f ? 1.0f : coverage));
    d[3] = toU8(a * 255.0f);
    t.gpuDirty = true;
}

void TileCanvas::setTile(int tx, int ty, bool allocated, const std::vector<std::uint8_t>& rgba) {
    if (tx < 0 || ty < 0 || tx >= tilesX_ || ty >= tilesY_) return;
    Tile& t = tileAt(tx, ty);

    // Ако все още записваме щрих, запази "преди" (предпазна мярка).
    if (recording_) recordBeforeIfNeeded(t, tx, ty);

    if (allocated) {
        t.px.assign(kTileBytes, 0);
        const std::size_t n = std::min(rgba.size(), kTileBytes);
        if (n > 0) std::memcpy(t.px.data(), rgba.data(), n);
        t.allocated = true;
    } else {
        t.px.clear();
        t.px.shrink_to_fit();
        t.allocated = false;
    }
    t.gpuDirty = true;
}

void TileCanvas::setSelection(int x0, int y0, int x1, int y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, width_  - 1);
    y1 = std::min(y1, height_ - 1);
    if (x0 > x1 || y0 > y1) { clearSelection(); return; }
    hasSel_ = true;
    selX0_  = x0;
    selY0_  = y0;
    selX1_  = x1;
    selY1_  = y1;
}

void TileCanvas::clearSelection() {
    hasSel_ = false;
}

void TileCanvas::beginStrokeRecording() {
    recorded_.clear();
    if (recordedMask_.size() != static_cast<std::size_t>(tilesX_) * tilesY_) {
        recordedMask_.assign(static_cast<std::size_t>(tilesX_) * tilesY_, 0);
    } else {
        std::fill(recordedMask_.begin(), recordedMask_.end(), static_cast<char>(0));
    }
    recording_ = true;
}

std::vector<TileSnapshot> TileCanvas::endStrokeRecording() {
    recording_ = false;
    std::vector<TileSnapshot> out = std::move(recorded_);
    recorded_.clear();
    return out;
}

void TileCanvas::cancelStrokeRecording() {
    recording_ = false;
    recorded_.clear();
}

bool TileCanvas::hasDirtyTiles() const {
    for (const Tile& t : tiles_) {
        if (t.gpuDirty) return true;
    }
    return false;
}

void TileCanvas::uploadDirtyTiles() {
    for (Tile& t : tiles_) {
        if (!t.gpuDirty) continue;

        if (!t.allocated) {
            if (t.glTexture != 0) {
                glDeleteTextures(1, &t.glTexture);
                t.glTexture = 0;
            }
            t.gpuDirty = false;
            continue;
        }

        if (t.glTexture == 0) {
            glGenTextures(1, &t.glTexture);
            glBindTexture(GL_TEXTURE_2D, t.glTexture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                            smooth_ ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        } else {
            glBindTexture(GL_TEXTURE_2D, t.glTexture);
        }

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kTileSize, kTileSize, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, t.px.data());
        t.gpuDirty = false;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void TileCanvas::releaseGpu() {
    for (Tile& t : tiles_) {
        if (t.glTexture != 0) {
            glDeleteTextures(1, &t.glTexture);
            t.glTexture = 0;
        }
    }
}

void TileCanvas::setSmoothFilter(bool smooth) {
    if (smooth_ == smooth) return;
    smooth_ = smooth;

    // Прилагаме новия филтър към вече създадените текстури.
    for (Tile& t : tiles_) {
        if (t.glTexture == 0) continue;
        glBindTexture(GL_TEXTURE_2D, t.glTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        smooth_ ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

std::vector<std::uint8_t> TileCanvas::composeRgba() const {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(width_) * height_ * 4, 0);
    for (int ty = 0; ty < tilesY_; ++ty) {
        for (int tx = 0; tx < tilesX_; ++tx) {
            const Tile& t = tileAt(tx, ty);
            if (!t.allocated) continue;

            const int baseX = tx * kTileSize;
            const int baseY = ty * kTileSize;
            const int tw = std::min(kTileSize, width_  - baseX);
            const int th = std::min(kTileSize, height_ - baseY);
            for (int y = 0; y < th; ++y) {
                const std::uint8_t* src = t.px.data() + static_cast<std::size_t>(y) * kTileSize * 4;
                std::uint8_t* dst = out.data() +
                                    (static_cast<std::size_t>(baseY + y) * width_ + baseX) * 4;
                std::memcpy(dst, src, static_cast<std::size_t>(tw) * 4);
            }
        }
    }
    return out;
}

}  // namespace kotopaint
