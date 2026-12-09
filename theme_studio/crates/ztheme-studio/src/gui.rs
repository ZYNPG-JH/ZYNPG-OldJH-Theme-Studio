use eframe::egui;
use std::collections::BTreeMap;
use std::fs;
use std::path::PathBuf;
use std::time::Instant;
use ztheme_core::anim::ReactiveAnimState;
use ztheme_core::package::{build_ztheme_v3_bytes, unpack_ztheme_bytes};
use ztheme_core::protocol::{
    list_themes, preview_boot_anim, push_sim_telemetry, push_theme, reset_theme,
};
use ztheme_core::schema::{
    wcag_contrast_ratio, CanvasElementSpec, CustomWidgetSpec, ThemeSpec, MAX_CANVAS_ELEMENTS,
    SUPPORTED_BINDS, SUPPORTED_BOOT_STYLES, SUPPORTED_CANVAS_BINDS, SUPPORTED_CANVAS_KINDS,
    SUPPORTED_CHROME_STYLES, SUPPORTED_LAYOUTS, SUPPORTED_TRANSITIONS,
};
use ztheme_core::telemetry::{Ae5iTelemetry, ScenarioPreset};
use ztheme_render::{
    render_boot_frame, render_dashboard_with_assets, render_home_menu_preview,
    render_settings_preview, FontBank, DASH_H, DASH_W,
};

pub fn launch_gui() {
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default()
            .with_inner_size([1400.0, 840.0])
            .with_title("ZEEHO AE5i MiniDash v3 主题设计工坊"),
        ..Default::default()
    };
    let _ = eframe::run_native(
        "ZEEHO AE5i MiniDash v3 主题设计工坊",
        options,
        Box::new(|cc| {
            install_chinese_font(&cc.egui_ctx);
            Ok(Box::new(ThemeStudioApp::new()))
        }),
    );
}

fn install_chinese_font(ctx: &egui::Context) {
    let candidates = [
        r"C:\Windows\Fonts\msyh.ttc",
    ];
    for p in candidates {
        if let Ok(bytes) = fs::read(p) {
            let mut defs = egui::FontDefinitions::default();
            defs.font_data
                .insert("puhuiti".into(), egui::FontData::from_owned(bytes).into());
            defs.families
                .entry(egui::FontFamily::Proportional)
                .or_default()
                .insert(0, "puhuiti".into());
            ctx.set_fonts(defs);
            break;
        }
    }
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum InspectorTab {
    Canvas,
    Dashboard,
    Chrome,
    BootAnim,
    TransitionsDay,
    Widgets,
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum CanvasDragKind {
    Move,
    ResizeBr,
}

struct CanvasDragState {
    elem_idx: usize,
    kind: CanvasDragKind,
    init_rect: [f32; 4],
    start_canvas: egui::Pos2,
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum PreviewView {
    Dashboard,
    HomeMenu,
    Settings,
    BootAnim,
}

struct ThemeStudioApp {
    presets: Vec<ThemeSpec>,
    active_idx: usize,
    spec: ThemeSpec,
    telemetry: Ae5iTelemetry,
    active_preset: ScenarioPreset,
    anim: ReactiveAnimState,
    fonts: FontBank,
    bg_png: Option<Vec<u8>>,
    inspector_tab: InspectorTab,
    preview_view: PreviewView,
    boot_scrub: f32,
    boot_playing: bool,
    auto_animate: bool,
    last_tick: Instant,
    tex: Option<egui::TextureHandle>,
    assets: BTreeMap<String, Vec<u8>>,
    selected_canvas_idx: Option<usize>,
    canvas_drag: Option<CanvasDragState>,
    show_canvas_hitboxes: bool,
    snap_grid: f32,
    snap_guides: (bool, bool),
    undo_stack: Vec<ThemeSpec>,
    redo_stack: Vec<ThemeSpec>,
    import_asset_path: String,
    load_theme_path: String,
    target_host: String,
    target_port: u16,
    export_dir: String,
    status_log: String,
}

impl ThemeStudioApp {
    fn new() -> Self {
        let presets = ThemeSpec::preset_library();
        let spec = presets[0].clone();
        let telemetry = Ae5iTelemetry::from_preset(ScenarioPreset::CityCruise);
        let mut anim = ReactiveAnimState::default();
        anim.snap_to(&spec.id, &telemetry);
        Self {
            presets,
            active_idx: 0,
            spec,
            telemetry,
            active_preset: ScenarioPreset::CityCruise,
            anim,
            fonts: FontBank::load_default(),
            bg_png: None,
            inspector_tab: InspectorTab::Dashboard,
            preview_view: PreviewView::Dashboard,
            boot_scrub: 0.65,
            boot_playing: true,
            auto_animate: true,
            last_tick: Instant::now(),
            tex: None,
            assets: BTreeMap::new(),
            selected_canvas_idx: None,
            canvas_drag: None,
            show_canvas_hitboxes: true,
            snap_grid: 4.0,
            snap_guides: (false, false),
            undo_stack: Vec::new(),
            redo_stack: Vec::new(),
            import_asset_path: String::new(),
            load_theme_path: String::new(),
            target_host: "192.168.0.1".into(),
            target_port: 10950,
            export_dir: "./dist".into(),
            status_log: "就绪（单主题槽位 v3.1）：支持 18 类元件/撤销重做/智能居中/校验诊断".into(),
        }
    }

    fn push_undo(&mut self) {
        if self.undo_stack.len() >= 64 {
            self.undo_stack.remove(0);
        }
        self.undo_stack.push(self.spec.clone());
        self.redo_stack.clear();
    }

    fn do_undo(&mut self) {
        if let Some(prev) = self.undo_stack.pop() {
            if self.redo_stack.len() >= 64 {
                self.redo_stack.remove(0);
            }
            self.redo_stack.push(self.spec.clone());
            self.spec = prev;
            if self.selected_canvas_idx.is_some_and(|i| i >= self.spec.canvas_elements.len()) {
                self.selected_canvas_idx = self.spec.canvas_elements.len().checked_sub(1);
            }
            self.status_log = format!("已撤销（剩余历史 {}）", self.undo_stack.len());
        }
    }

    fn do_redo(&mut self) {
        if let Some(next) = self.redo_stack.pop() {
            if self.undo_stack.len() >= 64 {
                self.undo_stack.remove(0);
            }
            self.undo_stack.push(self.spec.clone());
            self.spec = next;
            if self.selected_canvas_idx.is_some_and(|i| i >= self.spec.canvas_elements.len()) {
                self.selected_canvas_idx = self.spec.canvas_elements.len().checked_sub(1);
            }
            self.status_log = format!("已重做（剩余重做 {}）", self.redo_stack.len());
        }
    }

    fn load_theme_from_path(&mut self) -> Result<String, String> {
        let p = PathBuf::from(self.load_theme_path.trim().trim_matches('"'));
        let bytes = fs::read(&p).map_err(|e| format!("读取失败 {}: {e}", p.display()))?;
        self.push_undo();
        if p.extension().and_then(|s| s.to_str()).is_some_and(|e| e.eq_ignore_ascii_case("ztheme")) {
            let pkg = unpack_ztheme_bytes(&bytes).map_err(|e| e.to_string())?;
            let n_assets = pkg.assets.len();
            self.spec = pkg.theme;
            self.bg_png = pkg.bg_png;
            self.assets = pkg.assets;
            self.selected_canvas_idx = if self.spec.canvas_elements.is_empty() { None } else { Some(0) };
            if self.spec.layout == "custom_canvas" {
                self.inspector_tab = InspectorTab::Canvas;
                self.preview_view = PreviewView::Dashboard;
            }
            Ok(format!("已载入 .ztheme: {} (assets={n_assets})", self.spec.id))
        } else {
            let parsed: ThemeSpec = serde_json::from_slice(&bytes).map_err(|e| e.to_string())?;
            parsed.validate().map_err(|e| e.to_string())?;
            self.spec = parsed;
            self.selected_canvas_idx = if self.spec.canvas_elements.is_empty() { None } else { Some(0) };
            if self.spec.layout == "custom_canvas" {
                self.inspector_tab = InspectorTab::Canvas;
                self.preview_view = PreviewView::Dashboard;
            }
            Ok(format!("已载入 theme.json: {}", self.spec.id))
        }
    }
}

impl eframe::App for ThemeStudioApp {
    fn update(&mut self, ctx: &egui::Context, _frame: &mut eframe::Frame) {
        let now = Instant::now();
        let dt = now.duration_since(self.last_tick).as_secs_f32().clamp(0.001, 0.1);
        self.last_tick = now;

        if self.preview_view == PreviewView::BootAnim && self.boot_playing {
            let dur_s = (self.spec.boot_anim.duration_ms.max(300) as f32) / 1000.0;
            self.boot_scrub = (self.boot_scrub + dt / dur_s) % 1.0;
            ctx.request_repaint();
        } else if self.auto_animate {
            self.anim.step(
                &self.spec.id,
                self.spec.enable_animations,
                self.spec.show_boot_sweep,
                dt,
                &self.telemetry,
            );
            ctx.request_repaint();
        } else {
            self.anim.snap_to(&self.spec.id, &self.telemetry);
        }

        if !ctx.wants_keyboard_input() {
            let ctrl = ctx.input(|i| i.modifiers.ctrl || i.modifiers.command);
            let shift = ctx.input(|i| i.modifiers.shift);
            if ctrl && ctx.input(|i| i.key_pressed(egui::Key::Z)) {
                self.do_undo();
            } else if ctrl && ctx.input(|i| i.key_pressed(egui::Key::Y)) {
                self.do_redo();
            } else if self.preview_view == PreviewView::Dashboard && self.spec.layout == "custom_canvas" {
                if let Some(si) = self.selected_canvas_idx {
                    if si < self.spec.canvas_elements.len() {
                        if ctrl && ctx.input(|i| i.key_pressed(egui::Key::D))
                            && self.spec.canvas_elements.len() < MAX_CANVAS_ELEMENTS
                        {
                            self.push_undo();
                            let mut cloned = self.spec.canvas_elements[si].clone();
                            cloned.id = format!("{}_copy", cloned.id);
                            cloned.x = (cloned.x + 16.0).min(DASH_W as f32 - cloned.w);
                            cloned.y = (cloned.y + 16.0).min(DASH_H as f32 - cloned.h);
                            self.spec.canvas_elements.push(cloned);
                            self.selected_canvas_idx = Some(self.spec.canvas_elements.len() - 1);
                        } else if ctx.input(|i| i.key_pressed(egui::Key::Delete) || i.key_pressed(egui::Key::Backspace)) {
                            self.push_undo();
                            self.spec.canvas_elements.remove(si);
                            self.selected_canvas_idx = if self.spec.canvas_elements.is_empty() {
                                None
                            } else {
                                Some(si.min(self.spec.canvas_elements.len() - 1))
                            };
                        } else {
                            let step = if shift { 1.0 } else { self.snap_grid.max(1.0) };
                            let mut dx = 0.0_f32;
                            let mut dy = 0.0_f32;
                            if ctx.input(|i| i.key_pressed(egui::Key::ArrowLeft)) { dx -= step; }
                            if ctx.input(|i| i.key_pressed(egui::Key::ArrowRight)) { dx += step; }
                            if ctx.input(|i| i.key_pressed(egui::Key::ArrowUp)) { dy -= step; }
                            if ctx.input(|i| i.key_pressed(egui::Key::ArrowDown)) { dy += step; }
                            if dx != 0.0 || dy != 0.0 {
                                self.push_undo();
                                let el = &mut self.spec.canvas_elements[si];
                                el.x = (el.x + dx).clamp(0.0, DASH_W as f32 - el.w);
                                el.y = (el.y + dy).clamp(0.0, DASH_H as f32 - el.h);
                            }
                        }
                    }
                }
            }
        }

        // Left: Presets + Palette + Custom Widgets
        egui::SidePanel::left("theme_inspector")
            .default_width(330.0)
            .show(ctx, |ui| {
                egui::ScrollArea::vertical().show(ui, |ui| {
                    ui.heading("主题模板与样式");
                    for i in 0..self.presets.len() {
                        let sel = self.active_idx == i;
                        let lbl = format!("{} ({})", self.presets[i].name, self.presets[i].layout);
                        if ui.selectable_label(sel, lbl).clicked() {
                            self.active_idx = i;
                            self.spec = self.presets[i].clone();
                            self.selected_canvas_idx = if self.spec.canvas_elements.is_empty() { None } else { Some(0) };
                            self.canvas_drag = None;
                            if self.spec.layout == "custom_canvas" {
                                self.inspector_tab = InspectorTab::Canvas;
                                self.preview_view = PreviewView::Dashboard;
                            }
                            self.anim.trigger_boot_sweep();
                        }
                    }

                    ui.separator();
                    ui.horizontal_wrapped(|ui| {
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Canvas, "自由画布 v3");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Dashboard, "主屏配色");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Chrome, "二级界面");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::BootAnim, "开机动画");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::TransitionsDay, "转场日夜");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Widgets, "扩展胶囊");
                    });
                    ui.separator();

                    match self.inspector_tab {
                        InspectorTab::Canvas => {
                            if self.spec.layout != "custom_canvas" {
                                ui.colored_label(
                                    egui::Color32::from_rgb(255, 196, 80),
                                    "当前主题为固定模板，切换为 custom_canvas 后可自由拖拽所有元素：",
                                );
                                if ui.button("切换为自由画布模式 (custom_canvas v3)").clicked() {
                                    self.spec.layout = "custom_canvas".into();
                                    self.spec.schema_version = 3;
                                    if self.spec.canvas_elements.is_empty() {
                                        self.spec.canvas_elements.push(CanvasElementSpec {
                                            id: "speed_main".into(),
                                            kind: "big_number".into(),
                                            bind: "speed_kmh".into(),
                                            unit: "km/h".into(),
                                            align: "center".into(),
                                            glow: true,
                                            font_size: 148,
                                            min_val: 0.0,
                                            max_val: 120.0,
                                            x: 362.0,
                                            y: 150.0,
                                            w: 300.0,
                                            h: 220.0,
                                            color: self.spec.speed_color.clone(),
                                            border_color: self.spec.speed_glow.clone(),
                                            ..Default::default()
                                        });
                                        self.selected_canvas_idx = Some(0);
                                    }
                                    self.preview_view = PreviewView::Dashboard;
                                }
                                ui.separator();
                            }

                            ui.horizontal(|ui| {
                                if ui.add_enabled(!self.undo_stack.is_empty(), egui::Button::new("↩ 撤销 (Ctrl+Z)")).clicked() {
                                    self.do_undo();
                                }
                                if ui.add_enabled(!self.redo_stack.is_empty(), egui::Button::new("↪ 重做 (Ctrl+Y)")).clicked() {
                                    self.do_redo();
                                }
                            });
                            ui.horizontal(|ui| {
                                ui.checkbox(&mut self.show_canvas_hitboxes, "显示选框/热区");
                                ui.label("吸附:");
                                ui.selectable_value(&mut self.snap_grid, 1.0, "1px");
                                ui.selectable_value(&mut self.snap_grid, 4.0, "4px");
                                ui.selectable_value(&mut self.snap_grid, 8.0, "8px");
                                ui.selectable_value(&mut self.snap_grid, 16.0, "16px");
                            });

                            ui.label(format!("新增元素 ({}/{}):", self.spec.canvas_elements.len(), MAX_CANVAS_ELEMENTS));
                            ui.horizontal_wrapped(|ui| {
                                let presets: [(&str, &str, &str, f32, f32); 13] = [
                                    ("+车速大字", "big_number", "speed_kmh", 260.0, 190.0),
                                    ("+机甲卡", "chamfer_rect", "", 240.0, 180.0),
                                    ("+刻度环", "dial_ticks", "speed_kmh", 260.0, 260.0),
                                    ("+氛围光晕", "glow", "speed_kmh", 280.0, 280.0),
                                    ("+分段弧", "segmented_arc", "motor_rpm", 220.0, 220.0),
                                    ("+指针", "needle", "motor_rpm", 200.0, 200.0),
                                    ("+进度条", "bar", "power_w", 260.0, 44.0),
                                    ("+分段条", "segmented_bar", "soc_pct", 240.0, 28.0),
                                    ("+曲线", "curve", "power_w", 300.0, 140.0),
                                    ("+胶囊", "pill", "odo_km", 200.0, 40.0),
                                    ("+指示灯", "telltale", "lamp_ready", 110.0, 32.0),
                                    ("+矩形框", "rect", "", 220.0, 120.0),
                                    ("+PNG贴图", "image", "", 120.0, 120.0),
                                ];
                                for (lbl, kind, bind, dw, dh) in presets {
                                    if self.spec.canvas_elements.len() < MAX_CANVAS_ELEMENTS && ui.button(lbl).clicked() {
                                        self.push_undo();
                                        let idx = self.spec.canvas_elements.len();
                                        let mut el = CanvasElementSpec {
                                            id: format!("{kind}_{idx}"),
                                            kind: kind.into(),
                                            bind: bind.into(),
                                            x: ((idx as f32 * 24.0) % 420.0 + 40.0).min(1024.0 - dw),
                                            y: ((idx as f32 * 18.0) % 240.0 + 80.0).min(600.0 - dh),
                                            w: dw,
                                            h: dh,
                                            z_index: idx as i32,
                                            ..Default::default()
                                        };
                                        if kind == "big_number" {
                                            el.align = "center".into();
                                            el.unit = "km/h".into();
                                            el.font_size = 132;
                                            el.max_val = 120.0;
                                            el.color = "#FFFFFF".into();
                                            el.border_color = "#38BDF8".into();
                                            el.glow = true;
                                        } else if kind == "rect" || kind == "chamfer_rect" {
                                            el.bg_color = "#BE0F1624".into();
                                            el.border_color = "#30FFFFFF".into();
                                            el.color = "#FFFFD000".into();
                                            el.radius = if kind == "chamfer_rect" { 14.0 } else { 16.0 };
                                        } else if kind == "dial_ticks" {
                                            el.segments = 25;
                                            el.thickness = 12.0;
                                            el.max_val = 120.0;
                                            el.color = "#FFFFD000".into();
                                            el.bg_color = "#44FFFFFF".into();
                                        } else if kind == "glow" {
                                            el.max_val = 120.0;
                                            el.color = "#4038BDF8".into();
                                            el.z_index = 0;
                                        } else if kind == "bar" {
                                            el.label = "功率".into();
                                            el.unit = "W".into();
                                            el.max_val = 6800.0;
                                        } else if kind == "curve" {
                                            el.label = "功率曲线".into();
                                            el.unit = "W".into();
                                            el.min_val = -2000.0;
                                            el.max_val = 6800.0;
                                            el.color = "#34EE8E".into();
                                            el.bg_color = "#990D1422".into();
                                            el.radius = 16.0;
                                        } else if kind == "image" {
                                            if let Some(first_key) = self.assets.keys().next() {
                                                el.asset = first_key.clone();
                                            }
                                        }
                                        self.spec.canvas_elements.push(el);
                                        self.selected_canvas_idx = Some(idx);
                                    }
                                }
                            });
                            if let Some(si) = self.selected_canvas_idx {
                                if si < self.spec.canvas_elements.len() {
                                    ui.horizontal_wrapped(|ui| {
                                        ui.label("对齐/层级:");
                                        if ui.small_button("左齐").clicked() {
                                            self.push_undo();
                                            self.spec.canvas_elements[si].x = 24.0;
                                        }
                                        if ui.small_button("水平居中").clicked() {
                                            self.push_undo();
                                            let w = self.spec.canvas_elements[si].w;
                                            self.spec.canvas_elements[si].x = (512.0 - w * 0.5).clamp(0.0, DASH_W as f32 - w);
                                        }
                                        if ui.small_button("右齐").clicked() {
                                            self.push_undo();
                                            let w = self.spec.canvas_elements[si].w;
                                            self.spec.canvas_elements[si].x = (1000.0 - w).clamp(0.0, DASH_W as f32 - w);
                                        }
                                        if ui.small_button("垂直居中").clicked() {
                                            self.push_undo();
                                            let h = self.spec.canvas_elements[si].h;
                                            self.spec.canvas_elements[si].y = (300.0 - h * 0.5).clamp(0.0, DASH_H as f32 - h);
                                        }
                                        if ui.small_button("上移z").clicked() {
                                            self.push_undo();
                                            self.spec.canvas_elements[si].z_index += 1;
                                        }
                                        if ui.small_button("下移z").clicked() {
                                            self.push_undo();
                                            self.spec.canvas_elements[si].z_index -= 1;
                                        }
                                        if ui.small_button("置顶").clicked() {
                                            self.push_undo();
                                            let mx = self.spec.canvas_elements.iter().map(|e| e.z_index).max().unwrap_or(0);
                                            self.spec.canvas_elements[si].z_index = mx + 1;
                                        }
                                        if ui.small_button("置底").clicked() {
                                            self.push_undo();
                                            let mn = self.spec.canvas_elements.iter().map(|e| e.z_index).min().unwrap_or(0);
                                            self.spec.canvas_elements[si].z_index = mn - 1;
                                        }
                                    });
                                }
                            }

                            ui.separator();
                            ui.label(format!("PNG 精灵图素材库 ({}/16, <=512KiB):", self.assets.len()));
                            ui.horizontal(|ui| {
                                ui.text_edit_singleline(&mut self.import_asset_path);
                                if ui.button("导入 PNG").clicked() {
                                    let p = PathBuf::from(self.import_asset_path.trim().trim_matches('"'));
                                    match fs::read(&p) {
                                        Ok(bytes) => {
                                            let png_sig = [0x89u8, b'P', b'N', b'G', b'\r', b'\n', 0x1A, b'\n'];
                                            let fname = p.file_name().and_then(|s| s.to_str()).unwrap_or("sprite.png");
                                            let clean: String = fname
                                                .chars()
                                                .map(|c| if c.is_ascii_alphanumeric() || c == '_' || c == '-' || c == '.' { c } else { '_' })
                                                .collect();
                                            let key = format!("assets/{clean}");
                                            if !bytes.starts_with(&png_sig) {
                                                self.status_log = "导入失败: 不是有效 PNG 文件".into();
                                            } else if bytes.len() > 512 * 1024 {
                                                self.status_log = "导入失败: PNG 超过 512KiB 上限".into();
                                            } else if self.assets.len() >= 16 && !self.assets.contains_key(&key) {
                                                self.status_log = "导入失败: 最多 16 张贴图".into();
                                            } else {
                                                self.assets.insert(key.clone(), bytes);
                                                if let Some(sel) = self.selected_canvas_idx {
                                                    if let Some(el) = self.spec.canvas_elements.get_mut(sel) {
                                                        if el.kind == "image" {
                                                            el.asset = key.clone();
                                                        }
                                                    }
                                                }
                                                self.status_log = format!("已载入贴图 {key}");
                                            }
                                        }
                                        Err(e) => self.status_log = format!("读取失败: {e}"),
                                    }
                                }
                            });
                            let mut rm_asset = None;
                            for (ak, ab) in &self.assets {
                                ui.horizontal(|ui| {
                                    ui.label(format!("{ak} ({} B)", ab.len()));
                                    if ui.small_button("移除").clicked() {
                                        rm_asset = Some(ak.clone());
                                    }
                                });
                            }
                            if let Some(k) = rm_asset {
                                self.assets.remove(&k);
                            }

                            ui.separator();
                            ui.label("图层列表（点击画布可直接选中与拖拽）:");
                            let mut dup_idx = None;
                            let mut del_idx = None;
                            for i in 0..self.spec.canvas_elements.len() {
                                let el = &self.spec.canvas_elements[i];
                                let sel = self.selected_canvas_idx == Some(i);
                                let title = format!(
                                    "[z{}] {} ({}{})",
                                    el.z_index,
                                    if el.id.is_empty() { format!("#{i}") } else { el.id.clone() },
                                    el.kind,
                                    if el.bind.is_empty() { String::new() } else { format!(":{}", el.bind) }
                                );
                                ui.horizontal(|ui| {
                                    if ui.selectable_label(sel, title).clicked() {
                                        self.selected_canvas_idx = Some(i);
                                    }
                                    if ui.small_button("复制").clicked() && self.spec.canvas_elements.len() < MAX_CANVAS_ELEMENTS {
                                        dup_idx = Some(i);
                                    }
                                    if ui.small_button("删").clicked() {
                                        del_idx = Some(i);
                                    }
                                });
                            }
                            if let Some(di) = dup_idx {
                                let mut cloned = self.spec.canvas_elements[di].clone();
                                cloned.id = format!("{}_copy", cloned.id);
                                cloned.x = (cloned.x + 16.0).min(1024.0 - cloned.w);
                                cloned.y = (cloned.y + 16.0).min(600.0 - cloned.h);
                                self.spec.canvas_elements.push(cloned);
                                self.selected_canvas_idx = Some(self.spec.canvas_elements.len() - 1);
                            }
                            if let Some(ri) = del_idx {
                                self.spec.canvas_elements.remove(ri);
                                self.selected_canvas_idx = if self.spec.canvas_elements.is_empty() {
                                    None
                                } else {
                                    Some(ri.min(self.spec.canvas_elements.len() - 1))
                                };
                            }

                            if let Some(si) = self.selected_canvas_idx {
                                if let Some(el) = self.spec.canvas_elements.get_mut(si) {
                                    ui.separator();
                                    ui.heading("选中元素属性");
                                    ui.horizontal(|ui| {
                                        ui.label("ID:");
                                        ui.text_edit_singleline(&mut el.id);
                                    });
                                    egui::ComboBox::from_id_salt("ce_kind")
                                        .selected_text(&el.kind)
                                        .show_ui(ui, |ui| {
                                            for k in SUPPORTED_CANVAS_KINDS {
                                                ui.selectable_value(&mut el.kind, k.to_string(), k);
                                            }
                                        });
                                    egui::ComboBox::from_id_salt("ce_bind")
                                        .selected_text(if el.bind.is_empty() { "<静态>" } else { el.bind.as_str() })
                                        .show_ui(ui, |ui| {
                                            ui.selectable_value(&mut el.bind, String::new(), "<静态无绑定>");
                                            for b in SUPPORTED_CANVAS_BINDS {
                                                ui.selectable_value(&mut el.bind, b.to_string(), b);
                                            }
                                        });
                                    ui.horizontal(|ui| {
                                        ui.label("显隐条件:");
                                        ui.text_edit_singleline(&mut el.visible_when);
                                    });
                                    if el.kind == "image" || !el.asset.is_empty() {
                                        ui.horizontal(|ui| {
                                            ui.label("贴图:");
                                            ui.text_edit_singleline(&mut el.asset);
                                        });
                                    }
                                    ui.horizontal(|ui| {
                                        ui.label("文案:");
                                        ui.text_edit_singleline(&mut el.label);
                                        ui.label("单位:");
                                        ui.text_edit_singleline(&mut el.unit);
                                    });
                                    ui.horizontal(|ui| {
                                        ui.label("对齐:");
                                        ui.selectable_value(&mut el.align, "left".into(), "左");
                                        ui.selectable_value(&mut el.align, "center".into(), "中");
                                        ui.selectable_value(&mut el.align, "right".into(), "右");
                                        ui.add(egui::DragValue::new(&mut el.z_index).prefix("Z:"));
                                    });
                                    ui.horizontal(|ui| {
                                        ui.add(egui::DragValue::new(&mut el.x).speed(1.0).range(0.0..=(1024.0 - el.w).max(0.0)).prefix("X:"));
                                        ui.add(egui::DragValue::new(&mut el.y).speed(1.0).range(0.0..=(600.0 - el.h).max(0.0)).prefix("Y:"));
                                        ui.add(egui::DragValue::new(&mut el.w).speed(1.0).range(1.0..=(1024.0 - el.x).max(1.0)).prefix("W:"));
                                        ui.add(egui::DragValue::new(&mut el.h).speed(1.0).range(1.0..=(600.0 - el.y).max(1.0)).prefix("H:"));
                                    });
                                    ui.horizontal(|ui| {
                                        ui.add(egui::DragValue::new(&mut el.radius).speed(0.5).range(0.0..=300.0).prefix("圆角/R:"));
                                        ui.add(egui::DragValue::new(&mut el.thickness).speed(0.5).range(1.0..=48.0).prefix("线宽:"));
                                        ui.add(egui::DragValue::new(&mut el.font_size).range(12..=170).prefix("字号:"));
                                    });
                                    ui.horizontal(|ui| {
                                        ui.add(egui::DragValue::new(&mut el.start_angle).range(-360.0..=360.0).prefix("起始°:"));
                                        ui.add(egui::DragValue::new(&mut el.sweep_angle).range(-360.0..=360.0).prefix("扫角°:"));
                                        ui.add(egui::DragValue::new(&mut el.segments).range(1..=64).prefix("段数:"));
                                    });
                                    ui.horizontal(|ui| {
                                        ui.checkbox(&mut el.vertical, "纵向");
                                        ui.checkbox(&mut el.glow, "外发光");
                                    });
                                    ui.horizontal(|ui| {
                                        ui.add(egui::DragValue::new(&mut el.min_val).prefix("Min:"));
                                        ui.add(egui::DragValue::new(&mut el.max_val).prefix("Max:"));
                                    });
                                    ui.horizontal(|ui| {
                                        ui.add(egui::DragValue::new(&mut el.warn_val).prefix("预警:"));
                                        ui.add(egui::DragValue::new(&mut el.red_val).prefix("红线:"));
                                    });
                                    for (cl, cf) in [
                                        ("主色", &mut el.color),
                                        ("底色", &mut el.bg_color),
                                        ("边框/发光", &mut el.border_color),
                                        ("预警色", &mut el.warn_color),
                                        ("红线色", &mut el.red_color),
                                    ] {
                                        ui.horizontal(|ui| {
                                            ui.label(cl);
                                            ui.text_edit_singleline(cf);
                                        });
                                    }
                                }
                            }
                        }
                        InspectorTab::Dashboard => {
                            ui.label("基本属性 (Schema v2)");
                            ui.horizontal(|ui| {
                                ui.label("ID:");
                                ui.text_edit_singleline(&mut self.spec.id);
                            });
                            ui.horizontal(|ui| {
                                ui.label("名称:");
                                ui.text_edit_singleline(&mut self.spec.name);
                            });
                            egui::ComboBox::from_label("布局引擎")
                                .selected_text(&self.spec.layout)
                                .show_ui(ui, |ui| {
                                    for l in SUPPORTED_LAYOUTS {
                                        ui.selectable_value(&mut self.spec.layout, l.to_string(), l);
                                    }
                                });

                            ui.separator();
                            ui.label("颜色与光效 (#RRGGBB / #AARRGGBB)");
                            for (lbl, field) in [
                                ("背景上", &mut self.spec.bg_top),
                                ("背景下", &mut self.spec.bg_bottom),
                                ("卡片底", &mut self.spec.surface_fill),
                                ("主强调", &mut self.spec.accent_cyan),
                                ("电量绿", &mut self.spec.accent_green),
                                ("警示橙", &mut self.spec.accent_orange),
                                ("速度字", &mut self.spec.speed_color),
                            ] {
                                ui.horizontal(|ui| {
                                    ui.label(lbl);
                                    ui.text_edit_singleline(field);
                                });
                            }
                            ui.checkbox(&mut self.spec.show_fps_hud, "顶部 FPS 性能 HUD");
                            ui.checkbox(&mut self.spec.enable_animations, "启用动效总线 (dt 解耦)");
                            ui.checkbox(&mut self.spec.show_boot_sweep, "开机自检扫表 (0..1200ms)");
                            if ui.button("触发一次自检扫表").clicked() {
                                self.anim.trigger_boot_sweep();
                            }
                        }
                        InspectorTab::Chrome => {
                            let ch = &mut self.spec.ui_chrome;
                            egui::ComboBox::from_label("二级界面风格")
                                .selected_text(&ch.chrome_style)
                                .show_ui(ui, |ui| {
                                    for s in SUPPORTED_CHROME_STYLES {
                                        ui.selectable_value(&mut ch.chrome_style, s.to_string(), s);
                                    }
                                });
                            ui.horizontal(|ui| {
                                ui.label("背景:");
                                ui.text_edit_singleline(&mut ch.bg_color);
                            });
                            ui.horizontal(|ui| {
                                ui.label("顶栏:");
                                ui.text_edit_singleline(&mut ch.topbar_bg);
                            });
                            ui.horizontal(|ui| {
                                ui.label("卡片:");
                                ui.text_edit_singleline(&mut ch.card_bg);
                            });
                            ui.horizontal(|ui| {
                                ui.label("聚焦:");
                                ui.text_edit_singleline(&mut ch.card_focus_bg);
                            });
                            ui.horizontal(|ui| {
                                ui.label("底栏:");
                                ui.text_edit_singleline(&mut ch.dock_bg);
                            });
                            ui.horizontal(|ui| {
                                ui.label("固定色:");
                                ui.text_edit_singleline(&mut ch.accent_fixed);
                            });
                            ui.add(egui::Slider::new(&mut ch.card_radius, 0.0..=32.0).text("磁贴圆角"));
                            ui.add(egui::Slider::new(&mut ch.row_radius, 0.0..=28.0).text("行圆角"));
                            ui.checkbox(&mut ch.show_edge_pillars, "侧翼光柱");
                            ui.checkbox(&mut ch.show_bottom_glow, "底部地平线光晕");
                            ui.horizontal(|ui| {
                                ui.label("强调模式:");
                                ui.selectable_value(&mut ch.accent_mode, "drive_mode".into(), "随驾驶模式");
                                ui.selectable_value(&mut ch.accent_mode, "fixed".into(), "固定色");
                            });
                            ui.horizontal(|ui| {
                                ui.label("主页标题:");
                                ui.text_edit_singleline(&mut ch.home_title);
                            });
                            ui.horizontal(|ui| {
                                ui.label("设置标题:");
                                ui.text_edit_singleline(&mut ch.settings_title);
                            });
                        }
                        InspectorTab::BootAnim => {
                            let ba = &mut self.spec.boot_anim;
                            ui.checkbox(&mut ba.enabled, "启用主题开机动画");
                            fn style_label(s: &str) -> &str {
                                match s {
                                    "hypermi_wings" => "hypermi_wings · 澎湃无极光翼 (HyperOS)",
                                    "cyber_ignition" => "cyber_ignition · 极氪赛博脉冲 (ZEEKR)",
                                    "mecha_reactor" => "mecha_reactor · 机甲反应堆装甲 (Mecha)",
                                    "track_redline" => "track_redline · 红区暴走扫表 (MotoGP)",
                                    "warp_starfield" => "warp_starfield · 曲速星轨跃迁 (Warp)",
                                    "logo_pulse" => "logo_pulse · 蔚来星环涟漪 (Halo)",
                                    "minimal_fade" => "minimal_fade · 保时捷极简流光 (Pure)",
                                    "none" => "none · 关闭开机动画",
                                    _ => s,
                                }
                            }
                            egui::ComboBox::from_label("开机动画样式")
                                .selected_text(style_label(&ba.style))
                                .show_ui(ui, |ui| {
                                    for s in SUPPORTED_BOOT_STYLES {
                                        ui.selectable_value(&mut ba.style, s.to_string(), style_label(s));
                                    }
                                });
                            ui.add(egui::Slider::new(&mut ba.duration_ms, 300..=3000).text("时长 ms"));
                            ui.checkbox(&mut ba.show_boot_sweep, "开机后联动仪表扫表");
                            ui.horizontal(|ui| {
                                ui.label("背景:");
                                ui.text_edit_singleline(&mut ba.bg_color);
                            });
                            ui.horizontal(|ui| {
                                ui.label("主色:");
                                ui.text_edit_singleline(&mut ba.primary_color);
                            });
                            ui.horizontal(|ui| {
                                ui.label("辅色:");
                                ui.text_edit_singleline(&mut ba.secondary_color);
                            });
                            if ui.button("同步当前主题主/辅色").clicked() {
                                ba.bg_color = format!("#FF{}", self.spec.bg_top.trim_start_matches('#'));
                                ba.primary_color = format!("#FF{}", self.spec.accent_cyan.trim_start_matches('#'));
                                ba.secondary_color = format!("#FF{}", self.spec.accent_regen.trim_start_matches('#'));
                            }
                            ui.horizontal(|ui| {
                                ui.label("主标题:");
                                ui.text_edit_singleline(&mut ba.logo_text);
                            });
                            ui.horizontal(|ui| {
                                ui.label("副标题:");
                                ui.text_edit_singleline(&mut ba.subtitle_text);
                            });
                        }
                        InspectorTab::TransitionsDay => {
                            let tr = &mut self.spec.transitions;
                            egui::ComboBox::from_label("切页转场")
                                .selected_text(&tr.page_transition)
                                .show_ui(ui, |ui| {
                                    for s in SUPPORTED_TRANSITIONS {
                                        ui.selectable_value(&mut tr.page_transition, s.to_string(), s);
                                    }
                                });
                            ui.add(egui::Slider::new(&mut tr.transition_ms, 0..=400).text("转场 ms"));
                            ui.add(egui::Slider::new(&mut tr.focus_glide_ms, 20..=120).text("焦点滑移 ms"));
                            ui.checkbox(&mut tr.enable_nitro_fx, "高功率氮气点阵粒子");
                            ui.checkbox(&mut tr.enable_toast_anim, "灵动胶囊动画");
                            ui.separator();
                            let dp = &mut self.spec.day_palette;
                            ui.checkbox(&mut dp.enabled, "开启大灯联动日间配色 (day_palette)");
                            ui.horizontal(|ui| {
                                ui.label("日间背景:");
                                ui.text_edit_singleline(&mut dp.bg_top);
                            });
                            ui.horizontal(|ui| {
                                ui.label("日间强调:");
                                ui.text_edit_singleline(&mut dp.accent_cyan);
                            });
                        }
                        InspectorTab::Widgets => {
                            ui.horizontal(|ui| {
                                ui.label("扩展组件 (custom_widgets)");
                                if ui.button("+ 新增胶囊").clicked() {
                                    self.spec.custom_widgets.push(CustomWidgetSpec::default());
                                }
                            });
                            let mut remove_idx = None;
                            for (idx, w) in self.spec.custom_widgets.iter_mut().enumerate() {
                                ui.group(|ui| {
                                    ui.horizontal(|ui| {
                                        ui.label(format!("#{idx}"));
                                        ui.text_edit_singleline(&mut w.label);
                                        if ui.button("删").clicked() {
                                            remove_idx = Some(idx);
                                        }
                                    });
                                    egui::ComboBox::from_id_salt(format!("bind_{idx}"))
                                        .selected_text(&w.bind)
                                        .show_ui(ui, |ui| {
                                            for b in SUPPORTED_BINDS {
                                                ui.selectable_value(&mut w.bind, b.to_string(), b);
                                            }
                                        });
                                    ui.horizontal(|ui| {
                                        ui.add(egui::DragValue::new(&mut w.x).prefix("X:"));
                                        ui.add(egui::DragValue::new(&mut w.y).prefix("Y:"));
                                        ui.add(egui::DragValue::new(&mut w.w).prefix("W:"));
                                        ui.add(egui::DragValue::new(&mut w.h).prefix("H:"));
                                    });
                                });
                            }
                            if let Some(rm) = remove_idx {
                                self.spec.custom_widgets.remove(rm);
                            }
                        }
                    }
                });
            });

        // Right: Telemetry Sim & Live SoftAP Push
        egui::SidePanel::right("sim_and_deploy")
            .default_width(310.0)
            .show(ctx, |ui| {
                egui::ScrollArea::vertical().show(ui, |ui| {
                    ui.heading("AE5i 实时工况模拟");
                    ui.horizontal_wrapped(|ui| {
                        for p in ScenarioPreset::ALL {
                            if ui.selectable_label(self.active_preset == p, p.label()).clicked() {
                                self.active_preset = p;
                                self.telemetry = Ae5iTelemetry::from_preset(p);
                            }
                        }
                    });
                    ui.add(egui::Slider::new(&mut self.telemetry.speed_kmh, 0.0..=110.0).text("车速 km/h"));
                    ui.add(egui::Slider::new(&mut self.telemetry.power_w, -1500..=5000).text("功率 W"));
                    ui.add(egui::Slider::new(&mut self.telemetry.soc_pct, 0..=100).text("SOC %"));
                    ui.add(egui::Slider::new(&mut self.telemetry.motor_rpm, 0..=1500).text("RPM"));
                    ui.checkbox(&mut self.telemetry.lamp_turn_left, "左转向流水");
                    ui.checkbox(&mut self.telemetry.lamp_turn_right, "右转向流水");
                    ui.checkbox(&mut self.telemetry.lamp_charging, "充电呼吸灯");
                    ui.checkbox(&mut self.telemetry.ota_active, "预览 OTA 进度条浮层");
                    if self.telemetry.ota_active {
                        ui.add(egui::Slider::new(&mut self.telemetry.ota_progress, 0..=100).text("OTA %"));
                    }
                    ui.label("预览画布视图:");
                    ui.horizontal_wrapped(|ui| {
                        ui.selectable_value(&mut self.preview_view, PreviewView::Dashboard, "仪表主屏");
                        ui.selectable_value(&mut self.preview_view, PreviewView::HomeMenu, "主页菜单");
                        ui.selectable_value(&mut self.preview_view, PreviewView::Settings, "车辆设置");
                        ui.selectable_value(&mut self.preview_view, PreviewView::BootAnim, "开机动画");
                    });
                    if self.preview_view == PreviewView::BootAnim {
                        ui.add(egui::Slider::new(&mut self.boot_scrub, 0.0..=1.0).text("开机进度"));
                        ui.horizontal(|ui| {
                            if ui.button(if self.boot_playing { "暂停动画" } else { "播放动画" }).clicked() {
                                self.boot_playing = !self.boot_playing;
                            }
                            if ui.button("从头重播").clicked() {
                                self.boot_scrub = 0.0;
                                self.boot_playing = true;
                            }
                        });
                    }

                    ui.separator();
                    ui.heading("实时校验与性能诊断");
                    match self.spec.validate() {
                        Ok(()) => ui.colored_label(egui::Color32::from_rgb(52, 238, 142), "✓ Schema 校验通过（可安全下发）"),
                        Err(e) => ui.colored_label(egui::Color32::from_rgb(255, 79, 88), format!("✗ 校验失败: {e}")),
                    };
                    if let (Some(sc), Some(tc)) = (
                        wcag_contrast_ratio(&self.spec.speed_color, &self.spec.bg_top),
                        wcag_contrast_ratio(&self.spec.text_primary, &self.spec.bg_top),
                    ) {
                        let ok = sc >= 3.0 && tc >= 3.0;
                        let col = if ok { egui::Color32::from_rgb(56, 189, 248) } else { egui::Color32::from_rgb(255, 160, 64) };
                        ui.colored_label(col, format!("WCAG 对比度: 车速 {sc:.1}:1 | 文本 {tc:.1}:1 (>=3.0)"));
                    }
                    if self.spec.layout == "custom_canvas" {
                        let static_n = self.spec.canvas_elements.iter()
                            .filter(|e| e.bind.is_empty() && e.visible_when.is_empty() && e.kind != "curve")
                            .count();
                        let dyn_n = self.spec.canvas_elements.len().saturating_sub(static_n);
                        let dyn_area: f32 = self.spec.canvas_elements.iter()
                            .filter(|e| !(e.bind.is_empty() && e.visible_when.is_empty() && e.kind != "curve"))
                            .map(|e| e.w * e.h)
                            .sum();
                        let pct = (dyn_area * 100.0 / (DASH_W as f32 * DASH_H as f32)).min(100.0);
                        ui.label(format!("静态烘焙: {static_n} | 动态元件: {dyn_n} | 脏区占比 ~{pct:.0}%"));
                    }

                    ui.separator();
                    ui.heading("文件加载与单槽位下发 (:10950)");
                    ui.horizontal(|ui| {
                        ui.text_edit_singleline(&mut self.load_theme_path);
                        if ui.button("加载 .ztheme/.json").clicked() {
                            match self.load_theme_from_path() {
                                Ok(msg) => self.status_log = msg,
                                Err(e) => self.status_log = format!("加载失败: {e}"),
                            }
                        }
                    });
                    ui.horizontal(|ui| {
                        ui.label("目标IP:");
                        ui.text_edit_singleline(&mut self.target_host);
                    });
                    ui.horizontal(|ui| {
                        ui.label("导出目录:");
                        ui.text_edit_singleline(&mut self.export_dir);
                    });

                    if ui.button("导出 .ztheme (v3) + preview.png").clicked() {
                        match self.export_current_theme() {
                            Ok(msg) => self.status_log = msg,
                            Err(e) => self.status_log = format!("导出失败: {e}"),
                        }
                    }
                    if ui.button("一键下发替换当前主题").clicked() {
                        match self.push_current_theme() {
                            Ok(msg) => self.status_log = msg,
                            Err(e) => self.status_log = format!("推送失败: {e}"),
                        }
                    }
                    ui.horizontal(|ui| {
                        if ui.button("实机回放开机动画").clicked() {
                            match preview_boot_anim(&self.target_host, self.target_port) {
                                Ok(()) => self.status_log = "已触发车机回放 boot_anim".into(),
                                Err(e) => self.status_log = format!("回放失败: {e}"),
                            }
                        }
                        if ui.button("恢复出厂默认 HyperMI").clicked() {
                            match reset_theme(&self.target_host, self.target_port) {
                                Ok(()) => self.status_log = "已重置车机为出厂默认 HyperMI".into(),
                                Err(e) => self.status_log = format!("重置失败: {e}"),
                            }
                        }
                    });
                    ui.horizontal(|ui| {
                        if ui.button("查询单槽位状态").clicked() {
                            match list_themes(&self.target_host, self.target_port) {
                                Ok(r) => {
                                    self.status_log = format!(
                                        "mode={} v{} active={}",
                                        r.mode, r.schema_version, r.active_id
                                    );
                                }
                                Err(e) => self.status_log = format!("查询失败: {e}"),
                            }
                        }
                        if ui.button("同步模拟遥测").clicked() {
                            match push_sim_telemetry(&self.target_host, self.target_port, &self.telemetry) {
                                Ok(()) => self.status_log = "已推送遥测状态到 AE5i".into(),
                                Err(e) => self.status_log = format!("同步失败: {e}"),
                            }
                        }
                    });

                    ui.separator();
                    ui.label(&self.status_log);
                });
            });

        // Center: 1024x600 Interactive Canvas Preview
        egui::CentralPanel::default().show(ctx, |ui| {
            let canvas = match self.preview_view {
                PreviewView::Dashboard => render_dashboard_with_assets(
                    &self.spec,
                    &self.telemetry,
                    &self.anim,
                    self.bg_png.as_deref(),
                    &self.assets,
                    &mut self.fonts,
                ),
                PreviewView::HomeMenu => render_home_menu_preview(&self.spec, &self.telemetry, &mut self.fonts),
                PreviewView::Settings => render_settings_preview(&self.spec, &self.telemetry, &mut self.fonts),
                PreviewView::BootAnim => render_boot_frame(self.boot_scrub, &self.spec, &mut self.fonts),
            };
            let img = egui::ColorImage::from_rgba_unmultiplied([DASH_W, DASH_H], &canvas.rgba);
            match &mut self.tex {
                Some(t) => t.set(img, egui::TextureOptions::LINEAR),
                None => {
                    self.tex = Some(ctx.load_texture("dash_preview", img, egui::TextureOptions::LINEAR));
                }
            }
            if let Some(t) = &self.tex {
                let avail = ui.available_size();
                let aspect = DASH_W as f32 / DASH_H as f32;
                let w = avail.x.min(avail.y * aspect);
                let h = w / aspect;
                let resp = ui
                    .centered_and_justified(|ui| {
                        ui.add(
                            egui::Image::new(egui::load::SizedTexture::new(t.id(), [w, h]))
                                .sense(egui::Sense::click_and_drag()),
                        )
                    })
                    .inner;

                if self.preview_view == PreviewView::Dashboard && self.spec.layout == "custom_canvas" {
                    let r = resp.rect;
                    let sx = DASH_W as f32 / r.width().max(1.0);
                    let sy = DASH_H as f32 / r.height().max(1.0);
                    let to_canvas = |p: egui::Pos2| -> egui::Pos2 {
                        egui::pos2(
                            ((p.x - r.left()) * sx).clamp(0.0, DASH_W as f32),
                            ((p.y - r.top()) * sy).clamp(0.0, DASH_H as f32),
                        )
                    };
                    let to_screen_rect = |ex: f32, ey: f32, ew: f32, eh: f32| -> egui::Rect {
                        egui::Rect::from_min_max(
                            egui::pos2(r.left() + ex / sx, r.top() + ey / sy),
                            egui::pos2(r.left() + (ex + ew) / sx, r.top() + (ey + eh) / sy),
                        )
                    };

                    if self.show_canvas_hitboxes {
                        let painter = ui.painter_at(r);
                        for (i, el) in self.spec.canvas_elements.iter().enumerate() {
                            let sr = to_screen_rect(el.x, el.y, el.w, el.h);
                            let is_sel = self.selected_canvas_idx == Some(i);
                            if is_sel {
                                painter.rect_stroke(
                                    sr,
                                    2.0,
                                    egui::Stroke::new(2.0_f32, egui::Color32::from_rgb(56, 189, 248)),
                                    egui::StrokeKind::Outside,
                                );
                                let hbox = egui::Rect::from_min_size(
                                    egui::pos2(sr.right() - 8.0, sr.bottom() - 8.0),
                                    egui::vec2(10.0, 10.0),
                                );
                                painter.rect_filled(hbox, 2.0, egui::Color32::from_rgb(56, 189, 248));
                            } else {
                                painter.rect_stroke(
                                    sr,
                                    2.0,
                                    egui::Stroke::new(1.0_f32, egui::Color32::from_rgba_unmultiplied(255, 255, 255, 42)),
                                    egui::StrokeKind::Inside,
                                );
                            }
                        }
                        if self.snap_guides.0 {
                            let mx = r.left() + 512.0 / sx;
                            painter.line_segment(
                                [egui::pos2(mx, r.top()), egui::pos2(mx, r.bottom())],
                                egui::Stroke::new(1.0_f32, egui::Color32::from_rgb(255, 208, 0)),
                            );
                        }
                        if self.snap_guides.1 {
                            let my = r.top() + 300.0 / sy;
                            painter.line_segment(
                                [egui::pos2(r.left(), my), egui::pos2(r.right(), my)],
                                egui::Stroke::new(1.0_f32, egui::Color32::from_rgb(255, 208, 0)),
                            );
                        }
                    }

                    if resp.drag_started() {
                        if let Some(pos) = resp.interact_pointer_pos() {
                            let cp = to_canvas(pos);
                            let mut hit: Option<(usize, CanvasDragKind)> = None;
                            if let Some(si) = self.selected_canvas_idx {
                                if let Some(el) = self.spec.canvas_elements.get(si) {
                                    if (cp.x - (el.x + el.w)).abs() <= 14.0 && (cp.y - (el.y + el.h)).abs() <= 14.0 {
                                        hit = Some((si, CanvasDragKind::ResizeBr));
                                    }
                                }
                            }
                            if hit.is_none() {
                                let mut order: Vec<usize> = (0..self.spec.canvas_elements.len()).collect();
                                order.sort_by_key(|&i| (self.spec.canvas_elements[i].z_index, i));
                                for &i in order.iter().rev() {
                                    let el = &self.spec.canvas_elements[i];
                                    if cp.x >= el.x && cp.x <= el.x + el.w && cp.y >= el.y && cp.y <= el.y + el.h {
                                        let kind = if (cp.x - (el.x + el.w)).abs() <= 12.0 && (cp.y - (el.y + el.h)).abs() <= 12.0 {
                                            CanvasDragKind::ResizeBr
                                        } else {
                                            CanvasDragKind::Move
                                        };
                                        hit = Some((i, kind));
                                        break;
                                    }
                                }
                            }
                            if let Some((idx, kind)) = hit {
                                self.push_undo();
                                self.selected_canvas_idx = Some(idx);
                                self.inspector_tab = InspectorTab::Canvas;
                                let el = &self.spec.canvas_elements[idx];
                                self.canvas_drag = Some(CanvasDragState {
                                    elem_idx: idx,
                                    kind,
                                    init_rect: [el.x, el.y, el.w, el.h],
                                    start_canvas: cp,
                                });
                            }
                        }
                    } else if resp.dragged() {
                        self.snap_guides = (false, false);
                        if let (Some(ds), Some(pos)) = (&self.canvas_drag, resp.interact_pointer_pos()) {
                            let cp = to_canvas(pos);
                            let dx = cp.x - ds.start_canvas.x;
                            let dy = cp.y - ds.start_canvas.y;
                            let grid = self.snap_grid.max(1.0);
                            if let Some(el) = self.spec.canvas_elements.get_mut(ds.elem_idx) {
                                match ds.kind {
                                    CanvasDragKind::Move => {
                                        let mut nx = (((ds.init_rect[0] + dx) / grid).round() * grid).clamp(0.0, DASH_W as f32 - el.w);
                                        let mut ny = (((ds.init_rect[1] + dy) / grid).round() * grid).clamp(0.0, DASH_H as f32 - el.h);
                                        if ((nx + el.w * 0.5) - 512.0).abs() <= 6.0 {
                                            nx = (512.0 - el.w * 0.5).clamp(0.0, DASH_W as f32 - el.w);
                                            self.snap_guides.0 = true;
                                        }
                                        if ((ny + el.h * 0.5) - 300.0).abs() <= 6.0 {
                                            ny = (300.0 - el.h * 0.5).clamp(0.0, DASH_H as f32 - el.h);
                                            self.snap_guides.1 = true;
                                        }
                                        el.x = nx;
                                        el.y = ny;
                                    }
                                    CanvasDragKind::ResizeBr => {
                                        el.w = (((ds.init_rect[2] + dx) / grid).round() * grid).clamp(8.0, DASH_W as f32 - el.x);
                                        el.h = (((ds.init_rect[3] + dy) / grid).round() * grid).clamp(8.0, DASH_H as f32 - el.y);
                                    }
                                }
                            }
                        }
                    } else if resp.drag_stopped() {
                        self.canvas_drag = None;
                        self.snap_guides = (false, false);
                    } else if resp.clicked() {
                        if let Some(pos) = resp.interact_pointer_pos() {
                            let cp = to_canvas(pos);
                            let mut order: Vec<usize> = (0..self.spec.canvas_elements.len()).collect();
                            order.sort_by_key(|&i| (self.spec.canvas_elements[i].z_index, i));
                            self.selected_canvas_idx = None;
                            for &i in order.iter().rev() {
                                let el = &self.spec.canvas_elements[i];
                                if cp.x >= el.x && cp.x <= el.x + el.w && cp.y >= el.y && cp.y <= el.y + el.h {
                                    self.selected_canvas_idx = Some(i);
                                    self.inspector_tab = InspectorTab::Canvas;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        });
    }
}

impl ThemeStudioApp {
    fn export_current_theme(&mut self) -> Result<String, String> {
        let dir = PathBuf::from(&self.export_dir);
        fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
        let pv = render_dashboard_with_assets(
            &self.spec,
            &self.telemetry,
            &self.anim,
            self.bg_png.as_deref(),
            &self.assets,
            &mut self.fonts,
        )
        .to_png_bytes()?;
        let built = build_ztheme_v3_bytes(
            &self.spec,
            self.bg_png.as_deref(),
            Some(&pv),
            None,
            &self.assets,
        )
        .map_err(|e| e.to_string())?;
        let out_zip = dir.join(format!("{}.ztheme", self.spec.id));
        let out_png = dir.join(format!("{}_preview.png", self.spec.id));
        fs::write(&out_zip, &built.zip_bytes).map_err(|e| e.to_string())?;
        fs::write(&out_png, &pv).map_err(|e| e.to_string())?;
        Ok(format!(
            "已导出 {} ({} B, v{}, md5={})",
            out_zip.display(),
            built.zip_bytes.len(),
            built.theme.schema_version,
            built.md5_hex
        ))
    }

    fn push_current_theme(&mut self) -> Result<String, String> {
        let pv = render_dashboard_with_assets(
            &self.spec,
            &self.telemetry,
            &self.anim,
            self.bg_png.as_deref(),
            &self.assets,
            &mut self.fonts,
        )
        .to_png_bytes()?;
        let built = build_ztheme_v3_bytes(
            &self.spec,
            self.bg_png.as_deref(),
            Some(&pv),
            None,
            &self.assets,
        )
        .map_err(|e| e.to_string())?;
        let md5 = push_theme(&self.target_host, self.target_port, &self.spec.id, &built.zip_bytes, true)
            .map_err(|e| e.to_string())?;
        Ok(format!("已推送并激活 {} (v{}, md5={md5})", self.spec.id, built.theme.schema_version))
    }
}
