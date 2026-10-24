#include "ui/SettingsMenu.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cosmic::ui {

namespace {
constexpr int kVisibleRows = 18;
constexpr float kRowH = 20.f, kTop = 70.f;

template <typename T>
void Cycle(T& v, std::initializer_list<T> opts, int dir) {
    std::vector<T> o(opts);
    auto it = std::find(o.begin(), o.end(), v);
    int i = it == o.end() ? 0 : int(it - o.begin());
    i = (i + dir + int(o.size())) % int(o.size());
    v = o[size_t(i)];
}
std::string OnOff(bool b) { return b ? "On" : "Off"; }
std::string Pct(int v) { return std::to_string(v) + "%"; }
} // namespace

SettingsMenu::SettingsMenu(Settings& s, render::Renderer& r, input::Input& in, MenuHooks hooks)
    : s_(s), r_(r), in_(in), hooks_(std::move(hooks)) {}

void SettingsMenu::Open() {
    open_ = true;
    page_ = Page::Main;
    sel_ = 0;
    scroll_ = 0;
    status_.clear();
    RefreshModes();
}

void SettingsMenu::Close() {
    if (in_.Capturing()) in_.CancelCapture();
    captureAction_ = -1;
    open_ = false;
    hooks_.save();
}

void SettingsMenu::RefreshModes() {
    modes_.clear();
    modes_.push_back({0, 0}); // desktop resolution
    int n = 0;
    SDL_DisplayID d = SDL_GetDisplayForWindow(r_.Window());
    if (SDL_DisplayMode** list = SDL_GetFullscreenDisplayModes(d, &n)) {
        for (int i = 0; i < n; ++i) {
            std::pair<int, int> m{list[i]->w, list[i]->h};
            if (std::find(modes_.begin(), modes_.end(), m) == modes_.end()) modes_.push_back(m);
        }
        SDL_free(list);
    }
}

void SettingsMenu::Go(Page p) {
    page_ = p;
    sel_ = 0;
    scroll_ = 0;
    status_.clear();
}

void SettingsMenu::Back() {
    if (page_ == Page::Main) Close();
    else {
        hooks_.save();
        Go(Page::Main);
    }
}

std::string SettingsMenu::BindingText(Action a, bool keys) const {
    std::string out;
    const auto& list = keys ? s_.bindings.keys[size_t(a)] : s_.bindings.buttons[size_t(a)];
    for (int code : list) {
        if (!out.empty()) out += ", ";
        out += keys ? SDL_GetScancodeName(SDL_Scancode(code)) : SDL_GetGamepadStringForButton(SDL_GamepadButton(code));
    }
    return out.empty() ? "-" : out;
}

std::vector<SettingsMenu::Item> SettingsMenu::Build() {
    std::vector<Item> items;
    auto button = [&](std::string label, std::function<void()> act) { items.push_back({std::move(label), {}, {}, std::move(act)}); };
    auto option = [&](std::string label, std::function<std::string()> val, std::function<void(int)> change) {
        auto ch = change;
        items.push_back({std::move(label), std::move(val), change, [ch] { ch(1); }});
    };
    auto header = [&](std::string label) { items.push_back({std::move(label), {}, {}, {}, true}); };

    switch (page_) {
    case Page::Main:
        button("Resume", [this] { Close(); });
        button("Display", [this] { Go(Page::Display); });
        button("Performance", [this] { Go(Page::Performance); });
        button("Audio", [this] { Go(Page::Audio); });
        button("Controls", [this] { Go(Page::Controls); });
        button("Gameplay", [this] { Go(Page::Gameplay); });
        if (hooks_.inGameplay()) button("Quit to title", [this] { Close(); hooks_.quitToTitle(); });
        button("Exit game", [this] { Close(); hooks_.quitGame(); });
        break;

    case Page::Display: {
        option("Window mode", [this] {
            return s_.displayMode == DisplayMode::Windowed ? "Windowed" : s_.displayMode == DisplayMode::Borderless ? "Borderless fullscreen" : "Exclusive fullscreen";
        }, [this](int d) { Cycle(s_.displayMode, {DisplayMode::Windowed, DisplayMode::Borderless, DisplayMode::Exclusive}, d); hooks_.applyDisplay(); });
        option("Window size", [this] { return std::to_string(s_.windowWidth) + " x " + std::to_string(s_.windowHeight); },
               [this](int d) {
                   std::pair<int, int> cur{s_.windowWidth, s_.windowHeight};
                   Cycle(cur, {std::pair{640, 480}, std::pair{960, 720}, std::pair{1280, 960}, std::pair{1600, 1200}, std::pair{1920, 1440}, std::pair{1280, 720}, std::pair{1920, 1080}}, d);
                   s_.windowWidth = cur.first;
                   s_.windowHeight = cur.second;
                   if (s_.displayMode == DisplayMode::Windowed) hooks_.applyDisplay();
               });
        option("Fullscreen resolution", [this] {
            return s_.exclusiveWidth ? std::to_string(s_.exclusiveWidth) + " x " + std::to_string(s_.exclusiveHeight) : std::string("Desktop");
        }, [this](int d) {
            std::pair<int, int> cur{s_.exclusiveWidth, s_.exclusiveHeight};
            auto it = std::find(modes_.begin(), modes_.end(), cur);
            int i = it == modes_.end() ? 0 : int(it - modes_.begin());
            i = (i + d + int(modes_.size())) % int(modes_.size());
            s_.exclusiveWidth = modes_[size_t(i)].first;
            s_.exclusiveHeight = modes_[size_t(i)].second;
            if (s_.displayMode == DisplayMode::Exclusive) hooks_.applyDisplay();
        });
        option("Scaling", [this] {
            return s_.scaleMode == ScaleMode::Fit ? "Fit (keep 4:3)" : s_.scaleMode == ScaleMode::Integer ? "Integer (pixel perfect)" : "Stretch";
        }, [this](int d) { Cycle(s_.scaleMode, {ScaleMode::Fit, ScaleMode::Integer, ScaleMode::Stretch}, d); hooks_.applyDisplay(); });
        option("Filtering", [this] { return s_.linearFilter ? std::string("Smooth") : std::string("Sharp"); },
               [this](int) { s_.linearFilter = !s_.linearFilter; hooks_.applyDisplay(); });
        option("Internal resolution", [this] { return std::to_string(640 * s_.internalScale) + " x " + std::to_string(480 * s_.internalScale); },
               [this](int d) { s_.internalScale = std::clamp(s_.internalScale + d, 1, 4); hooks_.applyDisplay(); });
        option("VSync", [this] { return OnOff(s_.vsync); }, [this](int) { s_.vsync = !s_.vsync; hooks_.applyDisplay(); });
        button("Back", [this] { Back(); });
        break;
    }

    case Page::Performance:
        option("Frame rate limit", [this] {
            if (s_.vsync) return std::string("VSync");
            return s_.fpsLimit ? std::to_string(s_.fpsLimit) + " fps" : std::string("Uncapped");
        }, [this](int d) { Cycle(s_.fpsLimit, {0, 30, 60, 75, 90, 120, 144, 165, 240, 360}, d); });
        option("Precise frame pacing", [this] { return OnOff(s_.preciseFramePacing); }, [this](int) { s_.preciseFramePacing = !s_.preciseFramePacing; });
        option("Physics sub-step", [this] { return std::to_string(s_.maxSimStepMs) + " ms max"; },
               [this](int d) { s_.maxSimStepMs = std::clamp(s_.maxSimStepMs + d, 1, 33); });
        option("Show FPS", [this] { return OnOff(s_.showFps); }, [this](int) { s_.showFps = !s_.showFps; });
        button("Back", [this] { Back(); });
        break;

    case Page::Audio:
        option("Master volume", [this] { return Pct(s_.masterVolume); }, [this](int d) { s_.masterVolume = std::clamp(s_.masterVolume + d * 5, 0, 100); hooks_.applyAudio(); });
        option("Music volume", [this] { return Pct(s_.musicVolume); }, [this](int d) { s_.musicVolume = std::clamp(s_.musicVolume + d * 5, 0, 100); hooks_.applyAudio(); });
        option("Effects volume", [this] { return Pct(s_.sfxVolume); }, [this](int d) { s_.sfxVolume = std::clamp(s_.sfxVolume + d * 5, 0, 100); hooks_.applyAudio(); });
        option("Mute in background", [this] { return OnOff(s_.muteWhenUnfocused); }, [this](int) { s_.muteWhenUnfocused = !s_.muteWhenUnfocused; });
        button("Back", [this] { Back(); });
        break;

    case Page::Controls:
        header("Keyboard  (Enter: rebind, Delete: clear)");
        for (int a = 0; a < int(Action::Count); ++a) {
            items.push_back({ActionLabel(Action(a)), [this, a] { return captureAction_ == a && captureKeys_ ? std::string("press a key...") : BindingText(Action(a), true); },
                             {}, [this, a] { captureAction_ = a; captureKeys_ = true; in_.BeginCapture(); }});
        }
        header("Gamepad");
        for (int a = 0; a < int(Action::Count); ++a) {
            if (Action(a) == Action::ToggleFullscreen) continue;
            items.push_back({ActionLabel(Action(a)), [this, a] { return captureAction_ == a && !captureKeys_ ? std::string("press a button...") : BindingText(Action(a), false); },
                             {}, [this, a] { captureAction_ = a; captureKeys_ = false; in_.BeginCapture(); }});
        }
        option("Stick dead zone", [this] { return Pct(int(s_.stickDeadzone * 100 + 0.5f)); },
               [this](int d) { s_.stickDeadzone = std::clamp(s_.stickDeadzone + d * 0.05f, 0.05f, 0.9f); });
        option("Auto-fire (not original)",[this] { return OnOff(s_.autoFire); }, [this](int) { s_.autoFire = !s_.autoFire; });
        button("Reset to defaults", [this] { s_.bindings = Bindings::Defaults(); status_ = "Controls reset."; });
        button("Back", [this] { Back(); });
        break;

    case Page::Gameplay:
        option("Fix original bugs", [this] { return OnOff(s_.fixOriginalBugs); }, [this](int) { s_.fixOriginalBugs = !s_.fixOriginalBugs; });
        option("Skip intro movie", [this] { return OnOff(s_.skipIntro); }, [this](int) { s_.skipIntro = !s_.skipIntro; });
        button("Back", [this] { Back(); });
        break;
    }
    return items;
}

void SettingsMenu::Update() {
    if (!open_) return;
    auto items = Build();

    if (captureAction_ >= 0) {
        if (auto c = in_.TakeCaptured()) {
            if (c->isKey && c->code == SDL_SCANCODE_ESCAPE) {
                status_ = "Cancelled.";
            } else if (c->isKey == captureKeys_) {
                auto& list = captureKeys_ ? s_.bindings.keys[size_t(captureAction_)] : s_.bindings.buttons[size_t(captureAction_)];
                list = {c->code};
                status_ = "Bound.";
            } else {
                status_ = captureKeys_ ? "That was a gamepad button - press a key." : "That was a key - press a gamepad button.";
            }
            captureAction_ = -1;
        }
        return;
    }

    const int n = int(items.size());
    auto selectable = [&](int i) { return i >= 0 && i < n && !items[size_t(i)].header; };
    if (!selectable(sel_)) {
        sel_ = 0;
        while (sel_ < n && !selectable(sel_)) ++sel_;
    }
    if (in_.Repeated(Action::Up)) do { sel_ = (sel_ - 1 + n) % n; } while (!selectable(sel_));
    if (in_.Repeated(Action::Down)) do { sel_ = (sel_ + 1) % n; } while (!selectable(sel_));
    Item& it = items[size_t(sel_)];
    if (it.change && in_.Repeated(Action::Left)) it.change(-1);
    if (it.change && in_.Repeated(Action::Right)) it.change(1);
    if (in_.Pressed(Action::Confirm) && it.activate) it.activate();
    else if (in_.Pressed(Action::Back) || in_.Pressed(Action::Menu)) Back();

    if (page_ == Page::Controls) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        static bool wasDel = false;
        bool del = keys[SDL_SCANCODE_DELETE] || keys[SDL_SCANCODE_BACKSPACE];
        if (del && !wasDel) {
            // Map the selected row back to its action/device.
            int row = 0;
            for (int i = 0; i < n; ++i) {
                if (items[size_t(i)].header) continue;
                if (i == sel_) break;
                ++row;
            }
            const int nk = int(Action::Count), np = int(Action::Count) - 1;
            if (row < nk) s_.bindings.keys[size_t(row)].clear();
            else if (row < nk + np) {
                int a = row - nk;
                if (a >= int(Action::ToggleFullscreen)) ++a;
                s_.bindings.buttons[size_t(a)].clear();
            }
        }
        wasDel = del;
    }

    if (sel_ < scroll_) scroll_ = sel_;
    if (sel_ >= scroll_ + kVisibleRows) scroll_ = sel_ - kVisibleRows + 1;
}

void SettingsMenu::Render() {
    if (!open_) return;
    r_.FillRect(0, 0, 640, 480, {0, 0, 0, 200});
    r_.FillRect(40, 20, 560, 440, {12, 24, 16, 235});
    r_.DrawRect(40, 20, 560, 440, {200, 180, 40, 255});
    static const char* titles[] = {"PAUSED", "DISPLAY", "PERFORMANCE", "AUDIO", "CONTROLS", "GAMEPLAY"};
    const char* title = titles[int(page_)];
    r_.Text(320.f - float(std::strlen(title)) * 12.f, 34, title, 3.f, {240, 210, 60, 255});

    auto items = Build();
    for (int i = scroll_; i < int(items.size()) && i < scroll_ + kVisibleRows; ++i) {
        const auto& it = items[size_t(i)];
        const float y = kTop + float(i - scroll_) * kRowH;
        if (it.header) {
            r_.Text(60, y + 4, it.label, 1.f, {120, 200, 120, 255});
            continue;
        }
        const bool selected = i == sel_;
        if (selected) r_.FillRect(52, y - 2, 536, kRowH - 2, {60, 90, 40, 220});
        SDL_Color c = selected ? SDL_Color{255, 240, 120, 255} : SDL_Color{220, 220, 220, 255};
        r_.Text(64, y, it.label, 2.f, c);
        if (it.value) {
            std::string v = it.value();
            if (it.change) v = "< " + v + " >";
            // Use the large font only when label and value both fit on the row.
            const float labelEnd = 64.f + float(it.label.size()) * 16.f + 12.f;
            const float scale = 576.f - float(v.size()) * 16.f >= labelEnd ? 2.f : 1.f;
            r_.Text(576.f - float(v.size()) * 8.f * scale, y + (scale < 2.f ? 4.f : 0.f), v, scale, c);
        }
    }
    std::string help = status_.empty() ? "Up/Down: select   Left/Right: change   Enter: confirm   Esc: back" : status_;
    r_.Text(320.f - float(help.size()) * 4.f, 440, help, 1.f, {170, 170, 170, 255});
}

} // namespace cosmic::ui
