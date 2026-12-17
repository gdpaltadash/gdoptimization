#pragma once
#include <Geode/Geode.hpp>
#include <string>

// Copia en cache de los ajustes, para no buscar en el mapa de settings
// dentro de hooks que se ejecutan muchas veces por frame.
struct Cfg {
    bool potato = false;
    float renderScale = 1.f;
    bool lowDetail = false;
    bool hideHighDetail = true;
    bool autoLow = false;
    int autoLowFps = 45;
    float autoLowScale = 0.75f;
    bool noParticles = false;
    bool noGlow = false;
    bool noShaders = false;
    bool skipVisual = false;
    int particleRate = 100;
    bool fastSave = false;
    bool lagGuard = false;
    int lagMaxMs = 50;
    bool unfocusedEnabled = false;
    int unfocusedFps = 15;
    bool smoothPacing = false;
    bool fastLoad = false;
    bool fastStartup = false;
    bool largeAudio = false;
    std::string threadPriority = "Normal";
    bool discreteGpu = false;
    bool frameTimes = false;
    bool frameGraph = true;
    std::string framePos = "Top Left";
    int lowFpsPause = 0;
};

namespace opt {
    Cfg& cfg();
    // true mientras Auto Low Detail se haya disparado en el nivel actual
    bool& autoLowActive();

    void reloadConfig();
    void applySystemSettings(bool force = false);

    inline bool lowDetail()   { return cfg().potato || cfg().lowDetail; }
    inline bool noParticles() { return cfg().potato || cfg().noParticles || autoLowActive(); }
    inline bool noGlow()      { return cfg().potato || cfg().noGlow; }
    inline bool skipVisual()  { return cfg().potato || cfg().skipVisual || autoLowActive(); }

    inline float renderScale() {
        float s = cfg().renderScale;
        if (autoLowActive() && cfg().autoLowScale < s) s = cfg().autoLowScale;
        return s;
    }
    // Los shaders usan sus propios render textures y no se llevan bien con
    // la render scale reducida, asi que se apagan tambien en ese caso.
    inline bool noShaders() {
        return cfg().potato || cfg().noShaders || autoLowActive() || renderScale() < 0.999f;
    }
}
