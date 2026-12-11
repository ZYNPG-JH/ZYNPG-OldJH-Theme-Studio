# `ktm_h88_c` — KTM H88 · KISKA 竞速座舱 v1.0.5（纯 C99 `layout.so` 原生主题 · 实验性 ABI v2.1）

> [!NOTE]
> - **实验性原生插件（`native_plugin`）**：本目录面向实验性原生 C 宿主与 ABI v2.1 验证；当前 AE4 / AE5 量产固件使用 Schema v4 `custom_canvas` 引擎，如需直接刷入现网车机，请使用已通过 AE4 台架实测的 [`../community/ktm_h88.ztheme`](../community/ktm_h88.ztheme)。
> - **测试签名说明**：`dist/*_signed.ztheme` 默认使用 RFC 8032 测试向量 1 的开发种子（`9d61b19d...`）签名，仅供宿主验签流程联调，非量产固件授权密钥。

基于 [`zeewho-labs/themes/themes/com.zeewho.style.ktm-h88`](https://github.com/zeewho-labs/themes/tree/main/themes/com.zeewho.style.ktm-h88)（v1.0.5）移植的 MiniDash 原生 C99 动态库主题（ABI v2.1 `0x00020001`）：**零 `malloc`/`free`、零第三方图形库、静态层预烘焙 + 8 无重叠分区脏矩形增量刷新 + 全屏模式切换写实动画引擎**。

![preview](preview.png)

## 移植特性（同步上游 v1.0.5）

- **KISKA 切角与斜杠零矢量字形引擎**：将原主题 17 个定制多边形字符（`0..9`、`N`、`D`、`P`、`R`、`S`、`A`、`-`）离线耳切三角剖分为紧凑 `uint8_t` 常量表（`~3.5 KiB .rodata`），支持镂空孔洞、斜杠零与标尺数字深色描边，与 `evenOdd` 矢量填充 0 内部像素差异。
- **标准三档配色与车辆同步**：
  - `ECO`（经济绿 `#28D17C`，对应整车 `driving_mode=0`）、`SPORT`（KTM 竞技橙 `#FF5500`，`mode=1`）、`STREET`（v1.0.5 钛白 `#D4DCE8`，`mode=2`）；`mode=3` 及未知取值统一按 `SPORT` 处理。
- **KISKA 原生骑行模式切换 VFX 引擎**（2.12s 全流程 + 0.28s 顶条余韵微光，支持连续快速切档与故障自动抑制）：
  - 推拉联动的左紧凑实时 HUD（1..9 功率档 + 牵引圆弧 + 大档位 + 迷你模式卡 + 3 位车速）与右写实展示抽屉。
  - 内置 3 张模式实景底图、极核 AE5 / KTM 街车停驻与接地投影、前景骑手动态掠过（`SPORT`/`STREET`）、标题垂直滚动、确认勾按压回弹与双行实时遥测矩阵。
  - 若 `assets/*.png` 尚未加载（例如 P0 NVM 极速冷启动首帧）或运行于旧版宿主，自动平滑降级为纯矢量程序化渲染，零崩溃、零黑屏。
- **双座舱版式与 `callsign` 轻量配置标签**（共用同一份签名 `layout.so`）：
  - 默认（`"callsign": "ZEEHO AE5"`）：**H88 公路线性主表** + **极核 AE5** 模式切换车型。
  - `[RCR]`（如 `"callsign": "KTM 990 RC R [RCR] [KTM]"`）：**990 RC R 赛道对称双翼**（正中巨幅档位 + 左右镜像收敛双翼标尺 + 45° 橙色红区卡钳 + 左下 1..9 功率档位与牵引矢量圆弧）。
  - `[KTM]` / `[MOTO]`：模式切换特效车型切换为 **KTM 竞速街车**（`moto_hero` / `rider_pass`）。
  - `[PWR]`：主标尺切换为电驱功率带（`X 0.6 KW` / `REGEN KW`）。
  - `[ECO]` / `[SPORT]` / `[STREET]`：锁定主题配色（默认跟随整车骑行模式切换）。
  - `[NOZERO]`：隐藏车速前导暗零（`058` -> ` 58`）；`[NOFX]`：关闭模式切换全屏动画。
- **8 无重叠分区增量刷新**：稳态下 8 分区两两严格不重叠，P 档静止收敛至 `dirty_count = 0`（零空转 CPU）；模式切换期间自动切换为 `z_body` 单区刷新，结束后无缝恢复 8 分区增量渲染，全帧与增量帧 0 像素差异。

## 目录与产物

- `theme_ktm_h88.c`：纯 C99 主题源码（导出唯一符号 `minidash_theme_entry`）。
- `theme.json`：Schema v3 `native_plugin` 主题清单。
- `assets/*.png`：面向 1024×600 优化的三档写实场景与极核 AE5 / KTM 街车素材（单包 5 张 PNG）。
- `charset_zh.txt`：自动提取的汉字清单，已同步至 `src/font_atlas.h`（含 `Δ` 压差符号）。
- `build_ktm_h88_theme.py`：一键交叉编译 ARMv7hf `layout.so`、执行四道 ELF/GLIBC/零堆门禁审计、Ed25519 签名并打包 `.ztheme`。
- `dist/layout.so`：SPHE8368-U Cortex-A7 hardfp 动态库（`<= 96 KiB` P0 NVM 镜像上限，`Flags: 0x5000400`，`GLIBC_2.27`，0 堆符号）。
- `dist/ktm_h88_signed.ztheme`：H88 公路线性主表 · 极核 AE5 签名主题包（含 5 张 VFX 素材）。
- `dist/ktm_h88_rcr_signed.ztheme`：KTM 990 RC R 赛道对称双翼签名主题包（含 5 张 KTM 街车 VFX 素材）。
- `dist/ktm_h88_moto_signed.ztheme`：KTM H88 · KTM 街车版签名主题包（含 5 张 KTM 街车 VFX 素材）。
- `dist/ktm_h88_unsigned.ztheme`：开发者模式未签名测试包。

## 构建与校验命令

```powershell
# 1. 在主题仓库根目录编译 ARMv7hf layout.so + Ed25519 签名 + 打包 .ztheme
python themes\ktm_h88_c\build_ktm_h88_theme.py

# 2. 在固件仓库 (MIniddashProject_AE5) 运行车机真实 ThemeRenderer E2E 校验与预览图渲染
D:\mingw64\bin\g++.exe -std=gnu++17 -O2 -Isrc `
  tools\verify_ktm_h88_e2e.cpp `
  src\plugin_host.cpp src\theme_config.cpp src\theme_validator.cpp `
  src\theme_renderer.cpp src\minipng.cpp src\miniqr.cpp `
  -lgdi32 -o build\ktm_h88\verify_ktm_h88_e2e.exe
.\build\ktm_h88\verify_ktm_h88_e2e.exe ..\ZYNPG-OldJH-Theme-Studio\themes\ktm_h88_c ..\ZYNPG-OldJH-Theme-Studio\build\ktm_h88\layout_ktm_h88_host.dll build\ktm_h88\e2e_work
```
