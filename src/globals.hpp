#pragma once

#include <chrono>
#include <string>
#include <vector>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/render/Texture.hpp>
#include <hyprland/src/render/OpenGL.hpp>
#include <hyprland/src/config/values/types/FloatValue.hpp>
#include <hyprland/src/config/values/types/StringValue.hpp>

inline HANDLE PHANDLE = nullptr;

// Benannter Typ mit Absicht: `inline struct { ... } g_config` hätte interne
// Bindung, jede .cpp bekäme eine eigene, leere Kopie (Absturz in decoration.cpp).
struct SHFXConfig {
    SP<Config::Values::CStringValue> closeEffect;
    SP<Config::Values::CStringValue> openEffect;
    SP<Config::Values::CFloatValue>  duration;
};
inline SHFXConfig g_config;

struct SClosingAnimation {
    PHLWINDOWREF    window;
    std::string     effectName;
    float           duration;
    float           seed;
    std::chrono::steady_clock::time_point startTime;

    Vector2D        windowPos;
    Vector2D        windowSize;
    SP<Render::ITexture>    snapshotTex;

    float getProgress() const {
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - startTime).count();
        return std::clamp(elapsed / duration, 0.0f, 1.0f);
    }
};

struct SGlobalState {
    std::vector<SClosingAnimation> closingAnimations;
};

inline UP<SGlobalState> g_pGlobalState;
