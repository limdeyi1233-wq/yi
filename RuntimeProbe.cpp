#include "mod/RuntimeProbe.h"
#include "mod/Offsets_1_21_130_3.h"
#include <cstring>
#include <link.h>
#include <string_view>

namespace bedrock_toolbox {

namespace {

struct ProbeCtx {
    std::uintptr_t base = 0;
};

int phdrCallback(struct dl_phdr_info* info, size_t /*size*/, void* data) {
    if (!info || !info->dlpi_name) return 0;
    std::string_view name(info->dlpi_name);
    if (name.find("libminecraftpe.so") != std::string_view::npos) {
        auto* ctx = static_cast<ProbeCtx*>(data);
        ctx->base = static_cast<std::uintptr_t>(info->dlpi_addr);
        return 1;
    }
    return 0;
}

void checkOneVtable(
    pl::mod::ModContext& ctx,
    std::uintptr_t       base,
    std::uintptr_t       vtableRva,
    const char*          expectedRttiName
) {
    auto& logger = ctx.logger();
    const auto* vt = reinterpret_cast<const std::uintptr_t*>(base + vtableRva);
    const auto* typeInfo = reinterpret_cast<const std::uintptr_t*>(vt[-1]);
    if (!typeInfo) {
        logger.warn("[Probe] {} typeinfo is null", expectedRttiName);
        return;
    }
    const char* rttiName = reinterpret_cast<const char*>(typeInfo[1]);
    if (rttiName && std::strcmp(rttiName, expectedRttiName) == 0) {
        logger.info("[Probe] {} vtable VERIFIED OK (vt=0x{:x}, slot0=0x{:x})", expectedRttiName, base + vtableRva, vt[0]);
    } else {
        logger.warn("[Probe] {} mismatch! got={}", expectedRttiName, rttiName ? rttiName : "<null>");
    }
}

} // namespace

std::uintptr_t RuntimeProbe::findMinecraftBase() {
    ProbeCtx ctx{};
    dl_iterate_phdr(phdrCallback, &ctx);
    return ctx.base;
}

void RuntimeProbe::verifyVtables(pl::mod::ModContext& ctx) {
    auto& logger = ctx.logger();
    const std::uintptr_t base = findMinecraftBase();
    if (base == 0) {
        logger.error("[Probe] Could not locate libminecraftpe.so base address!");
        return;
    }
    logger.info("[Probe] libminecraftpe.so base = 0x{:x}", base);

    checkOneVtable(ctx, base, offsets::kLocalPlayerVtableRva, "11LocalPlayer");
    checkOneVtable(ctx, base, offsets::kPlayerVtableRva, "6Player");
    checkOneVtable(ctx, base, offsets::kLevelRendererPlayerVtableRva, "19LevelRendererPlayer");
    checkOneVtable(ctx, base, offsets::kMovePlayerPacketVtableRva, "16MovePlayerPacket");
}

} // namespace bedrock_toolbox
