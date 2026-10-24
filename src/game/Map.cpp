// Sector map: the 10x10 star chart between missions (state 1 in the original).
#include "game/Game.h"

namespace cosmic::game {

// FUN_00410822: build a level. 8/10/12 planets plus one hidden wormhole.
void Game::GenerateLevel(int level) {
    keys_ = 0;
    wormDigits_ = {};
    cursorX_ = cursorY_ = 0;
    planetCount_ = level * 2 + 8;
    allRevealed_ = false;
    for (auto& col : cells_) for (auto& c : col) c = MapCell{}; // FUN_0041041B
    for (int i = 0; i < planetCount_; ++i) PlacePlanet(i);
    PlaceWormhole();
    level_ = level; // also FUN_00406001 (difficulty level used by the spawners)
}

// FUN_00410496: the first four planets hold wormhole keys, the rest weapon upgrades.
void Game::PlacePlanet(int index) {
    int x = Rand() % 10, y = Rand() % 10;
    while (cells_[size_t(x)][size_t(y)].used) { x = Rand() % 10; y = Rand() % 10; }
    MapCell& c = cells_[size_t(x)][size_t(y)];
    c.anim = AnimState{};
    c.anim.Set(&a_.planets[Rand() % 10], now_);
    c.used = true;
    c.visible = true;
    c.px = x * 43 + 27;
    c.py = y * 43 + 23;
    c.flags = 2;
    c.pickup = index < 4 ? 1 : 2;
}

// FUN_00410647: the wormhole stays invisible until four keys are collected.
void Game::PlaceWormhole() {
    int x = Rand() % 10, y = Rand() % 10;
    while (cells_[size_t(x)][size_t(y)].used) { x = Rand() % 10; y = Rand() % 10; }
    MapCell& c = cells_[size_t(x)][size_t(y)];
    c.anim = AnimState{};
    c.anim.Set(&a_.wormhole, now_);
    c.anim.Restart(now_);
    c.used = true;
    c.visible = false;
    c.px = x * 43 + 27;
    c.py = y * 43 + 23;
    c.flags = 4;
    wormDigits_ = {(x + 1) / 10, (x + 1) % 10, (y + 1) / 10, (y + 1) % 10};
}

// FUN_00411151 + FUN_00410A2F.
void Game::UpdateMap() {
    auto& m = *ctx_.mixer;
    for (int s = 0; s < audio::Mixer::kSlots; ++s)
        if (s != snd::TitleMusic && s != snd::CursorMove) m.Stop(s);
    m.PlayIfIdle(snd::TitleMusic, true);

    auto& in = *ctx_.input;
    if (in.Pressed(Action::Confirm) || in.Pressed(Action::Fire)) {
        const MapCell& c = cells_[size_t(cursorX_)][size_t(cursorY_)];
        if (c.used && !(c.flags & 8)) EnterCell(cursorX_, cursorY_);
        return;
    }
    int ox = cursorX_, oy = cursorY_;
    if (in.Repeated(Action::Left)) --cursorX_;
    if (in.Repeated(Action::Right)) ++cursorX_;
    if (in.Repeated(Action::Up)) --cursorY_;
    if (in.Repeated(Action::Down)) ++cursorY_;
    cursorX_ = std::clamp(cursorX_, 0, 9);
    cursorY_ = std::clamp(cursorY_, 0, 9);
    if (ox != cursorX_ || oy != cursorY_) m.Play(snd::CursorMove);
    if (keys_ > 3 && !allRevealed_) {
        allRevealed_ = true;
        for (auto& col : cells_) for (auto& c : col) c.visible = true;
    }
}

// FUN_0041095D. The original blocked in Sleep(); the port keeps rendering instead.
void Game::EnterCell(int x, int y) {
    const MapCell& c = cells_[size_t(x)][size_t(y)];
    if (c.flags & 2) {
        ctx_.mixer->Play(snd::EnterPlanet);
        Delay(1000, [this] { EnterPlanet(); });
        return;
    }
    if ((c.flags & 4) && c.visible) {
        ctx_.mixer->PlayIfIdle(snd::Wormhole);
        Delay(4000, [this] {
            if (level_ < 2) {
                score_ += 500;
                GenerateLevel(level_ + 1);
            } else {
                EnterBoss();
            }
        });
    }
}

// FUN_00410BFF.
void Game::RenderMap() {
    DrawBitmap(116, 0, 0);
    ctx_.renderer->Draw(ctx_.assets->Bitmap(mapShip_.Frame()), 489, 11);
    mapShip_.Update(now_);

    DrawDigit(lives_ / 10, 534, 97, 0);
    DrawDigit(lives_, 553, 97, 0);
    const int sx[5] = {484, 511, 539, 565, 592};
    const int div[5] = {10000, 1000, 100, 10, 1};
    for (int i = 0; i < 5; ++i) DrawDigit(score_ / div[i], sx[i], 275, 1);
    DrawDigit(level_, 538, 353, 1);

    // Wormhole coordinates: unknown digits flicker randomly until revealed.
    const int wx[4] = {492, 519, 557, 585};
    for (int i = 0; i < 4; ++i) {
        int d = keys_ > i ? wormDigits_[size_t(i)] : Rand() % 10;
        DrawDigit(d, wx[i], 423, 1);
    }

    DrawBitmap(178, 512, 151);
    if (weapon_ > 0) DrawBitmap(179, 564, 151);
    if (weapon_ > 1) DrawBitmap(180, 512, 199);
    if (weapon_ > 2) DrawBitmap(181, 564, 199);

    const float curX = float(cursorX_ * 43 + 27), curY = float(cursorY_ * 43 + 23);
    DrawBitmap(177, curX, curY);
    bool exploding = false;
    for (auto& col : cells_) {
        for (auto& c : col) {
            if (!c.used || !c.visible) continue;
            ctx_.renderer->Draw(ctx_.assets->Bitmap(c.anim.Frame()), float(c.px), float(c.py));
            c.anim.Update(now_);
            if (c.flags & 0x20) {
                c.anim.Set(&a_.explosion[0], now_);
                if (c.anim.done) { c.flags = 0; c.used = false; }
                exploding = true;
            }
        }
    }
    if (exploding) DrawBitmap(177, curX, curY);
}

} // namespace cosmic::game
