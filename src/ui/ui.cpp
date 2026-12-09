// ui.cpp — реализация на модул "ui" (Етап 2: основен интерфейс).
#include "ui/ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <string>

#include <SDL3/SDL.h>

#include "imgui.h"

#include "project/png_export.hpp"

namespace kotopaint {

namespace {
const ImVec4 kAccent = ImVec4(0.37f, 0.30f, 0.77f, 1.00f);

// Размери на оформлението (в логически пиксели).
constexpr float kTopBarH  = 44.0f;
constexpr float kLeftW    = 86.0f;
constexpr float kRightW   = 280.0f;
constexpr float kGap      = 8.0f;
constexpr float kBtnH     = 28.0f;

bool fileExists(const char* path) {
    FILE* f = std::fopen(path, "rb");
    if (f) { std::fclose(f); return true; }
    return false;
}

Rgba8 colorFromFloat(const float c[4]) {
    Rgba8 out;
    out.r = static_cast<std::uint8_t>(c[0] * 255.0f + 0.5f);
    out.g = static_cast<std::uint8_t>(c[1] * 255.0f + 0.5f);
    out.b = static_cast<std::uint8_t>(c[2] * 255.0f + 0.5f);
    out.a = static_cast<std::uint8_t>(c[3] * 255.0f + 0.5f);
    return out;
}

// Път за експорт: <Pictures>/KoToPaint/kotopaint-YYYYMMDD-HHMMSS.png
std::string timestampedExportPath() {
    std::string dir;
    const char* pics = SDL_GetUserFolder(SDL_FOLDER_PICTURES);
    dir = (pics && *pics) ? pics : ".";
    dir += "/KoToPaint";
    SDL_CreateDirectory(dir.c_str());

    const std::time_t now = std::time(nullptr);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif

    char name[64];
    std::snprintf(name, sizeof(name), "/kotopaint-%04d%02d%02d-%02d%02d%02d.png",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                  tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    return dir + name;
}

// Центрира текст в наличната ширина (за лявата лента).
void centeredText(const char* text) {
    const float tw = ImGui::CalcTextSize(text).x;
    const float avail = ImGui::GetContentRegionAvail().x;
    if (avail > tw) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - tw) * 0.5f);
    }
    ImGui::TextUnformatted(text);
}

// Име на избрания пресет (или "—", ако няма).
const char* presetNameOf(const EditorRefs& refs) {
    const std::size_t i = static_cast<std::size_t>(refs.tool.presetIndex);
    if (refs.tool.presetIndex >= 0 && i < refs.brushes.count()) {
        return refs.brushes.at(i).name.c_str();
    }
    return "—";
}

// Име на инструмента (на български).
const char* toolName(ToolType t) {
    switch (t) {
        case ToolType::Eraser: return "Гума";
        case ToolType::Select: return "Селекция";
        case ToolType::Pencil:
        default:               return "Молив";
    }
}

const char* symmetryName(Symmetry mode) {
    switch (mode) {
        case Symmetry::Horizontal:   return "Ляво / дясно";
        case Symmetry::Vertical:     return "Горе / долу";
        case Symmetry::Quad:         return "Четири огледала";
        case Symmetry::Rotation:     return "Въртене";
        case Symmetry::Kaleidoscope: return "Калейдоскоп";
        case Symmetry::None:         return "Свободно";
    }
    return "";
}
}  // namespace

void loadAppFonts() {
    ImGuiIO& io = ImGui::GetIO();

    const char* candidates[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/opentype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/inter/Inter-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
    };

    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 1;
    cfg.PixelSnapH  = true;

    for (const char* path : candidates) {
        if (fileExists(path)) {
            if (io.Fonts->AddFontFromFileTTF(path, 16.0f, &cfg,
                                             io.Fonts->GetGlyphRangesCyrillic())) {
                return;
            }
        }
    }
    io.Fonts->AddFontDefault();
}

void Ui::applyTheme(bool dark) {
    darkTheme_ = dark;

    if (dark) ImGui::StyleColorsDark();
    else      ImGui::StyleColorsLight();

    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding    = 0.0f;   // прозорецът покрива целия екран
    s.ChildRounding     = 8.0f;
    s.FrameRounding     = 9.0f;
    s.PopupRounding     = 6.0f;
    s.GrabRounding      = 6.0f;
    s.ScrollbarRounding = 8.0f;
    s.WindowBorderSize  = 0.0f;
    s.ChildBorderSize   = 1.0f;
    s.FrameBorderSize   = 0.0f;
    s.WindowPadding     = ImVec2(10, 10);
    s.FramePadding      = ImVec2(10, 6);   // контроли ~28px височина
    s.ItemSpacing       = ImVec2(8, 6);
    s.ItemInnerSpacing  = ImVec2(8, 6);
    s.ScrollbarSize     = 14.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Header]           = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.55f);
    c[ImGuiCol_HeaderHovered]    = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.75f);
    c[ImGuiCol_HeaderActive]     = kAccent;
    c[ImGuiCol_Button]           = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.65f);
    c[ImGuiCol_ButtonHovered]    = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.85f);
    c[ImGuiCol_ButtonActive]     = kAccent;
    c[ImGuiCol_CheckMark]        = kAccent;
    c[ImGuiCol_SliderGrab]       = kAccent;
    c[ImGuiCol_SliderGrabActive] = ImVec4(kAccent.x + 0.12f, kAccent.y + 0.08f, kAccent.z, 1.0f);

    if (dark) {
        c[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.11f, 0.13f, 1.00f);
        c[ImGuiCol_ChildBg]  = ImVec4(0.15f, 0.15f, 0.21f, 1.00f);
        c[ImGuiCol_FrameBg]  = ImVec4(0.20f, 0.20f, 0.28f, 1.00f);
        c[ImGuiCol_Border]   = ImVec4(0.26f, 0.28f, 0.33f, 1.00f);
        c[ImGuiCol_Text]     = ImVec4(0.92f, 0.93f, 0.95f, 1.00f);
    } else {
        c[ImGuiCol_WindowBg] = ImVec4(0.96f, 0.96f, 0.97f, 1.00f);
        c[ImGuiCol_ChildBg]  = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
        c[ImGuiCol_Border]   = ImVec4(0.80f, 0.81f, 0.84f, 1.00f);
    }
}

void Ui::drawMenuBar(const EditorRefs& refs) {
    if (!ImGui::BeginMainMenuBar()) return;

    if (ImGui::BeginMenu("Файл")) {
        if (ImGui::MenuItem("Експорт като PNG...")) doExport(refs);
        ImGui::Separator();
        if (ImGui::MenuItem("Изход", "Esc")) quitRequested_ = true;
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Редакция")) {
        if (ImGui::MenuItem("Отмени", "Ctrl+Z", false, refs.history.canUndo())) refs.history.undo();
        if (ImGui::MenuItem("Възстанови", "Ctrl+Y", false, refs.history.canRedo())) refs.history.redo();
        ImGui::Separator();
        if (ImGui::MenuItem("Изчисти платното")) {
            refs.layers.clearAllLayers();
            refs.history.clear();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Нулирай селекцията", nullptr, false, refs.layers.hasSelection()))
            refs.layers.clearSelection();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Изглед")) {
        if (ImGui::MenuItem("Тъмна тема", nullptr, darkTheme_)) applyTheme(!darkTheme_);
        ImGui::Separator();
        if (ImGui::MenuItem("Побери в прозореца")) refs.view.requestFit();
        if (ImGui::MenuItem("Мащаб 100%", "0"))    refs.view.resetView();
        ImGui::Separator();
        if (ImGui::MenuItem("Десен панел", nullptr, rightPanelOpen_)) rightPanelOpen_ = !rightPanelOpen_;
        ImGui::MenuItem("Скрий менюто", "Tab", false, false);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Помощ")) {
        ImGui::MenuItem("KoToPaint — програма за рисуване", nullptr, false, false);
        ImGui::MenuItem("Етап 5: режим „Пиксел“ — пиксели и решетка", nullptr, false, false);
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void Ui::drawTopBar(const EditorRefs& refs) {
    // Отмени / възстанови.
    ImGui::BeginDisabled(!refs.history.canUndo());
    if (ImGui::ArrowButton("##undo", ImGuiDir_Left)) refs.history.undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!refs.history.canRedo());
    if (ImGui::ArrowButton("##redo", ImGuiDir_Right)) refs.history.redo();
    ImGui::EndDisabled();

    // Мащаб.
    ImGui::SameLine(0, 16);
    ImGui::TextUnformatted("Мащаб");
    ImGui::SameLine();
    if (ImGui::Button("-", ImVec2(30, kBtnH))) refs.view.zoomOut();
    ImGui::SameLine();
    ImGui::Text("%.0f%%", refs.view.zoom() * 100.0f);
    ImGui::SameLine();
    if (ImGui::Button("+", ImVec2(30, kBtnH))) refs.view.zoomIn();
    ImGui::SameLine();
    if (ImGui::Button("Побери", ImVec2(80, kBtnH))) refs.view.requestFit();
    ImGui::SameLine();
    if (ImGui::Button("1:1", ImVec2(48, kBtnH))) refs.view.resetView();

    // Експорт.
    ImGui::SameLine(0, 16);
    if (ImGui::Button("Експорт PNG", ImVec2(130, kBtnH))) doExport(refs);

    ImGui::SameLine(0, 16);
    const bool effectsActive = refs.tool.symmetry != Symmetry::None || refs.tool.rainbow;
    if (effectsActive) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
    if (ImGui::Button("Ефекти", ImVec2(108, kBtnH))) ImGui::OpenPopup("drawing-effects");
    if (effectsActive) ImGui::PopStyleColor();
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + 4.0f),
                            ImGuiCond_Appearing);
    ImGui::SetNextWindowSize(ImVec2(310, 0), ImGuiCond_Always);
    if (ImGui::BeginPopup("drawing-effects")) {
        drawEffects(refs);
        ImGui::EndPopup();
    }

    // Превключвател на десния панел — подравнен вдясно.
    ImGui::SameLine();
    const float remaining = ImGui::GetContentRegionAvail().x;
    const bool compact = remaining < 150.0f;
    const float btnW = compact ? 78.0f : 150.0f;
    if (remaining > btnW) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + remaining - btnW);
    const char* panelAction = rightPanelOpen_ ? "Скрий панела" : "Покажи панела";
    if (ImGui::Button(compact ? "Панел" : panelAction, ImVec2(btnW, kBtnH))) {
        rightPanelOpen_ = !rightPanelOpen_;
    }
    if (compact) ImGui::SetItemTooltip("%s", panelAction);
}

void Ui::drawToolStrip(const EditorRefs& refs) {
    const ImVec2 big(ImGui::GetContentRegionAvail().x, 43);

    auto toolButton = [&](const char* label, const char* tip, ToolType type) {
        const bool selected = refs.tool.tool == type;
        if (selected) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        if (ImGui::Button(label, big)) refs.tool.tool = type;
        if (selected) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetItemTooltip("%s", tip);
    };

    toolButton("Молив", "Молив (P)", ToolType::Pencil);
    ImGui::Spacing();
    toolButton("Гума", "Гума (E)", ToolType::Eraser);
    ImGui::Spacing();
    toolButton("Избор", "Селекция — правоъгълна маркийка (V)", ToolType::Select);

    // Режим "Пиксел" — превключвател (твърди пиксели, nearest-neighbor, решетка).
    ImGui::Spacing();
    {
        const bool on = refs.tool.pixelMode;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        if (ImGui::Button("Пиксел", big)) refs.tool.pixelMode = !refs.tool.pixelMode;
        if (on) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetItemTooltip("Режим „Пиксел“ — твърди пиксели и решетка");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Цвят — квадратче, което отваря палитра.
    ImGui::ColorEdit4("##color", colorF_,
                      ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel |
                      ImGuiColorEditFlags_AlphaPreview);
    refs.tool.color = colorFromFloat(colorF_);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Размер — вертикален слайдер, винаги видим.
    ImGui::VSliderFloat("##size", ImVec2(big.x, 160), &refs.tool.brush.size, 1.0f, 300.0f, "");
    if (ImGui::IsItemHovered()) ImGui::SetItemTooltip("Размер — клавиши [ и ]");

    char sz[16];
    std::snprintf(sz, sizeof(sz), "%.0f", refs.tool.brush.size);
    centeredText(sz);
}

void Ui::drawBrushGrid(const EditorRefs& refs) {
    const auto& presets = refs.brushes.presets();
    if (presets.empty()) {
        ImGui::TextDisabled("Няма заредени четки.");
        return;
    }

    const int   cols    = 3;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float avail   = ImGui::GetContentRegionAvail().x;
    const float w       = (avail - spacing * (cols - 1)) / cols;
    const float h       = w * 0.8f;

    ImDrawList* dl = ImGui::GetWindowDrawList();

    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        if ((i % cols) != 0) ImGui::SameLine();

        ImGui::PushID(i);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool selected = (refs.tool.presetIndex == i);

        if (ImGui::InvisibleButton("##preset", ImVec2(w, h))) {
            refs.tool.presetIndex = i;
            refs.tool.brush      = presets[static_cast<std::size_t>(i)].params;
        }
        const bool hovered = ImGui::IsItemHovered();

        const ImVec2 q(p.x + w, p.y + h);
        const ImU32 bg = selected ? ImGui::GetColorU32(kAccent)
                       : hovered  ? IM_COL32(70, 74, 84, 255)
                                  : IM_COL32(46, 48, 56, 255);
        dl->AddRectFilled(p, q, bg, 6.0f);
        dl->AddRect(p, q,
                    selected ? IM_COL32(172, 157, 250, 255)
                             : IM_COL32(80, 84, 96, 255),
                    6.0f);

        // Преглед: кръгче (или разсеяни точки за спрей, чертичка за калиграфия).
        const BrushParams& bp = presets[static_cast<std::size_t>(i)].params;
        const float cx = p.x + w * 0.5f;
        const float cy = p.y + h * 0.40f;
        const float rc = std::clamp(bp.size * 0.14f, 3.0f, h * 0.32f);
        const int   alpha  = static_cast<int>(std::clamp(bp.opacity, 0.15f, 1.0f) * 255.0f);
        const ImU32 dotCol = IM_COL32(222, 226, 234, alpha);

        if (bp.shape == StampShape::Spray) {
            for (int k = 0; k < 14; ++k) {
                const float a  = k * 2.39996f;                 // златен ъгъл
                const float rr = rc * (0.25f + 0.75f * ((k % 5) / 5.0f));
                dl->AddCircleFilled(
                    ImVec2(cx + std::cos(a) * rr, cy + std::sin(a) * rr),
                    1.3f, dotCol, 6);
            }
        } else if (bp.shape == StampShape::Calligraphy) {
            const float ang = bp.angle * 0.0174533f;   // градуси -> радиани
            const ImVec2 a(cx - std::cos(ang) * rc, cy - std::sin(ang) * rc);
            const ImVec2 b(cx + std::cos(ang) * rc, cy + std::sin(ang) * rc);
            dl->AddLine(a, b, dotCol, std::max(2.0f, rc * 0.4f));
        } else {
            dl->AddCircleFilled(ImVec2(cx, cy), rc, dotCol, 24);
        }

        // Име под прегледа.
        const char* name = presets[static_cast<std::size_t>(i)].name.c_str();
        const ImVec2 ts = ImGui::CalcTextSize(name);
        const float scale = std::min(1.0f, (w - 8.0f) / std::max(ts.x, 1.0f));
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * scale,
                    ImVec2(p.x + (w - ts.x * scale) * 0.5f, p.y + h - ts.y * scale - 3.0f),
                    IM_COL32(232, 234, 240, 255), name);

        if (hovered) ImGui::SetItemTooltip("%s", name);
        ImGui::PopID();
    }
}

void Ui::drawEffects(const EditorRefs& refs) {
    Symmetry& mode = refs.tool.symmetry;
    constexpr Symmetry modes[] = {
        Symmetry::None, Symmetry::Horizontal, Symmetry::Vertical,
        Symmetry::Quad, Symmetry::Rotation, Symmetry::Kaleidoscope,
    };
    constexpr const char* hints[] = {
        "Един отпечатък под четката.",
        "Огледало по вертикалната ос.",
        "Огледало по хоризонталната ос.",
        "Огледални отпечатъци в четирите части.",
        "Завърта щриха около центъра на платното.",
        "Завърта и отразява щриха около центъра.",
    };
    ImGui::TextUnformatted("Симетрия");
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float width = (ImGui::GetContentRegionAvail().x - spacing) * 0.5f;
    for (int i = 0; i < 6; ++i) {
        if (i % 2 != 0) ImGui::SameLine();
        const bool selected = mode == modes[i];
        if (selected) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        if (ImGui::Button(symmetryName(modes[i]), ImVec2(width, 36.0f))) mode = modes[i];
        if (selected) ImGui::PopStyleColor();
        ImGui::SetItemTooltip("%s", hints[i]);
    }

    if (mode == Symmetry::Rotation || mode == Symmetry::Kaleidoscope) {
        ImGui::TextUnformatted(mode == Symmetry::Kaleidoscope ? "Двойки отпечатъци" : "Брой отпечатъци");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##effect-copies", &refs.tool.symmetryCopies, 2, kMaxSymmetryCopies);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Checkbox("Дъга", &refs.tool.rainbow);
    ImGui::SetItemTooltip("Цветът се сменя по дължината на щриха.");
    if (ImGui::Button("Готово", ImVec2(-1, kBtnH))) ImGui::CloseCurrentPopup();
}

void Ui::drawLayersPanel(const EditorRefs& refs) {
    LayerStack& ls = refs.layers;

    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float half = (ImGui::GetContentRegionAvail().x - spacing) * 0.5f;

    if (ImGui::Button("+ Нов слой", ImVec2(half, kBtnH))) ls.addLayer();
    ImGui::SameLine();
    ImGui::BeginDisabled(ls.count() <= 1);
    if (ImGui::Button("Изтрий", ImVec2(half, kBtnH))) {
        if (ls.removeLayer(ls.activeIndex())) refs.history.clear();
    }
    ImGui::EndDisabled();

    ImGui::BeginDisabled(ls.activeIndex() <= 0);
    if (ImGui::Button("Нагоре", ImVec2(half, kBtnH))) {
        if (ls.moveLayer(ls.activeIndex(), ls.activeIndex() - 1)) refs.history.clear();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(ls.activeIndex() >= ls.count() - 1);
    if (ImGui::Button("Надолу", ImVec2(half, kBtnH))) {
        if (ls.moveLayer(ls.activeIndex(), ls.activeIndex() + 1)) refs.history.clear();
    }
    ImGui::EndDisabled();

    ImGui::Spacing();

    // Списък на слоевете (най-горният е първи).
    for (int i = 0; i < ls.count(); ++i) {
        Layer& layer = ls.at(i);
        ImGui::PushID(i);
        ImGui::Checkbox("##vis", &layer.visible);
        ImGui::SameLine();
        if (ImGui::Selectable(layer.name.c_str(), i == ls.activeIndex())) {
            ls.setActiveIndex(i);
        }
        ImGui::PopID();
    }

    ImGui::Spacing();
    Layer& act = ls.active();
    ImGui::TextUnformatted("Непрозрачност на слоя");
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##layerop", &act.opacity, 0.0f, 1.0f, "%.2f");
}

void Ui::drawRightPanel(const EditorRefs& refs) {
    BrushParams& brush = refs.tool.brush;

    constexpr ImVec4 colors[] = {
        {0.12f, 0.13f, 0.20f, 1.0f}, {0.94f, 0.25f, 0.37f, 1.0f},
        {0.99f, 0.70f, 0.18f, 1.0f}, {0.18f, 0.70f, 0.44f, 1.0f},
        {0.22f, 0.50f, 0.94f, 1.0f}, {0.61f, 0.31f, 0.90f, 1.0f},
        {1.00f, 1.00f, 1.00f, 1.0f},
    };
    constexpr const char* names[] = {"Черно", "Червено", "Жълто", "Зелено", "Синьо", "Лилаво", "Бяло"};
    ImGui::TextUnformatted("Бързи цветове");
    const float colorWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 6) / 7;
    for (int i = 0; i < 7; ++i) {
        if (i != 0) ImGui::SameLine();
        if (ImGui::ColorButton(names[i], colors[i], ImGuiColorEditFlags_NoTooltip, ImVec2(colorWidth, 26))) {
            colorF_[0] = colors[i].x;
            colorF_[1] = colors[i].y;
            colorF_[2] = colors[i].z;
            refs.tool.color = colorFromFloat(colorF_);
        }
        ImGui::SetItemTooltip("%s", names[i]);
    }
    ImGui::Spacing();

    if (ImGui::CollapsingHeader("Четки", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawBrushGrid(refs);
        ImGui::Spacing();
    }

    if (ImGui::CollapsingHeader("Четка", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::TextUnformatted("Размер");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderFloat("##rsize", &brush.size, 1.0f, 300.0f, "%.0f px");

        ImGui::TextUnformatted("Твърдост");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderFloat("##rhard", &brush.hardness, 0.0f, 1.0f, "%.2f");

        ImGui::TextUnformatted("Непрозрачност");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderFloat("##rop", &brush.opacity, 0.05f, 1.0f, "%.2f");

        ImGui::Spacing();
        ImGui::Checkbox("Натиск за размер", &brush.pressureSize);
        ImGui::Checkbox("Натиск за непрозрачност", &brush.pressureOpacity);
        ImGui::Spacing();
    }

    if (ImGui::CollapsingHeader("Режим")) {
        ImGui::Checkbox("Режим „Пиксел“", &refs.tool.pixelMode);
        ImGui::TextDisabled("Твърди пиксели без изглаждане,");
        ImGui::TextDisabled("nearest-neighbor зум и решетка.");
        ImGui::Spacing();
    }

    if (ImGui::CollapsingHeader("Слоеве", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawLayersPanel(refs);
        ImGui::Spacing();
    }

    if (ImGui::CollapsingHeader("История", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("За отмяна: %zu", refs.history.undoCount());
        ImGui::Text("За възстановяване: %zu", refs.history.redoCount());
        ImGui::Spacing();
        ImGui::BeginDisabled(!refs.history.canUndo());
        if (ImGui::Button("Отмени", ImVec2(-1, kBtnH))) refs.history.undo();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!refs.history.canRedo());
        if (ImGui::Button("Възстанови", ImVec2(-1, kBtnH))) refs.history.redo();
        ImGui::EndDisabled();
        ImGui::Spacing();
    }

    if (ImGui::CollapsingHeader("Таблет")) {
        const PenState& p = refs.pen;
        ImGui::Text("Натиск: %.2f", p.pressure);
        ImGui::ProgressBar(p.pressure, ImVec2(-1, 8));
        ImGui::Text("Наклон: %.0f° / %.0f°", p.tiltX, p.tiltY);
        ImGui::Text("Гумен край: %s", p.eraser ? "да" : "не");
        ImGui::TextDisabled("В близост: %s", p.inProximity ? "да" : "не");
    }
}

CanvasView::Output Ui::drawEditor(const EditorRefs& refs) {
    CanvasView::Output out;

    drawMenuBar(refs);

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);

    const ImGuiWindowFlags wflags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(kGap, kGap));
    ImGui::Begin("##editor", nullptr, wflags);
    ImGui::PopStyleVar();

    const float statusH = ImGui::GetTextLineHeightWithSpacing() + 6.0f;

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float middleH = avail.y - kTopBarH - statusH - kGap * 2.0f;
    if (middleH < 1.0f) middleH = 1.0f;

    constexpr ImGuiPopupFlags popupFlags = ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel;
    const bool popupWasOpen = ImGui::IsPopupOpen(nullptr, popupFlags);

    // --- Горна лента ---
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 4));
    ImGui::BeginChild("##topbar", ImVec2(avail.x, kTopBarH), ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_NoScrollbar);
    drawTopBar(refs);
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // --- Лява лента с инструменти ---
    ImGui::BeginChild("##tools", ImVec2(kLeftW, middleH), ImGuiChildFlags_Borders);
    drawToolStrip(refs);
    ImGui::EndChild();

    // --- Платно ---
    ImGui::SameLine(0.0f, kGap);
    const float canvasW =
        avail.x - kLeftW - (rightPanelOpen_ ? kRightW : 0.0f) - kGap * (rightPanelOpen_ ? 2.0f : 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("##canvas", ImVec2(canvasW > 1.0f ? canvasW : 1.0f, middleH),
                      ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    {
        const ImVec2 rmin = ImGui::GetCursorScreenPos();
        ImVec2 rsz = ImGui::GetContentRegionAvail();
        if (rsz.x < 1.0f) rsz.x = 1.0f;
        if (rsz.y < 1.0f) rsz.y = 1.0f;
        const ImVec2 rmax(rmin.x + rsz.x, rmin.y + rsz.y);

        const bool eraser = (refs.tool.tool == ToolType::Eraser) || refs.pen.eraser;
        const bool popupOpen = popupWasOpen || ImGui::IsPopupOpen(nullptr, popupFlags);
        suppressCanvasPress_ = refs.pen.down && (suppressCanvasPress_ || popupOpen);
        out = refs.view.draw(ImGui::GetWindowDrawList(), rmin, rmax, refs.pen,
                             refs.tool.brush.size * 0.5f, eraser, refs.tool.pixelMode,
                             !popupOpen && !suppressCanvasPress_);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // --- Десен панел (слоеве/история) ---
    if (rightPanelOpen_) {
        ImGui::SameLine(0.0f, kGap);
        ImGui::BeginChild("##right", ImVec2(kRightW, middleH), ImGuiChildFlags_Borders);
        drawRightPanel(refs);
        ImGui::EndChild();
    }

    drawStatusBar(refs, out);

    ImGui::End();
    return out;
}

void Ui::drawStatusBar(const EditorRefs& refs, const CanvasView::Output& out) {
    ImGui::Separator();
    ImGui::Text("Платно: %d x %d   Мащаб: %.0f%%   Инструмент: %s   Четка: %s   Размер: %.0f px   Ефекти: %s%s",
                refs.layers.width(), refs.layers.height(), refs.view.zoom() * 100.0f,
                toolName(refs.tool.tool), presetNameOf(refs), refs.tool.brush.size,
                symmetryName(refs.tool.symmetry), refs.tool.rainbow ? " + Дъга" : "");

    if (refs.tool.pixelMode) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.35f, 1.0f), "   Режим: Пиксел");
    }

    if (out.hovered) {
        ImGui::SameLine();
        ImGui::Text("   Курсор: %.0f, %.0f", out.canvasX, out.canvasY);
    }

    ImGui::SameLine();
    ImGui::TextDisabled("   Слоеве: %d   История: %zu / %zu",
                        refs.layers.count(),
                        refs.history.undoCount(), refs.history.redoCount());

    if (hasExportStatus_) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "   %s", exportStatus_);
    }
}

void Ui::doExport(const EditorRefs& refs) {
    const std::string path = timestampedExportPath();
    const bool ok = exportPng(refs.layers, path.c_str(), /*transparentBg=*/false,
                              Rgba8{ 255, 255, 255, 255 });

    hasExportStatus_ = true;
    if (ok) {
        std::snprintf(exportStatus_, sizeof(exportStatus_), "Записано: %s", path.c_str());
    } else {
        std::snprintf(exportStatus_, sizeof(exportStatus_), "Грешка при запис на PNG");
    }
    std::fprintf(stderr, "%s\n", exportStatus_);
}

}  // namespace kotopaint
