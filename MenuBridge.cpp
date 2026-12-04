#include "mod/MenuBridge.h"
#include "features/Freecam.h"
#include "features/Zoom.h"
#include <cstdlib>
#include <pl/ModMenu.hpp>
#include <string>

namespace bedrock_toolbox {

namespace {
constexpr const char* kModZoom    = "bt_zoom";
constexpr const char* kModFreecam = "bt_freecam";
constexpr const char* kBtnZoom    = "bt_btn_zoom";
constexpr const char* kBtnFreecam = "bt_btn_freecam";
} // namespace

void MenuBridge::registerAll(pl::mod::ModContext& ctx, ModConfig& cfg) {
    using namespace pl::modmenu;
    const std::string modId = ctx.id();

    const bool zModOk = ModuleBuilder(kModZoom, "Zoom 视野缩放")
        .modId(modId)
        .description("按住屏幕按钮快速拉近视野")
        .defaultEnabled(cfg.zoomEnabled)
        .config("multiplier", "缩放倍率", ConfigType::SliderFloat,
                std::to_string(cfg.zoomMultiplier), "1.5", "10.0")
        .onToggle([&cfg, &ctx](std::string_view, bool enabled) {
            cfg.zoomEnabled = enabled;
            if (!enabled) features::Zoom::setZooming(false);
            ctx.logger().info("[Menu] Zoom module -> {}", enabled);
        })
        .onConfigChanged([&cfg](std::string_view, std::string_view key, std::string_view value) {
            if (key == "multiplier") {
                cfg.zoomMultiplier = std::strtof(std::string(value).c_str(), nullptr);
            }
        })
        .registerModule();

    const bool zBtnOk = ButtonBuilder(kBtnZoom, "Zoom 快捷键")
        .moduleId(kModZoom)
        .modId(modId)
        .label("Zoom")
        .behavior(ButtonBehavior::Hold)
        .defaultVisible(true)
        .stylePreset(ButtonStylePreset::Keycap)
        .onEvent([&cfg](std::string_view, ButtonEvent ev, float) {
            if (!cfg.zoomEnabled) return;
            if (ev == ButtonEvent::Down) {
                features::Zoom::setZooming(true);
            } else if (ev == ButtonEvent::Up) {
                features::Zoom::setZooming(false);
            }
        })
        .registerButton();

    const bool fModOk = ModuleBuilder(kModFreecam, "灵魂出窍 (Freecam)")
        .modId(modId)
        .description("客户端自由视角漫游")
        .defaultEnabled(cfg.freecamEnabled)
        .config("speed", "飞行速度", ConfigType::SliderFloat,
                std::to_string(cfg.freecamSpeed), "0.2", "5.0")
        .onToggle([&cfg, &ctx](std::string_view, bool enabled) {
            cfg.freecamEnabled = enabled;
            features::Freecam::setActive(enabled);
            ctx.logger().info("[Menu] Freecam -> {}", enabled);
        })
        .onConfigChanged([&cfg](std::string_view, std::string_view key, std::string_view value) {
            if (key == "speed") {
                cfg.freecamSpeed = std::strtof(std::string(value).c_str(), nullptr);
            }
        })
        .registerModule();

    const bool fBtnOk = ButtonBuilder(kBtnFreecam, "灵魂出窍按钮")
        .moduleId(kModFreecam)
        .modId(modId)
        .label("Soul")
        .behavior(ButtonBehavior::Toggle)
        .defaultVisible(true)
        .stylePreset(ButtonStylePreset::Accent)
        .onEvent([&cfg](std::string_view, ButtonEvent ev, float value) {
            if (ev == ButtonEvent::StateChanged || ev == ButtonEvent::Click) {
                const bool next = (ev == ButtonEvent::StateChanged) ? (value > 0.5f) : !features::Freecam::isActive();
                cfg.freecamEnabled = next;
                features::Freecam::setActive(next);
                setModuleEnabled(kModFreecam, next);
            }
        })
        .registerButton();

    ctx.logger().info("[Menu] id='{}' zMod={} zBtn={} fMod={} fBtn={}",
                      modId, zModOk, zBtnOk, fModOk, fBtnOk);
}

void MenuBridge::unregisterAll() {
    pl::modmenu::unregisterButton(kBtnZoom);
    pl::modmenu::unregisterButton(kBtnFreecam);
    pl::modmenu::unregisterModule(kModZoom);
    pl::modmenu::unregisterModule(kModFreecam);
}

} // namespace bedrock_toolbox
