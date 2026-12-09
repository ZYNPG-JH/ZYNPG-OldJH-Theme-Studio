# ZYNPG-OldJH-Theme-Studio

Open-source **Theme Studio**, **Schema v2/v3 (`custom_canvas`) Specification**, **Presets (`.ztheme`)**, and **Android Theme Pusher** for **ZEEHO AE5i MiniDash (`1024×600`)**.

> 面向 ZEEHO AE5i 第三方极速开源仪表固件（MiniDash v4 · 单主题槽位架构）的主题可视化自由画布设计工坊、CLI 校验打包工具与手机端直推客户端。

---

## 效果预览

| 澎湃座舱 · 无极光翼 (`hypermi`) | 自由画布 · 机甲星环 (`canvas_mecha` v3.1) |
|---|---|
| ![hypermi](previews/hypermi_preview.png) | ![canvas_mecha](previews/canvas_mecha_preview.png) |

| 自由画布 · 极简视界 (`canvas_horizon` v3) | 车机主页菜单 (`hypermi` Chrome) |
|---|---|
| ![canvas_horizon](previews/canvas_horizon_preview.png) | ![home_menu](previews/hypermi_home_menu_preview.png) |

![boot_anim](previews/boot_hypermi_wings_montage.png)

---

## 核心特性

- **单主题槽位模型（Schema v2 / v3）**：支持一套激活主题原子热替换（`theme.json` + 可选 `bg.png` / `boot_logo.png` / `preview.png` + `assets/*.png` 精灵图），统一管控主仪表、`ui_chrome` 二级页面玻璃样式、`boot_anim` 8 种开机动画、`transitions` 转场与 `day_palette` 日夜大灯联动调色板。
- **自由画布引擎（Schema v3 / v3.1 `"layout": "custom_canvas"`）**：脱离固定模板坐标限制，支持最多 `48` 个声明式元件（`18` 种类型：`rect` / `chamfer_rect` 切角机甲卡 / `line` / `circle` / `label` / `big_number` / `text` / `pill` / `bar` 含双向功率条 / `segmented_bar` / `arc` / `segmented_arc` / `dial_ticks` 刻度盘 / `needle` / `telltale` / `curve` / `glow` 限域光晕 / `image` 双线性旋转裁剪）、`32` 项车辆信号、`visible_when`、`warn_color`/`red_color`、`compute_static_bake_mask` Z 序防遮挡静态烘焙与分类型脏矩形量化。
- **所见即所得桌面工坊 Pro + CLI (`ztheme-studio`)**：Rust (`egui` / `eframe`) 「自由画布 v3」页签支持点选/拖拽/右下角缩放、**64 步 Undo/Redo (`Ctrl+Z`/`Ctrl+Y`)**、键盘方向键微移与 `Ctrl+D`/`Delete`、对齐与层级置顶/置底、智能居中参考线、加载 `.ztheme`/`.json` 以及实时 **Schema 校验 + WCAG 对比度 + 脏区占比诊断**。
- **9 套开箱即用预设主题**：`hypermi`、`canvas_mecha`（v3.1 机甲星环）、`canvas_horizon`（v3 极简视界）、`neon_cyber`、`apex_dial`、`warp_hud`、`daylight_clean`、`minimal_pure`、`track_pro_custom`。
- **Android 手机端推包客户端 (`android_theme_pusher`)**：零 Gradle 轻量级 Java 工程，支持 Wi-Fi SoftAP 直连 `:10950` 推送 `.ztheme`。
- **实验性原生 C 插件原型 (`plugins/ggbond_c/`, PR #1)**：零堆分配纯 C99 `layout.so` 原型（`minidash_plugin_abi.h` + `theme_ggbond.c`），面向桌面 `ctypes` 预览与原生插件 ABI 探索；与当前生产可用的 **Schema v3 `custom_canvas` 声明式安全引擎** 区分，车机固件 `dlopen` 宿主及签名/开发者准入校验尚待后续版本完善。

---

## 快速开始

### 1. 直接使用（推荐）

前往本仓库 **[Releases](../../releases)** 下载预编译产物：
- `ztheme-studio-windows-x64.exe`：Windows 桌面 Theme Studio Pro & CLI
- `MiniDashThemePusher.apk`：Android 手机推包 APP（内置 9 套预设主题）
- `preset-themes-v1.2.0.zip`：9 套已校验的 `.ztheme` 主题包（含 `canvas_mecha.ztheme` 与 `canvas_horizon.ztheme`）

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
│   ├── THEME_INTERFACE_V2.md     # Schema v2/v3.1 契约、custom_canvas 与 :10950 / :8080 协议
│   ├── schema_v2_reference.json  # 参考 schema_v2 theme.json 模板
│   ├── schema_v3_canvas_reference.json # 参考 schema_v3 custom_canvas 模板
│   └── schema_v3_mecha_reference.json  # 参考 schema_v3.1 canvas_mecha 模板
├── presets/                      # 9 套预设 .ztheme 包（含 canvas_mecha 与 canvas_horizon）
├── previews/                     # 预设布局、二级界面与开机动画蒙太奇预览 PNG
├── plugins/ggbond_c/             # [实验性原型] 零堆分配 C99 原生 .so 布局插件示例
└── LICENSE                       # MIT License
```

---

## 协议与规范

- [设计约束与防变砖红线 (DESIGN_CONSTRAINTS.md)](docs/DESIGN_CONSTRAINTS.md)
- [开发与交接指南 (DEVELOPMENT_GUIDE.md)](docs/DEVELOPMENT_GUIDE.md)
- [Schema v2 与通信协议规范 (THEME_INTERFACE_V2.md)](docs/THEME_INTERFACE_V2.md)

## License

本项目采用 [MIT License](LICENSE) 开源。
