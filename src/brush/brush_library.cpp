// brush_library.cpp — реализация на библиотеката с четки (JSON ядро, Етап 3).
#include "brush/brush_library.hpp"

#include <cstdio>
#include <exception>
#include <fstream>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace kotopaint {

namespace {
using json = nlohmann::json;

// Низ -> форма на отпечатъка.
StampShape shapeFromString(const std::string& s) {
    if (s == "spray")       return StampShape::Spray;
    if (s == "calligraphy") return StampShape::Calligraphy;
    return StampShape::Round;
}

// JSON -> параметри на четка. Липсващите полета остават стойностите по подразбиране.
BrushParams paramsFromJson(const json& j) {
    BrushParams b;
    b.shape           = shapeFromString(j.value("shape", std::string("round")));
    b.size            = j.value("size", b.size);
    b.hardness        = j.value("hardness", b.hardness);
    b.opacity         = j.value("opacity", b.opacity);
    b.pressureSize    = j.value("pressureSize", b.pressureSize);
    b.pressureOpacity = j.value("pressureOpacity", b.pressureOpacity);
    b.spacing         = j.value("spacing", b.spacing);
    b.jitter          = j.value("jitter", b.jitter);
    b.angle           = j.value("angle", b.angle);
    b.tiltInfluence   = j.value("tiltInfluence", b.tiltInfluence);
    b.aspect          = j.value("aspect", b.aspect);
    b.sprayRadius     = j.value("sprayRadius", b.sprayRadius);
    b.sprayDensity    = j.value("sprayDensity", b.sprayDensity);
    return b;
}
}  // namespace

std::vector<BrushPreset> BrushLibrary::builtinPresets() {
    std::vector<BrushPreset> v;

    {   // Тънък твърд молив.
        BrushPreset p;
        p.name = "Молив";
        p.params.size = 6.0f;   p.params.hardness = 0.95f; p.params.opacity = 1.0f;
        p.params.pressureSize = true;  p.params.pressureOpacity = false;
        p.params.shape = StampShape::Round; p.params.spacing = 0.15f;
        v.push_back(std::move(p));
    }
    {   // Плътен маркер с постоянна непрозрачност.
        BrushPreset p;
        p.name = "Маркер";
        p.params.size = 28.0f;  p.params.hardness = 0.9f;  p.params.opacity = 0.85f;
        p.params.pressureSize = false; p.params.pressureOpacity = false;
        p.params.shape = StampShape::Round; p.params.spacing = 0.2f;
        v.push_back(std::move(p));
    }
    {   // Аерограф — спрей с мек ръб.
        BrushPreset p;
        p.name = "Аерограф";
        p.params.size = 48.0f;  p.params.hardness = 0.3f;  p.params.opacity = 0.35f;
        p.params.pressureSize = false; p.params.pressureOpacity = true;
        p.params.shape = StampShape::Spray; p.params.spacing = 0.08f;
        p.params.sprayRadius = 1.1f; p.params.sprayDensity = 0.7f;
        p.params.tiltInfluence = 0.3f;
        v.push_back(std::move(p));
    }
    {   // Калиграфия — плосък връх, следващ наклона.
        BrushPreset p;
        p.name = "Калиграфия";
        p.params.size = 36.0f;  p.params.hardness = 1.0f;  p.params.opacity = 1.0f;
        p.params.pressureSize = true;  p.params.pressureOpacity = false;
        p.params.shape = StampShape::Calligraphy; p.params.spacing = 0.04f;
        p.params.angle = 45.0f; p.params.tiltInfluence = 1.0f; p.params.aspect = 0.2f;
        v.push_back(std::move(p));
    }
    {   // Мека четка с голям размер.
        BrushPreset p;
        p.name = "Мека";
        p.params.size = 60.0f;  p.params.hardness = 0.0f;  p.params.opacity = 0.5f;
        p.params.pressureSize = true;  p.params.pressureOpacity = true;
        p.params.shape = StampShape::Round; p.params.spacing = 0.1f;
        v.push_back(std::move(p));
    }
    {   // Гума.
        BrushPreset p;
        p.name = "Гума";
        p.params.size = 40.0f;  p.params.hardness = 0.8f;  p.params.opacity = 1.0f;
        p.params.pressureSize = true;  p.params.pressureOpacity = false;
        p.params.shape = StampShape::Round; p.params.spacing = 0.2f;
        v.push_back(std::move(p));
    }

    return v;
}

bool BrushLibrary::loadFile(const char* path) {
    std::ifstream in(path);
    if (!in) return false;

    json root;
    try {
        in >> root;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Грешка в JSON (%s): %s\n", path, e.what());
        return false;
    }

    const json* arr = nullptr;
    if (root.is_array())                 arr = &root;
    else if (root.contains("brushes"))   arr = &root["brushes"];
    if (arr == nullptr || !arr->is_array()) return false;

    std::vector<BrushPreset> loaded;
    for (const json& item : *arr) {
        if (!item.is_object()) continue;
        BrushPreset p;
        p.name   = item.value("name", std::string("Без име"));
        p.params = paramsFromJson(item);
        loaded.push_back(std::move(p));
    }
    if (loaded.empty()) return false;

    presets_ = std::move(loaded);
    return true;
}

void BrushLibrary::load(const char* const* candidatePaths, int pathCount) {
    for (int i = 0; i < pathCount; ++i) {
        if (candidatePaths[i] && loadFile(candidatePaths[i])) {
            std::fprintf(stderr, "Четки: заредени %zu пресета от %s\n",
                         presets_.size(), candidatePaths[i]);
            return;
        }
    }
    presets_ = builtinPresets();
    std::fprintf(stderr, "Четки: използват се вградени пресети (%zu).\n",
                 presets_.size());
}

}  // namespace kotopaint
