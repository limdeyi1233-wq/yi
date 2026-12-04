#pragma once

namespace bedrock_toolbox {

struct ModConfig {
    int version = 1;

    // Zoom 视野缩放
    bool  zoomEnabled    = true;
    float zoomMultiplier = 4.0f; // 1.5x ~ 10.0x

    // 灵魂出窍 (Freecam)
    bool  freecamEnabled      = false;
    float freecamSpeed        = 1.0f;
    bool  freecamHideHand     = true;
    bool  freecamHideHud      = false;

    // 空中换鞘翅 (ElytraSwap)
    bool elytraSwapEnabled    = true;
    int  elytraLandDelayTicks = 5;
    int  elytraMinDurability  = 2;
};

} // namespace bedrock_toolbox
