# `ggbond_c` — 猪猪侠 · 五灵超星（纯 C99 `.so` 布局插件原型 · ABI v2）

基于 `zeewho-labs/themes` 中 `com.zeewho.style.ggbond` 的三区电摩仪表视觉架构，翻译为**零 `malloc`、零第三方图形库、支持静态层缓存 + 7 分区脏矩形增量刷新**的纯 C99 动态库布局插件原型，面向 AE5i MiniDash v4（SPHE8368-U Cortex-A7 hardfp）原生加载探索。

![preview](preview.png)

## 定位边界（与 Schema v3 `custom_canvas` 的关系）

- **Schema v3 `custom_canvas`（生产推荐）**：面向普通用户与主题创作者的**零代码、可视化拖拽、安全无线推包**引擎（`v1.1.0` 已在车机与 Studio 正式上线）。
- **`plugins/ggbond_c/`（实验性原生 C `.so` 原型）**：面向具备极高绘图自由度或原生算力需求的插件架构探索；若车机固件后续放开 `dlopen` 加载，须叠加 **Ed25519 签名 / 开发者开关准入**、分区可执行检查与 **`Boot-Guard` 崩溃自动回退**。

## 目录说明

- `minidash_plugin_abi.h`：ABI v2（`0x00020001`）稳定契约，含定长 `MiniDashTelemetry`、`MiniDashRect`、预烘焙字号档位映射 `MD_FONT_TIER_*` / `md_quantize_font_tier()`、15 个基础宿主回调 `MiniDashHostApi`（含 `restore_static_rect`）与插件入口 `minidash_theme_entry`。
- `theme_ggbond.c`：完整布局实现，拆分为：
  - `on_render_static`：主题加载时渲染一次至宿主 `static_fb`（全屏三段渐变、宽域氛围光、顶底分割线、4 张切角机甲卡壳、表盘基座/装甲槽/红线基轨、底部五灵锁胸章与固定标签）。
  - `on_render_dynamic`：每帧按 7 个独立分区做量化变更检测，仅对变化分区调用 `restore_static_rect` 并重绘动态元素，输出脏矩形数组 `MiniDashRect[]` 对接车机 `Gal2D::present_rects()`。
  - `on_render`：全帧一次性绘制便捷入口（兼容无静态缓存的简单宿主）。
- `c_host_preview.c`：纯 C99 零第三方库预览宿主（MinGW `gcc` 单命令直编），内置解析式 SDF 抗锯齿光栅器、`static_fb` 脏矩形恢复测试与无依赖 PNG 输出，同时作为车机 C 端实现 `MiniDashHostApi` 的参考代码。
- `render_preview.py`：Python `ctypes` + Pillow 预览与 ABI v2 冒烟脚本（支持 `--hero` 叠加圆形角色图）。
- `charset_zh.txt`：从 `theme_ggbond.c` 字符串字面量自动提取的精确去重 **87 个汉字清单**，供车机固件 `font_atlas.h` 预烘焙字库对齐与补字（CI 自动校验同步）。
- `preview.png`：实测渲染的 `1024×600` 预览图。

## 本地预览与脏矩形实测

**方式 1：纯 C99 MinGW 零依赖宿主（无需 Python）**

```powershell
gcc -std=c99 -O2 -Wall -Wextra -Werror `
  plugins/ggbond_c/c_host_preview.c plugins/ggbond_c/theme_ggbond.c `
  -lgdi32 -lm -o ggbond_c_host.exe
.\ggbond_c_host.exe ggbond_c_host_preview.png
```

实测增量刷新效果（`1024×600` 软件渲染）：首帧构建静态层 + 7 分区初始化后，仅功率微调的增量帧仅触发 **1 个脏矩形**（左下功率卡 `251×218`），单帧软件渲染降至 **`0.56 ms`**。

**方式 2：Python `ctypes` + Pillow（支持 `--hero` 叠加自定义胸章图）**

```powershell
python plugins/ggbond_c/render_preview.py
python plugins/ggbond_c/render_preview.py --hero path/to/hero.png --out plugins/ggbond_c/preview.png
```

## 交叉编译为 SPHE8368-U `layout.so`（`GLIBC <= 2.30`）

车机平台为 ARM Cortex-A7 hardfp（仅需 `armhf`），实车交叉编译命令（Arm GNU Toolchain 9.2）：

```sh
arm-none-linux-gnueabihf-gcc \
  -mcpu=cortex-a7 -mthumb -mfpu=neon -mfloat-abi=hard \
  -std=c99 -Os -fPIC -fvisibility=hidden -shared \
  -Wall -Wextra -Werror \
  plugins/ggbond_c/theme_ggbond.c -lm -o layout_ggbond_armhf.so
arm-none-linux-gnueabihf-strip --strip-unneeded layout_ggbond_armhf.so
```

仓库 CI 工作流 `.github/workflows/build-ggbond-plugin.yml` 自动使用官方 **Arm GNU Toolchain 9.2** 交叉编译 `layout_ggbond_armhf.so`，并强制执行三道闸门：
- 零警告通过 `-Wall -Wextra -Werror` 与 `charset_zh.txt` 同步检查。
- `nm -D -u` 断言零 `malloc`/`calloc`/`realloc`/`free` 堆分配符号。
- `readelf -V` 断言最高动态符号版本 **`<= GLIBC_2.30`**（实测为 `GLIBC_2.27`）。

## 预烘焙字库对齐建议（`font_atlas.h`）

车机运行时零 TTF 解析，宿主桥接层在 `draw_text()` 中可调用 `md_quantize_font_tier(px)` 将任意逻辑字号映射到 6 档预烘焙点阵字库：

| 档位常量 | 参考字号（1024×600） | 用途 |
|---|---|---|
| `MD_FONT_TIER_XS` | 11–12 px | 刻度数字、小标签 |
| `MD_FONT_TIER_SM` | 13–15 px | 顶/底栏、卡片副标题、档位胶囊 |
| `MD_FONT_TIER_MD` | 20–22 px | 极速 / 均速 |
| `MD_FONT_TIER_LG` | 26–28 px | 顶部时钟、预计续航 |
| `MD_FONT_TIER_XL` | 38–52 px | 电量 %、功率 kW、本次里程、胎压 |
| `MD_FONT_TIER_SPEED` | 110–130 px | 中央巨幅车速数字 |

所需全部 87 个汉字见同目录 [charset_zh.txt](charset_zh.txt)。
