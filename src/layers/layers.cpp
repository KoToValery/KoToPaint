// layers.cpp — реализация на модул "layers".
#include "layers/layers.hpp"

#include <algorithm>
#include <utility>

namespace kotopaint {

namespace {
inline std::uint8_t toU8(float v) {
    if (v <= 0.0f) return 0;
    if (v >= 255.0f) return 255;
    return static_cast<std::uint8_t>(v + 0.5f);
}
}  // namespace

void LayerStack::reset(int width, int height) {
    releaseGpu();
    layers_.clear();

    width_  = std::max(1, width);
    height_ = std::max(1, height);
    active_ = 0;
    nextId_ = 1;
    nameCounter_ = 0;
    hasSel_ = false;

    auto layer = std::make_unique<Layer>();
    layer->id   = nextId_++;
    layer->name = "Слой " + std::to_string(++nameCounter_);
    layer->canvas.reset(width_, height_);
    layer->canvas.setSmoothFilter(smooth_);
    layers_.push_back(std::move(layer));
}

void LayerStack::setActiveIndex(int i) {
    if (i < 0 || i >= count()) return;
    active_ = i;
    applySelectionToActive();
}

Layer* LayerStack::layerById(int id) {
    for (auto& l : layers_) {
        if (l->id == id) return l.get();
    }
    return nullptr;
}

const Layer* LayerStack::layerById(int id) const {
    for (const auto& l : layers_) {
        if (l->id == id) return l.get();
    }
    return nullptr;
}

int LayerStack::addLayer() {
    auto layer = std::make_unique<Layer>();
    layer->id   = nextId_++;
    layer->name = "Слой " + std::to_string(++nameCounter_);
    layer->canvas.reset(width_, height_);
    layer->canvas.setSmoothFilter(smooth_);

    // Индекс 0 е най-горе: новият слой застава точно над активния.
    const int pos = active_;
    layers_.insert(layers_.begin() + pos, std::move(layer));
    active_ = pos;
    applySelectionToActive();
    return active_;
}

bool LayerStack::removeLayer(int i) {
    if (layers_.size() <= 1) return false;   // пазим поне един слой
    if (i < 0 || i >= count()) return false;

    layers_.erase(layers_.begin() + i);
    if (i < active_) --active_;
    if (active_ >= count()) active_ = count() - 1;
    applySelectionToActive();
    return true;
}

bool LayerStack::moveLayer(int from, int to) {
    if (from < 0 || from >= count() || to < 0 || to >= count() || from == to) return false;
    auto layer = std::move(layers_[static_cast<std::size_t>(from)]);
    layers_.erase(layers_.begin() + from);
    layers_.insert(layers_.begin() + to, std::move(layer));
    active_ = to;
    return true;
}

void LayerStack::clearAllLayers() {
    for (auto& l : layers_) l->canvas.clear();
}

void LayerStack::applySelectionToActive() {
    if (layers_.empty()) return;
    TileCanvas& c = active().canvas;
    if (hasSel_) c.setSelection(selX0_, selY0_, selX1_, selY1_);
    else         c.clearSelection();
}

void LayerStack::setSelection(int x0, int y0, int x1, int y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, width_  - 1);
    y1 = std::min(y1, height_ - 1);
    if (x0 > x1 || y0 > y1) { clearSelection(); return; }

    hasSel_ = true;
    selX0_ = x0; selY0_ = y0; selX1_ = x1; selY1_ = y1;
    applySelectionToActive();
}

void LayerStack::clearSelection() {
    hasSel_ = false;
    if (!layers_.empty()) active().canvas.clearSelection();
}

bool LayerStack::selectionRect(int& x0, int& y0, int& x1, int& y1) const {
    if (!hasSel_) return false;
    x0 = selX0_; y0 = selY0_; x1 = selX1_; y1 = selY1_;
    return true;
}

void LayerStack::uploadDirtyTiles() {
    for (auto& l : layers_) l->canvas.uploadDirtyTiles();
}

void LayerStack::releaseGpu() {
    for (auto& l : layers_) l->canvas.releaseGpu();
}

void LayerStack::setSmoothFilter(bool smooth) {
    smooth_ = smooth;
    for (auto& l : layers_) l->canvas.setSmoothFilter(smooth);
}

std::vector<std::uint8_t> LayerStack::composeRgba() const {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(width_) * height_ * 4, 0);
    if (out.empty()) return out;

    // Рисуваме отдолу нагоре (последен индекс -> нулев).
    for (int i = count() - 1; i >= 0; --i) {
        const Layer& L = at(i);
        if (!L.visible || L.opacity <= 0.0f) continue;

        const std::vector<std::uint8_t> src = L.canvas.composeRgba();
        const float op = std::clamp(L.opacity, 0.0f, 1.0f);

        for (std::size_t k = 0; k + 3 < out.size(); k += 4) {
            const float sa = (src[k + 3] / 255.0f) * op;
            if (sa <= 0.0f) continue;
            const float da = out[k + 3] / 255.0f;
            const float oa = sa + da * (1.0f - sa);
            if (oa <= 0.0f) { out[k] = out[k + 1] = out[k + 2] = out[k + 3] = 0; continue; }
            const float inv = 1.0f / oa;
            out[k + 0] = toU8((src[k + 0] * sa + out[k + 0] * da * (1.0f - sa)) * inv);
            out[k + 1] = toU8((src[k + 1] * sa + out[k + 1] * da * (1.0f - sa)) * inv);
            out[k + 2] = toU8((src[k + 2] * sa + out[k + 2] * da * (1.0f - sa)) * inv);
            out[k + 3] = toU8(oa * 255.0f);
        }
    }
    return out;
}

}  // namespace kotopaint
