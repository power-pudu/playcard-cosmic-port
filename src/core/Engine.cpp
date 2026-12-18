#include "core/Engine.h"

#include "core/Log.h"
#include "game/Game.h"
#include "ui/SettingsMenu.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace cosmic {

namespace {
// Window and taskbar icon: the map ship (RT_BITMAP 127, first of its 30 frames),
// decoded from the player's own COSMIC.EXE and padded to a square. The game
// files are never shipped, so the program file itself carries no icon.
void SetWindowIconFromGame(SDL_Window* window, const assets::PeResources& pe) {
    constexpr int kShipId = 127;
    auto res = pe.Find(assets::ResType::Numeric(assets::RT_BITMAP), kShipId);
    std::optional<assets::Image> ship = res ? assets::DecodeDib(*res) : std::nullopt;
    if (!window || !ship) return;
    assets::ApplyOriginalColorKey(*ship, kShipId);
    const int side = std::max(ship->width, ship->height);
    std::vector<uint32_t> px(size_t(side) * side, 0);
    const int ox = (side - ship->width) / 2, oy = (side - ship->height) / 2;
    for (int y = 0; y < ship->height; ++y)
        std::copy_n(&ship->rgba[size_t(y) * ship->width], ship->width, &px[size_t(y + oy) * side + ox]);
    if (SDL_Surface* s = SDL_CreateSurfaceFrom(side, side, SDL_PIXELFORMAT_ABGR8888, px.data(), side * 4)) {
        if (!SDL_SetWindowIcon(window, s)) LOG_WARN("SDL_SetWindowIcon: %s", SDL_GetError());
        SDL_DestroySurface(s);
    }
}
} // namespace

Engine::Engine() = default;
Engine::~Engine() = default;

int Engine::Run(int argc, char** argv) {
    if (!Init(argc, argv)) {
        Shutdown();
        return 1;
    }
    lastNs_ = SDL_GetTicksNS();
    fpsStartNs_ = startNs_ = lastNs_;
    while (running_) Frame();
    SaveSettings();
    Shutdown();
    return 0;
}

bool Engine::Init(int argc, char** argv) {
    SDL_SetAppMetadata("Cosmic", "1.0.1", "org.cosmicport.cosmic");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    const std::string prefDir = Paths::UserDir();
    LogInit((prefDir + "cosmic.log").c_str());
    prefDir_ = prefDir;
    configPath_ = prefDir + "cosmic.ini";

    // Command line: --game <disc image or folder> (--data <folder> is the older name),
    // --config <file>, --windowed, --fullscreen, --skip-intro
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--config" && i + 1 < argc) configPath_ = argv[++i];
    }
    settings_ = Config::Load(configPath_);
    std::string game = settings_.dataDir; // --game overrides it for this run only, unsaved
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if ((a == "--game" || a == "--data") && i + 1 < argc) game = argv[++i];
        else if (a.rfind("--game=", 0) == 0) game = a.substr(7);
        else if (!a.empty() && a[0] != '-' && i == argc - 1 && std::filesystem::exists(a)) game = a; // dropped onto the .exe
        else if (a == "--windowed") settings_.displayMode = DisplayMode::Windowed;
        else if (a == "--fullscreen") settings_.displayMode = DisplayMode::Borderless;
        else if (a == "--skip-intro") settings_.skipIntro = true;
        else if (a == "--autoplay" && i + 1 < argc) LoadAutoplay(argv[++i]);
        else if (a == "--warp" && i + 1 < argc) warp_ = argv[++i];
    }

    paths_ = Paths::Discover(game);
    if (paths_.gameIso.empty() && paths_.gameExe.empty()) {
        const char* msg =
            "Could not find COSMIC.EXE.\n\n"
            "Start the game with --game <disc image or folder>, or copy cosmic.exe (and intro.avi) "
            "from the original CD into a folder named 'data' next to this program, or set COSMIC_DATA.";
        LOG_ERROR("%s", msg);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Cosmic", msg, nullptr);
        return false;
    }
    LOG_INFO("data: %s", paths_.Describe().c_str());

    std::vector<uint8_t> exe, intro;
    std::string err;
    if (!paths_.LoadGameFiles(exe, intro, &err)) {
        std::string msg = "Failed to read " + paths_.Describe() + ": " + err;
        LOG_ERROR("%s", msg.c_str());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Cosmic", msg.c_str(), nullptr);
        return false;
    }
    if (!renderer_.Init(settings_, "Cosmic")) return false;
    if (!assets_.Open(std::move(exe), paths_.overrideDir, &renderer_, &err)) {
        std::string msg = "Failed to read " + paths_.Describe() + ": " + err;
        LOG_ERROR("%s", msg.c_str());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Cosmic", msg.c_str(), renderer_.Window());
        return false;
    }
    SetWindowIconFromGame(renderer_.Window(), assets_.Pe());
    mixer_.Init();
    ApplyAudio();
    input_.Init(&settings_);
    SDL_HideCursor();

    game::Context ctx;
    ctx.settings = &settings_;
    ctx.renderer = &renderer_;
    ctx.mixer = &mixer_;
    ctx.input = &input_;
    ctx.assets = &assets_;
    ctx.introData = std::move(intro);
    ctx.prefDir = prefDir;
    ctx.warp = warp_;
    ctx.requestQuit = [this] { running_ = false; };
    game_ = std::make_unique<game::Game>(ctx);

    ui::MenuHooks hooks;
    hooks.applyDisplay = [this] { renderer_.ApplyDisplaySettings(settings_); };
    hooks.applyAudio = [this] { ApplyAudio(); };
    hooks.save = [this] { SaveSettings(); };
    hooks.quitToTitle = [this] { game_->QuitToTitle(); };
    hooks.quitGame = [this] { running_ = false; };
    hooks.inGameplay = [this] { return game_->InGameplay(); };
    menu_ = std::make_unique<ui::SettingsMenu>(settings_, renderer_, input_, hooks);

    return game_->Init();
}

void Engine::Shutdown() {
    game_.reset();
    menu_.reset();
    input_.Shutdown();
    mixer_.Shutdown();
    assets_.Close();
    renderer_.Shutdown();
    SDL_Quit();
    LogShutdown();
}

void Engine::ApplyAudio() {
    mixer_.SetVolumes(settings_.masterVolume / 100.f, settings_.musicVolume / 100.f, settings_.sfxVolume / 100.f);
}

void Engine::SaveSettings() {
    if (!Config::Save(configPath_, settings_)) LOG_WARN("could not save %s", configPath_.c_str());
}

void Engine::Frame() {
    const uint64_t frameStart = SDL_GetTicksNS();
    double dt = double(frameStart - lastNs_) / 1e6;
    lastNs_ = frameStart;
    dt = std::min(dt, 250.0); // after a stall, don't simulate a huge jump

    input_.BeginFrame();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        input_.HandleEvent(e);
        switch (e.type) {
        case SDL_EVENT_QUIT: running_ = false; break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            focused_ = true;
            mixer_.SetPaused(false);
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            focused_ = false;
            if (settings_.muteWhenUnfocused) mixer_.SetPaused(true);
            break;
        case SDL_EVENT_WINDOW_MINIMIZED: minimized_ = true; break;
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MAXIMIZED: minimized_ = false; break;
        case SDL_EVENT_WINDOW_RESIZED:
            if (settings_.displayMode == DisplayMode::Windowed && !(SDL_GetWindowFlags(renderer_.Window()) & SDL_WINDOW_MAXIMIZED)) {
                settings_.windowWidth = e.window.data1;
                settings_.windowHeight = e.window.data2;
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            if (!e.key.repeat && e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)) {
                settings_.displayMode = settings_.displayMode == DisplayMode::Windowed ? DisplayMode::Borderless : DisplayMode::Windowed;
                renderer_.ApplyDisplaySettings(settings_);
                input_.ClearAll();
            }
            if (!e.key.repeat && e.key.scancode == SDL_SCANCODE_F12) {
                std::error_code ec;
                std::filesystem::create_directories(prefDir_ + "screenshots", ec);
                char name[64];
                std::snprintf(name, sizeof name, "screenshots/cosmic-%lld.png", (long long)std::time(nullptr));
                pendingShot_ = prefDir_ + name;
            }
            break;
        default: break;
        }
    }
    RunAutoplay();
    input_.Update(dt);

    if (input_.Pressed(Action::ToggleFullscreen)) {
        settings_.displayMode = settings_.displayMode == DisplayMode::Windowed ? DisplayMode::Borderless : DisplayMode::Windowed;
        renderer_.ApplyDisplaySettings(settings_);
    }

    if (menu_->IsOpen()) {
        menu_->Update();
    } else if (input_.Pressed(Action::Menu) || (input_.Pressed(Action::Back) && game_->InGameplay())) {
        menu_->Open();
    } else if (focused_ && !minimized_) {
        // The original paused while the window was inactive (WM_ACTIVATE); keep that.
        const double step = std::max(1, settings_.maxSimStepMs);
        const int steps = std::max(1, int(std::ceil(dt / step)));
        const double h = dt / steps;
        for (int i = 0; i < steps && running_; ++i) game_->Update(h, i == 0);
    }

    if (!minimized_) {
        renderer_.BeginFrame();
        game_->Render();
        menu_->Render();
        if (settings_.showFps) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%.0f fps", fps_);
            renderer_.Text(560, 466, buf, 1.f, {255, 255, 0, 255});
        }
        if (!pendingShot_.empty()) {
            if (renderer_.SaveCanvasPng(pendingShot_)) LOG_INFO("screenshot: %s", pendingShot_.c_str());
            pendingShot_.clear();
        }
        renderer_.EndFrame();
    } else {
        SDL_Delay(16);
    }

    ++fpsFrames_;
    const uint64_t now = SDL_GetTicksNS();
    if (now - fpsStartNs_ >= 500'000'000ull) {
        fps_ = fpsFrames_ * 1e9 / double(now - fpsStartNs_);
        fpsFrames_ = 0;
        fpsStartNs_ = now;
    }
    Pace(frameStart);
}

// Script format, one command per line ('#' comments):
//   <seconds> press <action> [hold_ms]   tap an action (default 80 ms)
//   <seconds> hold <action> / release <action>
//   <seconds> shot <file.png>            save the next frame
//   <seconds> quit
// Actions use the config names: up down left right fire confirm back menu.
void Engine::LoadAutoplay(const std::string& path) {
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        ScriptCmd c{0, {}, {}, 80};
        double sec = 0;
        if (!(ss >> sec >> c.cmd)) continue;
        c.atMs = sec * 1000.0;
        ss >> c.arg >> c.holdMs;
        script_.push_back(c);
    }
    std::stable_sort(script_.begin(), script_.end(), [](auto& a, auto& b) { return a.atMs < b.atMs; });
}

void Engine::RunAutoplay() {
    if (script_.empty() && releases_.empty()) return;
    const double t = double(SDL_GetTicksNS() - startNs_) / 1e6;
    auto action = [](const std::string& n) -> std::optional<Action> {
        for (int a = 0; a < int(Action::Count); ++a) if (n == ActionName(Action(a))) return Action(a);
        return std::nullopt;
    };
    for (auto it = releases_.begin(); it != releases_.end();) {
        if (t >= it->first) { input_.Inject(it->second, false); it = releases_.erase(it); }
        else ++it;
    }
    while (scriptPos_ < script_.size() && script_[scriptPos_].atMs <= t) {
        const auto& c = script_[scriptPos_++];
        if (c.cmd == "quit") running_ = false;
        else if (c.cmd == "shot") pendingShot_ = c.arg;
        else if (auto a = action(c.arg)) {
            if (c.cmd == "press") { input_.Inject(*a, true); releases_.push_back({t + c.holdMs, *a}); }
            else if (c.cmd == "hold") input_.Inject(*a, true);
            else if (c.cmd == "release") input_.Inject(*a, false);
        }
    }
}

// Frame limiter for when VSync is off. Precise mode sleeps most of the interval
// and then busy-waits the remainder (SDL_DelayPrecise) for low jitter.
void Engine::Pace(uint64_t frameStartNs) {
    if (settings_.vsync || settings_.fpsLimit <= 0) return;
    const uint64_t target = frameStartNs + 1'000'000'000ull / uint64_t(settings_.fpsLimit);
    const uint64_t now = SDL_GetTicksNS();
    if (now >= target) return;
    if (settings_.preciseFramePacing) SDL_DelayPrecise(target - now);
    else SDL_DelayNS(target - now);
}

} // namespace cosmic
