# `lexus_is_c` — 雷克萨斯 IS · 机械滑移表盘（纯 C99 `layout.so` 原生主题 · 实验性 ABI v2.1）

> [!NOTE]
> - **实验性原生插件（`native_plugin`）**：本目录面向实验性原生 C 宿主与 ABI v2.1 验证（兼容基础 ABI v2 宿主降级调用）。
> - **测试签名说明**：`dist/lexus_is_signed.ztheme` 默认使用 RFC 8032 测试向量 1 的开发种子（`9d61b19d...`）签名，仅供宿主验签流程联调，非量产固件授权密钥。

基于 [`zeewho-labs/themes/themes/com.zeewho.style.lexus-is`](https://github.com/zeewho-labs/themes/tree/main/themes/com.zeewho.style.lexus-is) 移植的 MiniDash 原生 C99 动态库主题（ABI v2.1 `0x00020001`）：**零 `malloc`/`free`、零第三方图形库、3D 拉丝钛合金表圈静态层预烘焙 + 9 严格无重叠分区脏矩形增量刷新**。

![preview](preview.png)

## 移植特性

- **3D 精密滚花拉丝钛合金表圈预烘焙**：在 `on_render_static()` 中一次性烘焙外缘 156 齿 CNC 微滚花、各向异性斜向车削金属高光、7 道同心车床微纹、金刚石倒角反光与上下金属滑轨/梯形滑块，运行时动态刷新零开销。
- **LFA 风格悬浮外轨背光指针与内环呼吸光晕**：
  - 指针悬浮于 `0.720R..0.860R` 外轨，完全避开 `0.640R` 刻度数字，附带零接缝彗尾光迹与峰值记忆游标。
  - 居中直立几何 DIN 矢量车速大字、`/ F SPORT` 徽标、八角切角金属档位框（`P`/`D`/`R`）与 6 点位模式铭牌。
- **双翼弧形电量 / 功率回充条与无框遥测**：
  - 左翼 20 段阶梯式 SOC 弧形电量条（`F`→`E`，底 20% 红线储备）+ 预计续航 / 电量电压 / 本次里程与时长。
  - 右翼 14+6 段双向功率与动能回充弧形条（`PWR`→`REG`）+ 实时功率 / 峰值功率 / 双轮胎压与车轴微图（关闭胎压时切换极速/均速统计）。
  - 顶栏集成 BLE/VEH 状态、居中时钟日期、电池电量与转向/远近光/边撑/ABS/故障/充电/定速巡航指示；底栏展示总里程、电机/电池温度、电芯压差 `ΔmV` 与 8 方位中文航向。
- **标准三档配色与 `callsign` 轻量配置标签**：
  - 车辆同步模式：`0=ECO`（冰蓝 `#32A4FF`）、`1=SPORT`（F SPORT 炽红 `#E61E2B`）、`2=STREET`（冷白 `#DCE6F2`）；未知取值按 `SPORT` 处理。
  - `[ECO]` / `[SPORT]` / `[STREET]`：锁定三档视觉主题。
  - `[TITANIUM]`（默认拉丝钛银）/ `[GUNMETAL]`（曜石枪灰）/ `[CHAMPAGNE]`（香槟铂金）：切换金属表圈材质。
  - `[SPD]`（默认车速）/ `[PWR]`（电驱功率 `kW`）：切换主表环指针指标。
- **9 无重叠分区增量刷新**：顶栏、左续航、左里程、左 SOC 弧、中央表盘内腔、右功率弧、右功率、右胎压、底栏严格互不重叠；全帧与增量帧 **0 像素差异**，P 档静止自动收敛至 `dirty_count = 0`。

## 目录与产物

- `theme_lexus_is.c`：纯 C99 主题源码（导出唯一符号 `minidash_theme_entry`）。
- `minidash_plugin_abi.h`：指向 `../common/minidash_plugin_abi.h` 的薄转发头。
- `theme.json`：Schema v3 `native_plugin` 主题清单。
- `charset_zh.txt`：自动提取的汉字清单。
- `build_lexus_is_theme.py`：一键编译宿主测试库、交叉编译 ARMv7hf `layout.so`、执行四道 ELF/GLIBC/零堆门禁审计、Ed25519 签名并打包 `.ztheme`。
- `dist/layout.so`：SPHE8368-U Cortex-A7 hardfp 动态库（`<= 96 KiB` P0 NVM 镜像上限，`Flags: 0x5000400`，`GLIBC <= 2.30`，0 堆符号）。
- `dist/layout.so.sig`：64 字节 RFC 8032 Ed25519 签名。
- `dist/lexus_is_signed.ztheme`：签名主题包。
- `dist/lexus_is_unsigned.ztheme`：开发者模式未签名测试包。

## 构建与校验命令

```powershell
# 1. 在主题仓库根目录编译 ARMv7hf layout.so + Ed25519 签名 + 打包 .ztheme
python themes\lexus_is_c\build_lexus_is_theme.py
```
