// tile_canvas.hpp — модул "canvas": платно, разделено на плочки (tiles) 256×256.
//
// Идея: не пипаме цялото изображение, а само променените плочки. Паметта се
// заделя лениво (само за докоснатите плочки), а към GPU се качват само плочките,
// отбелязани като "мръсни" (променени).
#pragma once

#include <cstdint>
#include <vector>

namespace kotopaint {

// Размер на една плочка (в пиксели). Всички плочки са с еднакъв размер.
constexpr int kTileSize = 256;

// Цвят RGBA, 8 бита на канал, непремултиплиран (както при PNG).
struct Rgba8 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

// Една плочка от платното.
struct Tile {
    bool allocated = false;               // заделена ли е паметта (lazy)
    bool gpuDirty  = true;                // изисква ли (пре)качване към GPU
    std::vector<std::uint8_t> px;         // kTileSize*kTileSize*4 (RGBA), ако е заделена
    unsigned int glTexture = 0;           // OpenGL текстура (0 = няма още)
};

// Снимка на състоянието на плочка "преди" промяна — използва се от историята.
struct TileSnapshot {
    int  tx = 0;
    int  ty = 0;
    bool wasAllocated = false;
    std::vector<std::uint8_t> before;     // RGBA преди промяната (ако е била заделена)
};

class TileCanvas {
public:
    TileCanvas() = default;
    ~TileCanvas();

    TileCanvas(const TileCanvas&) = delete;
    TileCanvas& operator=(const TileCanvas&) = delete;

    // Ново празно платно със зададени размери. Изисква активен GL контекст
    // (изтрива старите текстури).
    void reset(int width, int height);

    // Изчиства съдържанието, без да променя размерите. Изисква активен GL контекст.
    void clear();

    int width()  const { return width_; }
    int height() const { return height_; }
    int tilesX() const { return tilesX_; }
    int tilesY() const { return tilesY_; }

    Tile&       tileAt(int tx, int ty)       { return tiles_[static_cast<std::size_t>(ty) * tilesX_ + tx]; }
    const Tile& tileAt(int tx, int ty) const { return tiles_[static_cast<std::size_t>(ty) * tilesX_ + tx]; }

    // Смесва един пиксел (src-over) с покритие 0..1. Извън границите — игнорира се.
    void paintPixel(int x, int y, Rgba8 color, float coverage);

    // Гума: dst.a *= (1 - coverage). Цветът се запазва. Извън границите — игнорира се.
    void erasePixel(int x, int y, float coverage);

    // Задава съдържанието на цяла плочка (използва се от историята при undo/redo).
    void setTile(int tx, int ty, bool allocated, const std::vector<std::uint8_t>& rgba);

    // --- Селекция (правоъгълна, в пикселни координати на платното) ---
    // Докато има селекция, рисуването и триенето се ограничават само до нея.
    void setSelection(int x0, int y0, int x1, int y1);
    void clearSelection();
    bool hasSelection() const { return hasSel_; }

    // --- История: запис на промените в рамките на един щрих ---
    void beginStrokeRecording();                       // започва запис на щрих
    std::vector<TileSnapshot> endStrokeRecording();    // спира записа и връща промените
    void cancelStrokeRecording();                      // отказва записа

    // --- GPU ---
    void uploadDirtyTiles();   // качва променените плочки (изисква активен GL контекст)
    bool hasDirtyTiles() const;
    void releaseGpu();         // изтрива GL текстурите (преди унищожаване на контекста)

    // Изглаждане при умаляване (min filter). true = линейно (гладко),
    // false = nearest-neighbor (ясни пиксели — режим "Пиксел").
    // Изисква активен GL контекст.
    void setSmoothFilter(bool smooth);

    // Сглобява цялото платно в един RGBA буфер (за експорт).
    std::vector<std::uint8_t> composeRgba() const;

private:
    void ensureAllocated(Tile& t);
    void recordBeforeIfNeeded(Tile& t, int tx, int ty);

    std::vector<Tile> tiles_;
    int width_  = 0;
    int height_ = 0;
    int tilesX_ = 0;
    int tilesY_ = 0;

    bool recording_ = false;
    std::vector<TileSnapshot> recorded_;
    std::vector<char> recordedMask_;   // tilesX_*tilesY_: докосвана ли е плочката в щриха

    bool smooth_ = true;   // изглаждане при умаляване (GL_LINEAR vs GL_NEAREST)

    // Селекция (включително граници). Активна само когато hasSel_ == true.
    bool hasSel_ = false;
    int  selX0_ = 0;
    int  selY0_ = 0;
    int  selX1_ = 0;
    int  selY1_ = 0;
};

}  // namespace kotopaint
