#pragma once
// Action-based input. Replaces the original's direct GetAsyncKeyState polling
// (FUN_0040c730 = "is down", FUN_0040c755 = "pressed since last poll") with
// remappable keyboard and SDL gamepad bindings.
#include "core/Config.h"

#include <SDL3/SDL.h>

#include <array>
#include <optional>
#include <vector>

namespace cosmic::input {

struct Captured {
    bool isKey = true;
    int code = 0;
};

class Input {
public:
    void Init(const Settings* settings);
    void Shutdown();

    void BeginFrame();
    void HandleEvent(const SDL_Event& e);
    void Update(double dtMs);

    bool Down(Action a) const { return down_[size_t(a)]; }
    bool Pressed(Action a) const { return pressed_[size_t(a)]; }
    // Pressed, or held long enough to trigger typematic repeat (menus, sector map).
    bool Repeated(Action a) const { return repeated_[size_t(a)]; }

    // Rebinding support: while capturing, the next key/button press is reported here
    // instead of driving actions.
    void BeginCapture() { capturing_ = true; captured_.reset(); }
    void CancelCapture() { capturing_ = false; captured_.reset(); }
    bool Capturing() const { return capturing_; }
    std::optional<Captured> TakeCaptured();

    bool AnyGamepad() const { return !pads_.empty(); }
    // Scripted input (--autoplay): forces an action down until released.
    void Inject(Action a, bool down) { injected_[size_t(a)] = down; }
    void ClearAll();

private:
    void OpenGamepad(SDL_JoystickID id);
    const Settings* settings_ = nullptr;
    std::vector<SDL_Gamepad*> pads_;
    static constexpr size_t N = size_t(Action::Count);
    std::array<bool, N> down_{}, prev_{}, pressed_{}, repeated_{}, injected_{};
    std::array<double, N> heldMs_{}, repeatAccum_{};
    bool capturing_ = false;
    std::optional<Captured> captured_;
    bool suppressUntilRelease_ = false;
};

} // namespace cosmic::input
