#pragma once
// Persistent user settings (cosmic.ini in the per-user preference directory).
// The original game had no options at all; everything here is new.
#include <array>
#include <map>
#include <string>
#include <vector>

namespace cosmic {

enum class DisplayMode { Windowed, Borderless, Exclusive };
enum class ScaleMode { Fit, Integer, Stretch };

enum class Action : int {
    Up, Down, Left, Right, Fire, Confirm, Back, Menu, ToggleFullscreen,
    Count
};
const char* ActionName(Action a);
const char* ActionLabel(Action a);

struct Bindings {
    // SDL_Scancode values and SDL_GamepadButton values (stored as ints to keep SDL out of this header).
    std::array<std::vector<int>, size_t(Action::Count)> keys;
    std::array<std::vector<int>, size_t(Action::Count)> buttons;
    static Bindings Defaults();
};

struct Settings {
    // [display]
    DisplayMode displayMode = DisplayMode::Windowed;
    int windowWidth = 1280, windowHeight = 960;
    int exclusiveWidth = 0, exclusiveHeight = 0, exclusiveRefresh = 0; // 0 = desktop mode
    ScaleMode scaleMode = ScaleMode::Fit;
    int internalScale = 1;     // canvas supersampling for high-res texture packs (1..4)
    bool linearFilter = false;
    bool vsync = true;
    // [performance]
    int fpsLimit = 0;          // 0 = uncapped (ignored while vsync is on)
    bool preciseFramePacing = true; // sleep + spin for accurate caps
    int maxSimStepMs = 8;      // sub-step size cap for the delta-time simulation
    bool showFps = false;
    // [audio]
    int masterVolume = 100, musicVolume = 80, sfxVolume = 100; // 0..100
    bool muteWhenUnfocused = true;
    // [input]
    Bindings bindings = Bindings::Defaults();
    float stickDeadzone = 0.35f;
    bool autoFire = false;     // original: one volley per key press
    // [gameplay]
    bool fixOriginalBugs = true;
    bool skipIntro = false;
    // [data]
    std::string dataDir;
};

class Config {
public:
    static Settings Load(const std::string& path);
    static bool Save(const std::string& path, const Settings& s);
};

} // namespace cosmic
