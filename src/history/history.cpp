// history.cpp — реализация на модул "history".
#include "history/history.hpp"

#include "lz4.h"

namespace kotopaint {

namespace {
constexpr int kTileBytes = kTileSize * kTileSize * 4;

// Компресира цяла плочка. Празен вход -> празен изход.
std::vector<std::uint8_t> compressTile(const std::vector<std::uint8_t>& in) {
    std::vector<std::uint8_t> out;
    if (in.empty()) return out;

    const int bound = LZ4_compressBound(static_cast<int>(in.size()));
    if (bound <= 0) return out;

    out.resize(static_cast<std::size_t>(bound));
    const int n = LZ4_compress_default(reinterpret_cast<const char*>(in.data()),
                                       reinterpret_cast<char*>(out.data()),
                                       static_cast<int>(in.size()), bound);
    if (n <= 0) {
        out.clear();
        return out;
    }
    out.resize(static_cast<std::size_t>(n));
    return out;
}

// Декомпресира плочка до пълния ѝ размер kTileBytes.
std::vector<std::uint8_t> decompressTile(const std::vector<std::uint8_t>& in) {
    std::vector<std::uint8_t> out;
    if (in.empty()) return out;

    out.resize(kTileBytes);
    const int n = LZ4_decompress_safe(reinterpret_cast<const char*>(in.data()),
                                      reinterpret_cast<char*>(out.data()),
                                      static_cast<int>(in.size()), kTileBytes);
    if (n < 0) {
        out.clear();
        return out;
    }
    out.resize(static_cast<std::size_t>(n));
    return out;
}
}  // namespace

void History::beginStroke() {
    if (!layers_) return;
    Layer& L = layers_->active();
    currentLayerId_ = L.id;
    L.canvas.beginStrokeRecording();
}

void History::cancelStroke() {
    if (!layers_) return;
    Layer* L = layers_->layerById(currentLayerId_);
    if (L) L->canvas.cancelStrokeRecording();
}

void History::commitStroke() {
    if (!layers_) return;
    Layer* L = layers_->layerById(currentLayerId_);
    if (!L) return;

    std::vector<TileSnapshot> snaps = L->canvas.endStrokeRecording();
    if (snaps.empty()) return;

    Entry entry;
    entry.layerId = currentLayerId_;
    entry.patches.reserve(snaps.size());
    for (const TileSnapshot& s : snaps) {
        Patch p;
        p.tx              = s.tx;
        p.ty              = s.ty;
        p.beforeAllocated = s.wasAllocated;
        p.before          = compressTile(s.before);

        const Tile& t = L->canvas.tileAt(s.tx, s.ty);
        p.afterAllocated = t.allocated;
        if (t.allocated) p.after = compressTile(t.px);

        entry.patches.push_back(std::move(p));
    }

    undo_.push_back(std::move(entry));
    redo_.clear();

    if (undo_.size() > kMaxEntries) {
        undo_.erase(undo_.begin());
    }
}

void History::applyEntry(const Entry& entry, bool useBefore) {
    if (!layers_) return;
    Layer* L = layers_->layerById(entry.layerId);
    if (!L) return;
    for (const Patch& p : entry.patches) {
        const bool allocated = useBefore ? p.beforeAllocated : p.afterAllocated;
        const std::vector<std::uint8_t>& src = useBefore ? p.before : p.after;
        std::vector<std::uint8_t> px = decompressTile(src);
        L->canvas.setTile(p.tx, p.ty, allocated, px);
    }
}

void History::undo() {
    if (undo_.empty()) return;
    Entry entry = std::move(undo_.back());
    undo_.pop_back();
    applyEntry(entry, /*useBefore=*/true);
    redo_.push_back(std::move(entry));
}

void History::redo() {
    if (redo_.empty()) return;
    Entry entry = std::move(redo_.back());
    redo_.pop_back();
    applyEntry(entry, /*useBefore=*/false);
    undo_.push_back(std::move(entry));
}

void History::clear() {
    undo_.clear();
    redo_.clear();
}

}  // namespace kotopaint
