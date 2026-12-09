# ZYNPG-OldJH-Theme-Studio 开发与交接指南

本文档面向接管 ZEEHO AE5i（MiniDash v4）主题与手机推包工具开发的工程师与设计师。

---

## 1. 环境准备

- **Rust 工具链**：`rustup` + `cargo`（1.75+），用于编译与运行 `theme_studio/`。
- **Android 构建环境**（可选，仅重编 APK 需要）：Python 3.10+、Android SDK（`platforms/android-*` + `build-tools`，通过 `ANDROID_HOME` 或常见安装目录自动发现）、JDK（`javac` + `keytool`，通过 `JAVA_HOME` 或 `PATH` 自动发现）。
- **字体配置**（可选）：若本地需要精确匹配车机普惠体预览效果，可设置环境变量 `ZTHEME_FONT_BOLD` / `ZTHEME_FONT_MEDIUM` 指向对应 `.ttf`，或在工作目录放置 `fonts/Alibaba-PuHuiTi-Bold.ttf` 与 `fonts/Alibaba-PuHuiTi-Medium.ttf`；未设置时会自动回退到系统字体（Windows `msyh.ttc`/`arial.ttf`，Linux `NotoSansCJK`，macOS `PingFang.ttc`）。

---

## 2. 从源码构建与运行

### 2.1 Theme Studio（桌面设计器 + CLI）

```powershell
cd theme_studio
cargo test
cargo build --release

# 启动可视化主题工坊 GUI
.\target\release\ztheme-studio.exe gui

# 校验内置预设 / 指定 theme.json 或 .ztheme
.\target\release\ztheme-studio.exe validate
.\target\release\ztheme-studio.exe validate --file ..\presets\hypermi.ztheme

# 导出参考 Schema v2 模板与渲染 1024x600 预览图
.\target\release\ztheme-studio.exe export-schema --out ..\docs\schema_v2_reference.json
.\target\release\ztheme-studio.exe render-all --out previews

# 打包全部预设 .ztheme
.\target\release\ztheme-studio.exe pack-all --out ..\presets
```

### 2.2 Android 手机推包客户端（`MiniDashThemePusher.apk`）

`android_theme_pusher/build_pusher_apk.py` 为零 Gradle 构建脚本，会自动发现 `theme_studio/dist` 或仓库根目录 `presets/` 中的 `.ztheme` 并打入 APK 资源，同时在首次构建时自动生成本地调试签名库 `debug.keystore`（已在 `.gitignore` 中排除）：

```powershell
python android_theme_pusher/build_pusher_apk.py
```

输出产物位于 `android_theme_pusher/out/MiniDashThemePusher.apk`。

---

## 3. 车机实机调试与推包流程

车机热点默认 IP 为 `192.168.0.1`（若通过开发板转发端口，可指定 `--host 127.0.0.1`）：

1. **TCP `:10950` 二进制直推（PC CLI）**：
   ```powershell
   .\target\release\ztheme-studio.exe list-themes --host 192.168.0.1
   .\target\release\ztheme-studio.exe push-theme --host 192.168.0.1 --file ..\presets\hypermi.ztheme
   .\target\release\ztheme-studio.exe sim-telemetry --host 192.168.0.1 --preset sport
   .\target\release\ztheme-studio.exe preview-boot --host 192.168.0.1
   .\target\release\ztheme-studio.exe reset-theme --host 192.168.0.1
   ```
2. **HTTP `:8080` Web 控制台（免 APP）**：
   - 连接车机热点后访问 `http://192.168.0.1:8080/` 上传 `.ztheme`、恢复默认、预览开机动画、查看实时帧率台架或抓取 `/api/screenshot.png` 实时屏显。

---

## 4. 协议与规范参考

- 完整 Schema v2 字段、TCP `:10950` / HTTP `:8080` 协议及 `1024×600` 触摸热区：[THEME_INTERFACE_V2.md](THEME_INTERFACE_V2.md)
- 设计约束、对比度与防变砖红线：[DESIGN_CONSTRAINTS.md](DESIGN_CONSTRAINTS.md)
- Schema v2 JSON 模板：[schema_v2_reference.json](schema_v2_reference.json)

---

## 5. 接管自检清单

- [ ] `cd theme_studio && cargo test` 全部通过
- [ ] `ztheme-studio validate` 与 `pack-all` 运行正常
- [ ] 阅读 [DESIGN_CONSTRAINTS.md](DESIGN_CONSTRAINTS.md) 中的触摸热区、WCAG `>= 3.0` 对比度与 `.ztheme` 体积限制
- [ ] 修改主题后通过 `validate --file <theme.json|.ztheme>` 确认零校验错误，再推送真机实测
