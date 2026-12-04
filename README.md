# BedrockToolboxNative (MCPE 1.21.130.3 · LeviLauncher C++)

专为 **LeviLauncher Android (`1.21.130.3` `arm64-v8a`)** 从零构建的 C++ 原生模组工程，已对齐 `preloader-android` `0.2.2` 官方接口，包含：
- **ModMenu 原生菜单 + 屏幕悬浮按钮**：内置 Zoom 缩放、灵魂出窍、空中换鞘翅三个模块开关、参数滑块，以及可拖动的屏幕悬浮按钮（`Zoom` 按住缩放、`Freecam` 开关）。
- **1.21.130.3 运行时探针**：自动校验 `LocalPlayer`、`Player`、`LevelRendererPlayer`、`MovePlayerPacket` 虚表定位。
- **GitHub Actions 一键云编译**：已修复 `0.2.2` 标签、`preloader` 目标名与 Android SDK 许可配置，可直接编译产出 `.levipack`。
