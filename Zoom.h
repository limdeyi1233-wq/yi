#pragma once
#include "mod/Config.h"
#include <pl/Mod.hpp>

namespace bedrock_toolbox::features {

class Zoom {
public:
    static void  init(pl::mod::ModContext& ctx, ModConfig& cfg);
    static void  shutdown();
    static void  setZooming(bool active);
    static bool  isZooming();
    static float applyFov(float baseFov);

private:
    static inline bool       sZooming = false;
    static inline ModConfig* sConfig  = nullptr;
};

} // namespace bedrock_toolbox::features
