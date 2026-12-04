#pragma once
#include "mod/Config.h"
#include <pl/Mod.hpp>

namespace bedrock_toolbox {

class MenuBridge {
public:
    static void registerAll(pl::mod::ModContext& ctx, ModConfig& cfg);
    static void unregisterAll();
};

} // namespace bedrock_toolbox
