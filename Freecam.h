#pragma once
#include "mod/Config.h"
#include <array>
#include <pl/Mod.hpp>

namespace bedrock_toolbox::features {

class Freecam {
public:
    static void init(pl::mod::ModContext& ctx, ModConfig& cfg);
    static void shutdown();

    static void setActive(bool active);
    static bool isActive();
    static void updatePosition(float forward, float strafe, float vertical, float deltaSeconds);
    static std::array<float, 3> getCameraOffset();

private:
    static inline bool                 sActive = false;
    static inline ModConfig*           sConfig = nullptr;
    static inline std::array<float, 3> sOffset{0.0f, 0.0f, 0.0f};
};

} // namespace bedrock_toolbox::features
