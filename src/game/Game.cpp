#include "game/Game.h"

#include "assets/Avi.h"
#include "assets/Cinepak.h"
#include "core/Log.h"

#include <ctime>
#include <fstream>

namespace cosmic::game {

// INTRO.AVI playback (FUN_00401733): 2 s of black, then the Cinepak clip at its
// native rate stretched to 640x480 with sound slot 0, then a 0.5 s hold.
struct Game::IntroPlayer {
    std::vector<uint8_t> file;
    assets::AviVideo avi;
    std::unique_ptr<assets::CinepakDecoder> dec;
    render::Texture tex;
    int shown = -1;
    double t = 0;
    bool soundStarted = false;
};

namespace {
Anim Range(int first, int count) {
    Anim a;
    for (int i = 0; i < count; ++i) a.frames.push_back(first + i);
    return a;
}
Anim One(int id) { return Anim{{id}}; }
} // namespace

Game::Game(const Context& ctx) : ctx_(ctx), world_(ctx.assets) {}
Game::~Game() = default;

bool Game::Init() {
    rand_.Seed(uint32_t(std::time(nullptr)));
    hiscore_.Init(ctx_.prefDir);
    BuildAnims();
    LoadSounds();
    if (!ctx_.warp.empty()) {
        LOG_INFO("debug warp: %s", ctx_.warp.c_str());
        NewGame();
        if (ctx_.warp == "boss") EnterBoss();
        else if (ctx_.warp == "ending") StartEnding();
        else if (ctx_.warp == "level2") { weapon_ = 3; GenerateLevel(2); }
        return true;
    }
    if (ctx_.settings->skipIntro || ctx_.introPath.empty()) StartTitle();
    else StartIntro();
    return true;
}

// Resource ids below were recovered from the loader routines FUN_00403BCE,
// FUN_0040FC59, FUN_00408D26 and FUN_00409ADF.
void Game::BuildAnims() {
    auto& a = a_;
    a.playerD = One(216); a.playerR = One(217); a.playerL = One(218); a.playerU = One(219);
    a.playerDeath = Range(342, 12);
    a.flameU = Range(244, 7); a.flameD = Range(252, 7); a.flameR = Range(260, 7); a.flameL = Range(268, 7);
    a.shotH = One(394); a.shotV = One(395); a.shotDiag1 = One(396); a.shotDiag2 = One(396);
    a.aliens[0] = Range(287, 7); a.aliens[1] = Range(294, 8); a.aliens[2] = Range(310, 8);
    a.aliens[3] = Range(318, 8); a.aliens[4] = Range(326, 8); a.aliens[5] = Range(334, 8);
    a.aliens[6] = Range(407, 8);
    for (int i = 0; i < 8; ++i) a.hunter[size_t(i)] = One(302 + i);
    a.mine = Range(207, 9);
    a.explosion[0] = Range(354, 9); a.explosion[1] = Range(363, 10); a.explosion[2] = Range(373, 10);
    a.stationEye = One(415); a.stationClosed = One(277); a.stationOpening = Range(277, 10);
    a.stationOpen = One(403); a.stationOpenHit = One(404); a.stationLaser = One(275);
    a.turretTop = One(405); a.turretTopHit = One(406); a.turretBottom = One(401); a.turretBottomHit = One(402);
    a.missile0 = One(276); a.missileUp1 = One(397); a.missileUp2 = One(398); a.missileDn1 = One(399); a.missileDn2 = One(400);
    a.pickupKey = Range(384, 9); a.pickupWeapon = Range(416, 8); a.arc = Range(575, 7);
    for (int i = 0; i < 10; ++i) a.planets[i] = One(117 + i);
    a.wormhole = Range(183, 10); a.mapShip = Range(127, 30);
    a.podA = One(430); a.podAHit = One(431); a.podADead = One(432);
    a.core = One(584); a.coreHit = One(585);
    a.emitterA = One(437); a.emitterAHit = One(438); a.emitterADead = One(439);
    a.emitterB = One(433); a.emitterBHit = One(434); a.emitterBDead = One(435);
    a.body = One(436); a.beam = Range(425, 5); a.podShot = One(440);
    a.bossMissile = One(441); a.bossMissileU1 = One(442); a.bossMissileU2 = One(443);
    a.bossMissileD1 = One(444); a.bossMissileD2 = One(445);
    a.ending = Range(447, 100);
}

// FUN_0040D61A, FUN_004111B0 and FUN_00408BC0 (with the per-slot volumes).
void Game::LoadSounds() {
    auto& m = *ctx_.mixer;
    auto load = [&](int res, int slot, audio::Bus bus, float gain = 1.f) {
        if (auto pcm = ctx_.assets->Sound(res)) {
            m.Load(slot, *pcm, bus);
            m.SetSlotGain(slot, gain);
        } else {
            LOG_WARN("sound %d missing", res);
        }
    };
    using audio::Bus;
    load(107, snd::Intro, Bus::Music);
    load(105, snd::MenuMove, Bus::Sfx);
    load(104, snd::MenuSelect, Bus::Sfx);
    load(571, snd::TitleMusic, Bus::Music);
    load(560, snd::Wormhole, Bus::Sfx);
    load(568, snd::CursorMove, Bus::Sfx, 0.8f);
    load(567, snd::EnterPlanet, Bus::Sfx, 0.8f);
    load(556, snd::CombatMusic, Bus::Music);
    load(566, snd::AlienExplode, Bus::Sfx);
    for (int i = 0; i < 20; ++i) m.Duplicate(snd::AlienExplode, snd::ExplodeCopies + i);
    load(570, snd::StationDestroyed, Bus::Sfx);
    load(569, snd::StationLaser, Bus::Sfx, 0.8f);
    load(572, snd::KeyPickup, Bus::Sfx);
    load(573, snd::WeaponPickup, Bus::Sfx);
    load(562, snd::MissileLaunch, Bus::Sfx, 0.8f);
    load(563, snd::PlayerDeath, Bus::Sfx);
    load(564, snd::Fire, Bus::Sfx, 0.8f);
    load(565, snd::Zap, Bus::Sfx, 0.8f);
    load(558, snd::Beam, Bus::Sfx);
    load(559, snd::PodFire, Bus::Sfx, 0.65f);
    load(557, snd::Ending, Bus::Music);
}

void Game::StartIntro() {
    auto ip = std::make_unique<IntroPlayer>();
    std::ifstream f(ctx_.introPath, std::ios::binary);
    ip->file.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    std::string err;
    if (!assets::ParseAvi(ip->file, ip->avi, &err) || std::string(ip->avi.fourcc) != "cvid") {
        LOG_WARN("intro skipped: %s", err.empty() ? "unsupported codec" : err.c_str());
        StartTitle();
        return;
    }
    ip->dec = std::make_unique<assets::CinepakDecoder>(ip->avi.width, ip->avi.height);
    ip->tex = ctx_.renderer->CreateTexture(ip->avi.width, ip->avi.height, nullptr, true);
    intro_ = std::move(ip);
    state_ = State::Intro;
}

void Game::UpdateIntro(double dt) {
    auto& ip = *intro_;
    ip.t += dt;
    auto& in = *ctx_.input;
    const double frameMs = ip.avi.usPerFrame ? ip.avi.usPerFrame / 1000.0 : 83.333;
    const double clipEnd = 2000.0 + frameMs * double(ip.avi.frames.size());
    if (in.Pressed(Action::Confirm) || in.Pressed(Action::Back) || in.Pressed(Action::Fire) || ip.t > clipEnd + 500.0) {
        ctx_.mixer->Stop(snd::Intro);
        ctx_.renderer->DestroyTexture(ip.tex);
        intro_.reset();
        StartTitle();
        return;
    }
    if (ip.t < 2000.0) return;
    if (!ip.soundStarted) {
        ctx_.mixer->Play(snd::Intro);
        ip.soundStarted = true;
    }
    int want = std::min(int((ip.t - 2000.0) / frameMs), int(ip.avi.frames.size()) - 1);
    while (ip.shown < want) {
        ++ip.shown;
        ip.dec->Decode(ip.avi.frames[size_t(ip.shown)]); // empty chunks simply repeat the last frame
    }
    ctx_.renderer->UpdateTexture(ip.tex, ip.dec->Pixels().data());
}

// FUN_0040D5ED -> FUN_0040D347: title with START / EXIT.
void Game::StartTitle() {
    LOG_INFO("title screen");
    ctx_.mixer->StopAll();
    state_ = State::Title;
    titleSel_ = 1;
    titleShowLoading_ = false;
    ctx_.mixer->Play(snd::TitleMusic, true);
}

void Game::UpdateTitle() {
    auto& in = *ctx_.input;
    if (titleSel_ != 1 && in.Pressed(Action::Left)) { titleSel_ = 1; ctx_.mixer->Play(snd::MenuMove); }
    if (titleSel_ != 2 && in.Pressed(Action::Right)) { titleSel_ = 2; ctx_.mixer->Play(snd::MenuMove); }
    if (in.Pressed(Action::Back)) { titleSel_ = 2; }
    if (in.Pressed(Action::Confirm) || in.Pressed(Action::Fire) || in.Pressed(Action::Back)) {
        ctx_.mixer->Play(snd::MenuSelect);
        if (titleSel_ == 2) {
            // FUN_0040D2E0: show the Playcard screen for two seconds, then exit.
            ctx_.mixer->StopAll();
            state_ = State::Playcard;
            Delay(2000, [this] { ctx_.requestQuit(); });
            return;
        }
        titleShowLoading_ = true;
        Delay(150, [this] { NewGame(); });
    }
}

void Game::NewGame() {
    // FUN_004108D7: score/lives/level reset (the original forgot the weapon level).
    score_ = 0;
    pending_ = 0;
    lives_ = 5;
    level_ = 0;
    if (ctx_.settings->fixOriginalBugs) weapon_ = 0;
    mapShip_ = AnimState{};
    mapShip_.fps = 15;
    mapShip_.Set(&a_.mapShip, now_);
    GenerateLevel(0);
    // FUN_0040600E
    world_.ClearAll();
    planetsVisited_ = 0;
    lastPlanet_ = -1;
    bgSeed_ = Rand() % 0x3019;
    ctx_.mixer->StopAll();
    state_ = State::Map;
    LOG_INFO("new game");
}

void Game::QuitToTitle() {
    ctx_.mixer->StopAll();
    StartTitle();
}

void Game::OnSettingsChanged() {}

void Game::Delay(double ms, std::function<void()> then) {
    delayFrom_ = state_;
    state_ = State::Delay;
    delayEnd_ = now_ + ms;
    delayThen_ = std::move(then);
}

void Game::UpdateHiScore() {
    hiscore_.Submit(score_);
    hiscoreShown_ = std::max(hiscore_.Get(), score_);
}

void Game::Update(double dt, bool first) {
    now_ += dt;
    switch (state_) {
    case State::Intro: if (first) UpdateIntro(dt); else intro_ ? void(intro_->t += dt) : void(); break;
    case State::Title: if (first) UpdateTitle(); break;
    case State::Map: if (first) UpdateMap(); break;
    case State::Combat: UpdateCombat(dt, first); break;
    case State::Boss: UpdateBoss(dt, first); break;
    case State::Ending:
        if (endingPhase_ == 0) {
            endingAnim_.Update(now_);
            if (endingAnim_.done) { endingPhase_ = 1; endingStart_ = now_; }
        } else if (now_ - endingStart_ > 8000) {
            QuitToTitle();
        }
        break;
    case State::Delay:
        if (now_ >= delayEnd_) {
            state_ = delayFrom_;
            auto then = std::move(delayThen_);
            delayThen_ = nullptr;
            if (then) then();
        }
        break;
    default: break;
    }
}

// FUN_00409ADF: final landing animation and congratulations screen.
void Game::StartEnding() {
    score_ += pending_;
    pending_ = 0;
    UpdateHiScore();
    world_.ClearKeepStats();
    ctx_.mixer->StopAll();
    ctx_.mixer->Play(snd::Ending);
    endingAnim_ = AnimState{};
    endingAnim_.fps = 18;
    endingAnim_.Set(&a_.ending, now_);
    endingPhase_ = 0;
    state_ = State::Ending;
}

void Game::RenderEnding() {
    auto& r = *ctx_.renderer;
    if (endingPhase_ == 0) {
        r.DrawStretched(ctx_.assets->Bitmap(endingAnim_.Frame()), 0, 0, 640, 480);
        return;
    }
    r.DrawStretched(ctx_.assets->Bitmap(a_.ending.frames.back()), 0, 0, 640, 480);
    DrawBitmap(549, 143, 109); // "landing on earth, congratulations!"
    RenderScores();
}

void Game::DrawBitmap(int id, float x, float y) {
    ctx_.renderer->Draw(ctx_.assets->Bitmap(id), x, y);
}

// FUN_0041036B: font 0 = small yellow digits (157..166), font 1 = large (167..176).
void Game::DrawDigit(int value, int x, int y, int font) {
    int d = value % 10;
    if (d < 0) d = 0;
    DrawBitmap((font == 0 ? 157 : 167) + d, float(x), float(y));
}

// FUN_004019C2: "your score" / "highscore" panel.
void Game::RenderScores() {
    DrawBitmap(554, 195, 253);
    const int xs[5] = {254, 282, 310, 338, 366};
    const int div[5] = {10000, 1000, 100, 10, 1};
    for (int i = 0; i < 5; ++i) DrawDigit(score_ / div[i], xs[i], 295, 1);
    DrawBitmap(551, 212, 358);
    for (int i = 0; i < 5; ++i) DrawDigit(hiscoreShown_ / div[i], xs[i], 407, 1);
}

void Game::Render() {
    auto& r = *ctx_.renderer;
    r.Clear();
    State s = state_ == State::Delay ? delayFrom_ : state_;
    switch (s) {
    case State::Intro:
        if (intro_ && intro_->shown >= 0) r.DrawStretched(intro_->tex, 0, 0, 640, 480);
        break;
    case State::Title:
        DrawBitmap(114, 0, 0);
        if (titleSel_ == 1) DrawBitmap(115, 100, 280);
        else DrawBitmap(112, 444, 280);
        if (titleShowLoading_) DrawBitmap(113, 204, 228);
        r.Text(8, 466, "F1: options", 1.f, {200, 200, 200, 160});
        break;
    case State::Playcard: DrawBitmap(103, 0, 0); break;
    case State::Map: RenderMap(); break;
    case State::Combat: RenderCombat(); break;
    case State::Boss: RenderBoss(); break;
    case State::Ending: RenderEnding(); break;
    default: break;
    }
}

} // namespace cosmic::game
