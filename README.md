# ZYNPG-OldJH-Theme-Studio

Open-source **Theme Studio**, **Schema v2 Specification**, **Presets (`.ztheme`)**, and **Android Theme Pusher** for **ZEEHO AE5i MiniDash (`1024×600`)**.

> 面向 ZEEHO AE5i 第三方极速开源仪表固件（MiniDash v4 · 单主题槽位架构）的主题可视化设计工坊、CLI 校验打包工具与手机端直推客户端。

---

## 效果预览

| 澎湃座舱 · 无极光翼 (`hypermi`) | 车机主页菜单 (`hypermi` Chrome) |
|---|---|
| ![hypermi](previews/hypermi_preview.png) | ![home_menu](previews/hypermi_home_menu_preview.png) |

| 曲速机甲 (`warp_hud`) | 机械双环 (`apex_dial`) |
|---|---|
| ![warp_hud](previews/warp_hud_preview.png) | ![apex_dial](previews/apex_dial_preview.png) |

![boot_anim](previews/boot_hypermi_wings_montage.png)

---

## 核心特性

- **单主题槽位模型（Schema v2）**：支持一套激活主题原子热替换（`theme.json` + 可选 `bg.png` / `boot_logo.png` / `preview.png`），统一管控主仪表、`ui_chrome` 二级页面玻璃样式、`boot_anim` 8 种开机动画、`transitions` 转场与 `day_palette` 日夜大灯联动调色板。
- **桌面设计工坊 + CLI (`ztheme-studio`)**：Rust (`egui` / `eframe`) 实时可视化调色与布局预览，内置 `validate`、`render-all`、`pack-all`、`export-schema`、`push-theme`、`sim-telemetry`、`preview-boot`、`reset-theme` 全套命令行能力。
- **7 套开箱即用预设主题**：`hypermi`、`neon_cyber`、`apex_dial`、`warp_hud`、`daylight_clean`、`minimal_pure`、`track_pro_custom`。
- **Android 手机端推包客户端 (`android_theme_pusher`)**：零 Gradle 轻量级 Java 工程，支持 Wi-Fi SoftAP 直连 `:10950` 推送 `.ztheme`。

---

## 快速开始

### 1. 直接使用（推荐）

前往本仓库 **[Releases](../../releases)** 下载预编译产物：
- `ztheme-studio-windows-x64.exe`：Windows 桌面 Theme Studio & CLI
- `MiniDashThemePusher.apk`：Android 手机推包 APP（内置 7 套预设主题）
- `preset-themes-v1.0.0.zip`：7 套已校验的 `.ztheme` 主题包

连接车机 Wi-Fi（默认 `192.168.0.1`）后即可一键推送预览：

```powershell
# 启动图形界面
.\ztheme-studio-windows-x64.exe gui

# 推送预设主题并触发遥测/开机动画预览
.\ztheme-studio-windows-x64.exe push-theme --host 192.168.0.1 --file hypermi.ztheme
.\ztheme-studio-windows-x64.exe sim-telemetry --host 192.168.0.1 --preset sport
.\ztheme-studio-windows-x64.exe preview-boot --host 192.168.0.1
```

### 2. 从源码构建

```powershell
cd theme_studio
cargo test
cargo build --release
.\target\release\ztheme-studio.exe pack-all --out ..\presets
```

Android 客户端编译（需本机配置 Android SDK 与 JDK）：

```powershell
python android_theme_pusher/build_pusher_apk.py
```

---

## 目录结构

```text
ZYNPG-OldJH-Theme-Studio/
├── theme_studio/                 # Rust Workspace (ztheme-core / ztheme-render / ztheme-studio)
├── android_theme_pusher/         # Android 手机推包 APP 源码与零 Gradle 构建脚本
├── docs/
│   ├── DESIGN_CONSTRAINTS.md     # 1024x600 设计约束、触摸热区、防变砖与性能红线
│   ├── DEVELOPMENT_GUIDE.md      # 工程构建与主题开发交接指南
│   ├── THEME_INTERFACE_V2.md     # Schema v2 契约、:10950 / :8080 协议详表
│   └── schema_v2_reference.json  # 参考 schema_v2 theme.json 模板
├── presets/                      # 7 套预设 .ztheme 包
├── previews/                     # 预设布局、二级界面与开机动画蒙太奇预览 PNG
└── LICENSE                       # MIT License
```

---

## 协议与规范

- [设计约束与防变砖红线 (DESIGN_CONSTRAINTS.md)](docs/DESIGN_CONSTRAINTS.md)
- [开发与交接指南 (DEVELOPMENT_GUIDE.md)](docs/DEVELOPMENT_GUIDE.md)
- [Schema v2 与通信协议规范 (THEME_INTERFACE_V2.md)](docs/THEME_INTERFACE_V2.md)

## License

本项目采用 [MIT License](LICENSE) 开源。
