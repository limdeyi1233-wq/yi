#pragma once
#include <cstdint>
#include <string_view>

namespace bedrock_toolbox::offsets {

// 从 MCPE 1.21.130.3 (arm64-v8a) libminecraftpe.so 实测提取的虚表 RVA
inline constexpr std::uintptr_t kLevelRendererPlayerVtableRva = 0x11555b60;
inline constexpr std::uintptr_t kLocalPlayerVtableRva         = 0x11574998;
inline constexpr std::uintptr_t kMovePlayerPacketVtableRva    = 0x1169b898;
inline constexpr std::uintptr_t kPlayerVtableRva              = 0x11803d50;

// 底层游戏函数特征码占位（填入实际 1.21.130.3 函数特征码后自动挂载 Hook）
inline constexpr std::string_view kSigLevelRendererPlayerGetFov = "";
inline constexpr std::string_view kSigLocalPlayerNormalTick     = "";
inline constexpr std::string_view kSigCameraUpdateView          = "";
inline constexpr std::string_view kSigExtractMoveInput          = "";

} // namespace bedrock_toolbox::offsets
