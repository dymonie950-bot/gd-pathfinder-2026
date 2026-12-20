#include "Pathfinder.hpp"
#include "Planner.hpp"

using namespace pf;

Pathfinder& Pathfinder::get() {
    static Pathfinder inst;
    return inst;
}

bool Pathfinder::enabled() const {
    return Mod::get()->getSettingValue<bool>("autoplay-enabled");
}

void Pathfinder::setEnabled(bool on) {
    Mod::get()->setSettingValue<bool>("autoplay-enabled", on);
}

// ------------------------------------------------------------------ level lifecycle

void Pathfinder::onLevelSetup(PlayLayer* pl) {
    m_cache.clear();
    m_built = false;
    m_label = nullptr;
    m_draw = nullptr;
    m_origTest = pl->m_isTestMode;
    m_used = false;
    m_hasPrev = false;
    m_hold = false;
    m_phase = 0;
}

void Pathfinder::onReset(PlayLayer* pl) {
    m_hasPrev = false;
    m_hold = false;
    m_planHold = false;
    m_phase = 0;
    m_used = false;
    pl->m_isTestMode = m_origTest;  // undo the "don't submit" flag from a previous bot attempt
}

void Pathfinder::onQuit() {
    m_cache.clear();
    m_built = false;
    m_label = nullptr;
    m_draw = nullptr;
    m_hasPrev = false;
    m_used = false;
}

// ------------------------------------------------------------------ object cache

static bool classify(GameObject* o, Obj& out) {
    out = Obj{};
    switch (o->m_objectType) {
        case GameObjectType::Solid:
        case GameObjectType::Slope:            out.kind = Kind::Solid; return true;   // slopes treated as blocks
        case GameObjectType::Hazard:           out.kind = Kind::Hazard; return true;
        case GameObjectType::YellowJumpPad:    out.kind = Kind::PadYellow; return true;
        case GameObjectType::PinkJumpPad:      out.kind = Kind::PadPink; return true;
        case GameObjectType::RedJumpPad:       out.kind = Kind::PadRed; return true;
        case GameObjectType::GravityPad:       out.kind = Kind::PadBlue; return true;
        case GameObjectType::YellowJumpRing:   out.kind = Kind::OrbYellow; return true;
        case GameObjectType::PinkJumpRing:     out.kind = Kind::OrbPink; return true;
        case GameObjectType::RedJumpRing:      out.kind = Kind::OrbRed; return true;
        case GameObjectType::GravityRing:      out.kind = Kind::OrbBlue; return true;
        case GameObjectType::InverseGravityPortal: out.kind = Kind::PortalGravFlip; return true;
        case GameObjectType::NormalGravityPortal:  out.kind = Kind::PortalGravNormal; return true;
        case GameObjectType::RegularSizePortal:    out.kind = Kind::PortalBig; return true;
        case GameObjectType::MiniSizePortal:       out.kind = Kind::PortalMini; return true;
        case GameObjectType::CubePortal:   out.kind = Kind::PortalMode; out.toMode = Mode::Cube; return true;
        case GameObjectType::ShipPortal:   out.kind = Kind::PortalMode; out.toMode = Mode::Ship; return true;
        case GameObjectType::BallPortal:   out.kind = Kind::PortalMode; out.toMode = Mode::Ball; return true;
        case GameObjectType::UfoPortal:    out.kind = Kind::PortalMode; out.toMode = Mode::Ufo; return true;
        case GameObjectType::WavePortal:   out.kind = Kind::PortalMode; out.toMode = Mode::Wave; return true;
        case GameObjectType::RobotPortal:  out.kind = Kind::PortalMode; out.toMode = Mode::Robot; return true;
        case GameObjectType::SpiderPortal: out.kind = Kind::PortalMode; out.toMode = Mode::Spider; return true;
        case GameObjectType::SwingPortal:  out.kind = Kind::PortalMode; out.toMode = Mode::Swing; return true;
        case GameObjectType::Modifier:
            switch (o->m_objectID) {   // speed portals
                case 200:  out.kind = Kind::PortalSpeed; out.speed = 251.16f; return true;
                case 201:  out.kind = Kind::PortalSpeed; out.speed = 311.58f; return true;
                case 202:  out.kind = Kind::PortalSpeed; out.speed = 387.42f; return true;
                case 203:  out.kind = Kind::PortalSpeed; out.speed = 468.00f; return true;
                case 1334: out.kind = Kind::PortalSpeed; out.speed = 576.00f; return true;
                default: return false;
            }
        default: return false;
    }
}

void Pathfinder::buildCache(PlayLayer* pl) {
    m_cache.clear();
    if (pl->m_objects) {
        for (auto* obj : CCArrayExt<GameObject*>(pl->m_objects)) {
            Obj proto;
            if (!obj || !classify(obj, proto)) continue;
            m_cache.push_back({obj, proto, obj->getPositionX()});
        }
    }
    std::sort(m_cache.begin(), m_cache.end(), [](Cached const& a, Cached const& b) { return a.x < b.x; });
    m_built = true;
}

void Pathfinder::buildWindow(float x, float lookahead, const pf::Config& cfg) {
    auto& objs = m_world.objs;
    objs.clear();
    auto it = std::lower_bound(m_cache.begin(), m_cache.end(), x - 150.f,
        [](Cached const& c, float v) { return c.x < v; });
    int uid = 0;
    float maxW = 30.f;
    for (; it != m_cache.end() && it->x <= x + lookahead; ++it) {
        Obj o = it->proto;
        CCRect r = it->obj->getObjectRect();
        o.box = {r.origin.x, r.origin.y, r.origin.x + r.size.width, r.origin.y + r.size.height};
        if (o.kind == Kind::Hazard) {
            float cx = (o.box.x0 + o.box.x1) * 0.5f, cy = (o.box.y0 + o.box.y1) * 0.5f;
            float hw = (o.box.x1 - o.box.x0) * 0.5f * cfg.hazardScale;
            float hh = (o.box.y1 - o.box.y0) * 0.5f * cfg.hazardScale;
            o.box = {cx - hw, cy - hh, cx + hw, cy + hh};
        }
        if (o.kind >= Kind::PadYellow && o.kind <= Kind::OrbBlue && uid < 64) o.uid = static_cast<int8_t>(uid++);
        maxW = std::max(maxW, o.box.x1 - o.box.x0);
        objs.push_back(o);
    }
    std::sort(objs.begin(), objs.end(), [](Obj const& a, Obj const& b) { return a.box.x0 < b.box.x0; });
    m_world.maxW = maxW;
}

// ------------------------------------------------------------------ reading the game

pf::Config Pathfinder::config() const {
    pf::Config cfg;
    cfg.hazardScale = static_cast<float>(Mod::get()->getSettingValue<double>("hazard-scale"));
    cfg.playerHazardHalf = static_cast<float>(Mod::get()->getSettingValue<double>("player-hazard-half"));
    return cfg;
}

static float speedFromFactor(float f) {
    if (f < 0.8f) return 251.16f;
    if (f < 1.0f) return 311.58f;
    if (f < 1.2f) return 387.42f;
    if (f < 1.45f) return 468.00f;
    return 576.00f;
}

pf::Sim Pathfinder::readState(PlayLayer* pl) const {
    PlayerObject* p = pl->m_player1;
    Sim s;
    s.x = p->getPositionX();
    s.y = p->getPositionY();
    s.vy = static_cast<float>(p->m_yVelocity);
    s.grav = p->m_isUpsideDown ? -1 : 1;
    s.mini = p->m_vehicleSize < 0.9f;
    s.onGround = p->m_isOnGround;
    s.speed = speedFromFactor(p->m_playerSpeed);
    s.holdPrev = m_hold;
    if (p->m_isShip) s.mode = Mode::Ship;
    else if (p->m_isBall) s.mode = Mode::Ball;
    else if (p->m_isBird) s.mode = Mode::Ufo;
    else if (p->m_isDart) s.mode = Mode::Wave;
    else if (p->m_isRobot) s.mode = Mode::Robot;
    else if (p->m_isSpider) s.mode = Mode::Spider;
    else if (p->m_isSwing) s.mode = Mode::Swing;
    else s.mode = Mode::Cube;
    return s;
}

// ------------------------------------------------------------------ main loop

void Pathfinder::tick(PlayLayer* pl, float dt) {
    if (!enabled()) {
        if (m_hold) setHold(pl, false);
        if (m_label) m_label->setVisible(false);
        if (m_draw) m_draw->clear();
        m_hasPrev = false;
        return;
    }
    PlayerObject* p = pl->m_player1;
    if (!p || p->m_isDead || pl->m_hasCompletedLevel || dt <= 0.f) return;
    if (pl->m_levelSettings && pl->m_levelSettings->m_platformerMode) {
        setStatus(pl, "Pathfinder: platformer levels not supported");
        return;
    }
    if (!m_built) buildCache(pl);
    m_used = true;

    Sim cur = readState(pl);
    if (m_hasPrev) m_calib.observe(m_prev, cur, m_prevHold, dt);

    const int stepTicks = static_cast<int>(Mod::get()->getSettingValue<int64_t>("step-ticks"));
    if (m_phase % std::max(1, stepTicks) == 0) replan(pl, cur, dt);
    ++m_phase;

    setHold(pl, m_planHold);
    m_prev = cur;
    m_prevHold = m_hold;
    m_hasPrev = true;
}

void Pathfinder::replan(PlayLayer* pl, const pf::Sim& cur, float dt) {
    auto* mod = Mod::get();
    const int stepTicks = static_cast<int>(mod->getSettingValue<int64_t>("step-ticks"));
    const int depth = static_cast<int>(mod->getSettingValue<int64_t>("horizon-steps"));
    const int budget = static_cast<int>(mod->getSettingValue<int64_t>("node-budget"));
    const pf::Config cfg = config();

    const float lookahead = cur.speed * dt * static_cast<float>(stepTicks * depth) + 150.f;
    buildWindow(cur.x, lookahead, cfg);
    m_calib.observeBounds(cur, m_world, cfg.playerHalf * (cur.mini ? 0.6f : 1.f));

    std::vector<uint8_t> holds;
    PlanResult res = plan(cur, m_world, m_calib, cfg, dt, stepTicks, depth, budget, holds);

    if (!holds.empty()) {
        m_planHold = holds.front() != 0;
        setStatus(pl, res.complete ? "Pathfinder: path found"
                                   : fmt::format("Pathfinder: partial path ({}/{})", res.depth, depth));
    } else {
        // Nothing survives even one decision: keep whichever input lives longest.
        int a = survival(cur, false, dt, m_world, m_calib, cfg, 240);
        int b = survival(cur, true, dt, m_world, m_calib, cfg, 240);
        m_planHold = b > a;
        setStatus(pl, "Pathfinder: no safe path (best effort)");
    }
    if (mod->getSettingValue<bool>("show-path")) drawPath(pl, cur, holds, dt, stepTicks);
    else if (m_draw) m_draw->clear();
}

void Pathfinder::setHold(PlayLayer* pl, bool hold) {
    if (hold == m_hold) return;
    m_hold = hold;
    pl->handleButton(hold, 1, true);
}

// ------------------------------------------------------------------ HUD

void Pathfinder::setStatus(PlayLayer* pl, std::string const& text) {
    if (!Mod::get()->getSettingValue<bool>("show-status")) {
        if (m_label) m_label->setVisible(false);
        return;
    }
    if (!m_label || !m_label->getParent()) {
        m_label = CCLabelBMFont::create("", "bigFont.fnt");
        m_label->setScale(0.32f);
        m_label->setOpacity(170);
        auto ws = CCDirector::get()->getWinSize();
        m_label->setPosition({ws.width / 2.f, ws.height - 12.f});
        pl->m_uiLayer->addChild(m_label, 1000);
    }
    m_label->setVisible(true);
    m_label->setString(text.c_str());
}

void Pathfinder::drawPath(PlayLayer* pl, pf::Sim s, std::vector<uint8_t> const& holds, float dt, int stepTicks) {
    if (!m_draw || !m_draw->getParent()) {
        m_draw = CCDrawNode::create();
        pl->m_objectLayer->addChild(m_draw, 1000);
    }
    m_draw->clear();
    const pf::Config cfg = config();
    CCPoint last = {s.x, s.y};
    int n = 0;
    for (uint8_t h : holds) {
        for (int t = 0; t < stepTicks && !s.dead; ++t) {
            step(s, h != 0, dt, m_world, m_calib, cfg);
            if (++n % 6 == 0) {
                CCPoint now = {s.x, s.y};
                m_draw->drawSegment(last, now, 0.8f, ccColor4F{0.2f, 1.f, 0.45f, 0.9f});
                last = now;
            }
        }
    }
}
