// application.cpp — реализация на модул "app".
#include "app/application.hpp"

#include <algorithm>
#include <cstdio>

#include <SDL3/SDL_opengl.h>

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"

namespace kotopaint {

namespace {
// Размер на новото платно по подразбиране (HD).
constexpr int kDefaultCanvasW = 1920;
constexpr int kDefaultCanvasH = 1080;
}  // namespace

bool Application::init() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init неуспешно: %s\n", SDL_GetError());
        return false;
    }

    window_ = SDL_CreateWindow("KoToPaint", 1280, 800,
                               SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                                   SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window_) {
        std::fprintf(stderr, "SDL_CreateWindow неуспешно: %s\n", SDL_GetError());
        return false;
    }

    // Първо опитваме desktop OpenGL 3.0; ако не успее (напр. GLES-only фирмуер
    // на Raspberry Pi) — преминаваме към OpenGL ES 3.0.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

    glContext_ = SDL_GL_CreateContext(window_);
    glslVersion_ = "#version 130";
    if (!glContext_) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        glContext_ = SDL_GL_CreateContext(window_);
        glslVersion_ = "#version 300 es";
    }
    if (!glContext_) {
        std::fprintf(stderr, "SDL_GL_CreateContext неуспешно: %s\n", SDL_GetError());
        return false;
    }

    SDL_GL_MakeCurrent(window_, glContext_);
    SDL_GL_SetSwapInterval(1);  // vsync — без натоварване в покой

    // Мост "писалка -> мишка": ако SDL не преобразува pen събитията в mouse сам,
    // включваме наше преобразуване, за да може интерфейсът да се управлява с
    // писалка (важно за Wayland/Raspberry Pi).
    if (pen_.initMouseBridge()) {
        std::fprintf(stderr,
                     "Мост писалка->мишка: активен (SDL_PEN_MOUSE_EVENTS = 0)\n");
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;  // не пишем imgui.ini

    loadAppFonts();       // шрифт с кирилица (Noto Sans / DejaVu / Inter...)
    ui_.applyTheme(true); // тъмна тема по подразбиране

    ImGui_ImplSDL3_InitForOpenGL(window_, glContext_);
    ImGui_ImplOpenGL3_Init(glslVersion_);

    // Модели на редактора.
    layers_.reset(kDefaultCanvasW, kDefaultCanvasH);
    history_.setLayers(&layers_);
    view_.setLayers(&layers_);
    view_.requestFit();

    // Библиотека с четки от JSON (Етап 3). Ако файлът липсва — вградени пресети.
    const char* brushPaths[] = {
        "assets/brushes.json",
        "../assets/brushes.json",
        "brushes.json",
    };
    brushes_.load(brushPaths, 3);
    if (!brushes_.empty()) {
        tool_.brush       = brushes_.at(0).params;
        tool_.presetIndex = 0;
    }

    running_ = true;
    return true;
}

void Application::run() {
    while (running_) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            // Мост: при нужда подаваме синтезирани mouse събития на ImGui, за да
            // реагират бутоните и на писалката. Когато SDL се справя сам, мостът
            // не връща нищо и тук няма дублиране.
            SDL_Event bridged[2];
            const int bridgedCount = pen_.bridgeMouseEvents(e, bridged);
            for (int i = 0; i < bridgedCount; ++i) {
                ImGui_ImplSDL3_ProcessEvent(&bridged[i]);
            }

            ImGui_ImplSDL3_ProcessEvent(&e);
            processEvent(e);
        }
        if (!running_) break;

        // Режим "Пиксел" променя филтъра на текстурите (nearest-neighbor).
        if (tool_.pixelMode != lastPixelMode_) {
            lastPixelMode_ = tool_.pixelMode;
            layers_.setSmoothFilter(!lastPixelMode_);
        }

        // Качваме към GPU промените, натрупани в предишния кадър.
        layers_.uploadDirtyTiles();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        CanvasView::Output out;
        if (showUi_) {
            EditorRefs refs{ layers_, history_, view_, tool_, pen_.state(), brushes_ };
            out = ui_.drawEditor(refs);
            if (ui_.quitRequested()) running_ = false;
        } else {
            ImGuiViewport* vp = ImGui::GetMainViewport();
            const ImVec2 rmin = vp->Pos;
            const ImVec2 rmax(rmin.x + vp->Size.x, rmin.y + vp->Size.y);
            out = view_.draw(ImGui::GetBackgroundDrawList(), rmin, rmax,
                             pen_.state(), tool_.brush.size * 0.5f, eraserActive(),
                             tool_.pixelMode);
            ImGui::GetBackgroundDrawList()->AddText(
                ImVec2(12, 12), IM_COL32(200, 200, 200, 170),
                "Tab — покажи менюто     F11 — цял екран");
        }

        // Обработваме входа за рисуване след оформлението (знаем дали е над платното).
        stroke_.update(layers_, history_, tool_, pen_.state(), out.hovered,
                       out.canvasX, out.canvasY);

        ImGui::Render();

        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(window_, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.09f, 0.09f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        SDL_GL_SwapWindow(window_);
    }
}

bool Application::eraserActive() const {
    return tool_.tool == ToolType::Eraser || pen_.state().eraser;
}

void Application::processEvent(const SDL_Event& e) {
    pen_.handleEvent(e);

    switch (e.type) {
        case SDL_EVENT_QUIT:
            running_ = false;
            break;

        case SDL_EVENT_KEY_DOWN: {
            const SDL_Keymod mod = e.key.mod;
            const bool ctrl  = (mod & SDL_KMOD_CTRL)  != 0;
            const bool shift = (mod & SDL_KMOD_SHIFT) != 0;

            if (ctrl && e.key.key == SDLK_Z) {
                if (shift) history_.redo(); else history_.undo();
                break;
            }
            if (ctrl && e.key.key == SDLK_Y) {
                history_.redo();
                break;
            }

            switch (e.key.key) {
                case SDLK_ESCAPE: running_ = false; break;
                case SDLK_TAB:    showUi_ = !showUi_; break;
                case SDLK_F11:
                    fullscreen_ = !fullscreen_;
                    SDL_SetWindowFullscreen(window_, fullscreen_);
                    break;
                case SDLK_E: tool_.tool = ToolType::Eraser; break;
                case SDLK_P: tool_.tool = ToolType::Pencil; break;
                case SDLK_V: tool_.tool = ToolType::Select; break;
                case SDLK_X: layers_.clearSelection(); break;
                case SDLK_LEFTBRACKET:
                    tool_.brush.size = std::max(1.0f, tool_.brush.size - 4.0f);
                    break;
                case SDLK_RIGHTBRACKET:
                    tool_.brush.size = std::min(300.0f, tool_.brush.size + 4.0f);
                    break;
                case SDLK_0: view_.resetView(); break;
                default: break;
            }
            break;
        }

        default:
            break;
    }
}

void Application::shutdown() {
    layers_.releaseGpu();   // изтрива GL текстурите, докато контекстът е валиден

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    if (glContext_) SDL_GL_DestroyContext(glContext_);
    if (window_)    SDL_DestroyWindow(window_);
    SDL_Quit();
}

}  // namespace kotopaint
