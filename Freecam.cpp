#include "features/Freecam.h"
#include "mod/Offsets_1_21_130_3.h"

namespace bedrock_toolbox::features {

void Freecam::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    sConfig = &cfg;
    sActive = cfg.freecamEnabled;
    if (offsets::kSigCameraUpdateView.empty() || offsets::kSigExtractMoveInput.empty()) {
        ctx.logger().warn("[Freecam] Awaiting 1.21.130.3 camera/input signatures; ModMenu & Soul button ready.");
    }
}

void Freecam::shutdown() {
    sActive = false;
    sOffset = {0.0f, 0.0f, 0.0f};
}

void Freecam::setActive(bool active) {
    sActive = active;
    if (!sActive) {
        sOffset = {0.0f, 0.0f, 0.0f};
    }
}

bool Freecam::isActive() {
    return sActive;
}

void Freecam::updatePosition(float forward, float strafe, float vertical, float deltaSeconds) {
    if (!sActive || !sConfig) return;
    const float speed = sConfig->freecamSpeed * 12.0f * deltaSeconds;
    sOffset[0] += strafe * speed;
    sOffset[1] += vertical * speed;
    sOffset[2] += forward * speed;
}

std::array<float, 3> Freecam::getCameraOffset() {
    return sOffset;
}

} // namespace bedrock_toolbox::features
