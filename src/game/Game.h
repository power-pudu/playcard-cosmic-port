#pragma once
// Game state machine and gameplay, reconstructed from the decompiled
// COSMIC.EXE (2000, "cosmic by cube" / Playcard). Function names in comments
// refer to the original addresses (Ghidra FUN_xxxxxxxx) so every behaviour can
// be traced back to the binary. See docs/ARCHITECTURE.md for the full map.
#include "assets/AssetManager.h"
#include "audio/Mixer.h"
#include "core/Config.h"
#include "game/HiScore.h"
#include "game/World.h"
#include "input/Input.h"
#include "render/Renderer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cosmic::game {

// Sound slots, exactly as the original assigned its DirectSound buffers.
namespace snd {
inline constexpr int Intro = 0, MenuMove = 2, MenuSelect = 3, TitleMusic = 4, Wormhole = 5,
    EnterPlanet = 6, CursorMove = 7, CombatMusic = 8, AlienExplode = 9, StationDestroyed = 10,
    StationLaser = 11, KeyPickup = 12, WeaponPickup = 13, MissileLaunch = 14, PlayerDeath = 15,
    Fire = 16, Zap = 17, PodFire = 18, Beam = 19, Ending = 20, ExplodeCopies = 30; // 30..49
}

// MSVC CRT rand(): the original seeded it with time(NULL) (FUN_00413088/00412CE8).
class MsvcRand {
public:
    void Seed(uint32_t s) { state_ = s; }
    int operator()() { state_ = state_ * 214013u + 2531011u; return int((state_ >> 16) & 0x7fff); }
private:
    uint32_t state_ = 1;
};

struct MapCell {           // 0x54-byte records at 0x425640, [x][y]
    AnimState anim;
    bool used = false;     // +0x24
    bool visible = false;  // +0x28
    uint32_t flags = 0;    // +0x2C: 2 = planet, 4 = wormhole, 0x20 = exploding
    int px = 0, py = 0;    // +0x48/+0x4C
    int pickup = 0;        // +0x50: 1 = wormhole key, 2 = weapon upgrade
};

struct Context {
    Settings* settings = nullptr;
    render::Renderer* renderer = nullptr;
    audio::Mixer* mixer = nullptr;
    input::Input* input = nullptr;
    assets::AssetManager* assets = nullptr;
    std::vector<uint8_t> introData; // INTRO.AVI, empty when the copy has none
    std::string prefDir;
    std::string warp; // debug: start directly in "boss", "ending" or "level2"
    std::function<void()> requestQuit;
    std::function<void()> openSettings;
};

class Game {
public:
    explicit Game(const Context& ctx);
    ~Game();
    bool Init();

    // Advances the simulation by `dtMs` of real time (already sub-stepped by the engine).
    void Update(double dtMs, bool firstStep);
    void Render();

    bool InGameplay() const { return state_ == State::Map || state_ == State::Combat || state_ == State::Boss; }
    void QuitToTitle();
    void OnSettingsChanged();

private:
    enum class State { Intro, Title, Loading, Map, Combat, Boss, Ending, Playcard, Delay };

    // --- flow (Game.cpp) -------------------------------------------------
    void BuildAnims();
    void LoadSounds();
    void StartIntro();
    void UpdateIntro(double dt);
    void StartTitle();                  // FUN_0040D5ED / 0040D347
    void UpdateTitle();
    void NewGame();                     // FUN_004108D7 + FUN_00410822(0) + FUN_0040600E
    void Delay(double ms, std::function<void()> then); // replaces blocking Sleep() calls

    // --- sector map (Map.cpp) ----------------------------------------------
    void GenerateLevel(int level);      // FUN_00410822
    void PlacePlanet(int index);        // FUN_00410496
    void PlaceWormhole();               // FUN_00410647
    void UpdateMap();                   // FUN_00411151 / 00410A2F
    void EnterCell(int x, int y);       // FUN_0041095D
    void RenderMap();                   // FUN_00410BFF

    // --- planet combat (Combat.cpp) --------------------------------------
    void EnterPlanet();                 // FUN_004060B5
    void ResetPlayer();                 // FUN_00401EF2
    void ResetStation();                // FUN_004020CF
    void UpdateCombat(double dt, bool firstStep); // FUN_0040624C (logic part)
    void CombatWorld(double dt);        // FUN_004064B5
    void PlayerControl(double dt, bool bossMode); // FUN_00408730 / 0040C168
    void Fire();                        // FUN_00408AF1
    void SpawnShot(int dir);            // FUN_004025E3
    void SpawnMines();                  // FUN_004037D5
    void RemoveMines();                 // FUN_004038D9
    void SpawnDrifter();                // FUN_00403956
    void SpawnHunter();                 // FUN_00403AB1
    void FireStationLasers();           // FUN_004022DA
    void LaunchStationMissiles();       // FUN_00402416
    void SpawnTurrets();                // FUN_00402065
    void UpdateMines();                 // FUN_0040814C
    void UpdateAliens(double dt);       // FUN_00407A69
    void UpdateStationMissiles(double dt); // FUN_00408386
    void SteerMissile(int i, double dt);   // FUN_0040854C
    void Integrate(double dt);          // FUN_0040748F
    void KillPlayer();
    void KillAlien(int i);
    void SpawnPickup();
    void PlayExplodeSound(int i) { ctx_.mixer->Play(snd::ExplodeCopies + i % 20); } // FUN_0040812E
    void HandleDeathAndExit(bool boss);
    void RenderCombat();                // FUN_00405EDD + FUN_00401BAC
    void RenderScores();                // FUN_004019C2

    // --- final battle (Boss.cpp) ---------------------------------------------
    void EnterBoss();                   // FUN_0040AB3E
    void ResetPlayerBoss();             // FUN_0040A8C8
    void UpdateBoss(double dt, bool firstStep); // FUN_0040BF6E
    void BossWorld(double dt);          // FUN_0040AD72
    void UpdateBossMissiles(double dt); // FUN_0040BB47
    void SteerBossMissile(int i, double dt); // FUN_0040BD0D
    void FirePod();                     // FUN_0040ACD6
    void RenderBoss();

    // --- ending (Game.cpp) -------------------------------------------------
    void StartEnding();                 // FUN_00409ADF
    void RenderEnding();

    // --- helpers ---------------------------------------------------------------
    void DrawBitmap(int id, float x, float y);
    void DrawDigit(int value, int x, int y, int font); // FUN_0041036B
    void UpdateHiScore();
    int Rand() { return rand_(); }

    Context ctx_;
    World world_;
    MsvcRand rand_;
    HiScore hiscore_;
    State state_ = State::Intro;
    double now_ = 0; // game clock in ms (pauses while the settings menu is open)

    // Delay state
    double delayEnd_ = 0;
    State delayFrom_ = State::Title;
    std::function<void()> delayThen_;

    // Intro
    struct IntroPlayer;
    std::unique_ptr<IntroPlayer> intro_;

    // Title
    int titleSel_ = 1;
    bool titleShowLoading_ = false;

    // Ending
    double endingStart_ = 0;
    int endingPhase_ = 0;
    AnimState endingAnim_;

    // --- original globals ------------------------------------------------------
    int score_ = 0;            // 0x427C8C
    int pending_ = 0;          // 0x42470C score earned on the current planet
    int lives_ = 5;            // 0x427C88
    int level_ = 0;            // 0x427C90 (0..2, then the boss)
    int planetsVisited_ = 0;   // 0x4249C8
    int lastPlanet_ = -1;      // 0x422730
    int kills_ = 0;            // 0x424348
    int weapon_ = 0;           // 0x439F98 (0..3)
    int bgSeed_ = 0;           // 0x4249F4
    int alienType_ = 0;        // 0x424230
    int hiscoreShown_ = 0;     // 0x424DB0
    int shotCounter_ = 0;      // 0x424DA4
    int alienCounter_ = 0;     // 0x424DA8
    int podShotCounter_ = 0;   // 0x424DBC
    int backgroundId_ = 193;

    // map
    std::array<std::array<MapCell, 10>, 10> cells_{};
    int planetCount_ = 0;      // 0x427710
    int cursorX_ = 0, cursorY_ = 0; // 0x427714/18
    std::array<int, 4> wormDigits_{}; // 0x42771C..28
    int keys_ = 0;             // 0x42772C
    bool allRevealed_ = false; // 0x427730
    AnimState mapShip_;        // 0x428104 rotating ship
    std::array<int, 4> flickerDigits_{};

    // player (its state bits live in world_[kPlayer].state, 0x439F7C:
    // 1 dying, 2 dead, 4 leaving the planet, 0x10 arriving)
    int playerDir_ = 1;        // 0x439F94: 1 left, 2 right, 4 up, 8 down
    float accelX_ = 0.001f, accelY_ = 0.001f;
    double lastFire_ = -1e9;   // 0x439F88

    // timers (ms on the game clock)
    double tSpawnA_ = 0, tSpawnB_ = 0, tStart_ = 0, tExtraShip_ = 0, tDeath_ = 0, tExit_ = 0;
    double tGunfire_ = 0, tMissile_ = 0, tStationHit_ = 0, tZone_ = 0, tBossEnd_ = 0;
    bool extraShipShown_ = false;
    bool inZone_ = false;
    bool bossWon_ = false;

    // animations (built in BuildAnims, named after the original globals)
    struct Anims {
        Anim playerL, playerR, playerU, playerD, playerDeath;
        Anim flameL, flameR, flameU, flameD;
        Anim shotH, shotV, shotDiag1, shotDiag2;
        std::array<Anim, 7> aliens;
        std::array<Anim, 8> hunter;
        Anim mine;
        std::array<Anim, 3> explosion;
        Anim stationEye, stationClosed, stationOpening, stationOpen, stationOpenHit, stationLaser;
        Anim turretTop, turretTopHit, turretBottom, turretBottomHit;
        Anim missile0, missileUp1, missileUp2, missileDn1, missileDn2;
        Anim pickupKey, pickupWeapon, arc;
        Anim planets[10], wormhole, mapShip;
        // boss
        Anim podA, podAHit, podADead, core, coreHit;
        Anim emitterA, emitterAHit, emitterADead, emitterB, emitterBHit, emitterBDead;
        Anim body, beam, podShot;
        Anim bossMissile, bossMissileU1, bossMissileU2, bossMissileD1, bossMissileD2;
        Anim ending;
    } a_;

    static constexpr int kPickup = 15, kShot0 = 30, kAlien0 = 100, kAlienEnd = 250, kMine0 = 250,
        kPlayer = 300, kFlame = 301, kLaser0 = 330, kMissile0 = 332, kPodShot0 = 335, kStation = 350,
        kTurret0 = 351, kExpl0 = 370, kBeam0 = 377, kArc = 380, kZone0 = 381, kBoss0 = 384;
};

} // namespace cosmic::game
