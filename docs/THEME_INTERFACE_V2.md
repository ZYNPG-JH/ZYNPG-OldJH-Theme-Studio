# MiniDash v4 统一主题接口规范（Schema v2.1 · 单主题槽位 & 防变砖契约）

> **设计目标**：车机端仅保留**一套当前生效主题（Single Active Theme Slot）**，出厂内置不可擦除基线 `hypermi`（澎湃座舱 · 无极光翼），由手机端（HTTP `:8080` / TCP `:10950`）或 Theme Studio 按需推送整包替换。所有外部主题推送均经过**防变砖多层安全校验**，确保永不阻塞行车、永不爆内存、永不破坏触摸与显示可读性，并在连续启动异常时自动回退至出厂主题。

---

## 1. 单主题槽位生命周期与存储布局

| 优先级 | 路径 / 来源 | 说明 |
|---:|---|---|
| 1 | `/media/flash/userdata/themes/active/theme.json` (+ `bg.png`, `boot_logo.png`) | 手机端 / Studio 推送安装的当前生效主题（整包替换，覆盖旧主题） |
| 2 | `/media/flash/nvm/themes/active/theme.json` (+ `boot_logo.png` ≤ 64 KiB) | NVM 持久化 P0 镜像槽位（安装主题时同步写入，保证 P0 冷启动无需等 `userdata` 挂载即直出当前主题） |
| 3 | 编译内置 `kBuiltinHypermiJson`（`hypermi`） | 出厂默认及“恢复默认主题”/“Boot-Guard 自动回退”后的不可擦除基线 |

- **安装 / 替换流程（全 NAND 暂存 + 双备份原子切换）**：
  1. 行车与 OTA 互锁检查（`speed_kmh <= 0.5` 且 `!ota_active`）。
  2. 可用空间预检：`userdata >= 16 MiB`，`nvm >= 1 MiB`。
  3. 流式写入 NAND 暂存 `/media/flash/userdata/themes/_stage_*`（**严禁占用 `/tmp` 内存盘**）。
  4. **解压前 Central Directory 安全检查**：验 Magic、Entry 白名单、防 Zip Slip、防软链、防加密、防 ZIP 炸弹（压缩比 ≤ 100:1，解压总量 ≤ 8 MiB）。
  5. 安全解压并执行 **Strict Schema v2 + WCAG 对比度 + PNG 实测解码校验**。
  6. 白名单拷贝常规文件至 `active.new` (`fsync`) -> `rename(active, active.bak)` -> `rename(active.new, active)` -> 删除 `active.bak` -> 同步原子镜像 `theme.json` 与紧凑 `boot_logo.png` (≤ 64 KiB) 至 `nvm/themes/active` -> 清除 `Boot-Guard` 计数并热加载转场。
- **意外断电自愈**：重启扫描时若 `active` 缺失且 `active.bak` 存在，自动 `rename(active.bak, active)` 恢复完整槽位。
- **恢复默认流程**：删除 `userdata/themes/active*`、`nvm/themes/active*` 与 `Boot-Guard` 文件 -> 立即回退内置 `hypermi`。
- **`.ztheme` 压缩包白名单**（标准 ZIP，Stored / Deflate）：
  - `theme.json`（必需，UTF-8，1..64 KiB，符合下述 Schema v2.1）
  - `bg.png`（可选，常规 PNG，≤ 4 MiB，分辨率 `64..1920 × 64..1080`）
  - `boot_logo.png`（可选，常规 ARGB PNG，≤ 512 KiB，分辨率 `16..512 × 16..512`；≤ 64 KiB 时同步镜像至 NVM）
  - `preview.png`（可选，PNG ≤ 2 MiB，仅用于预览展示）

---

## 2. 防变砖约束规则（硬件安全红线）

AE5i 车机主内存总计约 `80.7 MiB`（可用约 `46 MiB`，无 Swap），且 `Launcher` 进程 `oom_score_adj = -1000`，任何资源失控均可能导致 OOM 死机。所有接口强制执行以下硬约束：

| 类别 | 约束条件 | 拒绝错误码 |
|---|---|---|
| **行车 / OTA 互锁** | 车速 `> 0.5 km/h` 禁止上传替换主题/壁纸/开机动画；OTA 进行中禁止一切写槽位操作 | `409 riding_speed_interlock` / `409 ota_in_progress` |
| **存储与暂存安全** | 所有上传与解压必须在 `/media/flash/userdata/` 进行，禁止写入 `/tmp`；且要求 `userdata >= 16 MiB`、`nvm >= 1 MiB` | `507 insufficient_storage` |
| **压缩包体积与结构** | `.ztheme` ≤ 4 MiB；解压后总量 ≤ 8 MiB；文件数 ≤ 16；目录深度 ≤ 1（仅根目录或单层同名包目录）；严禁重复名、非白名单文件、加密条目 | `413 payload_too_large` / `zip_disallowed_file` / `zip_depth_exceeded` / `zip_mixed_roots` |
| **防路径穿越与软链** | 禁止 `/` 开头、`\`、`:`、`..`、`.`、控制字符；禁止符号链接 / FIFO / 设备节点（仅允许 POSIX 常规文件） | `zip_unsafe_path` / `zip_symlink_forbidden` / `unsafe_extracted_entry` |
| **防 ZIP / PNG 炸弹** | 单文件 > 4 KiB 时压缩比 ≤ 100:1；PNG 像素上限 `width,height <= 2048` 且 `W*H <= 2,457,600`、`IDAT <= 6 MiB`、`inflate` 硬限行缓冲上限，逐帧释放临时缓冲 | `zip_bomb_ratio` / `zip_bomb_size` / `invalid_bg_png` / `bg_png_dimensions` |
| **JSON 语法与标识** | `1..64 KiB`、合法单根 `{...}`、无 NUL/控制字符；`id` 匹配 `^[a-zA-Z0-9_-]{1,31}$` 且禁止保留字 `active` / `active.new` / `active.bak` / `default` / `reset` | `invalid_json_syntax` / `invalid_theme_id` / `reserved_theme_id` |
| **枚举与参数安全边界** | 校验 `schema_version` (`1|2`)、`layout`、`chrome_style`、`accent_mode`、`boot_anim.style`、`page_transition`、十六进制颜色、`ramp_*` (`40..300`)、`power_*` (`-20000..50000`)、`duration_ms` (`300..3000`)、`radius`、`alpha/dim` | `invalid_layout` / `invalid_color` / `invalid_speed_range` / `invalid_power_range` / `invalid_boot_duration` |
| **防黑屏可读性底线** | `speed_color` 必须完全不透明（Alpha=`0xFF`），`text_primary` Alpha ≥ `0xCC`；按 WCAG 2.1 计算亮度对比度，`speed_color` 与 `text_primary` 对 `bg_top` 必须 **≥ 3.0**（开启 `day_palette` 时一并校验） | `speed_color_transparent` / `text_color_transparent` / `low_contrast_speed` / `low_contrast_text` / `low_contrast_day_palette` |
| **安全区域保护** | `custom_widgets` 最多 16 个；`x >= 0 && x + w <= 1024 && y >= 64 && y + h <= 536`（严禁遮挡顶部状态栏 `0..63` 与底部 Dock `537..599`）；`bind` 限于 19 个已注册信号 | `too_many_widgets` / `widget_out_of_safe_zone` / `invalid_widget_bind` |
| **连续崩溃自愈（Boot-Guard）** | P0 加载第三方主题前，向 `/media/flash/nvm/theme_boot_guard.txt` 写入递增计数；进程稳定运行 `>= 8000 ms` 后自动清零。若连续 **2 次** 未稳定即重启/崩溃，第 3 次启动 P0 自动删除用户槽位与 NVM 槽位，强制回退内置 `hypermi` 并弹窗提示 | 日志 `[THEME_GUARD] Auto-rollback`、`guard.rolled_back: true` |

---

## 3. 主题开发规则与发布前自检规范

1. **包结构要求**：建议直接平铺压缩或单层文件夹打包，仅含 `theme.json` 及必需素材（`bg.png` / `boot_logo.png` / `preview.png`），严禁将 `.DS_Store`、`__MACOSX`、脚本、字体或可执行文件打入包内。
2. **推荐尺寸与格式**：
   - 仪表主屏幕实际分辨率为 `1024×600`，`bg.png` 推荐精确 `1024×600`（不超过 `1920×1080`、不大于 4 MiB），使用标准非交错 8-bit PNG。
   - 若开启 `boot_anim`，`boot_logo.png` 建议裁切为 `<= 220×220`、压缩后 **≤ 64 KiB**，以便镜像至 NVM 在 P0 首帧即生效。
3. **色彩与可读性**：所有颜色字段必须写作 `#RRGGBB` 或 `#AARRGGBB`（不支持颜色英文名、三位 `#RGB` 简写或 `rgba()`）；避免黑底配深灰车速字，确保对比度 ≥ 3.0。
4. **19 个合法 `custom_widgets.bind` 信号**：
   `speed_kmh` | `power_w` | `soc_pct` | `batt_voltage_v` | `batt_current_a` | `motor_rpm` | `motor_temp_c` | `batt_temp_c` | `odo_km` | `trip_km` | `range_km` | `front_bar` | `rear_bar` | `batt_12v_v` | `avg_speed_kmh` | `max_speed_kmh` | `clock` | `gear` | `driving_mode`
5. **发布前强制预检（Dry-Run）**：手机端或 Studio 在正式推包替换前，应先调用 `POST /api/themes/validate`（可传裸 `theme.json` 或完整 `.ztheme`），确认返回 `200 {"ok":true}` 后再执行 `POST /api/themes/upload` 或 `:10950` 推包；禁止未校准直接并发推送，车机端虽具备互斥锁与覆盖保护，客户端仍应顺序发送。

---

## 4. `theme.json` Schema v2 全量字段表

### 4.1 顶层基础信息与仪表配置（向后兼容 v1 扁平键）

| 键名 | 类型 / 格式 | 默认值（`hypermi`） | 说明 |
|---|---|---|---|
| `schema_version` | `u32` | `2` | 接口版本号（`1` 或 `2`） |
| `id` | `string` `[a-zA-Z0-9_-]{1,31}` | `"hypermi"` | 主题唯一标识 |
| `name` | `string` | `"澎湃座舱 · 无极光翼"` | 显示名称（UTF-8） |
| `layout` | enum | `"hypermi"` | 仪表主屏布局引擎：`hypermi` \| `neon_cyber` \| `apex_dial` \| `warp_hud` \| `daylight_clean` \| `minimal_pure` |
| `author` | `string` | `"zeewho-labs"` | 作者 |
| `bg_top` / `bg_bottom` | `#RRGGBB` / `#AARRGGBB` | `"#000000"` | 主屏背景渐变起止色 |
| `surface_fill` | `#AARRGGBB` | `"#E6121822"` | 仪表卡片玻璃底色 |
| `text_primary` / `text_muted` | `#RRGGBB` | `"#FFFFFF"` / `"#C4D6EB"` | 主/次文本色 |
| `accent_cyan` / `accent_green` / `accent_orange` / `accent_red` / `accent_regen` | `#RRGGBB` | `#3898FF` / `#3CE669` / `#FFB84D` / `#FF3B30` / `#34EE8E` | 语义强调色 |
| `speed_color` / `speed_glow` | `#RRGGBB` | `"#FFFFFF"` / `"#DA1822"` | 大车速字体与光晕色 |
| `wallpaper_alpha` / `wallpaper_dim` | `f32` (`0.0..1.0`) | `0.22` / `0.72` | 壁纸可见度与暗角遮罩 |
| `ramp_max_speed` / `ramp_warn_speed` / `ramp_red_speed` | `i32` | `100` / `70` / `85` | 速度标尺满度与橙/红警戒阈值 |
| `power_max_w` / `power_min_w` | `i32` | `6800` / `-1800` | 双向功率条正负量程（W） |
| `is_light` | `bool` | `false` | 是否日间浅色主题 |
| `show_tpms` / `show_power_arc` / `show_speed_ramp` / `show_battery_bars` / `show_clock` / `show_voltage` / `show_odo` / `show_fps_hud` | `bool` | 除 `show_fps_hud=false` 外均为 `true` | 各功能模块显隐开关 |
| `enable_animations` / `anim_intensity` | `bool` / `f32` (`0..2`) | `true` / `1.0` | 全局动效总线开关与阻尼强度 |
| `custom_widgets` | `CustomWidgetSpec[]` | `[]` | 最多 16 个自定义数据组件（`text`/`bar`/`arc`/`pill`，绑定 19 种实时信号，须在安全区 `x∈[0,1024-w], y∈[64,536-h]`） |

### 4.2 `ui_chrome` — 全局二级界面与浮层样式（主页菜单 / 设置 / 诊断 / 互联 / OTA / Toast）

| 键名 | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `chrome_style` | enum | `"hypermi_glass"` | 二级页面风格：`hypermi_glass` \| `cyber_dark` \| `daylight_card` \| `minimal_oled` |
| `bg_color` | `#AARRGGBB` | `"#FF000000"` | 二级页面纯黑/基底背景色 |
| `topbar_bg` | `#AARRGGBB` | `"#E2080C14"` | 顶栏玻璃底色 |
| `card_bg` | `#AARRGGBB` | `"#AC0D121C"` | 未聚焦磁贴 / 列表行 / 卡片底色 |
| `card_focus_bg` | `#AARRGGBB` | `"#D8151F2E"` | 聚焦磁贴 / 选中行底色 |
| `card_border` | `#AARRGGBB` | `"#28FFFFFF"` | 玻璃高光描边色 |
| `dock_bg` | `#AARRGGBB` | `"#760C121C"` | 底部透明悬浮提示/操作栏底色 |
| `card_radius` | `f32` (`0..32`) | `22.0` | 主页磁贴与信息卡圆角（px） |
| `row_radius` | `f32` (`0..28`) | `16.0` | 设置页列表行与按钮圆角（px） |
| `show_edge_pillars` | `bool` | `true` | 是否在二级页/OTA 左右安全外缘显示纤细光翼灯柱 |
| `show_bottom_glow` | `bool` | `true` | 是否在二级页/OTA 底部显示地平线光晕与 45° 碳纤维纹 |
| `accent_mode` | enum | `"drive_mode"` | `"drive_mode"`（随经济绿/巡航蓝/运动红动态联动）\| `"fixed"`（固定使用 `accent_fixed`） |
| `accent_fixed` | `#AARRGGBB` | `"#FF3898FF"` | `accent_mode=="fixed"` 时的固定强调色 |
| `home_title` / `settings_title` / `sysinfo_title` / `ota_title` | `string` | 标准中文标题 | 各二级页顶栏/模态标题文案 |
| `home_tile_colors` | `string[10]` | 默认 10 色 | 主页 10 个功能磁贴图标与焦点框配色（`#RRGGBB`） |

### 4.3 `boot_anim` — 开机动画配置（单次快速开机、支持 8 种风格、增量脏矩形高帧率渲染与行车安全保护）

| 键名 | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `enabled` | `bool` | `false` | 是否启用 Linux 端软件开机动画（出厂默认关闭：冷启动由 eCos `14_anm_logo` 硬件解码 1.00s @ 60fps 极速动画后直入待机仪表首帧，避免双开机动画；主题可显式设为 `true` 启用软件动画，或通过预览接口 `0x10000058` 回放） |
| `style` | enum | `"hypermi_wings"` | 共 8 种：`hypermi_wings`（小米 SU7/HyperOS 双侧光翼+三层流光+自检）\| `cyber_ignition`（极氪 001 FR 逆向双环激光+四角HUD+Glitch锁入）\| `mecha_reactor`（机甲反应堆12段能量核+左右液压臂）\| `track_redline`（MotoGP 五灯龙门+24段阶梯红区暴走扫表）\| `warp_starfield`（44条径向曲速星流+棱镜门跃迁）\| `logo_pulse`（蔚来谐波星环+双轨道彗星微粒）\| `minimal_fade`（保时捷泰坎极简流光，自动适配浅色/深色背景对比度）\| `none` |
| `duration_ms` | `i32` (`300..3000`) | `850` | 开机动画总时长（ms；默认快启推荐 `750~900ms`，分为点火/展开/锁入/淡出四阶段） |
| `show_boot_sweep` | `bool` | `false` | 开机动画结束后进仪表首帧是否额外联动功率/车速自检扫表（默认 `false` 直达稳态避免二次动效） |
| `bg_color` | `#AARRGGBB` | `"#FF000000"` | 开机动画背景色（亮背景将自动切换深墨色高对比字体 `boot_is_light_bg`） |
| `primary_color` | `#AARRGGBB` | `"#FF3898FF"` | 光翼 / 扫弧 / 星流主色调 |
| `secondary_color` | `#AARRGGBB` | `"#FF34EE8E"` | 辅助渐变色 |
| `logo_text` | `string` | `"ZEEHO AE5i"` | 中心品牌主标题（优先使用 52px 专属粗体几何字库 `FontBootTitle`） |
| `subtitle_text` | `string` | `"HYPERMI COCKPIT · MINIDASH V4"` | 副标题文案 |

> **单次快启与无缝接管策略**：默认固件在 eCos `14_anm_logo` 分区注入压缩至极速 `1.00s @ 60fps` 的 H.264 动画（`anm_logo_gman_fast.bin`），且出厂 `boot_anim.enabled` 默认置为 `false`，使 `minidash` P0 直接同步写好待机仪表 Frame 0 至双页帧缓冲，在 `Stop_Animation_Logo()` 交接后直达可用仪表，全过程**仅一次快速开机动画**。若第三方主题显式开启 `boot_anim.enabled: true`（或切换回纯黑 `anm_logo_black.bin`），则自动以软件动效接管并支持 `ThemeRenderer::render_boot_anim_incremental` + Vivante GC2D `present_rects` 增量刷新；若整车进入 OTA 升级状态或实时车速 `speed_kmh >= 5.0` km/h，将立即安全中断开机动画并直接切入交互界面。

### 4.4 `transitions` — 页面转场与动效总线参数

| 键名 | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `page_transition` | enum | `"slide_fade"` | `slide_fade` \| `cross_fade` \| `none` |
| `transition_ms` | `i32` (`0..400`) | `200` | 页面切换转场时长（ms） |
| `focus_glide_ms` | `i32` (`20..120`) | `55` | 主页磁贴/设置行焦点弹簧阻尼时间常数（ms） |
| `enable_nitro_fx` | `bool` | `true` | 高功率氮气点阵粒子开关 |
| `enable_toast_anim` | `bool` | `true` | 灵动胶囊提示滑入/淡出开关 |

### 4.5 `day_palette` — 单主题日夜自适应配置（大灯联动）

| 键名 | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `enabled` | `bool` | `false` | 开启 `day_night_auto` 时，开/关近光灯在日间与夜间配色间原地平滑切换 |
| `bg_top` / `bg_bottom` / `surface_fill` / `text_primary` / `text_muted` / `accent_cyan` / `wallpaper_dim` | 同 `palette` | 日间高对比值 | 关灯时自动生效，无需切换第二套主题文件 |

### 4.6 `canvas_elements` & `assets/*.png` — Schema v3 / v3.1 自由画布布局（`layout: "custom_canvas"`）

当 `layout` 设为 `"custom_canvas"`（`schema_version: 3`，向下兼容 v1/v2）时，主题可脱离内置模板坐标限制，由声明式元素数组 `canvas_elements`（最多 `48` 个）与可选透明 PNG 精灵图 `assets/*.png`（最多 `16` 张、单张 `<= 512 KiB`）自由拼装整屏 `1024×600` 仪表；至少须包含 1 个绑定 `"speed_kmh"` 的元素。

| 键名 | 类型 / 取值范围 | 默认值 | 说明 |
|---|---|---|---|
| `id` | `string` | `""` | 元素标识（用于拖拽列表与排错） |
| `kind` | enum (18) | `"text"` | `rect` \| `chamfer_rect`（切角机甲卡片+L角饰） \| `line` \| `circle` \| `label` \| `big_number` \| `text` \| `pill` \| `bar`（`min_val < 0 < max_val` 时自动启用双向正/负功率零点分色条） \| `segmented_bar` \| `arc` \| `segmented_arc` \| `dial_ticks`（25 格等动态点亮刻度盘） \| `needle` \| `telltale` \| `curve` \| `glow`（限域径向氛围光晕） \| `image`（双线性旋转 + 圆角 SDF 裁剪） |
| `bind` | enum (32) | `""` | 空串为静态修饰；否则绑定 19 项数值信号（`speed_kmh`、`power_w`、`soc_pct`、`motor_rpm`、`odo_km`、`range_km`、`front_bar`、`rear_bar`、`clock`、`gear`、`driving_mode` 等）或 13 项布尔指示灯（`lamp_turn_left`/`right`、`lamp_low_beam`/`high_beam`、`lamp_ready`、`lamp_side_stand`、`lamp_charging`、`lamp_abs_fault`、`lamp_fault`、`lamp_low_batt`、`lamp_cruise`、`lamp_ble_key`、`auto_hold`） |
| `visible_when` | expr | `""` | 条件显隐表达式：支持 `<bind>`、`!<bind>`、`==`、`!=`、`>=`、`<=`、`>`、`<`（如 `gear!=0`、`!lamp_fault`） |
| `asset` | path | `""` | 当 `kind == "image"` 时必填 `assets/<safe>.png`；若同时设置 `bind` 与非零 `sweep_angle` 则按信号角度旋转，若 `sweep_angle == 0` 则按比例横向裁剪 |
| `x` / `y` / `w` / `h` | `f32` | `0 / 0 / 180 / 40` | `1024×600` 画布边界内几何包围盒（`w>=1, h>=1, x+w<=1024, y+h<=600`） |
| `z_index` | `i32` | `0` | 图层叠放顺序，脏矩形自动追踪叠压重绘区域（`0 diffs`） |
| `radius` / `thickness` | `f32` | `0.0 / 8.0` | `circle`/`arc`/`segmented_arc`/`needle` 当 `radius <= 1.0` 时自动贴合 `min(w, h) * 0.5` |
| `start_angle` / `sweep_angle` / `segments` | `f32 / f32 / i32` | `135.0 / 270.0 / 16` | 弧形刻度起始角与扫角（顺时针自 3 点钟方向）；分段数 `1..64` |
| `font_size` / `align` / `vertical` / `glow` | `i32 / enum / bool / bool` | `17 / "left" / false / false` | 字号、对齐（`left`/`center`/`right`）、纵向条/线、车速外发光 |
| `min_val` / `max_val` / `warn_val` / `red_val` | `f32` | `0 / 100 / 0 / 0` | 量程（`max_val > min_val`）及阈值分色门限 |
| `color` / `bg_color` / `border_color` / `warn_color` / `red_color` | hex | `#FF3898FF` / 其余 `#00000000` | 当 `warn_color`/`red_color` 透明（Alpha=`00`）时不触发阈值变色；非透明且 `val >= red_val`/`warn_val` 时变色 |

---

## 5. 网络控制协议接口（`:10950` 二进制帧 & `:8080` Web API）

### 5.1 TCP `:10950`（Studio / 手机 APP 推包通道）

帧头 10 字节大端：`flag0(u8) | flag1(u8) | msg_type(u32 BE) | body_len(u32 BE)` + UTF-8 JSON / 二进制载荷。
ACK 通用返回码：`code=0` 成功；`code=3` 校验/格式/MD5 失败（附 `"error"` 与 `"detail"`）；`code=4` 安全互锁拒绝（`"riding_speed_interlock"` / `"ota_in_progress"`）。

| 消息号 | 方向 | 说明 |
|---|---|---|
| `0x10000051` / `0x80000051` | REQ/ACK | 查询当前单槽位主题摘要 JSON（含 `mode:"single_slot"`, `schema_version:2`, `guard:{armed,fails,rolled_back}`） |
| `0x10000052` / `0x80000052` | REQ/ACK | 确认/重载当前激活槽位（若 `id=="default"` 则重置默认，否则验证并重载 `active`） |
| `0x10000053`..`0x10000055` | PUSH | 上传 `.ztheme`（`START -> DATA chunks -> END` 限长 ≤ 4 MiB + MD5 + 预解包安检 + 原子替换热加载） |
| `0x10000056` / `0x80000056` | REQ/ACK | 重置并恢复出厂默认 `hypermi`（OTA 中拒绝 `code:4`） |
| `0x10000057` / `0x80000057` | SIM | 推送模拟遥测 JSON 实时预览主题响应 |
| `0x10000058` / `0x80000058` | REQ/ACK | 在车机实机屏幕上即时回放一次当前主题的 `boot_anim` 开机动画 |

### 5.2 HTTP `:8080`（手机浏览器 / 自动化控制台）

- `GET /`：单主题管理、手机上传 `.ztheme` 替换、恢复出厂默认、开机动画实机预览、车机参数设置与 OTA 页面。
- `GET /api/status`：返回当前单槽位主题、Boot-Guard 状态（`guard`）、整车实时遥测、真实渲染性能及用户偏好。
- `GET /api/themes`：返回当前单槽位主题详情、`guard` 状态与 Schema 版本。
- `GET /api/themes/spec`：返回机器可读的接口限制、允许文件白名单、合法枚举、安全区坐标与对比度阈值 JSON。
- `POST /api/themes/validate`：Dry-Run 预检（支持裸 `theme.json` ≤ 64 KiB 或 `.ztheme` ≤ 4 MiB），只校验不落盘覆盖。
- `POST /api/themes/upload`：上传 `.ztheme`（≤ 4 MiB），经全套防变砖校验后原子替换当前唯一主题。
- `POST /api/themes/reset`：删除用户与 NVM 槽位并恢复出厂 `hypermi`。
- `POST /api/action`：`{"action":"preview_boot"|"open_menu"|"open_settings"|"open_sysinfo"|"back"|...}`。
- `POST /api/prefs`：更新 `unit_mph`、`day_night_auto`、`show_fps_hud`、`show_hud_lyrics`、`brightness_level`、`carplay_auto_switch`、`trip_reset`、`bt_clear`。
- `POST /api/wallpaper`：推送自定义壁纸 PNG（≤ 4 MiB，64..1920 × 64..1080）或 PNG ZIP（先预解包解码再覆盖）。
- `POST /api/bench`：运行内置动作帧率台架测试并返回逐动作 JSON 报告。
- `GET /api/screenshot.png`：抓取当前车机帧缓冲 1024×600 PNG 实时画面。

**HTTP 错误状态码契约**：
- `200 OK`：校验或安装成功
- `400 Bad Request`：JSON 语法、字段枚举、颜色对比度、安全区、ZIP 遍历/炸弹、PNG 解码/尺寸失败（JSON 含 `error` 与 `detail`）
- `409 Conflict`：安全互锁拦截（`riding_speed_interlock` 或 `ota_in_progress`）
- `413 Payload Too Large`：上传包体超过 4 MiB
- `507 Insufficient Storage`：`userdata < 16 MiB` 或 `nvm < 1 MiB`

---

## 6. `1024×600` 电容触摸热区契约（主题定制不可破坏）

| 页面 | 功能 | 精确命中矩形 `(x0..x1, y0..y1)` |
|---|---|---|
| 待机仪表 | 左右滑动翻页 / 上滑进主页 | `\|dx\|>=110` / `dy<=-110` |
| 待机仪表 | 左上互联状态 / 右上状态区进互联/主页 | `(140..222, 48..78)` & `(712..870, 26..66)` / `(820..996, 14..78)` |
| 二级页通用 | 左上返回胶囊按钮 | `(24..156, 14..66)` |
| 主页菜单 | 右上主题信息/同步胶囊 | `(838..996, 14..66)` |
| 主页菜单 | 2×5 磁贴网格 | `x = 36 + col*194 (w=176)`, `y0=104 (h=188)`, `y1=312 (h=188)` |
| 车辆设置 | 7 条配置行 | `x: 36..988`, `y = 96 + row*60 (h=52)` |
| 无线互联 | 底部左/中操作按钮 | `(36..246, 522..578)`, `(256..520, 522..578)` |
| 主题信息页 | 回放开机动画 / 恢复默认 | `(36..340, 522..578)`, `(356..660, 522..578)` |
