#include "features/Zoom.h"
#include "mod/Offsets_1_21_130_3.h"

namespace bedrock_toolbox::features {

void Zoom::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    sConfig  = &cfg;
    sZooming = false;
    if (offsets::kSigLevelRendererPlayerGetFov.empty()) {
        ctx.logger().warn("[Zoom] Awaiting 1.21.130.3 getFov signature; ModMenu & Zoom button ready.");
    }
}

void Zoom::shutdown() {
    sZooming = false;
}

void Zoom::setZooming(bool active) {
    sZooming = active;
}

bool Zoom::isZooming() {
    return sZooming;
}

float Zoom::applyFov(float baseFov) {
    if (!sZooming || !sConfig || !sConfig->zoomEnabled) return baseFov;
    const float mult = sConfig->zoomMultiplier > 1.0f ? sConfig->zoomMultiplier : 1.0f;
    return baseFov / mult;
}

} // namespace bedrock_toolbox::features
