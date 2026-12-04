#include "features/Zoom.h"
#include "mod/Offsets_1_21_130_3.h"
#include <algorithm>
#include <cmath>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

namespace bedrock_toolbox::features {

namespace {

struct Vec2 {
    float x;
    float y;
};

using GetFovFn        = float (*)(void*, float, int);
using ApplyTurnFn     = void (*)(void*, Vec2*);
using HideHandFn      = bool (*)(void*);

GetFovFn    gGetFovOrig   = nullptr;
ApplyTurnFn gTurnOrig     = nullptr;
HideHandFn  gHideHandOrig = nullptr;

uintptr_t gGetFovTarget   = 0;
uintptr_t gTurnTarget     = 0;
uintptr_t gHideHandTarget = 0;

ModConfig* gConfig        = nullptr;
bool       gZooming       = false;
bool       gFirstFrame    = true;
bool       gAnimDone      = true;
float      gBaseFov       = 70.0f;
float      gCurrentFov    = 70.0f;

float getFovHook(void* self, float a, int enableVariableFov) {
    const float originalFov = gGetFovOrig ? gGetFovOrig(self, a, enableVariableFov) : 70.0f;

    // 过滤手臂/物品渲染用的固定 FOV (60 / 70)，只缩放世界视野
    if ((originalFov >= 69.5f && originalFov <= 70.5f) ||
        (originalFov >= 59.5f && originalFov <= 60.5f)) {
        return originalFov;
    }

    gBaseFov = originalFov;
    if (gFirstFrame) {
        gCurrentFov = originalFov;
        gFirstFrame = false;
    }

    const float mult = (gConfig && gConfig->zoomMultiplier > 1.0f) ? gConfig->zoomMultiplier : 4.0f;
    const float targetFov = originalFov / mult;

    if (gZooming && gConfig && gConfig->zoomEnabled) {
        gAnimDone   = false;
        gCurrentFov = std::lerp(gCurrentFov, targetFov, 0.25f);
        return gCurrentFov;
    }

    if (!gAnimDone) {
        gCurrentFov = std::lerp(gCurrentFov, originalFov, 0.25f);
        if (std::abs(gCurrentFov - originalFov) < 0.5f) {
            gAnimDone   = true;
            gCurrentFov = originalFov;
        }
        return gCurrentFov;
    }

    return originalFov;
}

void applyTurnDeltaHook(void* self, Vec2* delta) {
    if ((gZooming || !gAnimDone) && gBaseFov > 0.1f && delta) {
        const float ratio = std::clamp(gCurrentFov / gBaseFov, 0.05f, 1.0f);
        Vec2 scaled{delta->x * ratio, delta->y * ratio};
        if (gTurnOrig) gTurnOrig(self, &scaled);
        return;
    }
    if (gTurnOrig) gTurnOrig(self, delta);
}

bool hideItemInHandHook(void* self) {
    const bool hide = gHideHandOrig ? gHideHandOrig(self) : false;
    if (gZooming && gConfig && gConfig->zoomEnabled) return true;
    return hide;
}

} // namespace

void Zoom::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    gConfig     = &cfg;
    sConfig     = &cfg;
    gZooming    = false;
    sZooming    = false;
    gFirstFrame = true;
    gAnimDone   = true;

    gGetFovTarget = pl::memory::resolveSignature(offsets::kSigLevelRendererPlayerGetFov, "libminecraftpe.so");
    if (gGetFovTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gGetFovTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&getFovHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gGetFovOrig));
        ctx.logger().info("[Zoom] Hooked GetFov at 0x{:x}", gGetFovTarget);
    } else {
        ctx.logger().warn("[Zoom] GetFov signature not found (check MCPE 26.x version).");
    }

    gTurnTarget = pl::memory::resolveSignature(offsets::kSigLocalPlayerApplyTurnDelta, "libminecraftpe.so");
    if (gTurnTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gTurnTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&applyTurnDeltaHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gTurnOrig));
    }

    gHideHandTarget = pl::memory::resolveSignature(offsets::kSigHideItemInHand, "libminecraftpe.so");
    if (gHideHandTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gHideHandTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&hideItemInHandHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gHideHandOrig));
    }
}

void Zoom::shutdown() {
    gZooming = false;
    sZooming = false;
    if (gGetFovTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gGetFovTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&getFovHook));
        gGetFovTarget = 0;
    }
    if (gTurnTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gTurnTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&applyTurnDeltaHook));
        gTurnTarget = 0;
    }
    if (gHideHandTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gHideHandTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&hideItemInHandHook));
        gHideHandTarget = 0;
    }
}

void Zoom::setZooming(bool active) {
    if (active && !gZooming) {
        gFirstFrame = true;
        gAnimDone   = false;
    }
    gZooming = active;
    sZooming = active;
}

bool Zoom::isZooming() {
    return gZooming;
}

float Zoom::applyFov(float baseFov) {
    return baseFov;
}

} // namespace bedrock_toolbox::features
