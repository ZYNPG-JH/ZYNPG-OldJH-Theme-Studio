# ZYNPG-OldJH-Theme-Studio

Open-source **Theme Studio**, **Schema v2/v3/v4 (`custom_canvas` + 5-Page Interactive Hub + State FX) Specification**, **99 Production Themes (`.ztheme`)**, and **Android Theme Pusher** for **ZEEHO AE4 / AE5 MiniDash (`1024×600`)**.

> 面向 ZEEHO AE4 / AE5 第三方极速开源仪表固件（MiniDash Schema v4 · 5 页原厂交互中枢 + 单主题槽位架构）的主题可视化自由画布设计工坊、CLI 校验打包工具、99 套全量量产主题库与手机端直推客户端。

---

## 效果预览

| 澎湃座舱 · 无极光翼 (`hypermi`) | 自由画布 · 机甲星环 (`canvas_mecha` v3.1) |
|---|---|
| ![hypermi](previews/hypermi_preview.png) | ![canvas_mecha](previews/canvas_mecha_preview.png) |

| 自由画布 · 极简视界 (`canvas_horizon` v3) | 车机主页菜单 (`hypermi` Chrome) |
|---|---|
| ![canvas_horizon](previews/canvas_horizon_preview.png) | ![home_menu](previews/hypermi_home_menu_preview.png) |

![boot_anim](previews/boot_hypermi_wings_montage.png)

### AE4 实机 V4 全景验证（5 页交互中枢 & 6 大 `fx_style` 状态过渡）

| 5 页交互中枢 / 实时歌词 / 主菜单 (`interactive_pages: 5`) | 6 大 `fx_style` 多状态与过渡动效矩阵 |
|---|---|
| ![v4_interactive](previews/ae4_v4_interactive_pages_montage.png) | ![v4_state_fx](previews/ae4_v4_state_transitions_montage.png) |

---

## 核心特性

- **Schema v4 全域交互中枢（`interactive_pages: 5`，AE4 / AE5 统一）**：全部 99 套主题原生支持 Page 0 自由 HUD（非遮挡顶部状态胶囊 + 侧边 TPMS + 紧凑避让歌词胶囊 + `y=566..596` 交互 Dock）、Page 1 性能与行程（0-50km/h 加速计时/实时功率曲线/能耗统计）、Page 2 三电总览、Page 3 蓝牙与无线投屏、Page 4 黑胶媒体同步歌词，支持 `blades` / `reticle` / `aura` / `horology` / `poetic` / `daylight` 6 大 `fx_style` 状态过渡动效。
- **单主题槽位模型（Schema v2 / v3 / v4）**：支持一套激活主题原子热替换（`theme.json` + 可选 `bg.png` / `boot_logo.png` / `preview.png` + `assets/*.png` 精灵图），统一管控主仪表、`ui_chrome` 二级页面玻璃样式、`boot_anim` 8 种开机动画、`transitions` 转场与 `day_palette` 日夜大灯联动调色板。
- **自由画布引擎（Schema v3 / v4 `"layout": "custom_canvas"`）**：脱离固定模板坐标限制，支持最多 `48` 个声明式元件（`18` 种类型：`rect` / `chamfer_rect` 切角机甲卡 / `line` / `circle` / `label` / `big_number` / `text` / `pill` / `bar` 含双向功率条 / `segmented_bar` / `arc` / `segmented_arc` / `dial_ticks` 刻度盘 / `needle` / `telltale` / `curve` / `glow` 限域光晕 / `image` 双线性旋转裁剪）、`54` 项绑定信号（含 `visible_when`、`warn_color`/`red_color`）、`compute_static_bake_mask` Z 序防遮挡静态烘焙与分类型脏矩形量化。
- **所见即所得桌面工坊 Pro + CLI (`ztheme-studio` + `motion_fx.py`)**：Rust (`egui` / `eframe`) 「自由画布 v3」页签支持点选/拖拽/右下角缩放、**64 步 Undo/Redo (`Ctrl+Z`/`Ctrl+Y`)**、键盘方向键微移与 `Ctrl+D`/`Delete`、对齐与层级置顶/置底、智能居中参考线、加载 `.ztheme`/`.json` 以及实时 **Schema 校验 + WCAG 对比度 + 脏区占比诊断**；`motion_fx.py` 负责为全量自定义主题注入 V4 交互与状态动效参数。
- **99 套已校验 V4 主题全集**：
  - `presets/`：**9** 套预设主题（`hypermi`、`canvas_mecha`、`canvas_horizon`、`neon_cyber`、`apex_dial`、`warp_hud`、`daylight_clean`、`minimal_pure`、`track_pro_custom`）
  - `themes/story_20/`：**20** 套原创故事主题
  - `themes/legacy_20/`：**20** 套经典延展主题
  - `themes/cinema_50/`：**50** 套知名动画与电影主题
  - 全量索引与 MD5/SHA256 清单：[themes/catalog.json](themes/catalog.json)
- **Android 手机端推包客户端 (`android_theme_pusher`)**：零 Gradle 轻量级 Java 工程，支持 Wi-Fi SoftAP 直连 `:10950` 推送 `.ztheme`。
- **原生 C99 主题原型（实验性，`themes/ggbond_c/`、`themes/ktm_h88_c/`、`themes/akira_88_c/`、`themes/lexus_is_c/`、`themes/li_halo_c/`）**：零堆分配纯 C99 `layout.so` 原生插件（统一由 `themes/common/minidash_plugin_abi.h` 定义 ABI v2.1，含静态层预烘焙 + 脏矩形增量刷新 + Ed25519 测试签名打包）；与当前生产可用的 **Schema v4 `custom_canvas` 声明式安全引擎** 区分，现网 AE4 / AE5 量产固件目前默认使用 `custom_canvas`，机载 `dlopen` 宿主与生产签名准入校验尚未在生产固件启用（生产可用版 KTM 主题请使用已通过 AE4 台架实测的 [`themes/community/ktm_h88.ztheme`](themes/community/ktm_h88.ztheme)）。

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
├── presets/                      # 9 套预设 V4 .ztheme 包（含 canvas_mecha 与 canvas_horizon）
├── themes/                       # 扩展 V4 .ztheme 主题与实验性原生 C99 .so 主题
│   ├── catalog.json              # 全量主题元数据、MD5/SHA256 与路径清单
│   ├── common/                   # 统一原生插件 C ABI 头文件（minidash_plugin_abi.h）
│   ├── story_20/                 # 20 套原创故事主题
│   ├── legacy_20/                # 20 套经典延展主题
│   ├── cinema_50/                # 50 套知名动画与电影主题
│   ├── community/                # 生产可用社区 V4 custom_canvas 主题（含 AE4 实测 ktm_h88.ztheme）
│   ├── ggbond_c/                 # [实验性] 零堆分配 C99 原生 .so 主题：猪猪侠 · 五灵超星
│   ├── ktm_h88_c/                # [实验性] 零堆分配 C99 原生 .so 主题：KTM H88 / 990 RC R
│   ├── akira_88_c/               # [实验性] 零堆分配 C99 原生 .so 主题：阿基拉 1988 · 曜红光轨
│   ├── lexus_is_c/               # [实验性] 零堆分配 C99 原生 .so 主题：雷克萨斯 IS · 机械滑移表盘
│   └── li_halo_c/                # [实验性] 零堆分配 C99 原生 .so 主题：理想星环 · 曜石鎏金
├── previews/                     # 预设布局、AE4 实机 V4 交互/状态蒙太奇与开机动画预览 PNG
└── LICENSE                       # MIT License
```

---

## 协议与规范

- [设计约束与防变砖红线 (DESIGN_CONSTRAINTS.md)](docs/DESIGN_CONSTRAINTS.md)
- [开发与交接指南 (DEVELOPMENT_GUIDE.md)](docs/DEVELOPMENT_GUIDE.md)
- [Schema v2 与通信协议规范 (THEME_INTERFACE_V2.md)](docs/THEME_INTERFACE_V2.md)

## License

本项目采用 [MIT License](LICENSE) 开源。
