#include "core/Config.h"

#include "core/Log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace cosmic {

namespace {
struct ActionInfo { const char* key; const char* label; };
constexpr ActionInfo kActions[] = {
    {"up", "Move up"}, {"down", "Move down"}, {"left", "Move left"}, {"right", "Move right"},
    {"fire", "Fire"}, {"confirm", "Confirm"}, {"back", "Back / pause"}, {"menu", "Settings menu"},
    {"fullscreen", "Toggle fullscreen"},
};
static_assert(std::size(kActions) == size_t(Action::Count));

std::string Trim(std::string s) {
    auto ws = [](unsigned char c) { return std::isspace(c); };
    s.erase(s.begin(), std::find_if_not(s.begin(), s.end(), ws));
    s.erase(std::find_if_not(s.rbegin(), s.rend(), ws).base(), s.end());
    return s;
}
bool ParseBool(const std::string& v) { return v == "1" || v == "true" || v == "yes" || v == "on"; }
int ParseInt(const std::string& v, int def) {
    try { return std::stoi(v); } catch (...) { return def; }
}
std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string part;
    while (std::getline(ss, part, sep)) if (!Trim(part).empty()) out.push_back(Trim(part));
    return out;
}
} // namespace

const char* ActionName(Action a) { return kActions[size_t(a)].key; }
const char* ActionLabel(Action a) { return kActions[size_t(a)].label; }

Bindings Bindings::Defaults() {
    Bindings b;
    auto K = [&](Action a, std::initializer_list<int> v) { b.keys[size_t(a)] = v; };
    auto B = [&](Action a, std::initializer_list<int> v) { b.buttons[size_t(a)] = v; };
    // Original layout: arrows + Ctrl to fire, Enter to confirm, Esc to quit to title.
    K(Action::Up, {SDL_SCANCODE_UP, SDL_SCANCODE_W});
    K(Action::Down, {SDL_SCANCODE_DOWN, SDL_SCANCODE_S});
    K(Action::Left, {SDL_SCANCODE_LEFT, SDL_SCANCODE_A});
    K(Action::Right, {SDL_SCANCODE_RIGHT, SDL_SCANCODE_D});
    K(Action::Fire, {SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL, SDL_SCANCODE_SPACE});
    K(Action::Confirm, {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER});
    K(Action::Back, {SDL_SCANCODE_ESCAPE});
    K(Action::Menu, {SDL_SCANCODE_F1, SDL_SCANCODE_TAB});
    K(Action::ToggleFullscreen, {SDL_SCANCODE_F11});
    B(Action::Up, {SDL_GAMEPAD_BUTTON_DPAD_UP});
    B(Action::Down, {SDL_GAMEPAD_BUTTON_DPAD_DOWN});
    B(Action::Left, {SDL_GAMEPAD_BUTTON_DPAD_LEFT});
    B(Action::Right, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT});
    B(Action::Fire, {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER});
    B(Action::Confirm, {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_START});
    B(Action::Back, {SDL_GAMEPAD_BUTTON_EAST});
    B(Action::Menu, {SDL_GAMEPAD_BUTTON_BACK});
    return b;
}

Settings Config::Load(const std::string& path) {
    Settings s;
    std::ifstream f(path);
    if (!f) {
        LOG_INFO("no config at %s, using defaults", path.c_str());
        return s;
    }
    std::string line, section;
    int version = 1;
    while (std::getline(f, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') { section = line.substr(1, line.size() - 2); continue; }
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = Trim(line.substr(0, eq)), v = Trim(line.substr(eq + 1));
        if (section == "display") {
            if (k == "mode") s.displayMode = v == "borderless" ? DisplayMode::Borderless : v == "exclusive" ? DisplayMode::Exclusive : DisplayMode::Windowed;
            else if (k == "window_width") s.windowWidth = std::max(320, ParseInt(v, s.windowWidth));
            else if (k == "window_height") s.windowHeight = std::max(240, ParseInt(v, s.windowHeight));
            else if (k == "exclusive_width") s.exclusiveWidth = ParseInt(v, 0);
            else if (k == "exclusive_height") s.exclusiveHeight = ParseInt(v, 0);
            else if (k == "exclusive_refresh") s.exclusiveRefresh = ParseInt(v, 0);
            else if (k == "scaling") s.scaleMode = v == "integer" ? ScaleMode::Integer : v == "stretch" ? ScaleMode::Stretch : ScaleMode::Fit;
            else if (k == "internal_scale") s.internalScale = std::clamp(ParseInt(v, 1), 1, 4);
            else if (k == "linear_filter") s.linearFilter = ParseBool(v);
            else if (k == "vsync") s.vsync = ParseBool(v);
        } else if (section == "performance") {
            if (k == "fps_limit") s.fpsLimit = std::clamp(ParseInt(v, 0), 0, 1000);
            else if (k == "precise_pacing") s.preciseFramePacing = ParseBool(v);
            else if (k == "max_sim_step_ms") s.maxSimStepMs = std::clamp(ParseInt(v, 8), 1, 50);
            else if (k == "show_fps") s.showFps = ParseBool(v);
        } else if (section == "audio") {
            if (k == "master") s.masterVolume = std::clamp(ParseInt(v, 100), 0, 100);
            else if (k == "music") s.musicVolume = std::clamp(ParseInt(v, 80), 0, 100);
            else if (k == "sfx") s.sfxVolume = std::clamp(ParseInt(v, 100), 0, 100);
            else if (k == "mute_when_unfocused") s.muteWhenUnfocused = ParseBool(v);
        } else if (section == "input") {
            if (k == "stick_deadzone") s.stickDeadzone = std::clamp(float(ParseInt(v, 35)) / 100.f, 0.05f, 0.9f);
            else if (k == "auto_fire") s.autoFire = ParseBool(v);
            for (size_t a = 0; a < size_t(Action::Count); ++a) {
                std::string name = kActions[a].key;
                auto parse = [&](std::vector<int>& dst, bool isKey) {
                    dst.clear();
                    for (auto& tok : Split(v, ',')) {
                        int code = isKey ? int(SDL_GetScancodeFromName(tok.c_str()))
                                         : int(SDL_GetGamepadButtonFromString(tok.c_str()));
                        if (code > 0 || (!isKey && code == 0)) dst.push_back(code);
                    }
                };
                if (k == "key_" + name) parse(s.bindings.keys[a], true);
                else if (k == "pad_" + name) parse(s.bindings.buttons[a], false);
            }
        } else if (section == "meta") {
            if (k == "version") version = ParseInt(v, 1);
        } else if (section == "gameplay") {
            if (k == "fix_original_bugs") s.fixOriginalBugs = ParseBool(v);
            else if (k == "skip_intro") s.skipIntro = ParseBool(v);
        } else if (section == "data") {
            if (k == "dir") s.dataDir = v;
        }
    }
    // v1 files were written when hold-to-fire was the (wrong) default.
    if (version < 2) s.autoFire = false;
    return s;
}

bool Config::Save(const std::string& path, const Settings& s) {
    std::ofstream f(path);
    if (!f) return false;
    auto b = [](bool v) { return v ? "true" : "false"; };
    f << "; Cosmic port settings. Edit in-game (F1) or by hand.\n\n[meta]\nversion = 2\n\n[display]\n";
    f << "mode = " << (s.displayMode == DisplayMode::Borderless ? "borderless" : s.displayMode == DisplayMode::Exclusive ? "exclusive" : "windowed") << "\n";
    f << "window_width = " << s.windowWidth << "\nwindow_height = " << s.windowHeight << "\n";
    f << "exclusive_width = " << s.exclusiveWidth << "\nexclusive_height = " << s.exclusiveHeight << "\nexclusive_refresh = " << s.exclusiveRefresh << "\n";
    f << "scaling = " << (s.scaleMode == ScaleMode::Integer ? "integer" : s.scaleMode == ScaleMode::Stretch ? "stretch" : "fit") << "\n";
    f << "internal_scale = " << s.internalScale << "\n";
    f << "linear_filter = " << b(s.linearFilter) << "\nvsync = " << b(s.vsync) << "\n\n[performance]\n";
    f << "fps_limit = " << s.fpsLimit << "\nprecise_pacing = " << b(s.preciseFramePacing) << "\nmax_sim_step_ms = " << s.maxSimStepMs << "\nshow_fps = " << b(s.showFps) << "\n\n[audio]\n";
    f << "master = " << s.masterVolume << "\nmusic = " << s.musicVolume << "\nsfx = " << s.sfxVolume << "\nmute_when_unfocused = " << b(s.muteWhenUnfocused) << "\n\n[input]\n";
    f << "stick_deadzone = " << int(s.stickDeadzone * 100 + 0.5f) << "\nauto_fire = " << b(s.autoFire) << "\n";
    for (size_t a = 0; a < size_t(Action::Count); ++a) {
        f << "key_" << kActions[a].key << " = ";
        for (size_t i = 0; i < s.bindings.keys[a].size(); ++i)
            f << (i ? ", " : "") << SDL_GetScancodeName(SDL_Scancode(s.bindings.keys[a][i]));
        f << "\npad_" << kActions[a].key << " = ";
        for (size_t i = 0; i < s.bindings.buttons[a].size(); ++i)
            f << (i ? ", " : "") << SDL_GetGamepadStringForButton(SDL_GamepadButton(s.bindings.buttons[a][i]));
        f << "\n";
    }
    f << "\n[gameplay]\nfix_original_bugs = " << b(s.fixOriginalBugs) << "\nskip_intro = " << b(s.skipIntro) << "\n\n[data]\ndir = " << s.dataDir << "\n";
    return bool(f);
}

} // namespace cosmic
