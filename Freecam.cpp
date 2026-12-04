#include "features/Freecam.h"
#include "mod/Offsets_1_21_130_3.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

namespace bedrock_toolbox::features {

namespace {

constexpr std::size_t   kCameraOrientationOffset     = 0x28;
constexpr std::size_t   kClientInstanceLevelRenderer = 0x1B8;
constexpr std::size_t   kLevelRendererPlayer         = 0x430;
constexpr std::size_t   kLevelRendererPlayerCamPos   = 0x614;
constexpr std::size_t   kActorEntityContext          = 0x8;
constexpr std::uint32_t kMoveInputComponentId        = 0x018B1887;

struct Vec2 { float x, y; };
struct Vec3 { float x, y, z; };

struct MoveInputStateRaw {
    std::uint32_t flags;
    Vec2          analogMove;
    std::uint8_t  pad[4];
};

struct MoveInputComponentRaw {
    MoveInputStateRaw inputState;
    MoveInputStateRaw rawInputState;
    std::uint8_t      holdAutoJumpTicks;
    std::uint8_t      pad[3];
    Vec2              move;
    Vec2              lookDelta;
    Vec2              interactDir;
    Vec3              displacement;
    Vec3              displacementDelta;
    Vec3              cameraOrientation;
    std::uint16_t     flags;
    std::uint8_t      paddling[2];
};

template <typename T>
inline T readField(const void* ptr, std::size_t offset) {
    T val{};
    std::memcpy(&val, static_cast<const char*>(ptr) + offset, sizeof(T));
    return val;
}

MoveInputComponentRaw* getMoveInput(void* localPlayer) {
    if (!localPlayer) return nullptr;
    const void* ctx      = static_cast<const char*>(localPlayer) + kActorEntityContext;
    const void* registry = readField<const void*>(ctx, 0x8);
    if (!registry) return nullptr;

    const auto* buckets    = readField<const std::size_t*>(registry, 0x38);
    const auto* bucketsEnd = readField<const std::size_t*>(registry, 0x40);
    const char* nodes      = readField<const char*>(registry, 0x50);
    const char* nodesEnd   = readField<const char*>(registry, 0x58);
    if (!buckets || bucketsEnd <= buckets || !nodes || nodesEnd <= nodes) return nullptr;

    const std::size_t bucketCount = static_cast<std::size_t>(bucketsEnd - buckets);
    if (bucketCount == 0 || (bucketCount & (bucketCount - 1)) != 0) return nullptr;

    const std::size_t nodeCount = static_cast<std::size_t>(nodesEnd - nodes) / 0x20;
    std::size_t index = buckets[(bucketCount - 1) & kMoveInputComponentId];
    const void* storage = nullptr;
    for (std::size_t rem = nodeCount; rem && index < nodeCount; --rem) {
        const char* node = nodes + index * 0x20;
        if (readField<std::uint32_t>(node, 0x8) == kMoveInputComponentId) {
            storage = readField<const void*>(node, 0x10);
            break;
        }
        index = readField<std::size_t>(node, 0x0);
    }
    if (!storage) return nullptr;

    const std::uint32_t entity = readField<std::uint32_t>(ctx, 0x10);
    const std::uint32_t idx    = entity & 0x3FFFFu;
    const std::uint32_t gen    = entity & 0xFFFC0000u;

    const auto* spBegin = readField<const std::uint32_t* const*>(storage, 0x8);
    const auto* spEnd   = readField<const std::uint32_t* const*>(storage, 0x10);
    const std::size_t spPage = idx / 2048u;
    if (!spBegin || spEnd <= spBegin || spPage >= static_cast<std::size_t>(spEnd - spBegin)) return nullptr;
    const std::uint32_t* sparse = spBegin[spPage];
    if (!sparse) return nullptr;

    const std::uint32_t packed = sparse[idx % 2048u];
    if ((packed ^ gen) >= 0x3FFFFu) return nullptr;
    const std::uint32_t pIdx = packed & 0x3FFFFu;

    auto* const* plBegin = readField<MoveInputComponentRaw* const*>(storage, 0x50);
    auto* const* plEnd   = readField<MoveInputComponentRaw* const*>(storage, 0x58);
    const std::size_t plPage = pIdx / 128u;
    if (!plBegin || plEnd <= plBegin || plPage >= static_cast<std::size_t>(plEnd - plBegin)) return nullptr;
    MoveInputComponentRaw* payload = plBegin[plPage];
    return payload ? payload + (pIdx % 128u) : nullptr;
}

using UpdatePlayerFromCameraFn = void (*)(void*, void*, void*);
using GetPerspectiveFn         = int (*)(void*);
using ClientInstanceUpdateFn   = void* (*)(void*, bool);
using NormalTickFn             = void (*)(void*);
using GetLocalPlayerFn         = void* (*)(void*);

UpdatePlayerFromCameraFn gUpdatePlayerOrig = nullptr;
GetPerspectiveFn         gPerspectiveOrig  = nullptr;
ClientInstanceUpdateFn   gClientUpdateOrig = nullptr;
NormalTickFn             gNormalTickOrig   = nullptr;
GetLocalPlayerFn         gGetLocalPlayer   = nullptr;

uintptr_t gUpdatePlayerTarget = 0;
uintptr_t gPerspectiveTarget  = 0;
uintptr_t gClientUpdateTarget = 0;
uintptr_t gNormalTickTarget   = 0;
ModConfig* gConfig = nullptr;

std::atomic<bool>  gActive{false};
std::atomic<void*> gLocalPlayerPtr{nullptr};
std::atomic<float> gOffX{0.0f};
std::atomic<float> gOffY{0.0f};
std::atomic<float> gOffZ{0.0f};

std::array<float, 4> gCurQuat{0.0f, 0.0f, 0.0f, 1.0f};
std::array<float, 4> gSavedOrientation{};
void*                gSavedCamera = nullptr;
bool                 gWasActive   = false;
auto                 gLastTick    = std::chrono::steady_clock::now();

inline void* getLevelRendererPlayer(void* client) {
    if (!client) return nullptr;
    void* levelRenderer = readField<void*>(client, kClientInstanceLevelRenderer);
    if (!levelRenderer) return nullptr;
    return readField<void*>(levelRenderer, kLevelRendererPlayer);
}

void normalTickHook(void* actor) {
    const bool active = gActive.load(std::memory_order_relaxed);
    if (!active || actor != gLocalPlayerPtr.load(std::memory_order_relaxed)) {
        if (gNormalTickOrig) gNormalTickOrig(actor);
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    const float dt = std::clamp(std::chrono::duration<float>(now - gLastTick).count(), 0.01f, 0.1f);
    gLastTick = now;

    if (auto* input = getMoveInput(actor)) {
        const std::uint32_t rawFlags = input->rawInputState.flags;
        float strafe  = input->rawInputState.analogMove.x;
        float forward = input->rawInputState.analogMove.y;
        if (strafe == 0.0f && forward == 0.0f) {
            strafe  = input->move.x;
            forward = input->move.y;
        }
        if (rawFlags & (1u << 13)) forward += 1.0f;
        if (rawFlags & (1u << 14)) forward -= 1.0f;
        if (rawFlags & (1u << 15)) strafe  -= 1.0f;
        if (rawFlags & (1u << 16)) strafe  += 1.0f;

        float vertical = 0.0f;
        if (rawFlags & (1u << 7)) vertical += 1.0f;
        if (rawFlags & (1u << 0)) vertical -= 1.0f;

        const float x = gCurQuat[0], y = gCurQuat[1], z = gCurQuat[2], w = gCurQuat[3];
        const float fx = -2.0f * (x * z + w * y);
        const float fy = -2.0f * (y * z - w * x);
        const float fz = -(1.0f - 2.0f * (x * x + y * y));

        const float rx = 1.0f - 2.0f * (y * y + z * z);
        const float ry = 2.0f * (x * y + w * z);
        const float rz = 2.0f * (x * z - w * y);

     const float mult  = (gConfig && gConfig->freecamSpeed > 0.05f)
                                ? gConfig->freecamSpeed : 1.0f;
        const float speed = 14.0f * mult * dt;

        gOffX.store(gOffX.load(std::memory_order_relaxed) + (fx * forward + rx * strafe) * speed, std::memory_order_relaxed);
        gOffY.store(gOffY.load(std::memory_order_relaxed) + (fy * forward + ry * strafe + vertical) * speed, std::memory_order_relaxed);
        gOffZ.store(gOffZ.load(std::memory_order_relaxed) + (fz * forward + rz * strafe) * speed, std::memory_order_relaxed);

        input->move = {0.0f, 0.0f};
        input->displacement = {0.0f, 0.0f, 0.0f};
        input->displacementDelta = {0.0f, 0.0f, 0.0f};
        input->inputState.analogMove = {0.0f, 0.0f};
        input->inputState.flags = 0;
        input->flags = static_cast<std::uint16_t>((input->flags & ~0x1Fu) | (1u << 6));
    }

    if (gNormalTickOrig) gNormalTickOrig(actor);

    if (auto* input = getMoveInput(actor)) {
        input->move = {0.0f, 0.0f};
        input->displacement = {0.0f, 0.0f, 0.0f};
        input->displacementDelta = {0.0f, 0.0f, 0.0f};
        input->flags = static_cast<std::uint16_t>((input->flags & ~0x1Fu) | (1u << 6));
    }
}

void* clientInstanceUpdateHook(void* client, bool a2) {
    void* ret = gClientUpdateOrig ? gClientUpdateOrig(client, a2) : nullptr;
    if (!gActive.load(std::memory_order_relaxed)) {
        return ret;
    }

    if (gGetLocalPlayer && client) {
        gLocalPlayerPtr.store(gGetLocalPlayer(client), std::memory_order_relaxed);
    }
    if (void* lrp = getLevelRendererPlayer(client)) {
        auto* camPos = reinterpret_cast<Vec3*>(static_cast<char*>(lrp) + kLevelRendererPlayerCamPos);
        camPos->x += gOffX.load(std::memory_order_relaxed);
        camPos->y += gOffY.load(std::memory_order_relaxed);
        camPos->z += gOffZ.load(std::memory_order_relaxed);
    }
    return ret;
}

void updatePlayerFromCameraHook(void* camera, void* component, void* player) {
    if (!gUpdatePlayerOrig) return;

    const bool active = gActive.load(std::memory_order_relaxed);
    if (!active && !gWasActive) {
        gUpdatePlayerOrig(camera, component, player);
        return;
    }

    if (active && camera) {
        std::memcpy(gCurQuat.data(),
                    static_cast<const char*>(camera) + kCameraOrientationOffset,
                    sizeof(gCurQuat));
        if (!gWasActive || gSavedCamera != camera) {
            gSavedCamera      = camera;
            gSavedOrientation = gCurQuat;
            gWasActive        = true;
        }
        return;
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
}

int getPerspectiveHook(void* self) {
    if (gActive.load(std::memory_order_relaxed)) return 1;
    return gPerspectiveOrig ? gPerspectiveOrig(self) : 0;
}

} // namespace

void Freecam::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    sConfig = &cfg;
    gConfig = &cfg;
    sActive = cfg.freecamEnabled;
    gActive.store(sActive, std::memory_order_relaxed);
    gLastTick = std::chrono::steady_clock::now();

    gGetLocalPlayer = reinterpret_cast<GetLocalPlayerFn>(
        pl::memory::resolveSignature(offsets::kSigClientInstanceGetLocalPlayer, "libminecraftpe.so"));

    gNormalTickTarget = pl::memory::resolveSignature(offsets::kSigLocalPlayerNormalTick, "libminecraftpe.so");
    if (gNormalTickTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gNormalTickTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&normalTickHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gNormalTickOrig));
    }

    gClientUpdateTarget = pl::memory::resolveSignature(offsets::kSigClientInstanceUpdate, "libminecraftpe.so");
    if (gClientUpdateTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gClientUpdateTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&clientInstanceUpdateHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gClientUpdateOrig));
    }

    gUpdatePlayerTarget = pl::memory::resolveSignature(offsets::kSigUpdatePlayerFromCamera, "libminecraftpe.so");
    if (gUpdatePlayerTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gUpdatePlayerTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&updatePlayerFromCameraHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gUpdatePlayerOrig));
    }

    gPerspectiveTarget = pl::memory::resolveSignature(offsets::kSigGetPerspective, "libminecraftpe.so");
    if (gPerspectiveTarget != 0) {
        pl::memory::hook(reinterpret_cast<pl::memory::FuncPtr>(gPerspectiveTarget),
                         reinterpret_cast<pl::memory::FuncPtr>(&getPerspectiveHook),
                         reinterpret_cast<pl::memory::FuncPtr*>(&gPerspectiveOrig));
    }

    ctx.logger().info("[Freecam] Hooks ready (tick=0x{:x}, client=0x{:x}, cam=0x{:x})",
                      gNormalTickTarget, gClientUpdateTarget, gUpdatePlayerTarget);
}

void Freecam::shutdown() {
    setActive(false);
    if (gNormalTickTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gNormalTickTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&normalTickHook));
        gNormalTickTarget = 0;
    }
    if (gClientUpdateTarget) {
        pl::memory::unhook(reinterpret_cast<pl::memory::FuncPtr>(gClientUpdateTarget),
                           reinterpret_cast<pl::memory::FuncPtr>(&clientInstanceUpdateHook));
        gClientUpdateTarget = 0;
    }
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
    gActive.store(active, std::memory_order_relaxed);
    if (!active) {
        gOffX.store(0.0f, std::memory_order_relaxed);
        gOffY.store(0.0f, std::memory_order_relaxed);
        gOffZ.store(0.0f, std::memory_order_relaxed);
        sOffset = {0.0f, 0.0f, 0.0f};
    } else {
        gOffX.store(0.0f, std::memory_order_relaxed);
        gOffY.store(1.5f, std::memory_order_relaxed);
        gOffZ.store(0.0f, std::memory_order_relaxed);
    }
}

bool Freecam::isActive() {
    return gActive.load(std::memory_order_relaxed);
}

void Freecam::updatePosition(float forward, float strafe, float vertical, float deltaSeconds) {
    if (!isActive() || !sConfig) return;
    const float speed = sConfig->freecamSpeed * 12.0f * deltaSeconds;
    gOffX.store(gOffX.load(std::memory_order_relaxed) + strafe * speed, std::memory_order_relaxed);
    gOffY.store(gOffY.load(std::memory_order_relaxed) + vertical * speed, std::memory_order_relaxed);
    gOffZ.store(gOffZ.load(std::memory_order_relaxed) + forward * speed, std::memory_order_relaxed);
}

std::array<float, 3> Freecam::getCameraOffset() {
    return {
        gOffX.load(std::memory_order_relaxed),
        gOffY.load(std::memory_order_relaxed),
        gOffZ.load(std::memory_order_relaxed)
    };
}

} // namespace bedrock_toolbox::features
