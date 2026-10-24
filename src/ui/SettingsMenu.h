#pragma once
// In-game pause / settings overlay. Everything here is new: the 2000 release
// had no options at all (fixed 640x480 exclusive mode, no volume control,
// hard-wired arrow keys + Ctrl).
#include "audio/Mixer.h"
#include "core/Config.h"
#include "input/Input.h"
#include "render/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace cosmic::ui {

struct MenuHooks {
    std::function<void()> applyDisplay;   // window mode / scaling / vsync changed
    std::function<void()> applyAudio;     // volumes changed
    std::function<void()> save;           // persist settings
    std::function<void()> quitToTitle;
    std::function<void()> quitGame;
    std::function<bool()> inGameplay;     // show "quit to title"
};

class SettingsMenu {
public:
    SettingsMenu(Settings& s, render::Renderer& r, input::Input& in, MenuHooks hooks);

    void Open();
    void Close();
    bool IsOpen() const { return open_; }
    void Update();
    void Render();

private:
    enum class Page { Main, Display, Performance, Audio, Controls, Gameplay };
    struct Item {
        std::string label;
        std::function<std::string()> value;  // empty -> plain button
        std::function<void(int)> change;     // left/right
        std::function<void()> activate;      // confirm
        bool header = false;
    };

    std::vector<Item> Build();
    void Go(Page p);
    void Back();
    std::string BindingText(Action a, bool keys) const;
    void RefreshModes();

    Settings& s_;
    render::Renderer& r_;
    input::Input& in_;
    MenuHooks hooks_;
    bool open_ = false;
    Page page_ = Page::Main;
    int sel_ = 0;
    int scroll_ = 0;
    // controls page capture state
    int captureAction_ = -1;
    bool captureKeys_ = true;
    std::vector<std::pair<int, int>> modes_; // exclusive resolutions
    std::string status_;
};

} // namespace cosmic::ui
