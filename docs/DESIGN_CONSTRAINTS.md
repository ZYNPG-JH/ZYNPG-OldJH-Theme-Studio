# AE5i MiniDash v4 主题设计约束与红线手册

> 本文档面向主题设计师与客户端开发者，汇总 ZEEHO AE5i（`1024×600` 分辨率、SPHE8368-U 硬件平台）在视觉安全、触摸热区、`.ztheme` 防变砖校验、开机动画及性能方面的**硬性约束**。违反校验阈值的主题包会被车机端拒绝安装，或触发 Boot-Guard 回退至默认主题。

---

## 1. 屏幕规格与字库渲染约束

| 约束项 | 硬性要求 / 数值 | 说明与注意事项 |
|---|---|---|
| 物理分辨率 | `1024 × 600`（32-bit ARGB8888，横屏） | 所有页面、壁纸建议尺寸及预览图按 `1024×600` 设计 |
| 运行时字体 | **零 TTF 解析**（预烘焙字模图集） | 车机运行环境不动态读取 `.ttf`，依赖固件内建 ASCII + 中文常用 UI 字库 |
| 桌面设计器字体 | 支持自定义字体环境变量 | 可通过 `ZTHEME_FONT_BOLD` / `ZTHEME_FONT_MEDIUM` 或在工作目录放置 `fonts/Alibaba-PuHuiTi-*.ttf` 覆盖预览字体，否则回退至系统字体 |
| 主页/二级页安全区 | 顶部安全区 `y: 0..64`、底部安全区 `y: 536..600` | 自定义底部悬浮栏（`ui_chrome.dock_bg`）支持半透明设计，需确保文字在浅/深底色上清晰可读 |

---

## 2. 电容触摸热区红线（不可遮挡或错位）

车机端触摸事件按固定坐标命中检测（详情见 [THEME_INTERFACE_V2.md](THEME_INTERFACE_V2.md) 第 4 节），自定义视觉外观时必须使对应按键/滑块落在下列热区内：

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

车机端 HTTP `:8080` 与 TCP `:10950` 接收 `.ztheme` 时均执行严格防变砖拦截（完整字段定义见 [schema_v2_reference.json](schema_v2_reference.json)）：

### 3.1 ZIP 容器与文件白名单限制

| 校验项目 | 硬性阈值 | 超限后果 |
|---|---|---|
| `.ztheme` 总包体积 | `<= 4 MiB`（`4,194,304 B`） | 拒绝安装 |
| 解压后总字节数 | `<= 8 MiB`（`8,388,608 B`） | 拒绝安装 |
| ZIP 最大条目数 | `<= 16` 项 | 拒绝安装 |
| 单文件最大压缩比 | `<= 100x`（`uncompressed > 4096 B` 时校验） | 拦截 ZIP 炸弹 |
| 允许文件名 | 仅允许常规文件：`theme.json`、`bg.png`、`boot_logo.png`、`preview.png` | 禁止目录穿越（`..`）、禁止软链接、禁止脚本或无关文件 |
| 磁盘剩余空间保护 | `userdata >= 16 MiB`；`nvm >= 1 MiB` | 拒绝写入，防止写满闪存 |

### 3.2 PNG 资源规格

| 文件名 | 大小限制 | 分辨率限制 | 说明 |
|---|---|---|---|
| `bg.png`（可选） | `<= 4 MiB` | `64..1920` × `64..1080`（推荐 `1024×600`） | 会校验真实 PNG 解码；不写入 NVM，P1 阶段生效 |
| `boot_logo.png`（可选） | `<= 512 KiB`（NVM P0 镜像需 `<= 64 KiB`） | `16..512` × `16..512`（建议 `≤ 360×180` 透明 ARGB） | 若希望冷启动 P0 即刻呈现自定义徽标，文件体积请控制在 `<= 65,536 B` |
| `preview.png`（可选） | `<= 2 MiB` | `1024×600` | 供设计工具与手机端预览 |

### 3.3 `theme.json` Schema v2 字段与对比度红线

- **体积**：`theme.json` 非空且 `<= 64 KiB`（`65,536 B`），禁止 NUL 字节与未转义控制字符。
- **保留与命名约束**：
  - `id`：仅允许 `[a-z0-9_-]{1,32}`，且禁止保留名 `active`、`active.new`、`active.bak`、`default`、`reset`。
  - `name` / `author` / 文案字符串：单字段 `<= 128 B`（`ztheme-studio` 限制 `name` 为 `1..=24` 字符）。
- **枚举值白名单**：
  - `layout`：`hypermi` \| `neon_cyber` \| `apex_dial` \| `warp_hud` \| `daylight_clean` \| `minimal_pure`
  - `ui_chrome.chrome_style`：`hypermi_glass` \| `cyber_dark` \| `daylight_card` \| `minimal_oled`
  - `ui_chrome.accent_mode`：`drive_mode` \| `fixed`
  - `boot_anim.style`：`hypermi_wings` \| `cyber_ignition` \| `mecha_reactor` \| `track_redline` \| `warp_starfield` \| `logo_pulse` \| `minimal_fade` \| `none`
  - `transitions.page_transition`：`slide_fade` \| `cross_fade` \| `none`
- **防黑屏 WCAG 对比度红线**：
  - `speed_color` 对 `bg_top` 相对亮度对比度 **`>= 3.0`**
  - `text_primary` 对 `bg_top` 相对亮度对比度 **`>= 3.0`**
  - 若开启 `day_palette.enabled: true`，`day_palette.text_primary` 对 `day_palette.bg_top` 对比度也必须 **`>= 3.0`**
- **扩展小组件 `custom_widgets` 安全区**：
  - 数量最多 `16` 个；`kind` 限 `text` \| `bar` \| `arc` \| `pill`；坐标必须在避让顶底栏的安全区内：
    `x >= 0`，`x + w <= 1024`，**`y >= 64`**，**`y + h <= 536`**。
  - `bind` 必须属于 `19` 项白名单：
    `speed_kmh`、`power_w`、`soc_pct`、`batt_voltage_v`、`batt_current_a`、`motor_rpm`、`motor_temp_c`、`batt_temp_c`、`odo_km`、`trip_km`、`range_km`、`front_bar`、`rear_bar`、`batt_12v_v`、`avg_speed_kmh`、`max_speed_kmh`、`clock`、`gear`、`driving_mode`。

---

## 4. 开机动画、行车安全锁与性能准则

1. **单次快启原则**：
   - 默认出厂固件在底层硬解阶段播放快速开机动画，因此 `boot_anim.enabled` 默认值为 `false`，避免上车出现两次开机动画。
   - 主题作者若要展示自定义软件开机动画，可通过 `:10950` `0x10000058` / Web `preview_boot` 实机回放；若配合纯黑底层过渡固件，可在 `theme.json` 中显式开启 `"boot_anim": { "enabled": true }`。
2. **行车安全互锁与 Boot-Guard**：
   - 实车速度 `speed_kmh >= 0.5 km/h` 时车机拒绝热推送替换主题（HTTP 返回 `409`）；车速 `>= 5.0 km/h` 或处于 OTA 状态会立刻中断开机动画。
   - 若主题异常导致连续 `2` 次开机未能在 `8000 ms` 内进入稳态，Boot-Guard 会自动恢复出厂默认 `hypermi`。
3. **帧率门禁**：
   - 目标硬件（SPHE8368-U）上所有交互动作与动画均需满足 **`>= 45 FPS`**；请勿堆积超过 16 个高复杂度 `custom_widgets` 或使用超大未压缩 PNG。更多研发与推包命令见 [DEVELOPMENT_GUIDE.md](DEVELOPMENT_GUIDE.md)。
