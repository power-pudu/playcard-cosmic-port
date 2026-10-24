// Planet combat (state 2 in the original): FUN_0040624C and everything it calls.
#include "game/Game.h"

#include "core/Log.h"

#include <cmath>

namespace cosmic::game {

namespace {
constexpr float kPi = 3.14159265f;
float Sign(float v) { return v > 0 ? 1.f : (v < 0 ? -1.f : 0.f); }
} // namespace

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------

// FUN_004060B5: (re)enter the planet the cursor is on. Re-entering after a
// death keeps the station's damage; a new planet resets everything.
void Game::EnterPlanet() {
    state_ = State::Combat;
    LOG_INFO("enter planet %d (cell %d,%d, level %d)", planetsVisited_, cursorX_, cursorY_, level_);
    auto& m = *ctx_.mixer;
    const bool samePlanet = planetsVisited_ == lastPlanet_;
    if (samePlanet) {
        m.PlayIfIdle(snd::CombatMusic, true);
    } else {
        backgroundId_ = 193 + ((bgSeed_ + planetsVisited_) & 7); // FUN_00405E24
        alienType_ = planetsVisited_ % 7;
        kills_ = 0;
        m.StopAll();
        m.Play(snd::CombatMusic, true);
    }
    m.Stop(snd::Zap);
    tStart_ = tSpawnA_ = tSpawnB_ = tExtraShip_ = now_;
    extraShipShown_ = false;
    inZone_ = false;
    world_.ClearKeepStats();
    ResetPlayer();
    ResetStation();
    if (!samePlanet) {
        world_[kTurret0].hp = 10;
        world_[kTurret0 + 1].hp = 10;
    }
    // Invisible collision zones that follow the shape of the electric arc.
    const IRect zones[3] = {{0, 14, 73, 382}, {74, 28, 137, 366}, {138, 73, 186, 323}};
    for (int i = 0; i < 3; ++i) {
        world_.Spawn(kZone0 + i, &a_.arc, 0, 63, now_);
        world_[kZone0 + i].hit = zones[i];
        world_[kZone0 + i].active = false;
    }
    lastPlanet_ = planetsVisited_;
}

// FUN_00401EF2
void Game::ResetPlayer() {
    world_.Reset(kPlayer);
    world_.Spawn(kPlayer, &a_.playerL, 580, 240, now_);
    world_.Spawn(kFlame, &a_.flameL, 0, 0, now_);
    Entity& p = world_[kPlayer];
    accelX_ = accelY_ = 0.001f;
    p.maxVx = p.maxVy = 0.3f;
    playerDir_ = 1;
    p.vx = 0.15f * -0.3f;
    p.vy = 0;
    p.motion = 1;
    lastFire_ = -1e9;
    if (planetsVisited_ != lastPlanet_) {
        // New planet: fly in from the right, uncontrollable and unclamped for 4 s.
        world_.Spawn(kPlayer, &a_.playerL, 800, 240, now_);
        world_.Spawn(kFlame, &a_.flameL, 0, 0, now_);
        p.motion = 0x11;
        p.state = 0x10;
    }
}

// FUN_004020CF
void Game::ResetStation() {
    Entity& st = world_[kStation];
    const int hp = st.hp;
    const int bits = st.counter;
    const bool samePlanet = planetsVisited_ == lastPlanet_;
    world_.Reset(kStation);
    if (samePlanet && hp < 1) {
        st.active = false; // already destroyed
        return;
    }
    world_.Spawn(kStation, &a_.stationEye, 806, 60, now_);
    st.motion = 1;
    st.vx = -0.2f;
    st.maxVx = 0.2f;
    if (samePlanet) {
        st.hp = hp;
        st.counter = bits;
        if (!(bits & 2)) {
            world_.Spawn(kStation, &a_.stationClosed, 0, 60, now_);
            st.hit = {0, 58, 85, 322};
        } else {
            world_.Spawn(kStation, &a_.stationOpen, 0, 145, now_);
            st.state = 0xc0;
        }
        st.vx = 0;
    } else {
        st.hp = 40;
    }
}

// ---------------------------------------------------------------------------
// Per-frame update
// ---------------------------------------------------------------------------

void Game::UpdateCombat(double dt, bool firstStep) {
    const int prevTotal = score_ + pending_;
    PlayerControl(dt, false);
    CombatWorld(dt);
    HandleDeathAndExit(false);
    if (state_ != State::Combat) return;
    if ((score_ + pending_) % 1000 < prevTotal % 1000) { // extra ship every 1000 points
        ++lives_;
        tExtraShip_ = now_;
        extraShipShown_ = true;
    }
    if (extraShipShown_ && now_ - tExtraShip_ >= 1200) extraShipShown_ = false;
    (void)firstStep;
}

// Shared tail of FUN_0040624C / FUN_0040BF6E.
void Game::HandleDeathAndExit(bool boss) {
    Entity& p = world_[kPlayer];
    if ((p.state & 1) && p.anim.done) {
        p.state = 2;
        p.active = false;
        --lives_;
        if (lives_ < 0) {
            score_ += pending_;
            pending_ = 0;
            UpdateHiScore();
        }
    }
    if (!boss && (p.state & 4) && now_ - tExit_ > 1500) {
        score_ += pending_;
        pending_ = 0;
        ++planetsVisited_;
        state_ = State::Map;
        return;
    }
    if (boss) {
        score_ += pending_;
        pending_ = 0;
    }
    if ((p.state & 2) && now_ - tDeath_ > 1500) {
        if (lives_ >= 0) {
            weapon_ = std::max(0, weapon_ - 1); // FUN_00401DBB
            if (boss) {
                ResetPlayerBoss();
                ctx_.mixer->PlayIfIdle(snd::CombatMusic, true);
            } else {
                EnterPlanet();
            }
            return;
        }
        if (now_ - tDeath_ > 6500) QuitToTitle();
    }
}

// FUN_00408730 (planet) and FUN_0040C168 (boss: no turning, always faces right).
void Game::PlayerControl(double dt, bool boss) {
    auto& in = *ctx_.input;
    Entity& p = world_[kPlayer];
    const bool L = in.Down(Action::Left), R = in.Down(Action::Right);
    const bool U = in.Down(Action::Up), D = in.Down(Action::Down);
    const bool fire = ctx_.settings->autoFire ? in.Down(Action::Fire) : in.Pressed(Action::Fire);
    if (p.state & 0xf) return;
    if (weapon_ < 1) RemoveMines();
    else if (!world_[kMine0].active) SpawnMines();
    if (!boss && (p.state & 0x10)) return;

    if (!L && !R && !U && !D) p.vx = p.vy = 0;
    world_[kFlame].active = L || R || U || D;
    float speed;
    if (boss) speed = std::max(std::fabs(p.vx), std::fabs(p.vy));
    else speed = (playerDir_ & 3) ? std::fabs(p.vx) : (playerDir_ & 0xc) ? std::fabs(p.vy) : 0.f;
    const float fdt = float(dt);
    if (L && !R && !U && !D) {
        p.vx = -speed - fdt * accelX_; p.vy = 0;
        if (!boss && p.vx < 0) { playerDir_ = 1; p.anim.Set(&a_.playerL, now_); }
    }
    if (R && !L && !U && !D) {
        p.vx = fdt * accelX_ + speed; p.vy = 0;
        if (!boss && p.vx > 0) { playerDir_ = 2; p.anim.Set(&a_.playerR, now_); }
    }
    if (U && !D && !L && !R) {
        p.vy = -speed - fdt * accelY_; p.vx = 0;
        if (!boss && p.vy < 0) { playerDir_ = 4; p.anim.Set(&a_.playerU, now_); }
    }
    if (D && !U && !L && !R) {
        p.vy = fdt * accelY_ + speed; p.vx = 0;
        if (!boss && p.vy > 0) { playerDir_ = 8; p.anim.Set(&a_.playerD, now_); }
    }
    p.vx = std::clamp(p.vx, -p.maxVx, p.maxVx);
    p.vy = std::clamp(p.vy, -p.maxVy, p.maxVy);
    if (fire && now_ - lastFire_ > 120) {
        Fire();
        lastFire_ = now_;
    }
}

// FUN_00408AF1: the spread grows with the weapon level.
void Game::Fire() {
    auto opposite = [](int d) { return d == 1 ? 2 : d == 2 ? 1 : d == 4 ? 8 : d == 8 ? 4 : 0; };   // FUN_0040C670
    auto sideA = [](int d) { return d == 1 ? 8 : d == 2 ? 4 : d == 4 ? 1 : d == 8 ? 2 : 0; };      // FUN_0040C6B0
    auto sideB = [](int d) { return d == 1 ? 4 : d == 2 ? 8 : d == 4 ? 2 : d == 8 ? 1 : 0; };      // FUN_0040C6F0
    SpawnShot(playerDir_ | 0x1000);
    if (weapon_ >= 2) SpawnShot(opposite(playerDir_));
    if (weapon_ >= 3) {
        SpawnShot(sideA(playerDir_));
        SpawnShot(sideB(playerDir_));
    }
}

// FUN_004025E3. `dir` is a direction bit; 0x1000 requests the twin-cannon shot.
void Game::SpawnShot(int dir) {
    auto slot = [&]() {
        int i = shotCounter_ % 70 + kShot0;
        world_.Reset(i); // FUN_00402531
        world_.Spawn(i, &a_.shotH, 0, 0, now_);
        Entity& s = world_[i];
        s.motion = 1;
        s.maxVx = s.maxVy = 0.8f;
        return i;
    };
    const Entity& p = world_[kPlayer];
    const auto& pf = ctx_.assets->Bitmap(p.anim.Frame());
    const float pw = float(pf.w / 2), ph = float(pf.h / 2);
    ctx_.mixer->Play(snd::Fire);
    auto setup = [&](int i, const Anim* a, float x, float y, float vx, float vy) {
        Entity& s = world_[i];
        s.anim.Set(a, now_);
        s.x = x;
        s.y = y;
        s.vx = vx;
        s.vy = vy;
        ++shotCounter_;
    };
    auto bw = [&](const Anim* a) { return float(world_.FrameW(a)); };
    auto bh = [&](const Anim* a) { return float(world_.FrameH(a)); };
    const float v = 0.8f, d = 0.8f * 0.707f;
    switch (dir) {
    case 1: setup(slot(), &a_.shotH, p.x, ph + p.y - float(int(bh(&a_.shotH)) / 2), -v, 0); break;
    case 2: setup(slot(), &a_.shotH, pw + p.x, ph + p.y - float(int(bh(&a_.shotH)) / 2), v, 0); break;
    case 4: setup(slot(), &a_.shotV, pw + p.x - float(int(bw(&a_.shotV)) / 2), ph + p.y - bh(&a_.shotV), 0, -v); break;
    case 8: setup(slot(), &a_.shotV, pw + p.x - float(int(bw(&a_.shotV)) / 2), ph + p.y, 0, v); break;
    case 0x10: setup(slot(), &a_.shotDiag2, p.x, p.y, -d, -d); break;
    case 0x20: setup(slot(), &a_.shotDiag1, p.x + 30, p.y, d, -d); break;
    case 0x40: setup(slot(), &a_.shotDiag1, p.x, p.y + 30, -d, d); break;
    case 0x80: setup(slot(), &a_.shotDiag2, p.x + 30, p.y + 30, d, d); break;
    case 0x1001:
        setup(slot(), &a_.shotH, p.x, p.y + 5, -v, 0);
        setup(slot(), &a_.shotH, p.x, p.y + 44, -v, 0);
        break;
    case 0x1002:
        setup(slot(), &a_.shotH, pw + p.x, p.y + 5, v, 0);
        setup(slot(), &a_.shotH, pw + p.x, p.y + 44, v, 0);
        break;
    case 0x1004:
        setup(slot(), &a_.shotV, p.x + 5, ph + p.y - bh(&a_.shotV), 0, -v);
        setup(slot(), &a_.shotV, p.x + 44, ph + p.y - bh(&a_.shotV), 0, -v);
        break;
    case 0x1008:
        setup(slot(), &a_.shotV, p.x + 7, ph + p.y, 0, v);
        setup(slot(), &a_.shotV, p.x + 45, ph + p.y, 0, v);
        break;
    default: break;
    }
}

// FUN_004037D5(1): one spiked mine orbiting the ship (weapon level >= 1).
void Game::SpawnMines() {
    world_.Reset(kMine0);
    world_.Spawn(kMine0, &a_.mine, world_[kPlayer].x, world_[kPlayer].y, now_);
    world_[kMine0].angle = 0;
}

// FUN_004038D9
void Game::RemoveMines() {
    for (int i = kMine0; i < kMine0 + 8; ++i) world_[i].active = false;
}

// FUN_00403956: aliens that emerge from the left edge and drift toward the player.
void Game::SpawnDrifter() {
    const int i = alienCounter_ % 150 + kAlien0;
    world_.Reset(i);
    world_.SpawnCentered(i, &a_.aliens[size_t(alienType_)], -20, float(Rand() % 480), now_);
    ++alienCounter_;
    Entity& e = world_[i];
    e.motion = 1;
    e.maxVx = e.maxVy = 0.2f;
    e.hp = 1;
    e.vx = 0;
    e.vy = (float(Rand()) / 32767.f - 0.5f) * e.maxVy;
    e.timer = now_;
}

// FUN_00403AB1: armoured hunters entering from the right that home in on the player.
void Game::SpawnHunter() {
    const int i = alienCounter_ % 150 + kAlien0;
    world_.Reset(i);
    world_.SpawnCentered(i, &a_.hunter[4], 600, float(Rand() % 480), now_);
    ++alienCounter_;
    Entity& e = world_[i];
    e.motion = 0x41;
    e.maxVx = e.maxVy = 0.07f;
    e.hp = 3;
    e.vx = -0.07f;
    e.vy = 0;
}

// FUN_004022DA: each surviving turret fires a laser bolt to the right.
void Game::FireStationLasers() {
    for (int i = kLaser0; i < kLaser0 + 2; ++i) {
        const Entity& turret = world_[i + 21];
        if (!turret.active) {
            world_[i].active = false;
        } else if (!(turret.state & 1)) {
            world_.Reset(i);
            world_.Spawn(i, &a_.stationLaser, 104, float((i - kLaser0) * 144 + 164), now_);
            Entity& l = world_[i];
            l.vx = l.maxVx = 0.8f;
            l.motion = 1;
            ctx_.mixer->Play(snd::StationLaser);
        }
    }
}

// FUN_00402416
void Game::LaunchStationMissiles() {
    for (int i = kMissile0; i < kMissile0 + 2; ++i) {
        world_.Reset(i);
        world_.Spawn(i, &a_.missile0, -30, float((i - kMissile0) * 390 + 40), now_);
        Entity& m = world_[i];
        m.vx = 0.4f;
        m.vy = 0;
        m.maxVx = m.maxVy = 0.4f;
        m.motion = 1;
    }
    ctx_.mixer->Play(snd::MissileLaunch);
}

// FUN_00402065
void Game::SpawnTurrets() {
    Entity& t0 = world_[kTurret0];
    if (t0.hp >= 0 && !(t0.state & 0x100)) world_.Spawn(kTurret0, &a_.turretTop, 27, 146, now_);
    Entity& t1 = world_[kTurret0 + 1];
    if (t1.hp >= 0 && !(t1.state & 0x100)) world_.Spawn(kTurret0 + 1, &a_.turretBottom, 27, 298, now_);
}

void Game::KillPlayer() {
    Entity& p = world_[kPlayer];
    p.state = 1;
    p.vx = p.vy = 0;
    p.anim.Set(&a_.playerDeath, now_);
    ctx_.mixer->Play(snd::PlayerDeath);
    world_[kFlame].active = false;
    tDeath_ = now_;
    for (int i = kMine0; i < kMine0 + 8; ++i)
        if (world_[i].active) world_[i].state = 1;
}

void Game::KillAlien(int i) {
    Entity& e = world_[i];
    e.state = 1;
    e.vx = e.vy = 0;
    e.anim.Set(&a_.explosion[size_t(Rand() % 3)], now_);
    ++kills_;
    PlayExplodeSound(i);
    pending_ += 5;
}

void Game::SpawnPickup() {
    const MapCell& c = cells_[size_t(cursorX_)][size_t(cursorY_)];
    if (c.pickup == 1) world_.Spawn(kPickup, &a_.pickupKey, 35, 220, now_);
    if (c.pickup == 2) world_.Spawn(kPickup, &a_.pickupWeapon, 35, 220, now_);
}

// FUN_0040814C
void Game::UpdateMines() {
    for (int c = kMine0; c < kMine0 + 8; ++c) {
        Entity& m = world_[c];
        if (!m.active) continue;
        if (!(m.state & 1)) {
            for (int a = kAlien0; a < kAlienEnd; ++a)
                if (world_[a].active && !(world_[a].state & 1) && world_.Collide(c, a)) KillAlien(a);
            for (int k = kMissile0; k < kMissile0 + 2; ++k) {
                if (world_[k].active && world_.Collide(c, k)) {
                    world_[k].state = 1;
                    m.state = 1;
                }
            }
        } else {
            m.anim.Set(&a_.explosion[1], now_);
            if (m.anim.done) m.active = false;
        }
    }
}

// FUN_00407A69
void Game::UpdateAliens(double dt) {
    Entity& p = world_[kPlayer];
    for (int i = kAlien0; i < kAlienEnd; ++i) {
        Entity& e = world_[i];
        if (!e.active) continue;
        if (e.state == 1) {
            if (e.anim.done) e.active = false;
            continue;
        }
        if (!world_.OnScreen(i)) {
            e.active = false;
            continue;
        }
        if ((p.state & 0xf) == 0) {
            if (!(e.motion & 0x40)) {
                // Drifters accelerate toward the player on both axes (FUN_0040C620
                // is called with player.x - x and player.y - y).
                e.vx += Sign(p.x - e.x) * float(dt) / 20000.f;
                e.vy += Sign(p.y - e.y) * float(dt) / 20000.f;
            } else {
                float a = std::atan2(p.y - e.y, p.x - e.x);
                if (a < 0) a += 2 * kPi;
                int idx;
                if (a > 5.890486f || a < 0.392699f) { a = 0; idx = 0; }
                else if (a < 1.178097f) { a = 0.7853982f; idx = 7; }
                else if (a < 1.963495f) { a = 1.5707964f; idx = 6; }
                else if (a < 2.748894f) { a = 2.3561945f; idx = 5; }
                else if (a < 3.534292f) { a = 3.1415927f; idx = 4; }
                else if (a < 4.319690f) { a = 3.9269907f; idx = 3; }
                else if (a < 5.105088f) { a = 4.712389f; idx = 2; }
                else { a = 5.497787f; idx = 1; }
                if (!e.anim.Is(&a_.hunter[size_t(idx)]) && now_ - e.timer > 600) {
                    e.anim.Set(&a_.hunter[size_t(idx)], now_);
                    e.timer = now_;
                    e.vx = std::cos(a) * e.maxVx;
                    e.vy = std::sin(a) * e.maxVy;
                }
            }
            if (world_.Collide(kPlayer, i)) {
                KillPlayer();
                KillAlien(i);
                p.state = 1;
            }
        }
        for (int b = kShot0; b < kAlien0; ++b) {
            if (ctx_.settings->fixOriginalBugs && e.state == 1) break; // don't count one kill several times
            if (world_[b].active && world_.Collide(b, i)) {
                --e.hp;
                world_[b].active = false;
                if (e.hp < 1) KillAlien(i);
            }
        }
    }
}

// FUN_00408386
void Game::UpdateStationMissiles(double dt) {
    Entity& p = world_[kPlayer];
    for (int i = kMissile0; i < kMissile0 + 2; ++i) {
        Entity& m = world_[i];
        if (!m.active) continue;
        if (!(m.state & 1)) {
            if ((p.state & 0xf) == 0) {
                if (world_.Collide(kPlayer, i)) {
                    m.active = false;
                    KillPlayer();
                }
                SteerMissile(i, dt);
            }
        } else {
            m.vx = m.vy = 0;
            m.anim.Set(&a_.explosion[0], now_);
            if (m.anim.done) m.active = false;
        }
    }
}

// FUN_0040854C: limited-turn homing toward the player (+-45 degrees, blended over 300 ms).
void Game::SteerMissile(int i, double dt) {
    Entity& m = world_[i];
    const Entity& p = world_[kPlayer];
    float target = std::atan2(p.y - m.y, p.x - m.x);
    const float cur = std::atan2(m.vy, m.vx);
    target = std::clamp(target, -0.7853982f, 0.7853982f);
    float a = target;
    if (dt < 300) a = (float(dt) * target + float(300 - dt) * cur) / 300.f;
    m.vx = std::cos(a) * m.maxVx;
    m.vy = std::sin(a) * m.maxVy;
    if (std::fabs(a) < 0.261799f) m.anim.Set(&a_.missile0, now_);
    if (a > 0.261799f && a < 0.610865f) m.anim.Set(&a_.missileUp1, now_);
    if (a > 0.610865f) m.anim.Set(&a_.missileUp2, now_);
    if (a < -0.261799f && a > -0.610865f) m.anim.Set(&a_.missileDn1, now_);
    if (a < -0.610865f) m.anim.Set(&a_.missileDn2, now_);
}

// FUN_004064B5: the planet's rules.
void Game::CombatWorld(double dt) {
    Entity& p = world_[kPlayer];
    Entity& st = world_[kStation];
    auto& mix = *ctx_.mixer;
    const auto stationIs = [&](std::initializer_list<const Anim*> l) {
        for (auto* a : l) if (st.anim.Is(a)) return true;
        return false;
    };

    // The eye docks at the left edge 6 s after arrival.
    if (st.active && st.state == 0 && now_ - tStart_ > 6000) {
        world_.Spawn(kStation, &a_.stationClosed, 0, 60, now_);
        st.hit = {0, 58, 85, 322};
        st.vx = 0;
        st.x = 0;
        st.state |= 0x80;
    }
    if ((p.state & 0x10) && now_ - tStart_ > 4000) {
        p.motion &= ~0x10u;
        p.state &= ~0x10u;
    }
    // Once enough aliens are dead the station opens and its turrets come out.
    if (st.active && kills_ >= level_ * 50 + 50) {
        if ((st.state & 0x63) == 0) {
            tStationHit_ = now_;
            st.anim.Set(&a_.stationOpening, now_);
            st.state |= 0xa0;
            st.counter = 2;
        } else if (st.anim.Is(&a_.stationOpening) && st.anim.done && (st.state & 0x20)) {
            st.state = 0xc0;
            world_.Spawn(kStation, &a_.stationOpen, 0, 145, now_);
            st.counter = 2;
            tGunfire_ = tMissile_ = now_;
        }
        if (!(st.state & 0x20)) SpawnTurrets();
    }
    if (st.active) {
        if (now_ - tSpawnA_ > 835 - level_ * 120 - planetsVisited_ * 20 && st.anim.Is(&a_.stationClosed)) {
            SpawnDrifter();
            tSpawnA_ = now_;
        }
        if (now_ - tSpawnB_ > 5600 - level_ * 400 - planetsVisited_ * 50 &&
            stationIs({&a_.stationClosed, &a_.stationOpen, &a_.stationOpenHit})) {
            for (int k = 0; k < level_ + 1; ++k)
                if (st.anim.Is(&a_.stationClosed)) SpawnHunter();
            tSpawnB_ = now_;
        }
        if (stationIs({&a_.stationOpen, &a_.stationOpenHit})) {
            if (now_ - tGunfire_ > 2730) { FireStationLasers(); tGunfire_ = now_; }
            if (now_ - tMissile_ > 3950) { LaunchStationMissiles(); tMissile_ = now_; }
        }
    }
    UpdateMines();
    UpdateAliens(dt);
    UpdateStationMissiles(dt);

    if (st.active && (p.state & 0xf) == 0 && world_.OnScreen(kPlayer) && world_.OnScreen(kStation) &&
        world_.Collide(kPlayer, kStation))
        KillPlayer();

    // Station destroyed: big explosions and the planet's prize.
    if (st.active && st.hp < 1 && !(st.state & 1)) {
        st.state = 1;
        st.active = false;
        pending_ += 100;
        for (int i = kExpl0; i < kExpl0 + 6; ++i) {
            const float y = float((i - kExpl0) * 45 + 130);
            const float x = float(Rand() % 60 - 20);
            world_.Spawn(i, &a_.explosion[size_t(Rand() % 3)], x, y, now_);
            world_[i].counter = 2;
        }
        SpawnPickup();
        if (ctx_.settings->fixOriginalBugs) mix.Play(snd::StationDestroyed); // unreachable in the original
    }
    if (!(p.state & 4) && !st.active && !world_[kPickup].active) SpawnPickup();
    if (world_[kPickup].active && world_.Collide(kPlayer, kPickup)) {
        MapCell& c = cells_[size_t(cursorX_)][size_t(cursorY_)];
        if (c.pickup == 1) {
            if (keys_ < 4) {
                // The original overwrote the real coordinate digit with a random one,
                // so the revealed wormhole coordinates were wrong.
                if (!ctx_.settings->fixOriginalBugs) wormDigits_[size_t(keys_)] = Rand() % 9 + 1;
                ++keys_;
            }
            mix.PlayIfIdle(snd::KeyPickup);
        }
        if (c.pickup == 2) {
            weapon_ = std::min(weapon_ + 1, 3); // FUN_00401D88
            mix.PlayIfIdle(snd::WeaponPickup);
        }
        p.state = 4;
        p.vx = p.vy = 0;
        world_[kPickup].active = false;
        tExit_ = now_;
        c.flags = 0x20;
        c.px -= 29;
        c.py -= 29;
    }
    for (int i = kExpl0; i < kExpl0 + 6; ++i) {
        Entity& e = world_[i];
        if (!e.active) continue;
        if (!e.anim.anim) e.active = false;
        else if (e.anim.done && --e.counter == 0) e.active = false;
    }

    // The station's core can only be hurt once both turrets are gone.
    if (st.active && stationIs({&a_.stationOpen, &a_.stationOpenHit}) && !world_[kTurret0].active &&
        !world_[kTurret0 + 1].active) {
        for (int b = kShot0; b < kAlien0; ++b) {
            if (world_[b].active && world_.Collide(b, kStation)) {
                world_[b].active = false;
                tStationHit_ = now_;
                st.anim.Set(&a_.stationOpenHit, now_);
                --st.hp;
                mix.PlayIfIdle(snd::Zap);
            }
        }
        if (now_ - tStationHit_ > 150) st.anim.Set(&a_.stationOpen, now_);
    }

    // Electric arc that randomly sparks in front of the station.
    Entity& arc = world_[kArc];
    const bool arcStation = stationIs({&a_.stationClosed, &a_.stationOpen, &a_.stationOpenHit});
    if (st.active && !arc.active && now_ - arc.timer > arc.counter && arcStation) {
        world_.Spawn(kArc, &a_.arc, 0, 63, now_);
        arc.timer = now_;
        arc.counter = Rand() % 12000 + 1000;
    } else if (st.active && arc.active && now_ - arc.timer > arc.counter && arcStation) {
        arc.active = false;
        mix.Stop(snd::Zap);
        arc.timer = now_;
        arc.counter = Rand() % 12000 + 1000;
    }
    if (!st.active) {
        const double t = arc.timer;
        const int c = arc.counter;
        world_.Reset(kArc);
        arc.timer = t;
        arc.counter = c;
    }
    if (!arc.active || (p.state & 0xf)) {
        inZone_ = false;
    } else if (!world_.Collide(kPlayer, kZone0) && !world_.Collide(kPlayer, kZone0 + 1) && !world_.Collide(kPlayer, kZone0 + 2)) {
        if (inZone_) mix.Stop(snd::Zap);
        inZone_ = false;
    } else {
        mix.PlayIfIdle(snd::Zap, true);
        if (!inZone_) tZone_ = now_;
        else if (now_ - tZone_ > 1600) KillPlayer();
        inZone_ = true;
    }

    if (st.active && (p.state & 0xf) == 0) {
        for (int i = kLaser0; i < kLaser0 + 2; ++i) {
            if (world_[i].active && world_.Collide(kPlayer, i)) {
                world_[i].active = false;
                KillPlayer();
            }
        }
    }

    // Turrets: 11 hits each, flashing for 200 ms when struck.
    for (int t = kTurret0; t < kTurret0 + 2; ++t) {
        Entity& tu = world_[t];
        if (!tu.active) continue;
        if (tu.hp < 0) {
            tu.state = 1;
            tu.anim.Set(&a_.explosion[2], now_);
            if (tu.anim.done) tu.active = false;
        }
        if (!(tu.state & 0x100) || now_ - tu.timer < 201) {
            for (int b = kShot0; b < kAlien0; ++b) {
                if (world_[b].active && world_.Collide(b, t)) {
                    mix.Play(snd::Zap);
                    tu.state = 0x100;
                    --tu.hp;
                    tu.timer = now_;
                    world_[b].active = false;
                    if (tu.anim.Is(&a_.turretBottom)) tu.anim.Set(&a_.turretBottomHit, now_);
                    if (tu.anim.Is(&a_.turretTop)) tu.anim.Set(&a_.turretTopHit, now_);
                }
            }
        } else {
            if (tu.anim.Is(&a_.turretBottomHit)) tu.anim.Set(&a_.turretBottom, now_);
            if (tu.anim.Is(&a_.turretTopHit)) tu.anim.Set(&a_.turretTop, now_);
            tu.state &= ~0x100u;
        }
    }
    Integrate(dt);
}

// FUN_0040748F
void Game::Integrate(double dt) {
    world_.Integrate(dt);
    Entity& st = world_[kStation];
    if (st.active) {
        if (st.anim.Is(&a_.stationEye)) { if (st.x <= -223.f) st.x = -223.f; }
        else st.x = 0;
    }
    Entity& p = world_[kPlayer];
    for (int i = kMine0; i < kMine0 + 8; ++i) {
        Entity& m = world_[i];
        if (!m.active || (m.state & 1)) continue;
        m.x = std::cos(m.angle) * 70.f + p.x;
        m.y = std::sin(m.angle) * 70.f + p.y;
        m.angle += float(dt) * 0.00314159f;
    }
    Entity& f = world_[kFlame];
    switch (playerDir_) {
    case 1: f.anim.Set(&a_.flameL, now_); f.x = p.x + 49; f.y = p.y + 13; break;
    case 2: f.anim.Set(&a_.flameR, now_); f.x = p.x - 42; f.y = p.y + 14; break;
    case 4: f.anim.Set(&a_.flameU, now_); f.x = p.x + 14; f.y = p.y + 49; break;
    case 8: f.anim.Set(&a_.flameD, now_); f.x = p.x + 14; f.y = p.y - 44; break;
    default: break;
    }
    if (!(p.motion & 0x10)) {
        p.y = std::clamp(p.y, 0.f, 430.f);
        p.x = std::clamp(p.x, 0.f, 590.f);
    }
    world_.RememberPositions();
}

// FUN_00405EDD + FUN_00401BAC + overlays from FUN_0040624C.
void Game::RenderCombat() {
    DrawBitmap(backgroundId_, 0, 0);
    world_.Draw(*ctx_.renderer, now_);
    const int remaining = std::max(0, level_ * 50 + 50 - kills_);
    DrawBitmap(548, 64, 7);
    DrawDigit(remaining / 100, 154, 12, 0);
    DrawDigit(remaining / 10, 172, 12, 0);
    DrawDigit(remaining, 190, 12, 0);
    DrawBitmap(552, 247, 7);
    DrawDigit(lives_ / 10, 319, 12, 0);
    DrawDigit(lives_, 337, 12, 0);
    DrawBitmap(553, 396, 12);
    const int total = score_ + pending_;
    const int xs[5] = {491, 509, 527, 545, 563};
    const int div[5] = {10000, 1000, 100, 10, 1};
    for (int i = 0; i < 5; ++i) DrawDigit(total / div[i], xs[i], 12, 0);
    if (extraShipShown_) ctx_.renderer->DrawCentered(ctx_.assets->Bitmap(582), 320, 240);
    if ((world_[kPlayer].state & 2) && lives_ < 0 && now_ - tDeath_ > 1500) {
        DrawBitmap(550, 212, 134);
        RenderScores();
    }
}

} // namespace cosmic::game
