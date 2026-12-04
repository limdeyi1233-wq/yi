#include "mod/MyMod.h"
#include "features/ElytraSwap.h"
#include "features/Freecam.h"
#include "features/Zoom.h"
#include "mod/MenuBridge.h"
#include "mod/RuntimeProbe.h"
#include <pl/Config.hpp>

namespace bedrock_toolbox {

MyMod& MyMod::getInstance() {
    static MyMod instance;
    return instance;
}

bool MyMod::load(pl::mod::ModContext& ctx) {
    ctx.logger().info("Loading BedrockToolboxNative (1.21.130.3)...");
    pl::config::ConfigFile<ModConfig> cfgFile(mConfig);
    cfgFile.load();
    mConfig = cfgFile.value();
    return true;
}

bool MyMod::enable(pl::mod::ModContext& ctx) {
    // RuntimeProbe::verifyVtables(ctx);
    features::Zoom::init(ctx, mConfig);
    features::Freecam::init(ctx, mConfig);
    features::ElytraSwap::init(ctx, mConfig);
    MenuBridge::registerAll(ctx, mConfig);
    ctx.logger().info("BedrockToolboxNative enabled with ModMenu & buttons.");
    return true;
}

bool MyMod::disable(pl::mod::ModContext& /*ctx*/) {
    MenuBridge::unregisterAll();
    features::Zoom::shutdown();
    features::Freecam::shutdown();
    features::ElytraSwap::shutdown();
    return true;
}

bool MyMod::unload(pl::mod::ModContext& /*ctx*/) {
    return true;
}

} // namespace bedrock_toolbox
