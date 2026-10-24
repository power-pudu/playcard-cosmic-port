#include "game/World.h"

#include <algorithm>
#include <cmath>

namespace cosmic::game {

void AnimState::Set(const Anim* a, double now) {
    if (anim == a) return;
    anim = a;
    cur = 0;
    start = now;
    done = false;
}

void AnimState::Update(double now) {
    if (!anim || anim->frames.empty()) return;
    const int n = int(anim->frames.size());
    long long t = (long long)(now - start);
    if (t < 0) t = 0;
    int f = int((fps * t / 1000) % n);
    done = f < cur;
    cur = f;
}

void World::ClearAll() {
    for (auto& e : ents_) e = Entity{};
}

void World::ClearKeepStats() {
    for (auto& e : ents_) {
        int hp = e.hp, counter = e.counter;
        e = Entity{};
        e.hp = hp;
        e.counter = counter;
    }
}

int World::FrameW(const Anim* a) {
    return a && !a->frames.empty() ? assets_->Bitmap(a->frames[0]).w : 0;
}
int World::FrameH(const Anim* a) {
    return a && !a->frames.empty() ? assets_->Bitmap(a->frames[0]).h : 0;
}

void World::Spawn(int i, const Anim* anim, float x, float y, double now) {
    Entity& e = ents_[size_t(i)];
    if (!e.hasAnim) {
        e.anim = AnimState{};
        e.anim.fps = 10;
        e.hasAnim = true;
    }
    e.anim.Set(anim, now);
    e.anim.Restart(now);
    e.active = true;
    e.visible = true;
    e.x = e.lastX = x;
    e.y = e.lastY = y;
    // Note: like the original, the hit box always comes from the *first* animation
    // an entity is spawned with; later Set() calls do not resize it.
    e.hit = {0, 0, FrameW(anim), FrameH(anim)};
}

void World::SpawnCentered(int i, const Anim* anim, float x, float y, double now) {
    Spawn(i, anim, x + float(FrameW(anim) / 2), y + float(FrameH(anim) / 2), now);
}

bool World::Collide(int a, int b) const {
    const Entity& A = ents_[size_t(a)];
    const Entity& B = ents_[size_t(b)];
    int ax = int(A.x), ay = int(A.y), bx = int(B.x), by = int(B.y);
    int l = std::max(A.hit.l + ax, B.hit.l + bx);
    int t = std::max(A.hit.t + ay, B.hit.t + by);
    int r = std::min(A.hit.r + ax, B.hit.r + bx);
    int bo = std::min(A.hit.b + ay, B.hit.b + by);
    return l < r && t < bo;
}

bool World::OnScreen(int i) {
    Entity& e = ents_[size_t(i)];
    if (!e.active) return false;
    const auto* a = e.anim.anim;
    float w = float(FrameW(a)), h = float(FrameH(a));
    return !(e.lastX + w < 0 || e.lastX > 640 || e.lastY + h < 0 || e.lastY > 480);
}

void World::Integrate(double dt) {
    for (auto& e : ents_) {
        if (!e.active || !(e.motion & 1)) continue;
        e.vx = std::clamp(e.vx, -e.maxVx, e.maxVx);
        e.vy = std::clamp(e.vy, -e.maxVy, e.maxVy);
        e.x += float(dt) * e.vx;
        e.y += float(dt) * e.vy;
    }
}

void World::RememberPositions() {
    for (auto& e : ents_) {
        if (!e.active) continue;
        e.lastX = e.x;
        e.lastY = e.y;
    }
}

void World::Draw(render::Renderer& r, double now) {
    for (auto& e : ents_) {
        if (!e.active || !e.visible || !e.hasAnim || !e.anim.anim) continue;
        r.Draw(assets_->Bitmap(e.anim.Frame()), e.x, e.y);
        e.anim.Update(now);
    }
}

} // namespace cosmic::game
