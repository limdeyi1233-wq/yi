#include "features/ElytraSwap.h"
#include "mod/Offsets_1_21_130_3.h"

namespace bedrock_toolbox::features {

void ElytraSwap::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    sConfig      = &cfg;
    sGroundTicks = 0;
    sBackup      = std::nullopt;
    if (offsets::kSigLocalPlayerNormalTick.empty()) {
        ctx.logger().warn("[ElytraSwap] Awaiting 1.21.130.3 LocalPlayer::normalTick signature; ModMenu ready.");
    }
}

void ElytraSwap::shutdown() {
    onExitWorld();
}

void ElytraSwap::onExitWorld() {
    sGroundTicks = 0;
    sBackup      = std::nullopt;
}

void ElytraSwap::onTick(bool holdingFirework, bool onGroundOrSafe, bool isGliding) {
    if (!sConfig || !sConfig->elytraSwapEnabled) return;

    if (holdingFirework) {
        sGroundTicks = 0;
        if (!sBackup.has_value()) {
            // 挂载游戏接口后在此完成胸甲槽与鞘翅互换
        }
        return;
    }

    if (!sBackup.has_value()) return;

    if (onGroundOrSafe && !isGliding) {
        ++sGroundTicks;
        if (sGroundTicks >= sConfig->elytraLandDelayTicks) {
            sBackup.reset();
            sGroundTicks = 0;
        }
    } else {
        sGroundTicks = 0;
    }
}

} // namespace bedrock_toolbox::features
