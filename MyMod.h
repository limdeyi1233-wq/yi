#pragma once
#include "mod/Config.h"
#include <pl/Mod.hpp>

namespace bedrock_toolbox {

class MyMod {
public:
    static MyMod& getInstance();

    bool load(pl::mod::ModContext& ctx);
    bool enable(pl::mod::ModContext& ctx);
    bool disable(pl::mod::ModContext& ctx);
    bool unload(pl::mod::ModContext& ctx);

private:
    MyMod() = default;
    ModConfig mConfig;
};

} // namespace bedrock_toolbox
