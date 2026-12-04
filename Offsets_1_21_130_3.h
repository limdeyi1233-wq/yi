#pragma once
#include <cstdint>
#include <string_view>

namespace bedrock_toolbox::offsets {

inline constexpr std::uintptr_t kLevelRendererPlayerVtableRva = 0x11555b60;
inline constexpr std::uintptr_t kLocalPlayerVtableRva         = 0x11574998;
inline constexpr std::uintptr_t kMovePlayerPacketVtableRva    = 0x1169b898;
inline constexpr std::uintptr_t kPlayerVtableRva              = 0x11803d50;

inline constexpr std::string_view kSigLevelRendererPlayerGetFov =
    "? ? ? FC ? ? ? 6D ? ? ? A9 ? ? ? F9 ? ? ? A9 ? ? ? 91 08 40 20 1E F4 03 01 2A";

inline constexpr std::string_view kSigLocalPlayerApplyTurnDelta =
    "? ? ? D1 ? ? ? FD ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 56 D0 3B D5 F3 03 00 AA F4 03 01 AA ? ? ? F9 ? ? ? F8 ? ? ? F9 ? ? ? F9";

inline constexpr std::string_view kSigHideItemInHand =
    "? ? ? A9 FD 03 00 91 ? ? ? F9 ? ? ? 52 ? ? ? F9 00 01 3F D6 ? ? ? A8 ? ? ? ? ? ? ? A9 FD 03 00 91 ? ? ? F9 ? ? ? 52 ? ? ? F9 00 01 3F D6 ? ? ? B4";

inline constexpr std::string_view kSigLocalPlayerNormalTick =
    "? ? ? FC ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 ? ? ? D1 54 D0 3B D5 F3 03 00 AA ? ? ? F9 ? ? ? F8 ? ? ? 39";

inline constexpr std::string_view kSigCameraUpdateView = "";
inline constexpr std::string_view kSigExtractMoveInput = "";

} // namespace bedrock_toolbox::offsets
