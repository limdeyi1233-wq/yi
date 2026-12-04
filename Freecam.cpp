#include "features/Freecam.h"
#include "mod/Offsets_1_21_130_3.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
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

static_assert(sizeof(MoveInputComponentRaw) == 0x64);

template <typename T>
T readField(const void* ptr, std::size_t offset) {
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

UpdatePlayerFromCameraFn gUpdatePlayerOrig = nullptr;
GetPerspectiveFn         gPerspectiveOrig  = nullptr;
ClientInstanceUpdateFn   gClientUpdateOrig = nullptr;
NormalTickFn             gNormalTickOrig   = nullptr;

uintptr_t gUpdatePlayerTarget = 0;
uintptr_t gPerspectiveTarget  = 0;
uintptr_t gClientUpdateTarget = 0;
uintptr_t gNormalTickTarget   = 0;

std::mutex           gMutex;
std::atomic<bool>    gActive{false};
std::array<float, 3> gCamOffset{0.0f, 0.0f, 0.0f};
std::array<float, 4> gCurQuat{0.0f, 0.0f, 0.0f, 1.0f};
std::array<float, 4> gSavedOrientation{};
std::array<float, 4> gLastOrientation{};
void*                gSavedCamera = nullptr;
void*                gLastCamera  = nullptr;
bool                 gWasActive   = false;
auto                 gLastTick    = std::chrono::steady_clock::now();

void* getLevelRendererPlayer(void* client) {
    if (!client) return nullptr;
    void* levelRenderer = readField<void*>(client, kClientInstanceLevelRenderer);
    if (!levelRenderer) return nullptr;
    return readField<void*>(levelRenderer, kLevelRendererPlayer);
}

void normalTickHook(void* localPlayer) {
    const bool active = gActive.load(std::memory_order_relaxed);
    if (active && localPlayer) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::clamp(std::chrono::duration<float>(now - gLastTick).count(), 0.01f, 0.1f);
        gLastTick = now;

        if (auto* input = getMoveInput(localPlayer)) {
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
            if (rawFlags & (1u << 7)) vertical += 1.0f; // 跳跃上升
            if (rawFlags & (1u << 0)) vertical -= 1.0f; // 潜行下降

            std::array<float, 4> q{};
            {
                std::lock_guard<std::mutex> lock(gMutex);
                q = gCurQuat;
            }
            const float x = q[0], y = q[1], z = q[2], w = q[3];
            const float fx = -2.0f * (x * z + w * y);
            const float fy = -2.0f * (y * z - w * x);
            const float fz = -(1.0f - 2.0f * (x * x + y * y));

            const float rx = 1.0f - 2.0f * (y * y + z * z);
            const float ry = 2.0f * (x * y + w * z);
            const float rz = 2.0f * (x * z - w * y);

            const float speed = 14.0f * dt;
            {
                std::lock_guard<std::mutex> lock(gMutex);
                gCamOffset[0] += (fx * forward + rx * strafe) * speed;
                gCamOffset[1] += (fy * forward + ry * strafe + vertical) * speed;
                gCamOffset[2] += (fz * forward + rz * strafe) * speed;
            }

            // 锁死本体输入：清零摇杆与状态并置位 MoveInputStateLocked (bit 6)
            input->move = {0.0f, 0.0f};
            input->displacement = {0.0f, 0.0f, 0.0f};
            input->displacementDelta = {0.0f, 0.0f, 0.0f};
            input->inputState.analogMove = {0.0f, 0.0f};
            input->inputState.flags = 0;
            input->flags = static_cast<std::uint16_t>((input->flags & ~0x1Fu) | (1u << 6));
        }
    }

    if (gNormalTickOrig) gNormalTickOrig(localPlayer);

    // Tick 结束后再保险清一次，避免本帧移动生效
    if (active && localPlayer) {
        if (auto* input = getMoveInput(localPlayer)) {
            input->move = {0.0f, 0.0f};
            input->displacement = {0.0f, 0.0f, 0.0f};
            input->displacementDelta = {0.0f, 0.0f, 0.0f};
            input->flags = static_cast<std::uint16_t>((input->flags & ~0x1Fu) | (1u << 6));
        }
    }
}

void* clientInstanceUpdateHook(void* client, bool a2) {
    void* ret = gClientUpdateOrig ? gClientUpdateOrig(client, a2) : nullptr;
    if (gActive.load(std::memory_order_relaxed)) {
        if (void* lrp = getLevelRendererPlayer(client)) {
            auto* camPos = reinterpret_cast<Vec3*>(static_cast<char*>(lrp) + kLevelRendererPlayerCamPos);
            std::lock_guard<std::mutex> lock(gMutex);
            camPos->x += gCamOffset[0];
            camPos->y += gCamOffset[1];
            camPos->z += gCamOffset[2];
        }
    }
    return ret;
}

void updatePlayerFromCameraHook(void* camera, void* component, void* player) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gUpdatePlayerOrig) return;

    const bool active = gActive.load(std::memory_order_relaxed);
    if (active && camera) {
        std::memcpy(gCurQuat.data(),
                    static_cast<const char*>(camera) + kCameraOrientationOffset,
                    sizeof(gCurQuat));
        if (!gWasActive || gSavedCamera != camera) {
            gSavedCamera      = camera;
            gSavedOrientation = (gLastCamera == camera) ? gLastOrientation : gCurQuat;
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

    if (camera) {
        gLastCamera = camera;
        std::memcpy(gLastOrientation.data(),
                    static_cast<const char*>(camera) + kCameraOrientationOffset,
                    sizeof(gLastOrientation));
        gCurQuat = gLastOrientation;
    }
}

int getPerspectiveHook(void* self) {
    const int perspective = gPerspectiveOrig ? gPerspectiveOrig(self) : 0;
    return gActive.load(std::memory_order_relaxed) ? 1 : perspective;
}

} // namespace

void Freecam::init(pl::mod::ModContext& ctx, ModConfig& cfg) {
    sConfig = &cfg;
    sActive = cfg.freecamEnabled;
    gActive.store(sActive, std::memory_order_relaxed);
    gLastTick = std::chrono::steady_clock::now();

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
    std::lock_guard<std::mutex> lock(gMutex);
    if (!active) {
        gCamOffset = {0.0f, 0.0f, 0.0f};
        sOffset    = {0.0f, 0.0f, 0.0f};
    } else {
        gCamOffset = {0.0f, 1.5f, 0.0f};
    }
}

bool Freecam::isActive() {
    return gActive.load(std::memory_order_relaxed);
}

void Freecam::updatePosition(float forward, float strafe, float vertical, float deltaSeconds) {
    if (!isActive() || !sConfig) return;
    const float speed = sConfig->freecamSpeed * 12.0f * deltaSeconds;
    std::lock_guard<std::mutex> lock(gMutex);
    gCamOffset[0] += strafe * speed;
    gCamOffset[1] += vertical * speed;
    gCamOffset[2] += forward * speed;
}

std::array<float, 3> Freecam::getCameraOffset() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gCamOffset;
}

} // namespace bedrock_toolbox::features
