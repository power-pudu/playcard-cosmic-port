// Final battle above Earth (state 3 in the original): FUN_0040AB3E / 0040BF6E.
//
// Boss layout (entity: role, hit points):
//   384 lower gun pod (16)  - oscillates, fires bursts of plasma
//   385 core (50)           - only vulnerable after 384, 386, 387 and 389 are destroyed
//   386 lower beam emitter (25) - drives beam 378, vulnerable once pod 384 is down
//   387 upper beam emitter (25) - drives beam 377, vulnerable once pod 384 is down
//   388 hull (indestructible)
//   389 upper gun pod (16)  - oscillates in counter-phase
#include "game/Game.h"

#include "core/Log.h"

#include <cmath>

namespace cosmic::game {

namespace {
constexpr float kPi = 3.14159265f;
}

// FUN_0040AB3E
void Game::EnterBoss() {
    state_ = State::Boss;
    LOG_INFO("enter final battle");
    world_.ClearKeepStats();
    ctx_.mixer->StopAll();
    ctx_.mixer->Play(snd::CombatMusic, true);
    world_.Spawn(388, &a_.body, 481, 173, now_);
    world_.Spawn(385, &a_.core, 537, 181, now_);
    world_[385].hp = 50;
    world_.Spawn(386, &a_.emitterA, 463, 300, now_);
    world_[386].hp = 25;
    world_.Spawn(387, &a_.emitterB, 463, 112, now_);
    world_[387].hp = 25;
    world_.Spawn(389, &a_.podA, 543, 112, now_);
    world_[389].hp = 16;
    world_.Spawn(384, &a_.podA, 543, 300, now_);
    world_[384].hp = 16;
    for (int i = 384; i < 390; ++i) world_[i].state = 0;
    ResetPlayerBoss(); // FUN_0040AB1E
    ctx_.mixer->PlayIfIdle(snd::CombatMusic, true);
    tStart_ = tSpawnA_ = tSpawnB_ = tExtraShip_ = tGunfire_ = tBossEnd_ = tMissile_ = now_;
    world_.Spawn(kBeam0, &a_.beam, 0, 142, now_);
    world_.Spawn(kBeam0 + 1, &a_.beam, 0, 330, now_);
    bossWon_ = false;
    extraShipShown_ = false;
}

// FUN_0040A8C8: the ship starts on the left facing right and never turns here.
void Game::ResetPlayerBoss() {
    world_.Reset(kPlayer);
    world_.Spawn(kPlayer, &a_.playerR, 0, 240, now_);
    world_.Spawn(kFlame, &a_.flameR, 0, 0, now_);
    Entity& p = world_[kPlayer];
    accelX_ = accelY_ = 0.001f;
    p.maxVx = p.maxVy = 0.3f;
    playerDir_ = 2;
    p.motion = 1;
    p.vx = p.vy = 0;
    lastFire_ = -1e9;
}

// FUN_0040BF6E
void Game::UpdateBoss(double dt, bool) {
    PlayerControl(dt, true);
    BossWorld(dt);
    HandleDeathAndExit(true);
    if (state_ != State::Boss) return;
    if (bossWon_ && now_ - tBossEnd_ >= 3001) StartEnding();
}

// FUN_0040ACD6
void Game::FirePod() {
    const int i = podShotCounter_ % 14 + kPodShot0;
    ++podShotCounter_;
    world_.Spawn(i, &a_.podShot, world_[384].x, world_[384].y, now_);
    Entity& s = world_[i];
    s.motion = 1;
    s.maxVx = 0.3f;
    s.vx = -0.3f;
    s.vy = 0;
}

// FUN_0040BD0D: missiles are constrained to the left-facing quarter circle.
void Game::SteerBossMissile(int i, double dt) {
    Entity& m = world_[i];
    const Entity& p = world_[kPlayer];
    auto wrap = [](float a) { return a < 0 ? a + 2 * kPi : a; };
    float target = wrap(std::atan2(p.y - m.y, p.x - m.x));
    const float cur = wrap(std::atan2(m.vy, m.vx));
    auto clampDir = [](float a) { return a < 2.3561945f ? 2.3561945f : (a > 3.9269907f ? 3.9269907f : a); };
    target = clampDir(target);
    float a = target;
    if (dt < 300) a = clampDir((float(dt) * target + float(300 - dt) * cur) / 300.f);
    m.vx = std::cos(a) * m.maxVx;
    m.vy = std::sin(a) * m.maxVy;
    m.anim.Set(&a_.bossMissile, now_);
    if (a > 2.530727f && a < 2.879793f) m.anim.Set(&a_.bossMissileU1, now_);
    if (a < 2.530727f) m.anim.Set(&a_.bossMissileU2, now_);
    if (a > 3.403392f && a < 3.752458f) m.anim.Set(&a_.bossMissileD1, now_);
    if (a > 3.752458f) m.anim.Set(&a_.bossMissileD2, now_);
}

// FUN_0040BB47
void Game::UpdateBossMissiles(double dt) {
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
                SteerBossMissile(i, dt);
            }
        } else {
            m.vx = m.vy = 0;
            m.anim.Set(&a_.explosion[0], now_);
            if (m.anim.done) m.active = false;
        }
    }
}

// FUN_0040AD72
void Game::BossWorld(double dt) {
    Entity& p = world_[kPlayer];
    auto& mix = *ctx_.mixer;
    const bool fix = ctx_.settings->fixOriginalBugs;

    if ((p.state & 0xf) == 0) {
        auto check = [&](int from, int to) {
            for (int i = from; i < to && (p.state & 0xf) == 0; ++i)
                if (world_[i].active && world_.Collide(kPlayer, i)) KillPlayer();
        };
        check(kBoss0, kBoss0 + 8);       // hull and parts
        check(kBeam0, kBeam0 + 2);       // energy beams
        check(kPodShot0, kPodShot0 + 14);// plasma bursts
    }

    // Beam duty cycles (on 1-3 s, off 4-6 s) while their emitter survives.
    const int offDur = Rand() % 2000 + 4000;
    const int onDur = Rand() % 2000 + 1000;
    auto cycleBeam = [&](int beam, int emitter) {
        Entity& b = world_[beam];
        const Entity& e = world_[emitter];
        if (!e.active || e.state != 0) return;
        if (b.active && now_ - b.toggleTime > b.toggleDur) {
            b.active = false;
            b.toggleTime = now_;
            b.toggleDur = offDur;
            mix.Stop(snd::Beam);
        } else if (!b.active && now_ - b.toggleTime > b.toggleDur) {
            b.active = true;
            b.toggleTime = now_;
            b.toggleDur = onDur;
            mix.Play(snd::Beam);
        }
    };
    cycleBeam(kBeam0, 387);
    cycleBeam(kBeam0 + 1, 386);

    // Homing missiles from the hull every 5 s while the core lives.
    if (world_[385].active && now_ - tMissile_ > 5000) {
        mix.Play(snd::MissileLaunch);
        tMissile_ = now_;
        for (int k = 0; k < 2; ++k) {
            const int i = kMissile0 + k;
            world_.Spawn(i, &a_.bossMissile, 600, k == 0 ? 180.f : 250.f, now_);
            Entity& m = world_[i];
            m.motion = 1;
            m.state = 0;
            m.vx = -0.4f;
            m.vy = 0;
            m.maxVx = m.maxVy = 0.4f;
        }
    }
    UpdateBossMissiles(dt);

    // Gun pods bob up and down in counter-phase.
    if (world_[384].active) world_[384].y = std::sin(float(now_) * kPi / 2000.f) * 170.f + 190.f;
    if (world_[389].active) world_[389].y = std::sin(float(now_) * kPi / 2000.f + kPi) * 170.f + 190.f;

    // Lower pod fires 5 shots/s for 3 s, then rests 6 s.
    Entity& pod = world_[384];
    if (pod.active && !(pod.state & 1)) {
        if (pod.toggleOn && now_ - pod.toggleTime > pod.toggleDur) { pod.toggleOn = false; pod.toggleTime = now_; pod.toggleDur = 6000; }
        if (!pod.toggleOn && now_ - pod.toggleTime > pod.toggleDur) { pod.toggleOn = true; pod.toggleTime = now_; pod.toggleDur = 3000; }
        if (pod.toggleOn && now_ - tGunfire_ > 200) {
            FirePod();
            mix.Play(snd::PodFire);
            tGunfire_ = now_;
        }
    }

    // Damage.
    for (int k = kBoss0; k < kBoss0 + 8; ++k) {
        if (k == 388) continue;
        Entity& e = world_[k];
        if (!e.active) continue;
        if ((e.state & 2) && e.anim.Is(&a_.explosion[1]) && e.anim.done) e.active = false;
        for (int b = kShot0; b < kAlien0; ++b) {
            if (!world_[b].active || e.state != 0 || !world_.Collide(b, k)) continue;
            world_[b].active = false;
            if (k == 384 || k == 389) {
                --e.hp;
                e.flashing = true;
                e.flashTime = now_;
                e.anim.Set(&a_.podAHit, now_);
                pending_ += 5;
                mix.Play(snd::Zap);
                if (e.hp < 1) {
                    pending_ += 50;
                    e.state = 1;
                    e.anim.Set(&a_.podADead, now_);
                }
            }
            if (k == 385 && world_[384].state && world_[389].state && world_[386].state && world_[387].state) {
                --e.hp;
                e.flashing = true;
                e.flashTime = now_;
                e.anim.Set(&a_.coreHit, now_);
                mix.Play(snd::Zap);
                if (e.hp < 1) {
                    pending_ += 1005;
                    tBossEnd_ = now_;
                    bossWon_ = true;
                    e.state = 1;
                    for (int j = kBoss0; j < kBoss0 + 8; ++j) {
                        world_[j].anim.Set(&a_.explosion[1], now_);
                        world_[j].state = 2;
                    }
                    for (int j = kExpl0; j < kExpl0 + 6; ++j) {
                        const float y = float(Rand() % 280 + 80);
                        const float x = float(Rand() % 60 + 480);
                        world_.Spawn(j, &a_.explosion[size_t(Rand() % 3)], x, y, now_);
                    }
                } else {
                    pending_ += 5;
                }
            }
            if ((k == 386 || k == 387) && world_[384].state != 0) {
                --e.hp;
                e.flashing = true;
                e.flashTime = now_;
                mix.Play(snd::Zap);
                pending_ += 5;
                e.anim.Set(k == 386 ? &a_.emitterAHit : &a_.emitterBHit, now_);
                if (e.hp < 1) {
                    pending_ += 100;
                    e.state = 1;
                    e.anim.Set(k == 386 ? &a_.emitterADead : &a_.emitterBDead, now_);
                    // The original always switched off the lower beam (378), so the
                    // upper beam could stay on forever after its emitter died.
                    world_[fix ? (k == 386 ? kBeam0 + 1 : kBeam0) : kBeam0 + 1].active = false;
                    if (fix) mix.Stop(snd::Beam);
                }
            }
        }
        if (e.state == 0 && e.flashing && now_ - e.flashTime > 200) {
            if (k == 384 || k == 389) e.anim.Set(&a_.podA, now_);
            if (k == 385) e.anim.Set(&a_.core, now_);
            if (k == 386) e.anim.Set(&a_.emitterA, now_);
            if (k == 387) e.anim.Set(&a_.emitterB, now_);
            e.flashing = false;
            e.flashTime = now_;
        }
    }
    for (int i = kExpl0; i < kExpl0 + 6; ++i)
        if (world_[i].active && world_[i].anim.done) world_[i].active = false;
    if (world_[388].active && world_[388].anim.Is(&a_.explosion[1]) && world_[388].anim.done) world_[388].active = false;
    Integrate(dt);
}

void Game::RenderBoss() {
    DrawBitmap(583, 0, 0);
    world_[kFlame].active = false; // FUN_0040AAE9 hides the exhaust in this stage
    world_.Draw(*ctx_.renderer, now_);
    DrawBitmap(552, 247, 7);
    DrawDigit(lives_ / 10, 319, 12, 0);
    DrawDigit(lives_, 337, 12, 0);
    DrawBitmap(553, 396, 12);
    const int total = score_ + pending_;
    const int xs[5] = {491, 509, 527, 545, 563};
    const int div[5] = {10000, 1000, 100, 10, 1};
    for (int i = 0; i < 5; ++i) DrawDigit(total / div[i], xs[i], 12, 0);
    if ((world_[kPlayer].state & 2) && lives_ < 0 && now_ - tDeath_ > 1500) {
        DrawBitmap(550, 212, 134);
        RenderScores();
    }
}

} // namespace cosmic::game
