use serde::{Deserialize, Serialize};
use thiserror::Error;

#[derive(Debug, Error)]
pub enum SchemaError {
    #[error("主题 ID `{0}` 不合法：只允许小写字母、数字、下划线或短横线，长度 1..32")]
    InvalidId(String),
    #[error("主题名称不能为空且不超过 24 字符")]
    InvalidName,
    #[error("布局 `{0}` 不受支持")]
    InvalidLayout(String),
    #[error("颜色 `{field}` = `{value}` 格式错误（需 #RRGGBB 或 #AARRGGBB）")]
    InvalidColor { field: &'static str, value: String },
    #[error("车速标尺上限/预警值/红线区大小关系错误（需 warn < red <= max）")]
    InvalidRampRange,
    #[error("二级界面样式 `{0}` 不受支持")]
    InvalidChromeStyle(String),
    #[error("开机动画样式 `{0}` 不受支持")]
    InvalidBootStyle(String),
    #[error("转场样式 `{0}` 不受支持")]
    InvalidTransitionStyle(String),
    #[error("自由画布组件校验失败: {0}")]
    InvalidCanvasElement(String),
}

pub const MAX_CANVAS_ELEMENTS: usize = 48;

pub const SUPPORTED_CANVAS_KINDS: [&str; 18] = [
    "rect",
    "chamfer_rect",
    "line",
    "circle",
    "label",
    "big_number",
    "text",
    "pill",
    "bar",
    "segmented_bar",
    "arc",
    "segmented_arc",
    "dial_ticks",
    "needle",
    "telltale",
    "curve",
    "glow",
    "image",
];

pub const SUPPORTED_CANVAS_BINDS: [&str; 54] = [
    "speed_kmh",
    "power_w",
    "soc_pct",
    "batt_voltage_v",
    "batt_current_a",
    "motor_rpm",
    "motor_temp_c",
    "batt_temp_c",
    "temp_c",
    "odo_km",
    "trip_km",
    "trip1_km",
    "trip2_km",
    "range_km",
    "front_bar",
    "rear_bar",
    "front_temp_c",
    "rear_temp_c",
    "batt_12v_v",
    "avg_speed_kmh",
    "max_speed_kmh",
    "trip1_avg_power",
    "clock",
    "gear",
    "driving_mode",
    "lamp_turn_left",
    "lamp_turn_right",
    "lamp_low_beam",
    "lamp_high_beam",
    "lamp_pos_light",
    "lamp_auto_light",
    "lamp_ready",
    "lamp_side_stand",
    "lamp_charging",
    "lamp_abs_fault",
    "lamp_abs_off",
    "lamp_elec_connect",
    "ae4_nitrogen",
    "bt_connected",
    "proj_connected",
    "charging_time_min",
    "peak_power_w",
    "trip1_drive_h",
    "trip1_drive_m",
    "odo_avg_power",
    "media_playing",
    "dash_info_page",
    "lamp_tc",
    "lamp_fault",
    "lamp_low_batt",
    "lamp_cruise",
    "lamp_ble_key",
    "auto_hold",
    "lamp_parking",
];

pub const SUPPORTED_FX_STYLES: [&str; 8] = [
    "auto",
    "blades",
    "reticle",
    "aura",
    "horology",
    "poetic",
    "daylight",
    "none",
];

pub const SUPPORTED_CHROME_STYLES: [&str; 4] = [
    "hypermi_glass",
    "cyber_dark",
    "daylight_card",
    "minimal_oled",
];

pub const SUPPORTED_BOOT_STYLES: [&str; 8] = [
    "hypermi_wings",
    "cyber_ignition",
    "mecha_reactor",
    "track_redline",
    "warp_starfield",
    "logo_pulse",
    "minimal_fade",
    "none",
];

pub const SUPPORTED_TRANSITIONS: [&str; 3] = ["slide_fade", "cross_fade", "none"];

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct UiChromeSpec {
    pub chrome_style: String,
    pub bg_color: String,
    pub topbar_bg: String,
    pub card_bg: String,
    pub card_focus_bg: String,
    pub card_border: String,
    pub dock_bg: String,
    pub card_radius: f32,
    pub row_radius: f32,
    pub show_edge_pillars: bool,
    pub show_bottom_glow: bool,
    pub accent_mode: String,
    pub accent_fixed: String,
    pub home_title: String,
    pub settings_title: String,
    pub sysinfo_title: String,
    pub ota_title: String,
    pub home_tile_colors: Vec<String>,
}

impl Default for UiChromeSpec {
    fn default() -> Self {
        Self {
            chrome_style: "hypermi_glass".into(),
            bg_color: "#FF000000".into(),
            topbar_bg: "#E2080C14".into(),
            card_bg: "#AC0D121C".into(),
            card_focus_bg: "#D8151F2E".into(),
            card_border: "#2AFFFFFF".into(),
            dock_bg: "#760C121C".into(),
            card_radius: 22.0,
            row_radius: 16.0,
            show_edge_pillars: true,
            show_bottom_glow: true,
            accent_mode: "drive_mode".into(),
            accent_fixed: "#FF3898FF".into(),
            home_title: "车机主页菜单 · 多协议无线互联".into(),
            settings_title: "车辆设置与显示偏好".into(),
            sysinfo_title: "系统信息与多协议诊断".into(),
            ota_title: "近场 WiFi SoftAP OTA 刷写监控".into(),
            home_tile_colors: vec![
                "#3898FF".into(),
                "#38BDF8".into(),
                "#60A5FA".into(),
                "#34EE8E".into(),
                "#FF5E7E".into(),
                "#FF9F43".into(),
                "#D978FF".into(),
                "#FFB84D".into(),
                "#FF6B4A".into(),
                "#6EE7B7".into(),
            ],
        }
    }
}

impl UiChromeSpec {
    pub fn cyber_dark(accent: &str) -> Self {
        Self {
            chrome_style: "cyber_dark".into(),
            bg_color: "#FF060B11".into(),
            topbar_bg: "#E40A121C".into(),
            card_bg: "#C8101826".into(),
            card_focus_bg: "#E8162338".into(),
            card_border: "#361EE0FF".into(),
            dock_bg: "#8C0A121C".into(),
            card_radius: 16.0,
            row_radius: 12.0,
            show_edge_pillars: true,
            show_bottom_glow: true,
            accent_mode: "fixed".into(),
            accent_fixed: accent.into(),
            ..Self::default()
        }
    }

    pub fn daylight_card() -> Self {
        Self {
            chrome_style: "daylight_card".into(),
            bg_color: "#FFEDF3F8".into(),
            topbar_bg: "#F0FFFFFF".into(),
            card_bg: "#E4FFFFFF".into(),
            card_focus_bg: "#FFF0F9FF".into(),
            card_border: "#300284C7".into(),
            dock_bg: "#DCE2E8F0".into(),
            card_radius: 20.0,
            row_radius: 14.0,
            show_edge_pillars: false,
            show_bottom_glow: false,
            accent_mode: "fixed".into(),
            accent_fixed: "#FF0284C7".into(),
            ..Self::default()
        }
    }

    pub fn minimal_oled() -> Self {
        Self {
            chrome_style: "minimal_oled".into(),
            bg_color: "#FF080D14".into(),
            topbar_bg: "#B8080D14".into(),
            card_bg: "#960B121B".into(),
            card_focus_bg: "#CC121E2D".into(),
            card_border: "#22FFFFFF".into(),
            dock_bg: "#66080D14".into(),
            card_radius: 20.0,
            row_radius: 16.0,
            show_edge_pillars: false,
            show_bottom_glow: false,
            accent_mode: "fixed".into(),
            accent_fixed: "#FF38E8FF".into(),
            ..Self::default()
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct BootAnimSpec {
    pub enabled: bool,
    pub style: String,
    pub duration_ms: i32,
    pub show_boot_sweep: bool,
    pub bg_color: String,
    pub primary_color: String,
    pub secondary_color: String,
    pub logo_text: String,
    pub subtitle_text: String,
}

impl Default for BootAnimSpec {
    fn default() -> Self {
        Self {
            enabled: false,
            style: "hypermi_wings".into(),
            duration_ms: 850,
            show_boot_sweep: false,
            bg_color: "#FF000000".into(),
            primary_color: "#FF3898FF".into(),
            secondary_color: "#FF34EE8E".into(),
            logo_text: "ZEEHO AE5i".into(),
            subtitle_text: "HYPERMI COCKPIT · MINIDASH V4".into(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct TransitionSpec {
    pub page_transition: String,
    pub transition_ms: i32,
    pub focus_glide_ms: i32,
    pub enable_nitro_fx: bool,
    pub enable_toast_anim: bool,
    pub fx_style: String,
    pub enable_state_fx: bool,
    pub enable_interactive_dock: bool,
    pub fx_primary_color: String,
    pub fx_secondary_color: String,
    pub sport_tagline: String,
}

impl Default for TransitionSpec {
    fn default() -> Self {
        Self {
            page_transition: "slide_fade".into(),
            transition_ms: 200,
            focus_glide_ms: 55,
            enable_nitro_fx: true,
            enable_toast_anim: true,
            fx_style: "auto".into(),
            enable_state_fx: true,
            enable_interactive_dock: true,
            fx_primary_color: String::new(),
            fx_secondary_color: String::new(),
            sport_tagline: String::new(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct DayPaletteSpec {
    pub enabled: bool,
    pub bg_top: String,
    pub bg_bottom: String,
    pub surface_fill: String,
    pub text_primary: String,
    pub text_muted: String,
    pub accent_cyan: String,
    pub wallpaper_dim: f32,
}

impl Default for DayPaletteSpec {
    fn default() -> Self {
        Self {
            enabled: true,
            bg_top: "#EDF3F8".into(),
            bg_bottom: "#DCE5EF".into(),
            surface_fill: "#E8FFFFFF".into(),
            text_primary: "#0F172A".into(),
            text_muted: "#475569".into(),
            accent_cyan: "#0284C7".into(),
            wallpaper_dim: 0.25,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct CustomWidgetSpec {
    pub kind: String,
    pub bind: String,
    pub label: String,
    pub unit: String,
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
    pub min_val: f32,
    pub max_val: f32,
    pub color: String,
    pub font_size: i32,
}

impl Default for CustomWidgetSpec {
    fn default() -> Self {
        Self {
            kind: "pill".into(),
            bind: "motor_temp_c".into(),
            label: "电机温度".into(),
            unit: "°C".into(),
            x: 40.0,
            y: 96.0,
            w: 168.0,
            h: 32.0,
            min_val: 0.0,
            max_val: 120.0,
            color: "#1EE0FF".into(),
            font_size: 17,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct CanvasElementSpec {
    pub id: String,
    pub kind: String,
    pub bind: String,
    pub visible_when: String,
    pub asset: String,
    pub label: String,
    pub unit: String,
    pub align: String,
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
    pub radius: f32,
    pub thickness: f32,
    pub start_angle: f32,
    pub sweep_angle: f32,
    pub segments: i32,
    pub font_size: i32,
    pub vertical: bool,
    pub glow: bool,
    pub z_index: i32,
    pub min_val: f32,
    pub max_val: f32,
    pub warn_val: f32,
    pub red_val: f32,
    pub color: String,
    pub bg_color: String,
    pub border_color: String,
    pub warn_color: String,
    pub red_color: String,
}

impl Default for CanvasElementSpec {
    fn default() -> Self {
        Self {
            id: String::new(),
            kind: "text".into(),
            bind: String::new(),
            visible_when: String::new(),
            asset: String::new(),
            label: String::new(),
            unit: String::new(),
            align: "left".into(),
            x: 0.0,
            y: 0.0,
            w: 180.0,
            h: 40.0,
            radius: 0.0,
            thickness: 8.0,
            start_angle: 135.0,
            sweep_angle: 270.0,
            segments: 16,
            font_size: 17,
            vertical: false,
            glow: false,
            z_index: 0,
            min_val: 0.0,
            max_val: 100.0,
            warn_val: 0.0,
            red_val: 0.0,
            color: "#FF3898FF".into(),
            bg_color: "#00000000".into(),
            border_color: "#00000000".into(),
            warn_color: "#00000000".into(),
            red_color: "#00000000".into(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct ThemeSpec {
    pub schema_version: u32,
    pub id: String,
    pub name: String,
    pub layout: String,
    pub author: String,
    pub subtitle: String,

    pub bg_top: String,
    pub bg_bottom: String,
    pub surface_fill: String,
    pub text_primary: String,
    pub text_muted: String,
    pub accent_cyan: String,
    pub accent_green: String,
    pub accent_orange: String,
    pub accent_red: String,
    pub accent_regen: String,
    pub speed_color: String,
    pub speed_glow: String,

    pub wallpaper_alpha: f32,
    pub wallpaper_dim: f32,

    pub ramp_max_speed: i32,
    pub ramp_warn_speed: i32,
    pub ramp_red_speed: i32,
    pub power_max_w: i32,
    pub power_min_w: i32,

    pub is_light: bool,
    pub show_tpms: bool,
    pub show_power_arc: bool,
    pub show_speed_ramp: bool,
    pub show_battery_bars: bool,
    pub show_clock: bool,
    pub show_voltage: bool,
    pub show_odo: bool,
    pub show_boot_sweep: bool,
    pub show_fps_hud: bool,
    pub enable_animations: bool,
    pub anim_intensity: f32,

    pub ui_chrome: UiChromeSpec,
    pub boot_anim: BootAnimSpec,
    pub transitions: TransitionSpec,
    pub day_palette: DayPaletteSpec,

    pub custom_widgets: Vec<CustomWidgetSpec>,
    pub canvas_elements: Vec<CanvasElementSpec>,
}

impl Default for ThemeSpec {
    fn default() -> Self {
        Self::builtin_hypermi()
    }
}

pub const SUPPORTED_LAYOUTS: [&str; 7] = [
    "neon_cyber",
    "apex_dial",
    "warp_hud",
    "daylight_clean",
    "minimal_pure",
    "hypermi",
    "custom_canvas",
];

pub const SUPPORTED_BINDS: [&str; 19] = [
    "speed_kmh",
    "power_w",
    "soc_pct",
    "batt_voltage_v",
    "batt_current_a",
    "motor_rpm",
    "motor_temp_c",
    "batt_temp_c",
    "odo_km",
    "trip_km",
    "range_km",
    "front_bar",
    "rear_bar",
    "batt_12v_v",
    "avg_speed_kmh",
    "max_speed_kmh",
    "clock",
    "gear",
    "driving_mode",
];

/// Parse `#RRGGBB` or `#AARRGGBB` into `[r, g, b, a]`.
pub fn parse_hex_rgba(s: &str) -> Option<[u8; 4]> {
    let raw = s.trim().strip_prefix('#').unwrap_or(s.trim());
    if raw.len() == 6 {
        let v = u32::from_str_radix(raw, 16).ok()?;
        return Some([
            ((v >> 16) & 0xFF) as u8,
            ((v >> 8) & 0xFF) as u8,
            (v & 0xFF) as u8,
            255,
        ]);
    }
    if raw.len() == 8 {
        let v = u32::from_str_radix(raw, 16).ok()?;
        return Some([
            ((v >> 16) & 0xFF) as u8,
            ((v >> 8) & 0xFF) as u8,
            (v & 0xFF) as u8,
            ((v >> 24) & 0xFF) as u8,
        ]);
    }
    None
}

fn srgb_to_linear(c: u8) -> f32 {
    let x = (c as f32) / 255.0;
    if x <= 0.03928 {
        x / 12.92
    } else {
        ((x + 0.055) / 1.055).powf(2.4)
    }
}

/// Computes WCAG relative contrast ratio between `fg` (composited over `bg`) and opaque `bg`.
pub fn wcag_contrast_ratio(fg: &str, bg: &str) -> Option<f32> {
    let f = parse_hex_rgba(fg)?;
    let b = parse_hex_rgba(bg)?;
    let a = f[3] as f32 / 255.0;
    let inv = 1.0 - a;
    let r = (f[0] as f32 * a + b[0] as f32 * inv).round().clamp(0.0, 255.0) as u8;
    let g = (f[1] as f32 * a + b[1] as f32 * inv).round().clamp(0.0, 255.0) as u8;
    let bl = (f[2] as f32 * a + b[2] as f32 * inv).round().clamp(0.0, 255.0) as u8;
    let l1 = 0.2126 * srgb_to_linear(r) + 0.7152 * srgb_to_linear(g) + 0.0722 * srgb_to_linear(bl);
    let l2 = 0.2126 * srgb_to_linear(b[0]) + 0.7152 * srgb_to_linear(b[1]) + 0.0722 * srgb_to_linear(b[2]);
    let (hi, lo) = if l1 >= l2 { (l1, l2) } else { (l2, l1) };
    Some((hi + 0.05) / (lo + 0.05))
}

impl ThemeSpec {
    pub fn validate(&self) -> Result<(), SchemaError> {
        if self.id.is_empty()
            || self.id.len() > 32
            || !self
                .id
                .chars()
                .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '_' || c == '-')
        {
            return Err(SchemaError::InvalidId(self.id.clone()));
        }
        if self.name.trim().is_empty() || self.name.chars().count() > 24 {
            return Err(SchemaError::InvalidName);
        }
        if !SUPPORTED_LAYOUTS.contains(&self.layout.as_str()) {
            return Err(SchemaError::InvalidLayout(self.layout.clone()));
        }
        let color_fields = [
            ("bg_top", &self.bg_top),
            ("bg_bottom", &self.bg_bottom),
            ("surface_fill", &self.surface_fill),
            ("text_primary", &self.text_primary),
            ("text_muted", &self.text_muted),
            ("accent_cyan", &self.accent_cyan),
            ("accent_green", &self.accent_green),
            ("accent_orange", &self.accent_orange),
            ("accent_red", &self.accent_red),
            ("accent_regen", &self.accent_regen),
            ("speed_color", &self.speed_color),
            ("speed_glow", &self.speed_glow),
        ];
        for (field, val) in color_fields {
            if parse_hex_rgba(val).is_none() {
                return Err(SchemaError::InvalidColor {
                    field,
                    value: val.clone(),
                });
            }
        }
        if self.ramp_max_speed < 40
            || self.ramp_warn_speed >= self.ramp_red_speed
            || self.ramp_red_speed > self.ramp_max_speed
        {
            return Err(SchemaError::InvalidRampRange);
        }
        if !SUPPORTED_CHROME_STYLES.contains(&self.ui_chrome.chrome_style.as_str()) {
            return Err(SchemaError::InvalidChromeStyle(
                self.ui_chrome.chrome_style.clone(),
            ));
        }
        if !SUPPORTED_BOOT_STYLES.contains(&self.boot_anim.style.as_str()) {
            return Err(SchemaError::InvalidBootStyle(self.boot_anim.style.clone()));
        }
        if !SUPPORTED_TRANSITIONS.contains(&self.transitions.page_transition.as_str()) {
            return Err(SchemaError::InvalidTransitionStyle(
                self.transitions.page_transition.clone(),
            ));
        }
        if !SUPPORTED_FX_STYLES.contains(&self.transitions.fx_style.as_str()) {
            return Err(SchemaError::InvalidTransitionStyle(
                self.transitions.fx_style.clone(),
            ));
        }
        if !self.transitions.fx_primary_color.is_empty()
            && parse_hex_rgba(&self.transitions.fx_primary_color).is_none()
        {
            return Err(SchemaError::InvalidColor {
                field: "transitions.fx_primary_color",
                value: self.transitions.fx_primary_color.clone(),
            });
        }
        if !self.transitions.fx_secondary_color.is_empty()
            && parse_hex_rgba(&self.transitions.fx_secondary_color).is_none()
        {
            return Err(SchemaError::InvalidColor {
                field: "transitions.fx_secondary_color",
                value: self.transitions.fx_secondary_color.clone(),
            });
        }
        if self.transitions.sport_tagline.len() > 48 {
            return Err(SchemaError::InvalidTransitionStyle(
                self.transitions.sport_tagline.clone(),
            ));
        }
        for (field, val) in [
            ("ui_chrome.bg_color", &self.ui_chrome.bg_color),
            ("ui_chrome.topbar_bg", &self.ui_chrome.topbar_bg),
            ("ui_chrome.card_bg", &self.ui_chrome.card_bg),
            ("ui_chrome.card_focus_bg", &self.ui_chrome.card_focus_bg),
            ("ui_chrome.card_border", &self.ui_chrome.card_border),
            ("ui_chrome.dock_bg", &self.ui_chrome.dock_bg),
            ("ui_chrome.accent_fixed", &self.ui_chrome.accent_fixed),
            ("boot_anim.bg_color", &self.boot_anim.bg_color),
            ("boot_anim.primary_color", &self.boot_anim.primary_color),
            ("boot_anim.secondary_color", &self.boot_anim.secondary_color),
            ("day_palette.bg_top", &self.day_palette.bg_top),
            ("day_palette.bg_bottom", &self.day_palette.bg_bottom),
            ("day_palette.surface_fill", &self.day_palette.surface_fill),
            ("day_palette.text_primary", &self.day_palette.text_primary),
            ("day_palette.text_muted", &self.day_palette.text_muted),
            ("day_palette.accent_cyan", &self.day_palette.accent_cyan),
        ] {
            if parse_hex_rgba(val).is_none() {
                return Err(SchemaError::InvalidColor {
                    field,
                    value: val.clone(),
                });
            }
        }
        if self.canvas_elements.len() > MAX_CANVAS_ELEMENTS {
            return Err(SchemaError::InvalidCanvasElement(format!(
                "canvas_elements 最多支持 {} 个组件，当前 {}",
                MAX_CANVAS_ELEMENTS,
                self.canvas_elements.len()
            )));
        }
        for (i, el) in self.canvas_elements.iter().enumerate() {
            if !SUPPORTED_CANVAS_KINDS.contains(&el.kind.as_str()) {
                return Err(SchemaError::InvalidCanvasElement(format!(
                    "#{i} 不支持的 kind `{}`",
                    el.kind
                )));
            }
            if !el.bind.is_empty() && !SUPPORTED_CANVAS_BINDS.contains(&el.bind.as_str()) {
                return Err(SchemaError::InvalidCanvasElement(format!(
                    "#{i} 不支持的 bind `{}`",
                    el.bind
                )));
            }
            if !el.asset.is_empty() {
                let rest = el.asset.strip_prefix("assets/").unwrap_or("");
                let ok_name = el.asset.starts_with("assets/")
                    && rest.ends_with(".png")
                    && rest.len() > 4
                    && rest.len() <= 64
                    && !rest.contains("..")
                    && rest.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-' || b == b'.');
                if !ok_name {
                    return Err(SchemaError::InvalidCanvasElement(format!(
                        "#{i} asset `{}` 必须为 assets/<safe>.png",
                        el.asset
                    )));
                }
            }
            if el.kind == "image" && el.asset.is_empty() {
                return Err(SchemaError::InvalidCanvasElement(format!(
                    "#{i} image 组件必须设置 asset"
                )));
            }
            for (cname, cval) in [
                ("color", &el.color),
                ("bg_color", &el.bg_color),
                ("border_color", &el.border_color),
                ("warn_color", &el.warn_color),
                ("red_color", &el.red_color),
            ] {
                if parse_hex_rgba(cval).is_none() {
                    return Err(SchemaError::InvalidCanvasElement(format!(
                        "#{i} 颜色 `{cname}` = `{cval}` 格式错误"
                    )));
                }
            }
            if el.w < 1.0
                || el.h < 1.0
                || el.x < 0.0
                || el.y < 0.0
                || (el.x + el.w) > 1024.0
                || (el.y + el.h) > 600.0
                || !el.x.is_finite()
                || !el.y.is_finite()
                || !el.w.is_finite()
                || !el.h.is_finite()
            {
                return Err(SchemaError::InvalidCanvasElement(format!(
                    "#{i} 超出 1024x600 画布范围 (x={}, y={}, w={}, h={})",
                    el.x, el.y, el.w, el.h
                )));
            }
            if el.max_val <= el.min_val {
                return Err(SchemaError::InvalidCanvasElement(format!(
                    "#{i} max_val ({}) 必须大于 min_val ({})",
                    el.max_val, el.min_val
                )));
            }
            if el.segments < 1 || el.segments > 64 {
                return Err(SchemaError::InvalidCanvasElement(format!(
                    "#{i} segments ({}) 必须在 1..=64",
                    el.segments
                )));
            }
        }
        if self.layout == "custom_canvas"
            && !self.canvas_elements.iter().any(|e| e.bind == "speed_kmh")
        {
            return Err(SchemaError::InvalidCanvasElement(
                "custom_canvas 布局至少需要一个绑定 speed_kmh 的元素".into(),
            ));
        }
        Ok(())
    }

    pub fn builtin_neon_cyber() -> Self {
        Self {
            schema_version: 4,
            id: "neon_cyber".into(),
            name: "霓虹赛道".into(),
            layout: "neon_cyber".into(),
            author: "MiniDash".into(),
            subtitle: "斜切电柱 · 24段功率环 · 阶梯速度带".into(),
            bg_top: "#060B11".into(),
            bg_bottom: "#0A1017".into(),
            surface_fill: "#D0101822".into(),
            text_primary: "#F2F6FA".into(),
            text_muted: "#9FB0C2".into(),
            accent_cyan: "#1EE0FF".into(),
            accent_green: "#9BF23A".into(),
            accent_orange: "#FF8C1A".into(),
            accent_red: "#F52A38".into(),
            accent_regen: "#39E58C".into(),
            speed_color: "#FFF5F6".into(),
            speed_glow: "#FF3B5C".into(),
            wallpaper_alpha: 0.35,
            wallpaper_dim: 0.62,
            ramp_max_speed: 80,
            ramp_warn_speed: 58,
            ramp_red_speed: 70,
            power_max_w: 4500,
            power_min_w: -1000,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.0,
            ui_chrome: UiChromeSpec::cyber_dark("#FF1EE0FF"),
            boot_anim: BootAnimSpec {
                style: "cyber_ignition".into(),
                duration_ms: 850,
                primary_color: "#FF1EE0FF".into(),
                secondary_color: "#FF9BF23A".into(),
                subtitle_text: "NEON CYBER · MINIDASH V4".into(),
                ..BootAnimSpec::default()
            },
            transitions: TransitionSpec {
                fx_style: "blades".into(),
                fx_primary_color: "#FF1EE0FF".into(),
                fx_secondary_color: "#FF9BF23A".into(),
                sport_tagline: "CYBER OVERDRIVE".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec::default(),
            custom_widgets: Vec::new(),
            canvas_elements: Vec::new(),
        }
    }

    pub fn builtin_apex_dial() -> Self {
        Self {
            schema_version: 4,
            id: "apex_dial".into(),
            name: "机械双环".into(),
            layout: "apex_dial".into(),
            author: "MiniDash".into(),
            subtitle: "双240°机械指针 · 红区脉冲 · 中置三电".into(),
            bg_top: "#05070C".into(),
            bg_bottom: "#0B1018".into(),
            surface_fill: "#D8111824".into(),
            text_primary: "#F5F8FC".into(),
            text_muted: "#8FA2B6".into(),
            accent_cyan: "#22D3EE".into(),
            accent_green: "#34D399".into(),
            accent_orange: "#FB923C".into(),
            accent_red: "#EF4444".into(),
            accent_regen: "#2DD4BF".into(),
            speed_color: "#FFFFFF".into(),
            speed_glow: "#22D3EE".into(),
            wallpaper_alpha: 0.28,
            wallpaper_dim: 0.68,
            ramp_max_speed: 100,
            ramp_warn_speed: 72,
            ramp_red_speed: 85,
            power_max_w: 5000,
            power_min_w: -1200,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.0,
            ui_chrome: UiChromeSpec::cyber_dark("#FF22D3EE"),
            boot_anim: BootAnimSpec {
                style: "mecha_reactor".into(),
                duration_ms: 900,
                primary_color: "#FF22D3EE".into(),
                secondary_color: "#FF34D399".into(),
                subtitle_text: "APEX DIAL · MINIDASH V4".into(),
                ..BootAnimSpec::default()
            },
            transitions: TransitionSpec {
                fx_style: "horology".into(),
                fx_primary_color: "#FF22D3EE".into(),
                fx_secondary_color: "#FFEF4444".into(),
                sport_tagline: "TWIN CHRONO APEX".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec::default(),
            custom_widgets: Vec::new(),
            canvas_elements: Vec::new(),
        }
    }

    pub fn builtin_warp_hud() -> Self {
        Self {
            schema_version: 4,
            id: "warp_hud".into(),
            name: "曲速机甲".into(),
            layout: "warp_hud".into(),
            author: "MiniDash".into(),
            subtitle: "随速曲速星流 · 双翼能量阶梯 · 科幻座舱".into(),
            bg_top: "#040611".into(),
            bg_bottom: "#0D0B1E".into(),
            surface_fill: "#CC14162E".into(),
            text_primary: "#F8FAFF".into(),
            text_muted: "#9AA5C8".into(),
            accent_cyan: "#38BDF8".into(),
            accent_green: "#4ADE80".into(),
            accent_orange: "#F59E0B".into(),
            accent_red: "#F43F5E".into(),
            accent_regen: "#2DD4BF".into(),
            speed_color: "#F0F9FF".into(),
            speed_glow: "#818CF8".into(),
            wallpaper_alpha: 0.30,
            wallpaper_dim: 0.65,
            ramp_max_speed: 90,
            ramp_warn_speed: 65,
            ramp_red_speed: 78,
            power_max_w: 4500,
            power_min_w: -1000,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.1,
            ui_chrome: UiChromeSpec::cyber_dark("#FF38BDF8"),
            boot_anim: BootAnimSpec {
                style: "warp_starfield".into(),
                duration_ms: 900,
                primary_color: "#FF38BDF8".into(),
                secondary_color: "#FF818CF8".into(),
                subtitle_text: "WARP HUD · MINIDASH V4".into(),
                ..BootAnimSpec::default()
            },
            transitions: TransitionSpec {
                fx_style: "reticle".into(),
                fx_primary_color: "#FF38BDF8".into(),
                fx_secondary_color: "#FFF59E0B".into(),
                sport_tagline: "WARP DRIVE ENGAGED".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec::default(),
            custom_widgets: Vec::new(),
            canvas_elements: Vec::new(),
        }
    }

    pub fn builtin_daylight_clean() -> Self {
        Self {
            schema_version: 4,
            id: "daylight_clean".into(),
            name: "日间晴空".into(),
            layout: "daylight_clean".into(),
            author: "MiniDash".into(),
            subtitle: "高反差强光清晰 · 无框极净 · 晴天专用".into(),
            bg_top: "#EDF3F8".into(),
            bg_bottom: "#DCE5EF".into(),
            surface_fill: "#E8FFFFFF".into(),
            text_primary: "#0F172A".into(),
            text_muted: "#475569".into(),
            accent_cyan: "#0284C7".into(),
            accent_green: "#16A34A".into(),
            accent_orange: "#EA580C".into(),
            accent_red: "#DC2626".into(),
            accent_regen: "#0D9488".into(),
            speed_color: "#09111E".into(),
            speed_glow: "#38BDF8".into(),
            wallpaper_alpha: 0.18,
            wallpaper_dim: 0.25,
            ramp_max_speed: 80,
            ramp_warn_speed: 58,
            ramp_red_speed: 70,
            power_max_w: 4500,
            power_min_w: -1000,
            is_light: true,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 0.9,
            ui_chrome: UiChromeSpec::daylight_card(),
            boot_anim: BootAnimSpec {
                style: "minimal_fade".into(),
                duration_ms: 750,
                bg_color: "#FFEDF3F8".into(),
                primary_color: "#FF0284C7".into(),
                secondary_color: "#FF16A34A".into(),
                subtitle_text: "DAYLIGHT CLEAN · MINIDASH V4".into(),
                ..BootAnimSpec::default()
            },
            transitions: TransitionSpec {
                fx_style: "daylight".into(),
                fx_primary_color: "#FF0284C7".into(),
                fx_secondary_color: "#FF16A34A".into(),
                sport_tagline: "DAYLIGHT CRUISE".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec {
                enabled: false,
                ..DayPaletteSpec::default()
            },
            custom_widgets: Vec::new(),
            canvas_elements: Vec::new(),
        }
    }

    pub fn builtin_minimal_pure() -> Self {
        Self {
            schema_version: 4,
            id: "minimal_pure".into(),
            name: "极简壁纸".into(),
            layout: "minimal_pure".into(),
            author: "MiniDash".into(),
            subtitle: "高透壁纸展示 · 居中巨型车速 · 三页底栏".into(),
            bg_top: "#080D14".into(),
            bg_bottom: "#0B1119".into(),
            surface_fill: "#A80B121B".into(),
            text_primary: "#FFFFFF".into(),
            text_muted: "#D0DCE8".into(),
            accent_cyan: "#38E8FF".into(),
            accent_green: "#8DF550".into(),
            accent_orange: "#FFA133".into(),
            accent_red: "#FF4555".into(),
            accent_regen: "#39E58C".into(),
            speed_color: "#FFFFFF".into(),
            speed_glow: "#22C8F0".into(),
            wallpaper_alpha: 0.94,
            wallpaper_dim: 0.28,
            ramp_max_speed: 80,
            ramp_warn_speed: 58,
            ramp_red_speed: 70,
            power_max_w: 4500,
            power_min_w: -1000,
            is_light: false,
            show_tpms: true,
            show_power_arc: false,
            show_speed_ramp: false,
            show_battery_bars: false,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 0.8,
            ui_chrome: UiChromeSpec::minimal_oled(),
            boot_anim: BootAnimSpec {
                style: "logo_pulse".into(),
                duration_ms: 800,
                primary_color: "#FF38E8FF".into(),
                secondary_color: "#FF8DF550".into(),
                subtitle_text: "MINIMAL PURE · MINIDASH V4".into(),
                ..BootAnimSpec::default()
            },
            transitions: TransitionSpec {
                fx_style: "poetic".into(),
                fx_primary_color: "#FF38E8FF".into(),
                fx_secondary_color: "#FF8DF550".into(),
                sport_tagline: "PURE HORIZON".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec::default(),
            custom_widgets: Vec::new(),
            canvas_elements: Vec::new(),
        }
    }

    /// Showcase third-party custom theme demonstrating declarative custom_widgets binding.
    pub fn custom_track_pro() -> Self {
        Self {
            schema_version: 4,
            id: "track_pro_custom".into(),
            name: "极核赛道Pro".into(),
            layout: "apex_dial".into(),
            author: "Community".into(),
            subtitle: "社区扩展组件 · 电机温控弧 · 实时极速胶囊".into(),
            bg_top: "#07050D".into(),
            bg_bottom: "#14091B".into(),
            surface_fill: "#D8191229".into(),
            text_primary: "#FDF4FF".into(),
            text_muted: "#C4B5D6".into(),
            accent_cyan: "#38BDF8".into(),
            accent_green: "#4ADE80".into(),
            accent_orange: "#FB7185".into(),
            accent_red: "#F43F5E".into(),
            accent_regen: "#2DD4BF".into(),
            speed_color: "#FFFFFF".into(),
            speed_glow: "#F43F5E".into(),
            wallpaper_alpha: 0.25,
            wallpaper_dim: 0.65,
            ramp_max_speed: 100,
            ramp_warn_speed: 75,
            ramp_red_speed: 88,
            power_max_w: 5000,
            power_min_w: -1200,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.0,
            ui_chrome: UiChromeSpec::cyber_dark("#FFF43F5E"),
            boot_anim: BootAnimSpec {
                style: "track_redline".into(),
                duration_ms: 900,
                primary_color: "#FFFF3B30".into(),
                secondary_color: "#FF34EE8E".into(),
                subtitle_text: "TRACK PRO · MINIDASH V4".into(),
                ..BootAnimSpec::default()
            },
            transitions: TransitionSpec {
                fx_style: "blades".into(),
                fx_primary_color: "#FFF43F5E".into(),
                fx_secondary_color: "#FF38BDF8".into(),
                sport_tagline: "TRACK PRO TELEMETRY".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec::default(),
            custom_widgets: vec![
                CustomWidgetSpec {
                    kind: "pill".into(),
                    bind: "motor_temp_c".into(),
                    label: "电机温度".into(),
                    unit: "°C".into(),
                    x: 432.0,
                    y: 454.0,
                    w: 164.0,
                    h: 34.0,
                    min_val: 0.0,
                    max_val: 120.0,
                    color: "#FB7185".into(),
                    font_size: 17,
                },
                CustomWidgetSpec {
                    kind: "pill".into(),
                    bind: "max_speed_kmh".into(),
                    label: "极速".into(),
                    unit: "km/h".into(),
                    x: 432.0,
                    y: 96.0,
                    w: 164.0,
                    h: 34.0,
                    min_val: 0.0,
                    max_val: 120.0,
                    color: "#38BDF8".into(),
                    font_size: 17,
                },
            ],
            canvas_elements: Vec::new(),
        }
    }

    pub fn builtin_hypermi() -> Self {
        Self {
            schema_version: 4,
            id: "hypermi".into(),
            name: "澎湃座舱 · 无极光翼".into(),
            layout: "hypermi".into(),
            author: "zeewho-labs".into(),
            subtitle: "SU7无框座舱 · 对称光翼 · 滚动速度尺 · 黄金点阵".into(),
            bg_top: "#000000".into(),
            bg_bottom: "#000000".into(),
            surface_fill: "#E6121822".into(),
            text_primary: "#FFFFFF".into(),
            text_muted: "#C4D6EB".into(),
            accent_cyan: "#3898FF".into(),
            accent_green: "#3CE669".into(),
            accent_orange: "#FFB84D".into(),
            accent_red: "#FF3B30".into(),
            accent_regen: "#34EE8E".into(),
            speed_color: "#FFFFFF".into(),
            speed_glow: "#DA1822".into(),
            wallpaper_alpha: 0.22,
            wallpaper_dim: 0.72,
            ramp_max_speed: 100,
            ramp_warn_speed: 70,
            ramp_red_speed: 85,
            power_max_w: 6800,
            power_min_w: -1800,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.0,
            ui_chrome: UiChromeSpec::default(),
            boot_anim: BootAnimSpec::default(),
            transitions: TransitionSpec {
                fx_style: "blades".into(),
                fx_primary_color: "#FF3898FF".into(),
                fx_secondary_color: "#FFFFB84D".into(),
                sport_tagline: "HYPERMI ULTRA".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec::default(),
            custom_widgets: Vec::new(),
            canvas_elements: Vec::new(),
        }
    }

    pub fn custom_canvas_horizon() -> Self {
        Self {
            schema_version: 4,
            id: "canvas_horizon".into(),
            name: "自由画布 · 极简视界".into(),
            layout: "custom_canvas".into(),
            author: "ZYNPG-JH".into(),
            subtitle: "Schema v3 自由画布布局 · 所见即所得".into(),
            bg_top: "#060912".into(),
            bg_bottom: "#0A101E".into(),
            surface_fill: "#990D1422".into(),
            text_primary: "#F4F8FF".into(),
            text_muted: "#9AB0CA".into(),
            accent_cyan: "#38BDF8".into(),
            accent_green: "#34EE8E".into(),
            accent_orange: "#FFB84D".into(),
            accent_red: "#FF3B30".into(),
            accent_regen: "#34EE8E".into(),
            speed_color: "#FFFFFF".into(),
            speed_glow: "#38BDF8".into(),
            wallpaper_alpha: 0.72,
            wallpaper_dim: 0.48,
            ramp_max_speed: 120,
            ramp_warn_speed: 70,
            ramp_red_speed: 90,
            power_max_w: 6800,
            power_min_w: -2000,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.0,
            ui_chrome: UiChromeSpec::cyber_dark("#FF38BDF8"),
            boot_anim: BootAnimSpec {
                enabled: true,
                style: "warp_starfield".into(),
                duration_ms: 850,
                show_boot_sweep: false,
                bg_color: "#FF060912".into(),
                primary_color: "#FF38BDF8".into(),
                secondary_color: "#FF34EE8E".into(),
                logo_text: "HORIZON v3".into(),
                subtitle_text: "CUSTOM CANVAS · DECLARATIVE ENGINE".into(),
            },
            transitions: TransitionSpec {
                fx_style: "aura".into(),
                fx_primary_color: "#FF38BDF8".into(),
                fx_secondary_color: "#FF34EE8E".into(),
                sport_tagline: "HORIZON COCKPIT".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec {
                enabled: false,
                ..DayPaletteSpec::default()
            },
            custom_widgets: Vec::new(),
            canvas_elements: vec![
                CanvasElementSpec {
                    id: "top_bar".into(), kind: "rect".into(), x: 24.0, y: 12.0, w: 976.0, h: 46.0,
                    radius: 16.0, bg_color: "#990D1422".into(), border_color: "#28FFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "title_lbl".into(), kind: "label".into(), label: "HORIZON CANVAS v3".into(),
                    x: 44.0, y: 18.0, w: 220.0, h: 34.0, font_size: 17, color: "#38BDF8".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "clock_txt".into(), kind: "text".into(), bind: "clock".into(), align: "center".into(),
                    x: 442.0, y: 18.0, w: 140.0, h: 34.0, font_size: 22, color: "#F4F8FF".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "turn_l".into(), kind: "telltale".into(), bind: "lamp_turn_left".into(), label: "左转".into(),
                    x: 280.0, y: 19.0, w: 84.0, h: 32.0, color: "#34EE8E".into(), bg_color: "#22101A28".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "ready_tt".into(), kind: "telltale".into(), bind: "lamp_ready".into(), label: "READY".into(),
                    x: 872.0, y: 19.0, w: 112.0, h: 32.0, color: "#34EE8E".into(), bg_color: "#22101A28".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "rpm_ring_bg".into(), kind: "circle".into(),
                    x: 46.0, y: 116.0, w: 272.0, h: 272.0, radius: 136.0, thickness: 10.0,
                    bg_color: "#330D1626".into(), border_color: "#38FFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "rpm_arc".into(), kind: "segmented_arc".into(), bind: "motor_rpm".into(),
                    start_angle: 135.0, sweep_angle: 270.0, segments: 24, thickness: 18.0,
                    min_val: 0.0, max_val: 1600.0, warn_val: 1100.0, red_val: 1350.0,
                    x: 56.0, y: 126.0, w: 252.0, h: 252.0,
                    color: "#38BDF8".into(), bg_color: "#3818263A".into(), warn_color: "#FFB84D".into(), red_color: "#FF3B30".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "rpm_needle".into(), kind: "needle".into(), bind: "motor_rpm".into(),
                    start_angle: 135.0, sweep_angle: 270.0, thickness: 8.0,
                    min_val: 0.0, max_val: 1600.0, x: 76.0, y: 146.0, w: 212.0, h: 212.0,
                    color: "#FF5E7E".into(), z_index: 3,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "spd_big".into(), kind: "big_number".into(), bind: "speed_kmh".into(), unit: "km/h".into(),
                    align: "center".into(), glow: true, font_size: 148,
                    min_val: 0.0, max_val: 120.0, warn_val: 70.0, red_val: 90.0,
                    x: 336.0, y: 128.0, w: 304.0, h: 220.0,
                    color: "#FFFFFF".into(), warn_color: "#FFB84D".into(), red_color: "#FF3B30".into(), border_color: "#38BDF8".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "pwr_curve".into(), kind: "curve".into(), bind: "power_w".into(), label: "功率曲线".into(), unit: "W".into(),
                    min_val: -2000.0, max_val: 6800.0, thickness: 10.0, radius: 18.0,
                    x: 660.0, y: 116.0, w: 324.0, h: 156.0,
                    color: "#34EE8E".into(), bg_color: "#AA0D1422".into(), border_color: "#2AFFFFFF".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "soc_bar".into(), kind: "segmented_bar".into(), bind: "soc_pct".into(),
                    segments: 10, vertical: false, min_val: 0.0, max_val: 100.0,
                    x: 660.0, y: 292.0, w: 324.0, h: 28.0,
                    color: "#34EE8E".into(), bg_color: "#4418263A".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "pwr_bar".into(), kind: "bar".into(), bind: "power_w".into(), label: "实时功率".into(), unit: "W".into(),
                    min_val: 0.0, max_val: 6800.0, radius: 10.0,
                    x: 660.0, y: 336.0, w: 324.0, h: 46.0,
                    color: "#38BDF8".into(), bg_color: "#4418263A".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "dock_bg".into(), kind: "rect".into(),
                    x: 24.0, y: 514.0, w: 976.0, h: 68.0, radius: 20.0,
                    bg_color: "#960D1422".into(), border_color: "#2CFFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "odo_pill".into(), kind: "pill".into(), bind: "odo_km".into(), label: "总里程".into(), unit: "km".into(),
                    x: 42.0, y: 528.0, w: 220.0, h: 40.0, color: "#38BDF8".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "rng_pill".into(), kind: "pill".into(), bind: "range_km".into(), label: "续航".into(), unit: "km".into(),
                    x: 276.0, y: 528.0, w: 190.0, h: 40.0, color: "#34EE8E".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "tp_f".into(), kind: "pill".into(), bind: "front_bar".into(), label: "前胎压".into(), unit: "bar".into(),
                    x: 480.0, y: 528.0, w: 180.0, h: 40.0, color: "#FFB84D".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "mode_pill".into(), kind: "pill".into(), bind: "driving_mode".into(), label: "模式".into(),
                    visible_when: "gear!=0".into(),
                    x: 816.0, y: 528.0, w: 166.0, h: 40.0, color: "#FF5E7E".into(), z_index: 2,
                    ..Default::default()
                },
            ],
        }
    }

    pub fn custom_canvas_mecha() -> Self {
        Self {
            schema_version: 4,
            id: "canvas_mecha".into(),
            name: "自由画布 · 机甲星环".into(),
            layout: "custom_canvas".into(),
            author: "ZYNPG-JH".into(),
            subtitle: "Schema v3.1 切角机甲卡片 · 刻度环 · 氛围光晕".into(),
            bg_top: "#070910".into(),
            bg_bottom: "#0D1322".into(),
            surface_fill: "#BE0F1624".into(),
            text_primary: "#F8FAFC".into(),
            text_muted: "#94A3B8".into(),
            accent_cyan: "#38BDF8".into(),
            accent_green: "#34EE8E".into(),
            accent_orange: "#FFD000".into(),
            accent_red: "#E61E2A".into(),
            accent_regen: "#34EE8E".into(),
            speed_color: "#FFFFFF".into(),
            speed_glow: "#FFD000".into(),
            wallpaper_alpha: 0.72,
            wallpaper_dim: 0.50,
            ramp_max_speed: 120,
            ramp_warn_speed: 75,
            ramp_red_speed: 95,
            power_max_w: 6800,
            power_min_w: -2000,
            is_light: false,
            show_tpms: true,
            show_power_arc: true,
            show_speed_ramp: true,
            show_battery_bars: true,
            show_clock: true,
            show_voltage: true,
            show_odo: true,
            show_boot_sweep: false,
            show_fps_hud: false,
            enable_animations: true,
            anim_intensity: 1.0,
            ui_chrome: UiChromeSpec::cyber_dark("#FFFFD000"),
            boot_anim: BootAnimSpec {
                enabled: true,
                style: "mecha_reactor".into(),
                duration_ms: 850,
                show_boot_sweep: false,
                bg_color: "#FF070910".into(),
                primary_color: "#FFFFD000".into(),
                secondary_color: "#FFE61E2A".into(),
                logo_text: "MECHA v3.1".into(),
                subtitle_text: "CHAMFER WING · DIAL TICKS · BIDIR BAR".into(),
            },
            transitions: TransitionSpec {
                fx_style: "reticle".into(),
                fx_primary_color: "#FFFFD000".into(),
                fx_secondary_color: "#FFE61E2A".into(),
                sport_tagline: "MECHA REACTOR".into(),
                ..TransitionSpec::default()
            },
            day_palette: DayPaletteSpec {
                enabled: false,
                ..DayPaletteSpec::default()
            },
            custom_widgets: Vec::new(),
            canvas_elements: vec![
                CanvasElementSpec {
                    id: "top_hdr".into(), kind: "chamfer_rect".into(),
                    x: 20.0, y: 12.0, w: 984.0, h: 46.0, radius: 10.0, thickness: 6.0,
                    color: "#FFFFD000".into(), bg_color: "#AA0F1624".into(), border_color: "#33FFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "title_lbl".into(), kind: "label".into(), label: "MECHA CANVAS v3.1".into(),
                    x: 42.0, y: 18.0, w: 240.0, h: 34.0, font_size: 17, color: "#FFD000".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "clock_txt".into(), kind: "text".into(), bind: "clock".into(), align: "center".into(),
                    x: 442.0, y: 18.0, w: 140.0, h: 34.0, font_size: 22, color: "#F8FAFC".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "ready_tt".into(), kind: "telltale".into(), bind: "lamp_ready".into(), label: "READY".into(),
                    x: 876.0, y: 19.0, w: 110.0, h: 32.0, color: "#34EE8E".into(), bg_color: "#22101A28".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "left_wing".into(), kind: "chamfer_rect".into(),
                    x: 22.0, y: 76.0, w: 256.0, h: 426.0, radius: 14.0, thickness: 9.0,
                    color: "#FFFFD000".into(), bg_color: "#BE0F1624".into(), border_color: "#2EFFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "soc_txt".into(), kind: "text".into(), bind: "soc_pct".into(), label: "剩余电量".into(), unit: "%".into(),
                    x: 40.0, y: 96.0, w: 218.0, h: 40.0, font_size: 22, color: "#F8FAFC".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "soc_seg".into(), kind: "segmented_bar".into(), bind: "soc_pct".into(),
                    segments: 10, min_val: 0.0, max_val: 100.0, x: 40.0, y: 148.0, w: 218.0, h: 26.0,
                    color: "#FFD000".into(), bg_color: "#441C283B".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "rng_txt".into(), kind: "text".into(), bind: "range_km".into(), label: "续航".into(), unit: "km".into(),
                    x: 40.0, y: 192.0, w: 218.0, h: 36.0, font_size: 17, color: "#FFD000".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "volt_txt".into(), kind: "text".into(), bind: "batt_voltage_v".into(), label: "电压".into(), unit: "V".into(),
                    x: 40.0, y: 240.0, w: 218.0, h: 34.0, font_size: 17, color: "#94A3B8".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "tpms_f".into(), kind: "pill".into(), bind: "front_bar".into(), label: "前胎压".into(), unit: "bar".into(),
                    x: 40.0, y: 390.0, w: 218.0, h: 40.0, color: "#38BDF8".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "tpms_r".into(), kind: "pill".into(), bind: "rear_bar".into(), label: "后胎压".into(), unit: "bar".into(),
                    x: 40.0, y: 442.0, w: 218.0, h: 40.0, color: "#34EE8E".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "dial_glow".into(), kind: "glow".into(), bind: "speed_kmh".into(),
                    min_val: 0.0, max_val: 120.0, warn_val: 75.0, red_val: 95.0,
                    x: 318.0, y: 86.0, w: 388.0, h: 388.0,
                    color: "#34FFD000".into(), warn_color: "#44FF9F0A".into(), red_color: "#58E61E2A".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "dial_ring_bg".into(), kind: "circle".into(),
                    x: 332.0, y: 100.0, w: 360.0, h: 360.0, radius: 180.0, thickness: 8.0,
                    bg_color: "#280C121E".into(), border_color: "#33FFFFFF".into(), z_index: 1,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "dial_ticks".into(), kind: "dial_ticks".into(), bind: "speed_kmh".into(),
                    start_angle: 135.0, sweep_angle: 270.0, segments: 25, thickness: 12.0,
                    min_val: 0.0, max_val: 120.0, warn_val: 75.0, red_val: 95.0,
                    x: 346.0, y: 114.0, w: 332.0, h: 332.0,
                    color: "#FFD000".into(), bg_color: "#44FFFFFF".into(), warn_color: "#FF9F0A".into(), red_color: "#E61E2A".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "spd_arc".into(), kind: "arc".into(), bind: "speed_kmh".into(),
                    start_angle: 135.0, sweep_angle: 270.0, thickness: 14.0,
                    min_val: 0.0, max_val: 120.0, warn_val: 75.0, red_val: 95.0,
                    x: 336.0, y: 104.0, w: 352.0, h: 352.0,
                    color: "#FFD000".into(), bg_color: "#28FFFFFF".into(), warn_color: "#FF9F0A".into(), red_color: "#E61E2A".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "spd_big".into(), kind: "big_number".into(), bind: "speed_kmh".into(), unit: "km/h".into(),
                    align: "center".into(), glow: true, font_size: 140,
                    min_val: 0.0, max_val: 120.0, warn_val: 75.0, red_val: 95.0,
                    x: 368.0, y: 152.0, w: 288.0, h: 216.0,
                    color: "#FFFFFF".into(), warn_color: "#FFD000".into(), red_color: "#FF3B30".into(), border_color: "#FFD000".into(), z_index: 3,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "fg_badge_lbl".into(), kind: "label".into(), label: "MECHA-ZEEHO".into(), align: "center".into(),
                    x: 412.0, y: 366.0, w: 200.0, h: 28.0, font_size: 17, color: "#E2E8F0".into(), z_index: 4,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "emblem_ring".into(), kind: "circle".into(),
                    x: 484.0, y: 404.0, w: 56.0, h: 56.0, radius: 28.0, thickness: 14.0,
                    bg_color: "#FF121826".into(), border_color: "#FFE61E2A".into(), z_index: 4,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "emblem_core".into(), kind: "circle".into(),
                    x: 499.0, y: 419.0, w: 26.0, h: 26.0, radius: 13.0, thickness: 4.0,
                    bg_color: "#FFFFD000".into(), border_color: "#FFE61E2A".into(), z_index: 5,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "right_wing".into(), kind: "chamfer_rect".into(), vertical: true,
                    x: 746.0, y: 76.0, w: 256.0, h: 426.0, radius: 14.0, thickness: 9.0,
                    color: "#FFE61E2A".into(), bg_color: "#BE0F1624".into(), border_color: "#2EFFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "pwr_bidir".into(), kind: "bar".into(), bind: "power_w".into(), label: "实时功率".into(), unit: "W".into(),
                    min_val: -2000.0, max_val: 6800.0, radius: 10.0,
                    x: 764.0, y: 96.0, w: 218.0, h: 48.0,
                    color: "#E61E2A".into(), border_color: "#34EE8E".into(), bg_color: "#55182232".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "pwr_curve".into(), kind: "curve".into(), bind: "power_w".into(), label: "功率".into(), unit: "W".into(),
                    min_val: -2000.0, max_val: 6800.0, thickness: 10.0, radius: 14.0,
                    x: 764.0, y: 164.0, w: 218.0, h: 156.0,
                    color: "#34EE8E".into(), bg_color: "#880D1422".into(), border_color: "#26FFFFFF".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "rpm_bar".into(), kind: "segmented_bar".into(), bind: "motor_rpm".into(),
                    segments: 12, min_val: 0.0, max_val: 1600.0, warn_val: 1100.0, red_val: 1350.0,
                    x: 764.0, y: 340.0, w: 218.0, h: 24.0,
                    color: "#38BDF8".into(), warn_color: "#FFD000".into(), red_color: "#E61E2A".into(), bg_color: "#441C283B".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "mt_pill".into(), kind: "pill".into(), bind: "motor_temp_c".into(), label: "电机".into(), unit: "C".into(),
                    x: 764.0, y: 390.0, w: 218.0, h: 40.0, color: "#FFD000".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "bt_pill".into(), kind: "pill".into(), bind: "batt_temp_c".into(), label: "电池".into(), unit: "C".into(),
                    x: 764.0, y: 442.0, w: 218.0, h: 40.0, color: "#34EE8E".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "bot_bar".into(), kind: "chamfer_rect".into(),
                    x: 22.0, y: 516.0, w: 980.0, h: 68.0, radius: 12.0, thickness: 6.0,
                    color: "#FF38BDF8".into(), bg_color: "#AA0F1624".into(), border_color: "#30FFFFFF".into(), z_index: 0,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "odo_pill".into(), kind: "pill".into(), bind: "odo_km".into(), label: "总里程".into(), unit: "km".into(),
                    x: 42.0, y: 530.0, w: 240.0, h: 40.0, color: "#38BDF8".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "avg_pill".into(), kind: "pill".into(), bind: "avg_speed_kmh".into(), label: "均速".into(), unit: "km/h".into(),
                    x: 300.0, y: 530.0, w: 210.0, h: 40.0, color: "#34EE8E".into(), z_index: 2,
                    ..Default::default()
                },
                CanvasElementSpec {
                    id: "mode_pill".into(), kind: "pill".into(), bind: "driving_mode".into(), label: "模式".into(),
                    visible_when: "gear!=0".into(),
                    x: 810.0, y: 530.0, w: 172.0, h: 40.0, color: "#E61E2A".into(), z_index: 2,
                    ..Default::default()
                },
            ],
        }
    }

    pub fn preset_library() -> Vec<Self> {
        vec![
            Self::builtin_hypermi(),
            Self::custom_canvas_mecha(),
            Self::custom_canvas_horizon(),
            Self::builtin_neon_cyber(),
            Self::builtin_apex_dial(),
            Self::builtin_warp_hud(),
            Self::builtin_daylight_clean(),
            Self::builtin_minimal_pure(),
            Self::custom_track_pro(),
        ]
    }
}
