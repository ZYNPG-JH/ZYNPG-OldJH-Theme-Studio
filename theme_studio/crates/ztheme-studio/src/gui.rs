use eframe::egui;
use std::fs;
use std::path::PathBuf;
use std::time::Instant;
use ztheme_core::anim::ReactiveAnimState;
use ztheme_core::package::build_ztheme_bytes;
use ztheme_core::protocol::{
    list_themes, preview_boot_anim, push_sim_telemetry, push_theme, reset_theme,
};
use ztheme_core::schema::{
    CustomWidgetSpec, ThemeSpec, SUPPORTED_BINDS, SUPPORTED_BOOT_STYLES, SUPPORTED_CHROME_STYLES,
    SUPPORTED_LAYOUTS, SUPPORTED_TRANSITIONS,
};
use ztheme_core::telemetry::{Ae5iTelemetry, ScenarioPreset};
use ztheme_render::{
    render_boot_frame, render_dashboard, render_home_menu_preview, render_settings_preview,
    FontBank, DASH_H, DASH_W,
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
    let mut candidates: Vec<String> = Vec::new();
    if let Ok(p) = std::env::var("ZTHEME_FONT_MEDIUM") {
        candidates.push(p);
    }
    candidates.extend([
        "fonts/Alibaba-PuHuiTi-Medium.ttf".into(),
        r"C:\Windows\Fonts\msyh.ttc".into(),
        r"C:\Windows\Fonts\simhei.ttf".into(),
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc".into(),
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc".into(),
        "/System/Library/Fonts/PingFang.ttc".into(),
    ]);
    for p in candidates {
        if let Ok(bytes) = fs::read(&p) {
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
    Dashboard,
    Chrome,
    BootAnim,
    TransitionsDay,
    Widgets,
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
            target_host: "192.168.0.1".into(),
            target_port: 10950,
            export_dir: "dist".into(),
            status_log: "就绪（单主题槽位 v2）：调试仪表/二级页/开机动画，一键下发替换车机".into(),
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
                            self.anim.trigger_boot_sweep();
                        }
                    }

                    ui.separator();
                    ui.horizontal_wrapped(|ui| {
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Dashboard, "主屏配色");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Chrome, "二级界面 ui_chrome");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::BootAnim, "开机动画 boot_anim");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::TransitionsDay, "转场与日夜");
                        ui.selectable_value(&mut self.inspector_tab, InspectorTab::Widgets, "扩展组件");
                    });
                    ui.separator();

                    match self.inspector_tab {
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
                    ui.heading("单主题槽位下发 (:10950)");
                    ui.horizontal(|ui| {
                        ui.label("目标IP:");
                        ui.text_edit_singleline(&mut self.target_host);
                    });
                    ui.horizontal(|ui| {
                        ui.label("导出目录:");
                        ui.text_edit_singleline(&mut self.export_dir);
                    });

                    if ui.button("导出 .ztheme (v2) + preview.png").clicked() {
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

        // Center: 1024x600 Canvas Preview
        egui::CentralPanel::default().show(ctx, |ui| {
            let canvas = match self.preview_view {
                PreviewView::Dashboard => render_dashboard(
                    &self.spec,
                    &self.telemetry,
                    &self.anim,
                    self.bg_png.as_deref(),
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
                ui.centered_and_justified(|ui| {
                    ui.image(egui::load::SizedTexture::new(t.id(), [w, h]));
                });
            }
        });
    }
}

impl ThemeStudioApp {
    fn export_current_theme(&mut self) -> Result<String, String> {
        let dir = PathBuf::from(&self.export_dir);
        fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
        let pv = render_dashboard(
            &self.spec,
            &self.telemetry,
            &self.anim,
            self.bg_png.as_deref(),
            &mut self.fonts,
        )
        .to_png_bytes()?;
        let built = build_ztheme_bytes(&self.spec, self.bg_png.as_deref(), Some(&pv))
            .map_err(|e| e.to_string())?;
        let out_zip = dir.join(format!("{}.ztheme", self.spec.id));
        let out_png = dir.join(format!("{}_preview.png", self.spec.id));
        fs::write(&out_zip, &built.zip_bytes).map_err(|e| e.to_string())?;
        fs::write(&out_png, &pv).map_err(|e| e.to_string())?;
        Ok(format!(
            "已导出 {} ({} B, md5={})",
            out_zip.display(),
            built.zip_bytes.len(),
            built.md5_hex
        ))
    }

    fn push_current_theme(&mut self) -> Result<String, String> {
        let pv = render_dashboard(
            &self.spec,
            &self.telemetry,
            &self.anim,
            self.bg_png.as_deref(),
            &mut self.fonts,
        )
        .to_png_bytes()?;
        let built = build_ztheme_bytes(&self.spec, self.bg_png.as_deref(), Some(&pv))
            .map_err(|e| e.to_string())?;
        let md5 = push_theme(&self.target_host, self.target_port, &self.spec.id, &built.zip_bytes, true)
            .map_err(|e| e.to_string())?;
        Ok(format!("已推送并激活 {} (md5={md5})", self.spec.id))
    }
}
