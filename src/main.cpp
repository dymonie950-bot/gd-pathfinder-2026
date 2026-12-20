#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include "Pathfinder.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Input: runs once per physics step, right before the game processes commands.
// ---------------------------------------------------------------------------
class $modify(PFGameLayer, GJBaseGameLayer) {
    void processCommands(float dt) {
        if (auto* pl = PlayLayer::get()) {
            if (static_cast<GJBaseGameLayer*>(pl) == this) Pathfinder::get().tick(pl, dt);
        }
        GJBaseGameLayer::processCommands(dt);
    }
};

// ---------------------------------------------------------------------------
// Level lifecycle + "autoplayed runs never submit" guard.
// ---------------------------------------------------------------------------
class $modify(PFPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        Pathfinder::get().onLevelSetup(this);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        Pathfinder::get().onReset(this);
    }

    void onQuit() {
        Pathfinder::get().onQuit();
        PlayLayer::onQuit();
    }

    void levelComplete() {
        // Test mode never saves progress or rewards, so a bot run can't hit leaderboards.
        if (Pathfinder::get().usedThisAttempt()) m_isTestMode = true;
        PlayLayer::levelComplete();
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        const bool before = m_isTestMode;
        if (Pathfinder::get().usedThisAttempt()) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, obj);
        m_isTestMode = before;
    }
};

// ---------------------------------------------------------------------------
// Pause-menu toggle (works on touch devices, no keyboard needed).
// ---------------------------------------------------------------------------
class $modify(PFPauseLayer, PauseLayer) {
    static std::string label() {
        return Pathfinder::get().enabled() ? "Pathfinder: ON" : "Pathfinder: OFF";
    }

    void customSetup() {
        PauseLayer::customSetup();
        auto winSize = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("pathfinder-menu"_spr);
        menu->setPosition({winSize.width - 85.f, 32.f});

        auto spr = ButtonSprite::create(label().c_str());
        spr->setScale(0.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(PFPauseLayer::onPathfinder));
        btn->setID("pathfinder-toggle"_spr);
        menu->addChild(btn);
        this->addChild(menu, 10);
    }

    void onPathfinder(CCObject* sender) {
        auto& pf = Pathfinder::get();
        pf.setEnabled(!pf.enabled());
        if (auto* btn = typeinfo_cast<CCMenuItemSpriteExtra*>(sender)) {
            if (auto* spr = typeinfo_cast<ButtonSprite*>(btn->getNormalImage())) {
                spr->setString(label().c_str());
            }
        }
    }
};
