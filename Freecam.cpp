#include "features/Freecam.h"
#include "mod/Offsets_1_21_130_3.h"
#include <array>
#include <cstring>
#include <mutex>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

namespace bedrock_toolbox::features {

namespace {

constexpr std::size_t kCameraOrientationOffset = 0x28;

using UpdatePlayerFromCameraFn = void (*)(void*, void*, void*);
using GetPerspectiveFn         = int (*)(void*);

UpdatePlayerFromCameraFn gUpdatePlayerOrig = nullptr;
GetPerspectiveFn         gPerspectiveOrig  = nullptr;

uintptr_t gUpdatePlayerTarget = 0;
uintptr_t gPerspectiveTarget  = 0;

std::mutex           gMutex;
void*                gSavedCamera = nullptr;
std::array<float, 4> gSavedOrientation{};
std::array<float, 4> gLastOrientation{};
void*                gLastCamera  = nullptr;
bool                 gWasActive   = false;

void updatePlayerFromCameraHook(void* camera, void* component, void* player) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gUpdatePlayerOrig) return;

    const bool active = Freecam::isActive();
    if (active && camera) {
        if (!gWasActive || gSavedCamera != camera) {
            gSavedCamera = camera;
            if (gLastCamera == camera) {
                gSavedOrientation = gLastOrientation;
            } else {
                std::memcpy(gSavedOrientation.data(),
                            static_cast<const char*>(camera) + kCameraOrientationOffset,
                            sizeof(gSavedOrientation));
            }
            gWasActive = true;
        }
        return; // 脱离相机朝向同步，保留自由视角
    }

    if (gWasActive) {
        if (camera && gSavedCamera == camera) {
            std::memcpy(static_cast<char*>(camera) + kCameraOrientationOffset,
                        gSavedOrientation.data(),
                        sizeof(gSavedOrientation));
        }
        gWasActive   = false;
        gSavedCamera = nullptr;
    }

    gUpdatePlayerOrig(camera, component, player);

    if (camera) {
        gLastCamera = camera;
        std::memcpy(gLastOrientation.data(),
                    static_cast<const char*>(camera) + kCameraOrientationOffset,
                    sizeof(gLastOrientation));
    }
}

int getPerspectiveHook(void* self) {
    const int perspective = gPerspectiveOrig ? gPerspectiveOrig(self) : 0;
    if (Freecam::isActive()) {
        return 1; // 激活时切为第三人称以便观察本体周围
    }
    return perspective;
}

} // namespace

void Freecam::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    sConfig = &cfg;
    sActive = cfg.freecamEnabled;

    gUpdatePlayerTarget = pl::memory::resolveSignature(offsets::kSigUpdatePlayerFromCamera, "libminecraftpe.so");
    if (gUpdatePlayerTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gUpdatePlayerTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&updatePlayerFromCameraHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gUpdatePlayerOrig));
        ctx.logger().info("[Freecam] Hooked UpdatePlayerFromCamera at 0x{:x}", gUpdatePlayerTarget);
    } else {
        ctx.logger().warn("[Freecam] UpdatePlayerFromCamera signature not found.");
    }

    gPerspectiveTarget = pl::memory::resolveSignature(offsets::kSigGetPerspective, "libminecraftpe.so");
    if (gPerspectiveTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gPerspectiveTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&getPerspectiveHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gPerspectiveOrig));
        ctx.logger().info("[Freecam] Hooked GetPerspective at 0x{:x}", gPerspectiveTarget);
    }
}

void Freecam::shutdown() {
    sActive      = false;
    gWasActive   = false;
    gSavedCamera = nullptr;
    gLastCamera  = nullptr;
    sOffset      = {0.0f, 0.0f, 0.0f};

    if (gUpdatePlayerTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gUpdatePlayerTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&updatePlayerFromCameraHook));
        gUpdatePlayerTarget = 0;
    }
    if (gPerspectiveTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gPerspectiveTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&getPerspectiveHook));
        gPerspectiveTarget = 0;
    }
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
