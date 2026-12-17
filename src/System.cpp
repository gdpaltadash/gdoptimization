// Ajustes a nivel de sistema: config, prioridad, timer, GPU, buffer de audio.
#include "Config.hpp"

#include <Windows.h>
#include <timeapi.h>
#include <Geode/fmod/fmod.hpp>

using namespace geode::prelude;

namespace opt {

Cfg& cfg() { static Cfg c; return c; }
bool& autoLowActive() { static bool b = false; return b; }

template <class T>
static T get(char const* key) { return Mod::get()->getSettingValue<T>(key); }

void reloadConfig() {
    auto& c = cfg();
    c.potato           = get<bool>("potato-mode");
    c.renderScale      = static_cast<float>(get<double>("render-scale"));
    c.lowDetail        = get<bool>("low-detail");
    c.hideHighDetail   = get<bool>("hide-high-detail");
    c.autoLow          = get<bool>("auto-low-detail");
    c.autoLowFps       = static_cast<int>(get<int64_t>("auto-low-fps"));
    c.autoLowScale     = static_cast<float>(get<double>("auto-low-render-scale"));
    c.noParticles      = get<bool>("no-particles");
    c.noGlow           = get<bool>("no-glow");
    c.noShaders        = get<bool>("no-shaders");
    c.skipVisual       = get<bool>("skip-visual-triggers");
    c.particleRate     = static_cast<int>(get<int64_t>("particle-rate"));
    c.fastSave         = get<bool>("fast-save");
    c.lagGuard         = get<bool>("lag-spike-guard");
    c.lagMaxMs         = static_cast<int>(get<int64_t>("lag-spike-max-ms"));
    c.unfocusedEnabled = get<bool>("unfocused-fps-enabled");
    c.unfocusedFps     = static_cast<int>(get<int64_t>("unfocused-fps"));
    c.smoothPacing     = get<bool>("smooth-frame-pacing");
    c.fastLoad         = get<bool>("fast-level-load");
    c.fastStartup      = get<bool>("fast-startup");
    c.largeAudio       = get<bool>("large-audio-buffer");
    c.threadPriority   = get<std::string>("thread-priority");
    c.discreteGpu      = get<bool>("discrete-gpu");
    c.frameTimes       = get<bool>("frame-times");
    c.frameGraph       = get<bool>("frame-times-graph");
    c.framePos         = get<std::string>("frame-times-position");
    c.lowFpsPause      = static_cast<int>(get<int64_t>("low-fps-pause"));
}

// ---------- Smooth Frame Pacing ----------
static void setSmoothPacing(bool on) {
    static bool active = false;
    if (on == active) return;
    active = on;
    if (on) timeBeginPeriod(1);
    else    timeEndPeriod(1);

    PROCESS_POWER_THROTTLING_STATE st{};
    st.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    // ControlMask con StateMask 0 = "nunca frenar"; ControlMask 0 = por defecto del sistema
    st.ControlMask = on ? PROCESS_POWER_THROTTLING_EXECUTION_SPEED : 0;
    st.StateMask = 0;
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &st, sizeof(st));
}

// ---------- Thread Priority ----------
// Se llama siempre desde el hilo principal, asi que GetCurrentThread() es el de GD.
static void setPriority(std::string const& p) {
    static std::string current;
    if (p == current) return;
    current = p;
    DWORD cls = NORMAL_PRIORITY_CLASS;
    int thr = THREAD_PRIORITY_NORMAL;
    if (p == "Above Normal") { cls = ABOVE_NORMAL_PRIORITY_CLASS; thr = THREAD_PRIORITY_ABOVE_NORMAL; }
    else if (p == "High")    { cls = HIGH_PRIORITY_CLASS;         thr = THREAD_PRIORITY_HIGHEST; }
    SetPriorityClass(GetCurrentProcess(), cls);
    SetThreadPriority(GetCurrentThread(), thr);
}

// ---------- Discrete GPU ----------
// Los exports NvOptimusEnablement/AmdPowerXpressRequestHighPerformance solo
// funcionan desde el .exe, no desde una DLL. En su lugar se usa la preferencia
// grafica por aplicacion de Windows (la misma que Configuracion > Pantalla > Graficos).
static void setDiscreteGpu(bool on) {
    static int state = -1;
    if (state == static_cast<int>(on)) return;
    state = on;

    wchar_t exe[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return;

    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences",
                        0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return;

    constexpr wchar_t pref[] = L"GpuPreference=2;";
    if (on) {
        RegSetValueExW(key, exe, 0, REG_SZ, reinterpret_cast<BYTE const*>(pref), sizeof(pref));
    } else {
        // Solo borra el valor si es el que puso este mod
        wchar_t buf[64]{};
        DWORD size = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(key, exe, nullptr, &type, reinterpret_cast<BYTE*>(buf), &size) == ERROR_SUCCESS &&
            type == REG_SZ && wcscmp(buf, pref) == 0) {
            RegDeleteValueW(key, exe);
        }
    }
    RegCloseKey(key);
}

void applySystemSettings(bool) {
    auto& c = cfg();
    setSmoothPacing(c.smoothPacing);
    setPriority(c.threadPriority);
    setDiscreteGpu(c.discreteGpu);
}

} // namespace opt

// ---------- Large Audio Buffer ----------
// setDSPBufferSize solo funciona antes de FMOD::System::init, asi que se
// engancha esa funcion exportada por fmod.dll.
static FMOD_RESULT systemInitHook(FMOD::System* self, int maxChannels, FMOD_INITFLAGS flags, void* extra) {
    if (Mod::get()->getSettingValue<bool>("large-audio-buffer")) {
        self->setDSPBufferSize(1024, 4);
    }
    return self->init(maxChannels, flags, extra); // llama al original
}

$on_mod(Loaded) {
    opt::reloadConfig();
    opt::applySystemSettings(true);

    if (auto fmod = GetModuleHandleW(L"fmod.dll")) {
        auto addr = GetProcAddress(fmod, "?init@System@FMOD@@QEAA?AW4FMOD_RESULT@@HIPEAX@Z");
        if (addr) {
            auto res = Mod::get()->hook(
                reinterpret_cast<void*>(addr), &systemInitHook, "FMOD::System::init",
                tulip::hook::TulipConvention::Thiscall
            );
            if (res.isErr()) log::warn("No se pudo enganchar FMOD::System::init: {}", res.unwrapErr());
        } else {
            log::warn("FMOD::System::init no encontrado; Large Audio Buffer no tendra efecto");
        }
    }
}
