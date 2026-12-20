// Standalone sanity test for the planner (no Geode needed):
//   g++ -std=c++20 -O2 -Isrc tests/planner_test.cpp src/Physics.cpp src/Planner.cpp -o planner_test && ./planner_test
#include <cstdio>
#include "Planner.hpp"
using namespace pf;

static Obj spike(float x, float y = 105.f) {   // 30x30 spike on the floor, shrunk like the mod does
    Obj o; o.kind = Kind::Hazard;
    float cx = x, cy = y, h = 15.f * 0.7f;
    o.box = {cx - h, cy - h, cx + h, cy + h};
    return o;
}
static Obj block(float x, float y) {
    Obj o; o.kind = Kind::Solid; o.box = {x - 15, y - 15, x + 15, y + 15}; return o;
}
static void finish(World& w) {
    std::sort(w.objs.begin(), w.objs.end(), [](const Obj& a, const Obj& b) { return a.box.x0 < b.box.x0; });
}

static bool run(const char* name, World w, Sim s, float endX) {
    finish(w);
    Calib c; Config cfg; const float dt = 1.f / 240.f; const int stepTicks = 4;
    bool hold = false; int ticks = 0; int clicks = 0;
    while (s.x < endX && ticks < 20000) {
        if (ticks % stepTicks == 0) {
            std::vector<uint8_t> holds;
            plan(s, w, c, cfg, dt, stepTicks, 36, 6000, holds);
            if (!holds.empty()) hold = holds[0];
        }
        bool prev = s.holdPrev;
        step(s, hold, dt, w, c, cfg);
        if (hold && !prev) ++clicks;
        if (s.dead) { std::printf("[FAIL] %s: died at x=%.0f y=%.0f\n", name, s.x, s.y); return false; }
        ++ticks;
    }
    std::printf("[ OK ] %s: reached x=%.0f with %d clicks\n", name, s.x, clicks);
    return true;
}

int main() {
    bool ok = true;
    {   // cube: spikes + a block staircase
        World w;
        for (float x : {600.f, 900.f, 930.f, 1400.f}) w.objs.push_back(spike(x));
        for (float x = 1800; x < 2100; x += 30) w.objs.push_back(block(x, 105.f));
        w.objs.push_back(block(1800.f, 135.f));
        Sim s; s.x = 200; s.y = 105; s.onGround = true;
        ok &= run("cube spikes/blocks", w, s, 2600);
    }
    {   // ship: tunnel with a gap that moves up and down
        World w;
        for (int i = 0; i < 100; ++i) {
            float x = 150.f + i * 30.f;
            float gap = 220.f + 70.f * std::sin(i * 0.25f);
            w.objs.push_back(block(x, gap - 15.f - 45.f));      // floor block
            w.objs.push_back(block(x, gap + 45.f + 15.f));      // ceiling block
        }
        Sim s; s.mode = Mode::Ship; s.x = 200; s.y = 252;
        ok &= run("ship tunnel", w, s, 2800);
    }
    {   // wave: zig-zag of spikes above and below
        World w;
        for (int i = 0; i < 20; ++i) { w.objs.push_back(spike(700.f + i * 120.f, (i % 2) ? 300.f : 150.f)); }
        Sim s; s.mode = Mode::Wave; s.x = 200; s.y = 225;
        ok &= run("wave zigzag", w, s, 3200);
    }
    return ok ? 0 : 1;
}
