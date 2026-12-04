#pragma once
#include <cstdint>
#include <pl/Mod.hpp>

namespace bedrock_toolbox {

class RuntimeProbe {
public:
    static std::uintptr_t findMinecraftBase();
    static void           verifyVtables(pl::mod::ModContext& ctx);
};

} // namespace bedrock_toolbox
