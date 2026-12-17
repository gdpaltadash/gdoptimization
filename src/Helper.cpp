// Nodo persistente que corre cada frame: recarga de config, Unfocused FPS,
// Auto Low Detail, Low FPS Pause y el overlay de Frame Times.
#include "Config.hpp"

#include <Geode/modify/MenuLayer.hpp>
#include <Windows.h>

#include <array>
#include <chrono>

using namespace geode::prelude;
using namespace opt;

class OptHelper : public CCNode {
    using Clock = std::chrono::steady_clock;

    Clock::time_point m_last = Clock::now();
    float m_cfgTimer = 0.f;

    // Frame times (en segundos)
    static constexpr int kSamples = 120;
    std::array<float, kSamples> m_samples{};
    int m_head = 0;
    float m_avgFt = 1.f / 60.f;
    float m_labelTimer = 0.f;

    // Unfocused FPS
    bool m_throttled = false;
    double m_savedInterval = 1.0 / 60.0;

    // Estado por nivel
    PlayLayer* m_lastPL = nullptr;
    float m_levelTime = 0.f;
    float m_lowFpsTime = 0.f;
    float m_pauseCooldown = 0.f;
    int m_lowStreak = 0;

    CCLabelBMFont* m_label = nullptr;
    CCDrawNode* m_graph = nullptr;

public:
    static OptHelper* create() {
        auto ret = new OptHelper();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }

    bool init() override {
        if (!CCNode::init()) return false;
        this->setID("optimize-helper"_spr);
        this->setZOrder(100000);

        m_label = CCLabelBMFont::create("", "bigFont.fnt");
        m_label->setScale(0.3f);
        this->addChild(m_label);

        m_graph = CCDrawNode::create();
        this->addChild(m_graph);

        this->scheduleUpdate();
        return true;
    }

    static bool windowFocused() {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }

    void update(float) override {
        auto now = Clock::now();
        float ft = std::chrono::duration<float>(now - m_last).count();
        m_last = now;
        if (ft <= 0.f) return;

        m_cfgTimer += ft;
        if (m_cfgTimer >= 0.25f) {
            m_cfgTimer = 0.f;
            reloadConfig();
            applySystemSettings();
        }

        m_samples[m_head] = ft;
        m_head = (m_head + 1) % kSamples;
        m_avgFt += (ft - m_avgFt) * 0.1f;

        this->updateUnfocused();
        this->updateLevel(ft);
        this->updateOverlay(ft);
    }

    void updateUnfocused() {
        auto dir = CCDirector::sharedDirector();
        bool limit = cfg().unfocusedEnabled && !windowFocused();
        if (limit) {
            double target = 1.0 / (std::max)(1, cfg().unfocusedFps);
            if (!m_throttled) {
                m_savedInterval = dir->getAnimationInterval();
                m_throttled = true;
            }
            if (dir->getAnimationInterval() != target) dir->setAnimationInterval(target);
        } else if (m_throttled) {
            dir->setAnimationInterval(m_savedInterval);
            m_throttled = false;
        }
    }

    static bool isPlaying(PlayLayer* pl) {
        if (!pl || !pl->m_player1 || pl->m_player1->m_isDead || pl->m_hasCompletedLevel) return false;
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        return scene && !scene->getChildByType<PauseLayer>(0);
    }

    void updateLevel(float ft) {
        auto pl = PlayLayer::get();
        if (pl != m_lastPL) {
            m_lastPL = pl;
            m_levelTime = m_lowFpsTime = m_pauseCooldown = 0.f;
            m_lowStreak = 0;
            if (!pl) autoLowActive() = false;
        }
        if (!pl || !isPlaying(pl)) { m_lowStreak = 0; return; }

        m_levelTime += ft;
        float fps = 1.f / ft;

        // Auto Low Detail: FPS medio bajo el umbral durante 1.5 s acumulados
        if (cfg().autoLow && !autoLowActive() && m_levelTime > 2.f) {
            if (1.f / m_avgFt < cfg().autoLowFps) m_lowFpsTime += ft;
            else m_lowFpsTime = (std::max)(0.f, m_lowFpsTime - ft);
            if (m_lowFpsTime > 1.5f) {
                autoLowActive() = true;
                Notification::create("Auto Low Detail activado", NotificationIcon::Info)->show();
            }
        }

        // Low FPS Pause: 2 frames seguidos por debajo del limite
        int limit = cfg().lowFpsPause;
        if (m_pauseCooldown > 0.f) m_pauseCooldown -= ft;
        if (limit > 0 && m_levelTime > 1.5f && m_pauseCooldown <= 0.f) {
            m_lowStreak = fps < limit ? m_lowStreak + 1 : 0;
            if (m_lowStreak >= 2) {
                m_lowStreak = 0;
                m_pauseCooldown = 3.f;
                pl->pauseGame(false);
            }
        }
    }

    void updateOverlay(float ft) {
        bool show = cfg().frameTimes;
        this->setVisible(show);
        if (!show) return;

        auto ws = CCDirector::sharedDirector()->getWinSize();
        constexpr float gw = 120.f, gh = 36.f, pad = 5.f;
        auto const& pos = cfg().framePos;
        bool right = pos.find("Right") != std::string::npos;
        bool bottom = pos.find("Bottom") != std::string::npos;

        float x0 = right ? ws.width - pad - gw : pad;
        float labelY = bottom ? pad + (cfg().frameGraph ? gh + 4.f : 0.f) : ws.height - pad;
        float graphY = bottom ? pad : ws.height - pad - 14.f - gh;

        m_label->setAnchorPoint({ right ? 1.f : 0.f, bottom ? 0.f : 1.f });
        m_label->setPosition({ right ? ws.width - pad : pad, labelY });

        m_labelTimer += ft;
        if (m_labelTimer >= 0.1f) {
            m_labelTimer = 0.f;
            m_label->setString(fmt::format("{:.0f} FPS  {:.2f} ms", 1.f / m_avgFt, m_avgFt * 1000.f).c_str());
        }

        m_graph->clear();
        if (!cfg().frameGraph) return;

        constexpr float maxMs = 33.3f;
        m_graph->drawRect({ x0, graphY }, { x0 + gw, graphY + gh }, { 0, 0, 0, 0.45f }, 0.f, { 0, 0, 0, 0 });
        float step = gw / (kSamples - 1);
        for (int i = 1; i < kSamples; i++) {
            float a = m_samples[(m_head + i - 1) % kSamples] * 1000.f;
            float b = m_samples[(m_head + i) % kSamples] * 1000.f;
            float ya = graphY + (std::min)(a / maxMs, 1.f) * gh;
            float yb = graphY + (std::min)(b / maxMs, 1.f) * gh;
            ccColor4F col = b > 20.f ? ccColor4F{ 1.f, 0.3f, 0.3f, 1.f } : ccColor4F{ 0.4f, 1.f, 0.5f, 1.f };
            m_graph->drawSegment({ x0 + (i - 1) * step, ya }, { x0 + i * step, yb }, 0.5f, col);
        }
    }
};

// Crea el nodo una sola vez y lo mantiene entre escenas
class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        static bool created = false;
        if (!created) {
            created = true;
            SceneManager::get()->keepAcrossScenes(OptHelper::create());
        }
        return true;
    }
};
