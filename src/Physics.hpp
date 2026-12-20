#pragma once
// Pure C++ physics model used by the planner. No Geode / Cocos headers in here,
// so it can be unit-tested on any machine (see tests/ in the repo root).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pf {

enum class Mode : uint8_t { Cube, Ship, Ball, Ufo, Wave, Robot, Spider, Swing };
constexpr int kModeCount = 8;

struct Box { float x0, y0, x1, y1; };

inline bool overlaps(const Box& a, const Box& b) {
    return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0;
}

enum class Kind : uint8_t {
    Solid, Hazard,
    PadYellow, PadPink, PadRed, PadBlue,
    OrbYellow, OrbPink, OrbRed, OrbBlue,
    PortalMode, PortalGravNormal, PortalGravFlip, PortalSpeed, PortalMini, PortalBig
};

struct Obj {
    Box box{};
    Kind kind = Kind::Solid;
    Mode toMode = Mode::Cube;  // PortalMode only
    float speed = 0.f;         // PortalSpeed only (units / second)
    int8_t uid = -1;           // pads + orbs only (0..63), tracks "already used"
};

struct Config {
    float hazardScale = 0.7f;       // hazard hitboxes are shrunk to this fraction
    float playerHazardHalf = 6.f;   // half-size of the player's hazard hitbox
    float playerHalf = 15.f;        // half-size of the player's solid hitbox
};

struct Sim {
    float x = 0.f, y = 0.f;
    float vy = 0.f;            // world-space, units per 60Hz frame (GD convention)
    float speed = 311.58f;     // horizontal units / second
    Mode mode = Mode::Cube;
    int8_t grav = 1;           // +1 normal, -1 flipped
    bool mini = false;
    bool onGround = false;
    bool holdPrev = false;
    bool dead = false;
    uint64_t used = 0;         // bitmask of used pads/orbs
};

struct World;

// Physics constants. Defaults are close to GD's real values and are refined
// at runtime from what the game actually does (see Calib::observe).
struct Calib {
    float accel[kModeCount][2];   // gravity-relative accel [mode][holding]
    float jump[kModeCount];       // gravity-relative impulse velocity
    float minVy[kModeCount];
    float maxVy[kModeCount];
    float waveSlope[2] = {1.f, 1.f};
    float yScale = 1.f;
    float floorY = 90.f;
    float ceilY = 390.f;

    Calib();
    void observe(const Sim& prev, const Sim& now, bool heldPrev, float dt);
    void observeBounds(const Sim& now, const World& w, float half);
};

struct World {
    std::vector<Obj> objs;   // sorted by box.x0
    float maxW = 60.f;

    size_t first(float x) const {
        auto it = std::lower_bound(objs.begin(), objs.end(), x - maxW,
            [](const Obj& o, float v) { return o.box.x0 < v; });
        return static_cast<size_t>(it - objs.begin());
    }
};

void step(Sim& s, bool hold, float dt, const World& w, const Calib& c, const Config& cfg);

} // namespace pf
