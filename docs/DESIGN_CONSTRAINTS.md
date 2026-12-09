# AE5i MiniDash v4 主题设计约束与红线手册

> 本文档面向主题设计师与前端/嵌入式二开工程师，汇总 ZEEHO AE5i（`1024×600` 分辨率、SPHE8368-U 硬件平台）在视觉安全、触摸交互、`.ztheme` 防变砖校验、开机动画与帧率性能方面的**硬性约束**。违反校验阈值的主题包会被车机端 [theme_validator.cpp](../06_source_packages/minidash_theme_core_src/theme_validator.cpp) 自动拒收，或触发 Boot-Guard 回退默认主题。

---

## 1. 屏幕规格与字库渲染约束

| 约束项 | 硬性要求 / 数值 | 说明与注意事项 |
|---|---|---|
| 物理分辨率 | `1024 × 600`（32-bit ARGB8888，横屏） | 所有页面及预览图按 `1024×600` 设计，严禁硬编码更高或非等比尺寸 |
| 运行时字体 | **零 TTF 解析**（预烘焙字模图集 `font_atlas.h`） | C++ 端不读取 `.ttf`；仅支持 ASCII + `gen_font_atlas.py` 已烘焙汉字 |
| 新增中文字符 | **必须重新烘焙字库** | 二开若引入新中文文案（含预设主题名称/副标题/页签文案），必须运行 `02_tools\scripts\gen_font_atlas.py` 后重编车机固件，否则界面显示空白 |
| 主页/二级页底栏 | 顶部安全区 `y: 0..64`、底部安全区 `y: 536..600` | 自定义底栏支持透明浮层设计（`ui_chrome.dock_bg`），需保证浅色/深色背景下的文本可读性 |

---

## 2. 电容触摸热区红线（不可遮挡或错位）

车机端触摸事件按固定坐标命中检测（见 [THEME_INTERFACE_V2.md](THEME_INTERFACE_V2.md) 第 4 节），自定义视觉外观时必须使对应按键/滑块落在下列热区内：

| 页面 | 交互功能 | 精确命中坐标 `(x0..x1, y0..y1)` |
|---|---|---|
| 待机仪表 | 左右滑动翻页 / 上滑进主页 | `|dx| >= 110` / `dy <= -110` |
| 待机仪表 | 左上互联状态 / 右上状态区进互联 / 右上进主页 | `(140..222, 48..78)` / `(712..870, 26..66)` / `(820..996, 14..78)` |
| 二级页通用 | 左上返回胶囊按钮 | `(24..156, 14..66)` |
| 主页菜单 | 右上主题信息 / 同步胶囊按钮 | `(838..996, 14..66)` |
| 主页菜单 | `2×5` 磁贴网格 | `x = 36 + col*194 (w=176)`，`y0 = 104 (h=188)`，`y1 = 312 (h=188)` |
| 车辆设置 | `7` 条设置行 | `x: 36..988`，`y = 96 + row*60 (h=52)` |
| 无线互联 | 底部左 / 中操作按钮 | `(36..246, 522..578)`、`(256..520, 522..578)` |
| 主题信息页 | 回放开机动画 / 恢复默认 | `(36..340, 522..578)`、`(356..660, 522..578)` |

---

## 3. `.ztheme` 压缩包安全与防变砖校验红线

车机端 HTTP `:8080` 与 TCP `:10950` 均经过 [theme_validator.h](../06_source_packages/minidash_theme_core_src/theme_validator.h) 与 `theme_validator.cpp` 严格校验：

### 3.1 ZIP 容器与文件白名单限制

| 校验项目 | 硬性阈值 | 超限后果 / 错误码 |
|---|---|---|
| `.ztheme` 总包体积 | `<= 4 MiB`（`4,194,304 B`） | 拒绝安装 |
| 解压后总字节数 | `<= 8 MiB`（`8,388,608 B`） | 拒绝安装 |
| ZIP 最大条目数 | `<= 32` 项（含 `assets/*.png`） | 拒绝安装 |
| 单文件最大压缩比 | `<= 100x`（`uncompressed > 4096 B` 时校验） | 拦截 ZIP 炸弹 |
| 允许文件名 | 白名单常规文件：`theme.json`、`bg.png`、`boot_logo.png`、`preview.png`，以及 `assets/<safe>.png`（最多 `16` 张） | 禁止目录穿越（Zip Slip `..`）、禁止软链接（`zip_symlink_forbidden`）、禁止隐藏/可执行脚本 |
| 磁盘剩余空间保护 | `/media/flash/userdata >= 16 MiB`；`/media/flash/nvm >= 1 MiB` | 拒绝写入，防止写爆 Flash |

### 3.2 PNG 资源规格

| 文件名 | 大小限制 | 分辨率限制 | 说明 |
|---|---|---|---|
| `bg.png`（可选） | `<= 4 MiB` | `64..1920` × `64..1080`（推荐 `1024×600`） | 解码验证 PNG 合法性；**不写入 NVM**，P1 挂载 `userdata` 后生效 |
| `boot_logo.png`（可选） | `<= 512 KiB`（NVM P0 镜像需 `<= 64 KiB`） | `16..512` × `16..512`（建议 `≤ 360×180` 透明 ARGB） | 若超过 `64 KiB`（`65,536 B`），冷启动 P0 阶段将无法从 NVM 加载，只能使用默认字标 |
| `assets/*.png`（Schema v3 可选） | 单张 `<= 512 KiB`，最多 `16` 张 | `1..1024` × `1..600`（透明 ARGB 精灵图） | 供 `"layout": "custom_canvas"` 中 `kind: "image"` 元素引用，支持旋转/裁剪 |
| `preview.png`（可选） | `<= 2 MiB` | `1024×600` | 供手机端及工具预览展示 |

### 3.3 `theme.json` Schema v2 / v3 字段与可读性红线

- **体积**：`theme.json` 非空且 `<= 64 KiB`（`65,536 B`），必须是单个合法 JSON 对象 `{...}`，禁止 NUL 字节与未转义控制字符。
- **保留与命名约束**：
  - `id`：仅允许 `[a-z0-9_-]{1,32}`（C++ 端校验安全字符并禁止保留名 `active`、`active.new`、`active.bak`、`default`、`reset`）。
  - `name` / `author` / 文案字符串：单字段 `<= 128 B`（Rust 校验 `name` 字符数 `1..=24`）。
- **枚举值白名单**：
  - `layout`：`hypermi` \| `custom_canvas` \| `neon_cyber` \| `apex_dial` \| `warp_hud` \| `daylight_clean` \| `minimal_pure`
  - `ui_chrome.chrome_style`：`hypermi_glass` \| `cyber_dark` \| `daylight_card` \| `minimal_oled`
  - `ui_chrome.accent_mode`：`drive_mode` \| `fixed`
  - `boot_anim.style`：`hypermi_wings` \| `cyber_ignition` \| `mecha_reactor` \| `track_redline` \| `warp_starfield` \| `logo_pulse` \| `minimal_fade` \| `none`
  - `transitions.page_transition`：`slide_fade` \| `cross_fade` \| `none`
- **自由画布 `canvas_elements`（Schema v3，`layout == "custom_canvas"`）**：
  - 数量最多 `48` 个；坐标须严格在 `1024×600` 画布内（`x >= 0, y >= 0, w >= 1, h >= 1, x+w <= 1024, y+h <= 600`）；`segments` 范围 `1..64`、`max_val > min_val`。
  - 至少须包含 1 个绑定 `"speed_kmh"` 的元素（否则报 `missing_speed_element`）；支持 `18` 种 `kind`（含 `chamfer_rect` / `dial_ticks` / `glow` / 双向 `bar` / 双线性旋转圆角裁剪 `image`）、`32` 项 `bind` 信号（19 数值 + 13 布尔状态）、`visible_when` 条件显隐与透明阈值门控（`warn_color`/`red_color` Alpha=`00` 时不触发变色）。
- **防黑屏 WCAG 对比度红线**：
  - `speed_color` 对 `bg_top` 相对亮度对比度必须 **`>= 3.0`**（否则报 `low_contrast_speed`）
  - `text_primary` 对 `bg_top` 相对亮度对比度必须 **`>= 3.0`**（否则报 `low_contrast_text`）
  - `day_palette` 启用时：`day_palette.text_primary` 对 `day_palette.bg_top` 对比度必须 **`>= 3.0`**（否则报 `low_contrast_day_palette`）
- **扩展小组件 `custom_widgets` 安全区**：
  - 数量最多 `16` 个；`kind` 限 `text` \| `bar` \| `arc` \| `pill`；坐标必须在避让顶底栏的安全区内：
    `x >= 0`，`x + w <= 1024`，**`y >= 64`**，**`y + h <= 536`**。
  - `bind` 必须属于 `19` 项白名单：
    `speed_kmh`、`power_w`、`soc_pct`、`batt_voltage_v`、`batt_current_a`、`motor_rpm`、`motor_temp_c`、`batt_temp_c`、`odo_km`、`trip_km`、`range_km`、`front_bar`、`rear_bar`、`batt_12v_v`、`avg_speed_kmh`、`max_speed_kmh`、`clock`、`gear`、`driving_mode`。

---

## 4. 单次快启开机动画与交互安全规范

1. **双动画互斥红线**：
   - 出厂固件在 eCos `14_anm_logo` 分区采用 `1.00s @ 60fps` 硬解开机动画（`04_boot_anim/anm_logo_gman_fast.bin`），并设置 `boot_anim.enabled = false`，由 Linux `minidash` P0 直接将待机仪表 Frame 0 写入 `/dev/fb0` 双页缓冲完成无缝交接。
   - 仅当将 `14_anm_logo` 替换为纯黑静帧 `04_boot_anim/anm_logo_black.bin` 时，才建议主题启用 `boot_anim.enabled = true`，否则冷启动会出现二次动画。
2. **eCos `14_anm_logo` 视频硬解约束**（修改硬件开机视频时必须遵守）：
   - 容器：`PART` 分区镜像严格 **`56,320 B`**（`0x30` 字节头 + `logo.mkv` **`<= 56,272 B`**）。
   - 视频流：`Matroska (.mkv)`、编码 `V_MPEG4/ISO/AVC`（`libx264` `High@L3.2`）、`yuv420p`、`1024×600`、`60 fps`、无 B 帧（`-bf 0`）、**禁止音轨（`-an -sn`）**。
3. **行车安全互锁与防砖回退（Boot-Guard）**：
   - **行车速度锁**：车速 `>= 0.5 km/h`（HTTP/TCP 推包校验 `kSpeedInterlockKmh`）时拒绝热替换主题（返回 `409`）；实车行驶中 `speed_kmh >= 5.0` 或进入 OTA 状态会立刻中断任何正在播放的软件开机动画。
   - **Boot-Guard 自恢复**：`/media/flash/nvm/theme_boot_guard.txt` 跟踪连续启动异常次数，若新主题导致连续 **`2`** 次启动未能在 **`8000 ms`** 内达到稳态，系统自动清回默认 `hypermi`。

---

## 5. 渲染性能与画质验收红线

- **帧率红线**：在 SPHE8368-U 台架（Vivante GC2D 开启或 `--no-gal2d` NEON 软渲）下，执行 `/application/bin/Launcher --bench` 或 `POST /api/bench`，所有动作平均帧率必须 **`>= 45 FPS`**。
- **增量一致性红线**：修改 `theme_renderer.cpp` 后，必须通过 `host_verify` 对全部 `8` 组布局（6 套内置 + `canvas_horizon` + `canvas_mecha`，各 `6` 帧）及 `7` 种开机动画（各 `12` 帧）的全量/增量脏矩形逐像素对比（**必须 `0 diffs`**）。
- **高帧率编码守则**：禁止在主渲染循环中执行动态文件 I/O、TTF 解析或大面积每帧全屏软件 Alpha 混合；动态特效（光翼脉冲、星流、重点焦点弹簧阻尼）应绑定 `ThemeRenderer` 脏矩形边界提交 `Gal2D::present_rects`。
