// Hooks del juego y de cocos2d.
#include "Config.hpp"

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/ShaderLayer.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/CCTransitionFade.hpp>
#include <Geode/modify/AppDelegate.hpp>
#include <Geode/modify/LoadingLayer.hpp>

#include <algorithm>
#include <unordered_set>

using namespace geode::prelude;
using namespace opt;

// =====================================================================
// Render Scale: el PlayLayer se dibuja en un render texture mas pequeno
// y luego se estira a pantalla completa.
// =====================================================================
class RenderScaleNode : public CCNode {
    CCRenderTexture* m_rt = nullptr;
    int m_w = 0, m_h = 0;

public:
    static RenderScaleNode* create() {
        auto ret = new RenderScaleNode();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }

    ~RenderScaleNode() override { CC_SAFE_RELEASE(m_rt); }

    void visit() override {
        float s = renderScale();
        if (s >= 0.999f || !this->isVisible()) {
            CCNode::visit();
            return;
        }

        auto ws = CCDirector::sharedDirector()->getWinSize();
        int w = (std::max)(1, static_cast<int>(ws.width * s));
        int h = (std::max)(1, static_cast<int>(ws.height * s));

        if (!m_rt || w != m_w || h != m_h) {
            CC_SAFE_RELEASE(m_rt);
            m_rt = CCRenderTexture::create(w, h, kCCTexture2DPixelFormat_RGBA8888, GL_DEPTH24_STENCIL8);
            if (!m_rt) { CCNode::visit(); return; }
            m_rt->retain();
            m_rt->getSprite()->getTexture()->setAntiAliasTexParameters();
            m_w = w;
            m_h = h;
        }
        m_rt->setPosition(ws / 2);
        m_rt->setScaleX(ws.width / w);
        m_rt->setScaleY(ws.height / h);

        m_rt->beginWithClear(0, 0, 0, 1);
        CCNode::visit();
        m_rt->end();
        m_rt->visit();
    }
};

// =====================================================================
// PlayLayer: Low Detail, objetos High Detail, No Glow, Render Scale
// =====================================================================
class $modify(OptPlayLayer, PlayLayer) {
    static CCScene* scene(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        auto sc = PlayLayer::scene(level, useReplay, dontCreateObjects);
        if (!sc) return sc;

        // Solo se envuelve si hace falta, para no tocar la jerarquia de escenas en vano
        bool wantWrap = cfg().renderScale < 0.999f || (cfg().autoLow && cfg().autoLowScale < 0.999f);
        if (!wantWrap) return sc;

        if (auto pl = sc->getChildByType<PlayLayer>(0)) {
            auto wrap = RenderScaleNode::create();
            int z = pl->getZOrder();
            pl->retain();
            pl->removeFromParentAndCleanup(false);
            wrap->addChild(pl);
            pl->release();
            sc->addChild(wrap, z);
        }
        return sc;
    }

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        autoLowActive() = false;
        if (lowDetail() && level) level->m_lowDetailModeToggled = true;
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void addObject(GameObject* obj) {
        if (obj) {
            if (lowDetail() && cfg().hideHighDetail && obj->m_isHighDetail) return;
            if (noGlow()) obj->m_hasNoGlow = true;
        }
        PlayLayer::addObject(obj);
    }

    void onQuit() {
        autoLowActive() = false;
        PlayLayer::onQuit();
    }
};

// =====================================================================
// Skip Visual Triggers
// =====================================================================
static bool isVisualTrigger(int id) {
    static const std::unordered_set<int> ids = {
        1006,                   // pulse
        1520,                   // shake
        1818, 1819,             // bg effect on/off
        2904, 2905, 2907, 2909, 2910, 2911, 2912, 2913, 2914,
        2915, 2916, 2917, 2919, 2920, 2921, 2922, 2923, 2924, // shaders
    };
    return ids.contains(id);
}

class $modify(EffectGameObject) {
    void triggerObject(GJBaseGameLayer* layer, int uniqueID, gd::vector<int> const* remapKeys) {
        if (skipVisual() && PlayLayer::get() && isVisualTrigger(this->m_objectID)) return;
        EffectGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
};

// =====================================================================
// No Shaders
// =====================================================================
class $modify(ShaderLayer) {
    void visit() {
        if (noShaders()) {
            CCNode::visit();
            return;
        }
        ShaderLayer::visit();
    }
};

// =====================================================================
// No Particles / Particle Rate
// =====================================================================
static unsigned int scaledCount(unsigned int n) {
    int rate = cfg().particleRate;
    if (rate >= 100 || n == 0) return n;
    return (std::max)(1u, n * static_cast<unsigned int>(rate) / 100u);
}

class $modify(CCParticleSystemQuad) {
    bool initWithTotalParticles(unsigned int count) {
        return CCParticleSystemQuad::initWithTotalParticles(scaledCount(count));
    }
    void setTotalParticles(unsigned int count) {
        CCParticleSystemQuad::setTotalParticles(scaledCount(count));
    }
    void draw() {
        if (noParticles()) return;
        CCParticleSystemQuad::draw();
    }
};

class $modify(CCParticleSystem) {
    void update(float dt) {
        if (noParticles()) return;
        CCParticleSystem::update(dt);
    }
    void setEmissionRate(float rate) {
        int r = cfg().particleRate;
        CCParticleSystem::setEmissionRate(r >= 100 ? rate : rate * r / 100.f);
    }
};

// =====================================================================
// Lag Spike Guard
// =====================================================================
class $modify(CCScheduler) {
    void update(float dt) {
        if (cfg().lagGuard) dt = (std::min)(dt, cfg().lagMaxMs / 1000.f);
        CCScheduler::update(dt);
    }
};

// =====================================================================
// Fast Level Load
// =====================================================================
class $modify(CCTransitionFade) {
    static CCTransitionFade* create(float duration, CCScene* scene) {
        if (cfg().fastLoad) duration = (std::min)(duration, 0.05f);
        return CCTransitionFade::create(duration, scene);
    }
};

// =====================================================================
// Fast Save: no guardar al minimizar / perder el foco
// =====================================================================
static bool s_enteringBackground = false;

class $modify(AppDelegate) {
    void applicationDidEnterBackground() {
        s_enteringBackground = true;
        AppDelegate::applicationDidEnterBackground();
        s_enteringBackground = false;
    }
    void trySaveGame(bool p0) {
        if (cfg().fastSave && s_enteringBackground) return;
        AppDelegate::trySaveGame(p0);
    }
};

// =====================================================================
// Fast Startup: sin limite de FPS durante la carga inicial
// =====================================================================
static bool s_fastStartupActive = false;
static double s_savedInterval = 1.0 / 60.0;

class $modify(LoadingLayer) {
    bool init(bool fromReload) {
        if (!LoadingLayer::init(fromReload)) return false;
        if (cfg().fastStartup && !s_fastStartupActive) {
            auto dir = CCDirector::sharedDirector();
            s_savedInterval = dir->getAnimationInterval();
            dir->setAnimationInterval(1.0 / 1000.0);
            s_fastStartupActive = true;
        }
        return true;
    }
    void loadingFinished() {
        if (s_fastStartupActive) {
            CCDirector::sharedDirector()->setAnimationInterval(s_savedInterval);
            s_fastStartupActive = false;
        }
        LoadingLayer::loadingFinished();
    }
};
