// tablet_input.hpp — модул за вход от таблет/писалка (модул "tablet").
//
// Не зависи от UI или платното: само консумира SDL3 pen събития и поддържа
// актуално състояние на писалката (натиск, наклон, гума, бутони, позиция).
#pragma once

#include <SDL3/SDL.h>

namespace kotopaint {

// Актуално състояние на писалката.
struct PenState {
    bool  seen        = false;  // имало ли е поне едно pen събитие
    bool  inProximity = false;  // писалката е близо до таблета
    bool  down        = false;  // върхът докосва повърхността (рисува)
    bool  eraser      = false;  // използва се гуменият край
    SDL_PenID id      = 0;

    float x = 0.0f;             // позиция в прозореца (SDL координати)
    float y = 0.0f;

    float pressure           = 0.0f;  // 0..1
    float tiltX              = 0.0f;  // -90..90 градуса
    float tiltY              = 0.0f;  // -90..90 градуса
    float distance           = 0.0f;  // 0..1
    float rotation           = 0.0f;  // -180..180 градуса
    float tangentialPressure = 0.0f;  // страничен натиск
    float slider             = 0.0f;  // колелце/слайдер

    Uint32 buttons = 0;               // SDL_PEN_INPUT_* битове (вкл. DOWN/ERASER_TIP)

    // Броячи за тестване на драйвера (Етап 0).
    unsigned long downEvents   = 0;
    unsigned long motionEvents = 0;
    unsigned long axisEvents   = 0;
    unsigned long buttonEvents = 0;

    float maxPressure = 0.0f;         // най-големият отчетен натиск
};

// Приема SDL събития и обновява PenState.
//
// Ако няма писалка, работи fallback с мишката (натиск = 1.0), за да може
// приложението да се тества и без таблет.
class PenTracker {
public:
    void handleEvent(const SDL_Event& event);
    const PenState& state() const { return state_; }

    // --- Мост "писалка -> мишка" ---
    //
    // ImGui приема вход само чрез SDL mouse събития. SDL3 по подразбиране сам
    // преобразува pen събитията в mouse (hint SDL_PEN_MOUSE_EVENTS = 1). Ако
    // това преобразуване е изключено (напр. от средата), писалката не може да
    // натиска бутоните на интерфейса. Тогава включваме собствен мост.
    //
    // Извиква се веднъж след SDL_Init(). Връща true, ако мостът е активен.
    bool initMouseBridge();

    // Ако мостът е активен и събитието е pen събитие, попълва до 2 синтезирани
    // mouse събития в out и връща броя им; иначе връща 0.
    // Подай ги на ImGui_ImplSDL3_ProcessEvent() преди самото pen събитие.
    int bridgeMouseEvents(const SDL_Event& penEvent, SDL_Event out[2]);

private:
    void applyAxis(int axis, float value);
    void syncCommonFlags(Uint32 penState);

    PenState state_;

    bool mouseBridgeActive_ = false;  // SDL не преобразува сам -> правим го ние
    bool mouseDownSent_     = false;  // има ли вече изпратен mouse button down
};

}  // namespace kotopaint
