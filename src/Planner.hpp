#pragma once
#include "Physics.hpp"

namespace pf {

struct PlanResult {
    bool complete = false;  // true = found a path that survives the whole horizon
    int depth = 0;          // number of macro-steps that are known-safe
};

// Depth-first search over "hold / release" decisions. Each decision lasts
// `stepTicks` physics ticks. `holds` receives the best path found.
PlanResult plan(const Sim& s0, const World& w, const Calib& c, const Config& cfg,
                float dt, int stepTicks, int maxDepth, int budget,
                std::vector<uint8_t>& holds);

// How many ticks the player survives if `hold` is simply kept constant.
int survival(Sim s, bool hold, float dt, const World& w, const Calib& c,
             const Config& cfg, int maxTicks);

} // namespace pf
