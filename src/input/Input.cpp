#include "input/Input.h"

#include "core/Log.h"

#include <cmath>

namespace cosmic::input {

namespace {
constexpr double kRepeatDelayMs = 350.0;
constexpr double kRepeatRateMs = 90.0;
} // namespace

void Input::Init(const Settings* settings) {
    settings_ = settings;
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        for (int i = 0; i < count; ++i) OpenGamepad(ids[i]);
        SDL_free(ids);
    }
}

void Input::Shutdown() {
    for (auto* p : pads_) SDL_CloseGamepad(p);
    pads_.clear();
}

void Input::OpenGamepad(SDL_JoystickID id) {
    if (SDL_Gamepad* p = SDL_OpenGamepad(id)) {
        pads_.push_back(p);
        LOG_INFO("gamepad connected: %s", SDL_GetGamepadName(p));
    }
}

void Input::BeginFrame() {
    pressed_.fill(false);
    repeated_.fill(false);
}

void Input::HandleEvent(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_GAMEPAD_ADDED: OpenGamepad(e.gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (auto it = pads_.begin(); it != pads_.end(); ++it) {
            if (SDL_GetGamepadID(*it) == e.gdevice.which) {
                SDL_CloseGamepad(*it);
                pads_.erase(it);
                break;
            }
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        if (capturing_ && !e.key.repeat) { captured_ = Captured{true, int(e.key.scancode)}; capturing_ = false; suppressUntilRelease_ = true; }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (capturing_) { captured_ = Captured{false, int(e.gbutton.button)}; capturing_ = false; suppressUntilRelease_ = true; }
        break;
    default: break;
    }
}

std::optional<Captured> Input::TakeCaptured() {
    auto c = captured_;
    captured_.reset();
    return c;
}

void Input::ClearAll() {
    down_.fill(false);
    prev_.fill(false);
    heldMs_.fill(0);
    suppressUntilRelease_ = true;
}

void Input::Update(double dtMs) {
    const auto& b = settings_->bindings;
    const bool* keys = SDL_GetKeyboardState(nullptr);
    std::array<bool, N> now{};
    for (size_t a = 0; a < N; ++a) {
        for (int sc : b.keys[a]) if (sc > 0 && sc < SDL_SCANCODE_COUNT && keys[sc]) now[a] = true;
        for (auto* p : pads_)
            for (int btn : b.buttons[a]) if (btn >= 0 && SDL_GetGamepadButton(p, SDL_GamepadButton(btn))) now[a] = true;
    }
    // Left stick drives the four movement actions.
    const float dz = settings_->stickDeadzone;
    for (auto* p : pads_) {
        float x = SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTX) / 32767.f;
        float y = SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTY) / 32767.f;
        // The original only supports exclusive 4-way movement, so pick the dominant axis.
        if (std::fabs(x) > dz || std::fabs(y) > dz) {
            if (std::fabs(x) >= std::fabs(y)) now[size_t(x < 0 ? Action::Left : Action::Right)] = true;
            else now[size_t(y < 0 ? Action::Up : Action::Down)] = true;
        }
        if (SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000) now[size_t(Action::Fire)] = true;
    }
    for (size_t a = 0; a < N; ++a) now[a] = now[a] || injected_[a];
    if (capturing_) now.fill(false);
    if (suppressUntilRelease_) {
        bool any = false;
        for (bool v : now) any |= v;
        if (any) now.fill(false);
        else suppressUntilRelease_ = false;
    }
    for (size_t a = 0; a < N; ++a) {
        prev_[a] = down_[a];
        down_[a] = now[a];
        pressed_[a] = down_[a] && !prev_[a];
        repeated_[a] = pressed_[a];
        if (down_[a]) {
            heldMs_[a] += dtMs;
            if (heldMs_[a] > kRepeatDelayMs) {
                repeatAccum_[a] += dtMs;
                if (repeatAccum_[a] >= kRepeatRateMs) { repeatAccum_[a] = 0; repeated_[a] = true; }
            }
        } else {
            heldMs_[a] = 0;
            repeatAccum_[a] = 0;
        }
    }
}

} // namespace cosmic::input
