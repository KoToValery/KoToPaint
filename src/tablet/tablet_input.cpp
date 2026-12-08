// tablet_input.cpp — реализация на модул "tablet".
#include "tablet/tablet_input.hpp"

namespace kotopaint {

namespace {
inline float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// Същото като SDL_HINT_PEN_MOUSE_EVENTS, но като низ — така работи и със SDL3
// версии, в които макросът още не е дефиниран.
constexpr char kPenMouseEventsHint[] = "SDL_PEN_MOUSE_EVENTS";
}  // namespace

bool PenTracker::initMouseBridge() {
    // Ако SDL сам преобразува pen -> mouse, не правим нищо (иначе дублираме).
    mouseBridgeActive_ = !SDL_GetHintBoolean(kPenMouseEventsHint, true);
    mouseDownSent_     = false;
    return mouseBridgeActive_;
}

int PenTracker::bridgeMouseEvents(const SDL_Event& e, SDL_Event out[2]) {
    if (!mouseBridgeActive_ || out == nullptr) return 0;

    int n = 0;

    auto addMotion = [&](float x, float y, Uint64 ts, SDL_WindowID win) {
        if (n >= 2) return;
        SDL_zero(out[n]);
        out[n].type             = SDL_EVENT_MOUSE_MOTION;
        out[n].motion.timestamp = ts;
        out[n].motion.windowID  = win;
        out[n].motion.which     = 0;
        out[n].motion.state     = mouseDownSent_ ? SDL_BUTTON_LMASK : 0;
        out[n].motion.x         = x;
        out[n].motion.y         = y;
        ++n;
    };

    auto addButton = [&](bool down, float x, float y, Uint64 ts, SDL_WindowID win) {
        if (n >= 2) return;
        SDL_zero(out[n]);
        out[n].type             = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        out[n].button.timestamp = ts;
        out[n].button.windowID  = win;
        out[n].button.which     = 0;
        out[n].button.button    = SDL_BUTTON_LEFT;
        out[n].button.down      = down;
        out[n].button.clicks    = 1;
        out[n].button.x         = x;
        out[n].button.y         = y;
        mouseDownSent_          = down;
        ++n;
    };

    switch (e.type) {
        case SDL_EVENT_PEN_MOTION:
            addMotion(e.pmotion.x, e.pmotion.y, e.pmotion.timestamp, e.pmotion.windowID);
            break;

        case SDL_EVENT_PEN_DOWN:
            addMotion(e.ptouch.x, e.ptouch.y, e.ptouch.timestamp, e.ptouch.windowID);
            addButton(true, e.ptouch.x, e.ptouch.y, e.ptouch.timestamp, e.ptouch.windowID);
            break;

        case SDL_EVENT_PEN_UP:
            addMotion(e.ptouch.x, e.ptouch.y, e.ptouch.timestamp, e.ptouch.windowID);
            addButton(false, e.ptouch.x, e.ptouch.y, e.ptouch.timestamp, e.ptouch.windowID);
            break;

        case SDL_EVENT_PEN_PROXIMITY_OUT:
            // Писалката напусна — отпускаме бутона, за да не "залепне" в ImGui.
            if (mouseDownSent_) {
                addButton(false, state_.x, state_.y, e.pproximity.timestamp,
                          e.pproximity.windowID);
            }
            break;

        default:
            break;
    }
    return n;
}

// Синхронизира общите флагове (натиснат връх / гума) от pen_state битовете.
void PenTracker::syncCommonFlags(Uint32 penState) {
    state_.buttons = penState;
    state_.down    = (penState & SDL_PEN_INPUT_DOWN) != 0;
    state_.eraser  = (penState & SDL_PEN_INPUT_ERASER_TIP) != 0;
}

void PenTracker::applyAxis(int axis, float value) {
    switch (axis) {
        case SDL_PEN_AXIS_PRESSURE:
            state_.pressure = clamp01(value);
            if (state_.pressure > state_.maxPressure) state_.maxPressure = state_.pressure;
            break;
        case SDL_PEN_AXIS_XTILT:              state_.tiltX = value; break;
        case SDL_PEN_AXIS_YTILT:              state_.tiltY = value; break;
        case SDL_PEN_AXIS_DISTANCE:           state_.distance = value; break;
        case SDL_PEN_AXIS_ROTATION:           state_.rotation = value; break;
        case SDL_PEN_AXIS_TANGENTIAL_PRESSURE: state_.tangentialPressure = value; break;
        case SDL_PEN_AXIS_SLIDER:             state_.slider = value; break;
        default: break;
    }
}

void PenTracker::handleEvent(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_PEN_PROXIMITY_IN:
            state_.seen = true;
            state_.inProximity = true;
            state_.id = e.pproximity.which;
            state_.eraser = false;
            break;

        case SDL_EVENT_PEN_PROXIMITY_OUT:
            state_.inProximity = false;
            state_.down = false;
            state_.pressure = 0.0f;
            state_.buttons = 0;
            break;

        case SDL_EVENT_PEN_DOWN:
            state_.seen = true;
            state_.id = e.ptouch.which;
            state_.x = e.ptouch.x;
            state_.y = e.ptouch.y;
            state_.down = e.ptouch.down;
            state_.eraser = e.ptouch.eraser;
            state_.buttons = e.ptouch.pen_state;
            ++state_.downEvents;
            break;

        case SDL_EVENT_PEN_UP:
            state_.x = e.ptouch.x;
            state_.y = e.ptouch.y;
            state_.down = e.ptouch.down;
            state_.eraser = e.ptouch.eraser;
            state_.pressure = 0.0f;
            state_.buttons = e.ptouch.pen_state;
            break;

        case SDL_EVENT_PEN_MOTION:
            state_.seen = true;
            state_.id = e.pmotion.which;
            state_.x = e.pmotion.x;
            state_.y = e.pmotion.y;
            syncCommonFlags(e.pmotion.pen_state);
            ++state_.motionEvents;
            break;

        case SDL_EVENT_PEN_BUTTON_DOWN:
            state_.seen = true;
            state_.id = e.pbutton.which;
            state_.x = e.pbutton.x;
            state_.y = e.pbutton.y;
            syncCommonFlags(e.pbutton.pen_state);
            ++state_.buttonEvents;
            break;

        case SDL_EVENT_PEN_BUTTON_UP:
            state_.x = e.pbutton.x;
            state_.y = e.pbutton.y;
            syncCommonFlags(e.pbutton.pen_state);
            ++state_.buttonEvents;
            break;

        case SDL_EVENT_PEN_AXIS:
            state_.seen = true;
            state_.id = e.paxis.which;
            state_.x = e.paxis.x;
            state_.y = e.paxis.y;
            syncCommonFlags(e.paxis.pen_state);
            applyAxis(static_cast<int>(e.paxis.axis), e.paxis.value);
            ++state_.axisEvents;
            break;

        // Fallback с мишка, докато не е открита истинска писалка.
        case SDL_EVENT_MOUSE_MOTION:
            if (!state_.seen) {
                state_.x = e.motion.x;
                state_.y = e.motion.y;
                state_.down = (e.motion.state & SDL_BUTTON_LMASK) != 0;
                state_.pressure = state_.down ? 1.0f : 0.0f;
                if (state_.pressure > state_.maxPressure) state_.maxPressure = state_.pressure;
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (!state_.seen) {
                state_.x = e.button.x;
                state_.y = e.button.y;
                state_.down = e.button.down;
                state_.pressure = state_.down ? 1.0f : 0.0f;
                if (state_.pressure > state_.maxPressure) state_.maxPressure = state_.pressure;
            }
            break;

        default:
            break;
    }
}

}  // namespace kotopaint
