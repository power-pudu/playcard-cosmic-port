#pragma once
// Entity storage and helpers recovered from COSMIC.EXE.
//
// The original kept every game object in one static array of 420 records of
// 0xF4 bytes at 0x428130 and partitioned it by index. The port keeps the same
// partitioning so the reconstructed logic reads like the original:
//
//   15        pickup (wormhole key or weapon upgrade)       0x428F7C
//   30..99    player bullets                                 FUN_004025e3
//   100..249  aliens                                         FUN_00403956 / 00403AB1
//   250..257  orbiting mines (weapon level >= 1)             FUN_004037D5
//   300       player ship                                    0x439F20
//   301       player exhaust flame                           0x43A014
//   330,331   station lasers                                 FUN_004022DA
//   332,333   homing missiles                                FUN_00402416 / boss
//   335..348  boss pod bullets                               FUN_0040ACD6
//   350       planet station ("eye")                         0x43CEC8
//   351,352   station turrets                                FUN_00402065
//   370..375  big explosions
//   377,378   boss energy beams
//   380       electric arc, 381..383 arc hit zones
//   384..389  boss parts
#include "assets/AssetManager.h"
#include "render/Renderer.h"

#include <cstdint>
#include <span>
#include <vector>

namespace cosmic::game {

// An animation is an ordered list of RT_BITMAP resource ids (the original
// built these at load time from 32-byte surface records, FUN_00401000/00401061).
struct Anim {
    std::vector<int> frames;
};

// FUN_004010C2 / 00401209 / 0040119B: time-based animation player.
struct AnimState {
    const Anim* anim = nullptr;
    int fps = 10;
    double start = 0;
    int cur = 0;
    bool done = false; // set on the update in which the animation wrapped

    void Set(const Anim* a, double now);   // FUN_00401209: switch (no-op if same)
    void Restart(double now) { start = now; cur = 0; done = false; } // FUN_00401183
    void Update(double now);               // FUN_0040119B
    int Frame() const { return anim && !anim->frames.empty() ? anim->frames[size_t(cur) % anim->frames.size()] : 0; }
    bool Is(const Anim* a) const { return anim == a; }
};

struct IRect { int l = 0, t = 0, r = 0, b = 0; };

struct Entity {
    AnimState anim;
    bool hasAnim = false;
    float x = 0, y = 0;      // top-left, game pixels
    float lastX = 0, lastY = 0; // position at the end of the previous update ([7],[8])
    float angle = 0;         // orbit angle (mines)
    bool visible = false;    // [0x0B]
    bool active = false;     // [0x0C]
    float vx = 0, vy = 0;    // px/ms
    float maxVx = 0, maxVy = 0;
    uint32_t state = 0;      // [0x17]: 1 = dying, 2 = exploding (boss), 0x100 = hit flash
    uint32_t motion = 0;     // [0x18]: 1 = integrate velocity, 0x10 = no clamp (player), 0x40 = homing
    int hp = 0;              // [0x19] (preserved across ClearKeepStats)
    double timer = 0;        // [0x1A]
    int counter = 0;         // [0x1E] (preserved across ClearKeepStats)
    double flashTime = 0;    // boss part hit flash ([0x1C])
    bool flashing = false;   // [0x1F]
    double toggleTime = 0;   // beam / pod duty-cycle timers
    int toggleDur = 0;
    bool toggleOn = false;
    IRect hit;               // hit box relative to (x, y)
};

class World {
public:
    static constexpr int kCount = 420;

    explicit World(assets::AssetManager* assets) : assets_(assets) { ents_.resize(kCount); }

    Entity& operator[](int i) { return ents_[size_t(i)]; }
    const Entity& operator[](int i) const { return ents_[size_t(i)]; }

    void ClearAll();        // FUN_0040600E: zero every record
    void ClearKeepStats();  // FUN_0041146D: zero, but keep hp and counter
    void Reset(int i) { ents_[size_t(i)] = Entity{}; } // memset before re-use

    // FUN_00411321: (re)initialises an entity at (x, y) with `anim` playing.
    void Spawn(int i, const Anim* anim, float x, float y, double now);
    // FUN_00411436: same, but the position is offset by half the first frame.
    void SpawnCentered(int i, const Anim* anim, float x, float y, double now);

    int FrameW(const Anim* a);
    int FrameH(const Anim* a);

    bool Collide(int a, int b) const;   // FUN_0040152F
    bool OnScreen(int i);               // FUN_00401DF7
    void Integrate(double dt);          // first loop of FUN_0040748F
    void RememberPositions();           // tail of FUN_0040748F
    void Draw(render::Renderer& r, double now); // FUN_00405F08: draw + advance animations

private:
    assets::AssetManager* assets_;
    std::vector<Entity> ents_;
};

} // namespace cosmic::game
