# `akira_88_c` — 阿基拉 1988 · 曜红光轨（纯 C99 `layout.so` 原生主题 · 实验性 ABI v2.1）

> [!NOTE]
> - **实验性原生插件（`native_plugin`）**：本目录面向实验性原生 C 宿主与 ABI v2.1 验证；当前 AE4 / AE5 量产固件使用 Schema v4 `custom_canvas` 引擎。
> - **测试签名说明**：`dist/*_signed.ztheme` 默认使用 RFC 8032 测试向量 1 的开发种子（`9d61b19d...`）签名，仅供宿主验签流程联调，非量产固件授权密钥。

基于 [`zeewho-labs/themes/themes/com.zeewho.style.akira-88`](https://github.com/zeewho-labs/themes/tree/main/themes/com.zeewho.style.akira-88) 移植的 MiniDash 原生 C99 动态库主题（ABI v2.1 `0x00020001`）：**零 `malloc`/`free`、零第三方图形库、静态层预烘焙 + 12 严格不重叠分区脏矩形增量刷新 + 64 点零堆环形缓冲磷光示波器**。

![preview](preview.png)

## 移植特性

- **新东京切角与斜杠零矢量字形引擎**：将原主题 16 个定制多边形字符（`0..9`、`D`、`P`、`R`、`G`、`!`、`-`）离线耳切三角剖分为紧凑 `uint8_t` 常量表（`~3.2 KiB .rodata`），完整还原烟熏暗玻璃斜杠前导零与高反差浮动大字车速。
- **偏心 240° 敞口计时表冠**：Zaratsu 双斜面暗钛外圈、51 刻度钻石切面微雕、85% 红区陶瓷釉光轨、外周浮动剑形指针（零遮挡数字）、机械日历窗档位（`P`/`D`/`R`/`G`/`!`）与双语骑行模式铭文。
- **三层长曝光双向绯红光轨地平线**：由 3 点钟敞口表冠光学导管引出零点宝石节点，正向驱动向右拉出三层长曝光曜红光轨与动态尾迹微光，动能回收向左反向射入翡翠绿光轨。
- **无框光学遥测翼与 64 点磷光示波器**：
  - 右上：预计续航 `RANGE` + SOC% + 16 段精密 VFD 电量格 + 电压/电流，以及本次里程 `TRIP` + 均速/极速。
  - 右下：实时功率 `POWER` + 峰值 + 固定环形缓冲 64 点 CRT 磷光功率示波器（`+6k` / `0` / `-2k`），以及陶瓷双转子 2WD 车架胎压线框蓝图（前/后胎压与胎温，异常红色脉冲告警）。
  - 顶底栏：顶部 `● BLE · VEH` 胶囊、呼号、红白金田胶囊徽章 + 时钟、转向灯箭头、告警/灯光/定速/回收/充电指示灯、`NT-88` 档案标与电量图标；底部总里程、电机/电池温度、电芯压差 `ΔmV`、骑行时长与旋转微罗盘航向。
- **三档模式与 `callsign` 轻量配置标签**（共用同一份签名 `layout.so`）：
  - 默认跟随整车骑行模式：`0=ECO`（冷翡翠 `#2EE6B8`）、`1=SPORT`（曜红 `#E61E32`）、`2=STREET`（琥珀金 `#E8A849`），未知取值回退 `SPORT`。
  - `[ECO]` / `[SPORT]` / `[STREET]`：锁定骑行模式显示与配色。
  - `[RED]` / `[AMBER]` / `[JADE]`：独立锁定视觉光轨配色（曜红 / 琥珀金 / 冷翡翠）。
  - `[NOZERO]`：隐藏车速前导暗零并居中有效数字；`[NOSCOPE]`：关闭 64 点示波器并显示能耗摘要。
- **12 无重叠分区增量刷新**：所有分区两两严格不重叠且内建裁剪边界，全帧与增量帧 **0 像素差异**；P 档静止自动收敛至 `dirty_count = 0`（零空转 CPU）。
- **离线金属拉丝纹理降级**：预载 `assets/titanium_sheen.png` 烘焙至静态背景层，缺失或旧宿主下自动降级为纯程序化暗钛拉丝纹理。

## 目录与产物

- `theme_akira_88.c`：纯 C99 主题源码（导出唯一符号 `minidash_theme_entry`）。
- `minidash_plugin_abi.h`：指向 `../common/minidash_plugin_abi.h` 的 5 行转发头。
- `theme.json`：Schema v3 `native_plugin` 主题清单。
- `assets/titanium_sheen.png`：1024×600 暗钛金属拉丝静态纹理。
- `charset_zh.txt`：自动提取的汉字清单。
- `build_akira_88_theme.py`：一键交叉编译 ARMv7hf `layout.so`、执行四道 ELF/GLIBC/零堆门禁审计、Ed25519 签名并打包 `.ztheme`。
- `dist/layout.so`：SPHE8368-U Cortex-A7 hardfp 动态库（`<= 96 KiB` P0 NVM 镜像上限，`Flags: 0x5000400`，`GLIBC<=2.30`，0 堆符号）。
- `dist/akira_88_signed.ztheme` / `dist/akira_88_unsigned.ztheme`：签名与开发者模式未签名主题包。

## 构建命令

```powershell
# 在主题仓库根目录编译 ARMv7hf layout.so + Ed25519 签名 + 打包 .ztheme
python themes\akira_88_c\build_akira_88_theme.py
```
