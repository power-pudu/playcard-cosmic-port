#pragma once
// Engine core: owns the platform subsystems and runs the main loop.
//
// The original WinMain (FUN_0040FA4D) created a fullscreen popup window, set a
// 640x480 DirectDraw mode, then spun PeekMessage + one game tick per frame with
// no frame limiter. Time was measured with timeGetTime() at 1 ms resolution and
// every state machine step consumed one wall-clock delta. Here the delta is
// measured with a nanosecond clock, split into bounded sub-steps, and the
// frame rate is decoupled from the simulation.
#include "assets/AssetManager.h"
#include "audio/Mixer.h"
#include "core/Config.h"
#include "core/Paths.h"
#include "input/Input.h"
#include "render/Renderer.h"

#include <memory>
#include <string>
#include <vector>

namespace cosmic {
namespace game { class Game; }
namespace ui { class SettingsMenu; }

class Engine {
public:
    Engine();
    ~Engine();
    int Run(int argc, char** argv);

private:
    bool Init(int argc, char** argv);
    void Shutdown();
    void Frame();
    void ApplyAudio();
    void SaveSettings();
    void Pace(uint64_t frameStartNs);
    void LoadAutoplay(const std::string& path);
    void RunAutoplay();

    // --autoplay <file>: timed scripted input for automated testing / attract demos.
    struct ScriptCmd { double atMs; std::string cmd, arg; double holdMs; };
    std::vector<ScriptCmd> script_;
    size_t scriptPos_ = 0;
    std::vector<std::pair<double, Action>> releases_;
    std::string pendingShot_;
    std::string prefDir_;
    std::string warp_;
    uint64_t startNs_ = 0;

    Settings settings_;
    Paths paths_;
    std::string configPath_;
    render::Renderer renderer_;
    audio::Mixer mixer_;
    input::Input input_;
    assets::AssetManager assets_;
    std::unique_ptr<game::Game> game_;
    std::unique_ptr<ui::SettingsMenu> menu_;

    bool running_ = true;
    bool focused_ = true;
    bool minimized_ = false;
    uint64_t lastNs_ = 0;
    // FPS counter
    int fpsFrames_ = 0;
    uint64_t fpsStartNs_ = 0;
    double fps_ = 0;
};

} // namespace cosmic
