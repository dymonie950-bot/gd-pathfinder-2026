#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <vector>
#include "Physics.hpp"

using namespace geode::prelude;

class Pathfinder {
public:
    static Pathfinder& get();

    bool enabled() const;
    void setEnabled(bool on);

    void onLevelSetup(PlayLayer* pl);   // PlayLayer::setupHasCompleted
    void onReset(PlayLayer* pl);        // PlayLayer::resetLevel
    void onQuit();                      // PlayLayer::onQuit
    void tick(PlayLayer* pl, float dt); // once per physics step

    // Autoplayed runs never count: used by the PlayLayer hooks.
    bool usedThisAttempt() const { return m_used; }
    bool origTestMode() const { return m_origTest; }

private:
    struct Cached {
        GameObject* obj;
        pf::Obj proto;
        float x;
    };

    void buildCache(PlayLayer* pl);
    void buildWindow(float x, float lookahead, const pf::Config& cfg);
    pf::Config config() const;
    pf::Sim readState(PlayLayer* pl) const;
    void replan(PlayLayer* pl, const pf::Sim& cur, float dt);
    void setHold(PlayLayer* pl, bool hold);
    void setStatus(PlayLayer* pl, std::string const& text);
    void drawPath(PlayLayer* pl, pf::Sim s, std::vector<uint8_t> const& holds, float dt, int stepTicks);

    std::vector<Cached> m_cache;
    bool m_built = false;

    pf::World m_world;
    pf::Calib m_calib;
    pf::Sim m_prev;
    bool m_hasPrev = false;
    bool m_prevHold = false;

    bool m_hold = false;      // what we are currently telling the game
    bool m_planHold = false;  // what the last plan decided
    int m_phase = 0;
    bool m_used = false;
    bool m_origTest = false;

    Ref<CCLabelBMFont> m_label;
    Ref<CCDrawNode> m_draw;
};
