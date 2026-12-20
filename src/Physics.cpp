#include "Physics.hpp"

namespace pf {

Calib::Calib() {
    auto set = [&](Mode m, float rel, float held, float jmp, float lo, float hi) {
        int i = static_cast<int>(m);
        accel[i][0] = rel; accel[i][1] = held;
        jump[i] = jmp; minVy[i] = lo; maxVy[i] = hi;
    };
    //         mode          release  hold    impulse  minVy   maxVy
    set(Mode::Cube,   -0.958f, -0.958f, 11.18f, -15.f, 1000.f);
    set(Mode::Robot,  -0.958f, -0.958f, 10.00f, -15.f, 1000.f);
    set(Mode::Ship,   -0.400f,  0.500f,  0.00f,  -8.f,    8.f);
    set(Mode::Ball,   -0.600f, -0.600f, -1.00f, -15.f, 1000.f);
    set(Mode::Spider, -0.600f, -0.600f, -1.00f, -15.f, 1000.f);
    set(Mode::Ufo,    -0.450f, -0.450f,  7.00f,  -8.f,    8.f);
    set(Mode::Wave,    0.000f,  0.000f,  0.00f, -1000.f, 1000.f);
    set(Mode::Swing,  -0.500f, -0.500f,  0.00f,  -8.f,    8.f);
}

void Calib::observe(const Sim& prev, const Sim& now, bool heldPrev, float dt) {
    if (dt <= 0.f) return;
    if (prev.mode != now.mode || prev.grav != now.grav) return;
    const float k = dt * 60.f;
    const int mi = static_cast<int>(now.mode);
    const float g = static_cast<float>(now.grav);
    const float vp = prev.vy * g, vn = now.vy * g;
    const float dv = vn - vp;
    const bool airborne = !prev.onGround && !now.onGround;
    auto ema = [](float& v, float target) { v += (target - v) * 0.08f; };

    // How far the player actually moved vs. what velocity predicts.
    if (airborne && now.mode != Mode::Wave && std::fabs(now.vy) > 4.f) {
        float ratio = (now.y - prev.y) / (now.vy * k);
        if (ratio > 0.5f && ratio < 2.f) ema(yScale, ratio);
    }

    const bool smooth = airborne && dv < 0.f && dv > -2.f * k;
    switch (now.mode) {
        case Mode::Cube: case Mode::Robot: case Mode::Ball: case Mode::Spider:
            if (smooth) { ema(accel[mi][0], dv / k); accel[mi][1] = accel[mi][0]; }
            if ((now.mode == Mode::Cube || now.mode == Mode::Robot) &&
                prev.onGround && heldPrev && vn > 4.f) ema(jump[mi], vn);
            break;
        case Mode::Ship: case Mode::Swing:
            if (airborne && std::fabs(dv) < 2.f * k && vn > minVy[mi] + 0.1f && vn < maxVy[mi] - 0.1f)
                ema(accel[mi][heldPrev ? 1 : 0], dv / k);
            break;
        case Mode::Ufo:
            if (smooth) ema(accel[mi][0], dv / k);
            else if (heldPrev && dv > 3.f) ema(jump[mi], vn);
            break;
        case Mode::Wave:
            if (std::fabs(vn) > 0.5f) {
                float ratio = std::fabs(vn) / (now.speed / 60.f);
                if (ratio > 0.3f && ratio < 4.f) ema(waveSlope[now.mini ? 1 : 0], ratio);
            }
            break;
    }
}

void Calib::observeBounds(const Sim& now, const World& w, float half) {
    if (!now.onGround) return;
    const float bottom = now.y - half, top = now.y + half;
    for (size_t i = w.first(now.x - half); i < w.objs.size(); ++i) {
        const Obj& o = w.objs[i];
        if (o.box.x0 > now.x + half) break;
        if (o.kind != Kind::Solid || o.box.x1 < now.x - half) continue;
        float edge = now.grav > 0 ? o.box.y1 - bottom : top - o.box.y0;
        if (std::fabs(edge) < 3.f) return;  // standing on a block, not the floor
    }
    if (now.grav > 0 && bottom > -50.f && bottom < 240.f) floorY = bottom;
    if (now.grav < 0 && top > 200.f && top < 1500.f) ceilY = top;
}

void step(Sim& s, bool hold, float dt, const World& w, const Calib& c, const Config& cfg) {
    const float k = dt * 60.f;
    const bool edge = hold && !s.holdPrev;
    s.holdPrev = hold;
    const float half0 = s.mini ? cfg.playerHalf * 0.6f : cfg.playerHalf;

    // ---------------------------------------------------------------- portals / pads / orbs
    Mode newMode = s.mode;
    int newGrav = 0, miniSet = -1;
    float newSpeed = s.speed, padVel = 0.f, orbVel = 0.f;
    bool blue = false;
    {
        Box pb{s.x - half0, s.y - half0, s.x + half0, s.y + half0};
        for (size_t i = w.first(pb.x0); i < w.objs.size(); ++i) {
            const Obj& o = w.objs[i];
            if (o.box.x0 > pb.x1) break;
            if (o.kind == Kind::Solid || o.kind == Kind::Hazard) continue;
            if (!overlaps(pb, o.box)) continue;
            const uint64_t bit = o.uid >= 0 ? (1ull << o.uid) : 0ull;
            auto fresh = [&]() { if (!bit || (s.used & bit)) return false; s.used |= bit; return true; };
            switch (o.kind) {
                case Kind::PortalMode: newMode = o.toMode; break;
                case Kind::PortalGravNormal: newGrav = 1; break;
                case Kind::PortalGravFlip: newGrav = -1; break;
                case Kind::PortalSpeed: newSpeed = o.speed; break;
                case Kind::PortalMini: miniSet = 1; break;
                case Kind::PortalBig: miniSet = 0; break;
                case Kind::PadYellow: if (fresh()) padVel = 16.0f; break;
                case Kind::PadPink:   if (fresh()) padVel = 10.4f; break;
                case Kind::PadRed:    if (fresh()) padVel = 19.2f; break;
                case Kind::PadBlue:   if (fresh()) blue = true; break;
                case Kind::OrbYellow: if (edge && fresh()) orbVel = 11.18f; break;
                case Kind::OrbPink:   if (edge && fresh()) orbVel = 7.2f; break;
                case Kind::OrbRed:    if (edge && fresh()) orbVel = 15.5f; break;
                case Kind::OrbBlue:   if (edge && fresh()) blue = true; break;
                default: break;
            }
        }
    }
    s.mode = newMode;
    if (newGrav != 0) s.grav = static_cast<int8_t>(newGrav);
    s.speed = newSpeed;
    if (miniSet >= 0) s.mini = (miniSet == 1);
    if (blue) s.grav = static_cast<int8_t>(-s.grav);

    float g = static_cast<float>(s.grav);
    const int mi = static_cast<int>(s.mode);
    float vr = s.vy * g;  // gravity-relative velocity (positive = away from floor)

    bool launched = false;
    if (padVel > 0.f)      { vr = padVel; launched = true; }
    else if (orbVel > 0.f) { vr = orbVel; launched = true; }
    if (launched) s.onGround = false;

    // ---------------------------------------------------------------- per-mode vertical physics
    switch (s.mode) {
        case Mode::Cube: case Mode::Robot:
            if (launched) {}
            else if (hold && s.onGround) { vr = c.jump[mi]; s.onGround = false; }
            else vr += c.accel[mi][0] * k;
            break;
        case Mode::Ship:
            vr += c.accel[mi][hold ? 1 : 0] * k;
            break;
        case Mode::Ball: case Mode::Spider:
            if (launched) {}
            else if (edge && s.onGround) {
                s.grav = static_cast<int8_t>(-s.grav); g = static_cast<float>(s.grav);
                vr = c.jump[mi]; s.onGround = false;
            } else vr += c.accel[mi][0] * k;
            break;
        case Mode::Ufo:
            if (launched) {}
            else if (edge) vr = c.jump[mi];
            else vr += c.accel[mi][0] * k;
            break;
        case Mode::Wave:
            vr = (hold ? 1.f : -1.f) * (s.speed / 60.f) * c.waveSlope[s.mini ? 1 : 0];
            break;
        case Mode::Swing:
            if (edge) { s.grav = static_cast<int8_t>(-s.grav); g = static_cast<float>(s.grav); vr = -vr; }
            vr += c.accel[mi][0] * k;
            break;
    }
    if (s.mode != Mode::Wave) vr = std::clamp(vr, c.minVy[mi], c.maxVy[mi]);
    s.vy = vr * g;

    // ---------------------------------------------------------------- movement
    s.x += s.speed * dt;
    s.y += s.vy * k * c.yScale;
    s.onGround = false;

    const float half = s.mini ? cfg.playerHalf * 0.6f : cfg.playerHalf;
    Box pb{s.x - half, s.y - half, s.x + half, s.y + half};
    const size_t start = w.first(pb.x0);

    // pass 1: landings and head-bonks on solids
    for (size_t i = start; i < w.objs.size(); ++i) {
        const Obj& o = w.objs[i];
        if (o.box.x0 >= pb.x1) break;
        if (o.kind != Kind::Solid || !overlaps(pb, o.box)) continue;
        float pLo, pHi, bLo, bHi;
        if (g > 0.f) { pLo = pb.y0; pHi = pb.y1; bLo = o.box.y0; bHi = o.box.y1; }
        else { pLo = -pb.y1; pHi = -pb.y0; bLo = -o.box.y1; bHi = -o.box.y0; }
        const float penAbove = bHi - pLo;
        const float penBelow = pHi - bLo;
        const float tol = 5.f + std::fabs(vr) * k * c.yScale;
        if (penAbove <= tol && penAbove <= penBelow) {
            if (vr <= 0.f) { s.y += g * penAbove; vr = 0.f; s.vy = 0.f; s.onGround = true; }
        } else if (penBelow <= tol) {
            if (vr > 0.f) { s.y -= g * penBelow; vr = 0.f; s.vy = 0.f; }
        }
        pb = Box{s.x - half, s.y - half, s.x + half, s.y + half};
    }

    // pass 2: anything still embedded in a solid is a wall hit
    for (size_t i = start; i < w.objs.size(); ++i) {
        const Obj& o = w.objs[i];
        if (o.box.x0 >= pb.x1) break;
        if (o.kind != Kind::Solid || !overlaps(pb, o.box)) continue;
        float ox = std::min(pb.x1, o.box.x1) - std::max(pb.x0, o.box.x0);
        float oy = std::min(pb.y1, o.box.y1) - std::max(pb.y0, o.box.y0);
        if (ox > 2.f && oy > 2.f) { s.dead = true; return; }
    }

    // hazards (spikes, saws, ...)
    const float hh = s.mini ? cfg.playerHazardHalf * 0.6f : cfg.playerHazardHalf;
    Box hb{s.x - hh, s.y - hh, s.x + hh, s.y + hh};
    for (size_t i = start; i < w.objs.size(); ++i) {
        const Obj& o = w.objs[i];
        if (o.box.x0 > hb.x1) break;
        if (o.kind == Kind::Hazard && overlaps(hb, o.box)) { s.dead = true; return; }
    }

    // floor / ceiling
    const float fl = c.floorY + half, ce = c.ceilY - half;
    if (s.y <= fl) { s.y = fl; if (s.vy < 0.f) s.vy = 0.f; if (s.grav > 0) s.onGround = true; }
    const bool ceilActive = (s.mode != Mode::Cube && s.mode != Mode::Robot) || s.grav < 0;
    if (ceilActive && s.y >= ce) { s.y = ce; if (s.vy > 0.f) s.vy = 0.f; if (s.grav < 0) s.onGround = true; }
}

} // namespace pf
