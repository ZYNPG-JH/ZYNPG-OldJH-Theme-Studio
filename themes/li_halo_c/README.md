# `li_halo_c` — 理想星环 · 曜石鎏金（纯 C99 `layout.so` 原生主题 · 实验性 ABI v2.1）

> [!NOTE]
> - **实验性原生插件（`native_plugin`）**：本目录面向实验性原生 C 宿主与 ABI v2.1 验证；完全采用纯 C99 零堆分配矢量渲染，无需任何外部 PNG 贴图资源。
> - **测试签名说明**：`dist/li_halo_signed.ztheme` 默认使用 RFC 8032 测试向量 1 的开发种子（`9d61b19d...`）签名，仅供宿主验签流程联调，非量产固件授权密钥。

基于 [`zeewho-labs/themes/themes/com.zeewho.style.li-halo`](https://github.com/zeewho-labs/themes/tree/main/themes/com.zeewho.style.li-halo) 移植的 MiniDash 原生 C99 动态库主题（ABI v2.1 `0x00020001`）：**零 `malloc`/`free`、零第三方图形库、静态层预烘焙 + 8 严格无重叠分区脏矩形增量刷新**。

![preview](preview.png)

## 移植特性

- **贯穿无断点星环光穹与精密钟表速尺**：
  - 使用多层解析抗锯齿同心圆弧构建无缝光学星环穹顶，搭配随车速游标 100% 垂直锁定的镜面高光冠、P→D 展翼扫光、高爆发香槟金光学涟漪与精密线性速尺（`0, 20, 40, 60, 80, 100` + 钻石切面游标 + 光学细丝光针）。
- **3500K 曜石鎏金主舞台与 P 档静谧座舱**：
  - 居中巨幅温润象牙白车速，左侧 `P / D / R` 触感挡位胶囊列（断蓝牙切换为 `GPS` 微标），右侧 `km/h` + 曜石半透模式胶囊（`● 运动` / `● 街道` / `● 经济` / `● 定速巡航` / `● 故障`）。
  - P 档驻车自动平滑过渡至同心光环 `P` 驻车静谧座舱（插枪充电切换为翡翠绿超充仪式）。
- **双向零点液态功率轨**：
  - 左侧 32% 玉青动能回收域 + 右侧 68% 鎏金电驱输出域，带铂金零点锚珠、尾端微光与峰值功率水印。
- **双联曜石磨砂玻璃浮台 + 中央星环同心核**：
  - 左浮台「电能与续航」：电压、低电/充电磨砂胶囊、剩余电量 `%`、预计续航 `km` 与底部连续鎏金能量条。
  - 中央同心星环呼吸核：按 `告警 > 充电 > 智驾 > 回收 > 待机 > GPS` 优先级变换色彩与状态微标。
  - 右浮台「本次行程 + 双轮胎压」：本次里程、时长/均速、丝绒实时功率微波形曲线与极简工业俯视双轮胎压雕塑（异常胎压自动绯红泛光告警）。
- **L9 Livis 双发丝铂金底栏**：
  - 顶部双发丝香槟腰线，承载总里程、`机/电` 温度、四级语义色电芯压差 `ΔXXmV` 与中文八向航向角。
- **三档模式联动与 `callsign` 轻量配置标签**（共用同一份签名 `layout.so`）：
  - 默认车辆同步：`driving_mode=0` 经济（墨玉深绿）、`mode=1` 运动（赤曜鎏金）、`mode=2` 街道（晨曦香槟），未知模式按运动处理；断蓝牙无锁定模式时切换为银灰 GPS 色板。
  - `[ECO]` / `[SPORT]` / `[STREET]`：锁定骑行模式显示与默认配色。
  - `[GOLD]` / `[JADE]` / `[BLUE]` / `[AMBER]`：锁定星环色板（晨曦香槟 / 墨玉深绿 / 智驾蓝 / 雪地琥珀）。
  - `[LEADZERO]`：开启 3 位车速前导暗零（如 `046`）。
  - `[STATIC_HALO]`：固定柔和星环常亮（关闭呼吸律动与加速涟漪）。
- **8 无重叠分区增量刷新与 P 档零空转收敛**：
  - 8 分区两两严格不重叠并配合裁剪矩形保护，全帧与增量渲染严格 0 像素差异；P 档静止自动收敛至 `dirty_count = 0` 且 `is_animating = false`。

## 目录与产物

- `theme_li_halo.c`：纯 C99 主题源码（导出唯一符号 `minidash_theme_entry`）。
- `minidash_plugin_abi.h`：指向 `../common/minidash_plugin_abi.h` 的薄转发头。
- `theme.json`：Schema v3 `native_plugin` 主题清单。
- `charset_zh.txt`：自动提取的汉字清单，供固件 `font_atlas.h` 同步。
- `build_li_halo_theme.py`：一键交叉编译 ARMv7hf `layout.so`、执行四道 ELF/GLIBC/零堆门禁审计、Ed25519 签名并打包 `.ztheme`。
- `dist/layout.so`：SPHE8368-U Cortex-A7 hardfp 动态库（`<= 96 KiB` P0 NVM 镜像上限，`Flags: 0x5000400`，`GLIBC <= 2.30`，0 堆符号）。
- `dist/li_halo_signed.ztheme`：签名主题包。
- `dist/li_halo_unsigned.ztheme`：开发者模式未签名测试包。

## 构建与校验命令

```powershell
# 1. 在主题仓库根目录编译 ARMv7hf layout.so + Ed25519 签名 + 打包 .ztheme
python themes\li_halo_c\build_li_halo_theme.py
```
