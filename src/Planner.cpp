#include "Planner.hpp"
#include <unordered_set>

namespace pf {

namespace {

struct Ctx {
    const World* w = nullptr; const Calib* c = nullptr; const Config* cfg = nullptr;
    float dt = 0.f; int stepTicks = 1, maxDepth = 1, budget = 1;
    int nodes = 0, bestDepth = -1;
    std::vector<uint8_t> path, best;
    std::unordered_set<uint64_t> seen;
};

inline uint64_t mix(uint64_t h, uint64_t v) {
    return h ^ (v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2));
}

uint64_t keyOf(const Sim& s, int depth) {
    uint64_t h = static_cast<uint64_t>(depth);
    h = mix(h, static_cast<uint64_t>(static_cast<int64_t>(std::lround(s.y * 0.5f))));
    h = mix(h, static_cast<uint64_t>(static_cast<int64_t>(std::lround(s.vy * 2.f))));
    uint64_t flags = (static_cast<uint64_t>(s.mode) << 5) | ((s.grav > 0 ? 1u : 0u) << 4) |
                     ((s.holdPrev ? 1u : 0u) << 3) | ((s.onGround ? 1u : 0u) << 2) | (s.mini ? 1u : 0u);
    h = mix(h, flags);
    return mix(h, s.used);
}

bool dfs(Ctx& x, const Sim& s, int depth) {
    if (depth > x.bestDepth) { x.bestDepth = depth; x.best = x.path; }
    if (depth >= x.maxDepth) return true;
    if (++x.nodes > x.budget) return false;
    if (!x.seen.insert(keyOf(s, depth)).second) return false;

    const bool first = s.holdPrev;  // prefer keeping the current input: fewer clicks
    for (int i = 0; i < 2; ++i) {
        const bool hold = (i == 0) ? first : !first;
        Sim n = s;
        for (int t = 0; t < x.stepTicks && !n.dead; ++t) step(n, hold, x.dt, *x.w, *x.c, *x.cfg);
        if (n.dead) continue;
        x.path.push_back(hold ? 1 : 0);
        if (dfs(x, n, depth + 1)) return true;
        x.path.pop_back();
        if (x.nodes > x.budget) return false;
    }
    return false;
}

} // namespace

PlanResult plan(const Sim& s0, const World& w, const Calib& c, const Config& cfg,
                float dt, int stepTicks, int maxDepth, int budget,
                std::vector<uint8_t>& holds) {
    Ctx x{};
    x.w = &w; x.c = &c; x.cfg = &cfg; x.dt = dt;
    x.stepTicks = stepTicks; x.maxDepth = maxDepth; x.budget = budget;
    x.seen.reserve(static_cast<size_t>(budget) * 2);
    const bool ok = dfs(x, s0, 0);
    holds = ok ? x.path : x.best;
    PlanResult r;
    r.complete = ok;
    r.depth = ok ? maxDepth : std::max(0, x.bestDepth);
    return r;
}

int survival(Sim s, bool hold, float dt, const World& w, const Calib& c,
             const Config& cfg, int maxTicks) {
    int t = 0;
    for (; t < maxTicks; ++t) {
        step(s, hold, dt, w, c, cfg);
        if (s.dead) break;
    }
    return t;
}

} // namespace pf
