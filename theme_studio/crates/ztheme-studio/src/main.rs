mod gui;

use clap::{Parser, Subcommand};
use std::fs;
use std::path::PathBuf;
use ztheme_core::anim::ReactiveAnimState;
use ztheme_core::package::{build_ztheme_v3_bytes, unpack_ztheme_bytes};
use ztheme_core::protocol::{
    list_themes, preview_boot_anim, push_sim_telemetry, push_theme, reset_theme, select_theme,
};
use ztheme_core::schema::ThemeSpec;
use ztheme_core::telemetry::{Ae5iTelemetry, ScenarioPreset};
use ztheme_render::{
    render_boot_montage, render_dashboard, render_home_menu_preview, render_settings_preview,
    FontBank,
};

#[derive(Parser)]
#[command(name = "ztheme-studio", about = "ZEEHO AE5i MiniDash v3 Theme Studio & CLI")]
struct Cli {
    #[command(subcommand)]
    cmd: Option<Cmd>,
}

#[derive(Subcommand)]
enum Cmd {
    /// Launch desktop interactive theme studio (default)
    Gui,
    /// Validate preset library or a theme.json / .ztheme file
    Validate {
        #[arg(long)]
        file: Option<PathBuf>,
    },
    /// Render 1024x600 preview PNGs for all preset themes + OTA + boot frames
    RenderAll {
        #[arg(long, default_value = "previews")]
        out: PathBuf,
    },
    /// Build .ztheme packages (with embedded preview.png) for all preset themes
    PackAll {
        #[arg(long, default_value = "dist")]
        out: PathBuf,
    },
    /// Query installed themes from live AE5i :10950
    ListThemes {
        #[arg(long, default_value = "192.168.0.1")]
        host: String,
        #[arg(long, default_value_t = 10950)]
        port: u16,
    },
    /// Switch active theme on live AE5i :10950
    SelectTheme {
        #[arg(long, default_value = "192.168.0.1")]
        host: String,
        #[arg(long, default_value_t = 10950)]
        port: u16,
        #[arg(long)]
        id: String,
    },
    /// Push a .ztheme zip package to AE5i :10950
    PushTheme {
        #[arg(long, default_value = "192.168.0.1")]
        host: String,
        #[arg(long, default_value_t = 10950)]
        port: u16,
        #[arg(long)]
        file: PathBuf,
        #[arg(long, default_value_t = true)]
        activate: bool,
    },
    /// Push simulated telemetry preset to AE5i :10950
    SimTelemetry {
        #[arg(long, default_value = "192.168.0.1")]
        host: String,
        #[arg(long, default_value_t = 10950)]
        port: u16,
        #[arg(long, default_value = "city")]
        preset: String,
    },
    /// Reset live AE5i active slot back to factory default hypermi
    ResetTheme {
        #[arg(long, default_value = "192.168.0.1")]
        host: String,
        #[arg(long, default_value_t = 10950)]
        port: u16,
    },
    /// Replay active theme boot animation on live AE5i
    PreviewBoot {
        #[arg(long, default_value = "192.168.0.1")]
        host: String,
        #[arg(long, default_value_t = 10950)]
        port: u16,
    },
    /// Export Schema v2 reference theme.json (hypermi)
    ExportSchema {
        #[arg(long, default_value = "schema_v2_example.json")]
        out: PathBuf,
    },
}

fn parse_preset(name: &str) -> ScenarioPreset {
    match name.to_ascii_lowercase().as_str() {
        "parked" | "p" => ScenarioPreset::Parked,
        "sport" | "sprint" => ScenarioPreset::SportSprint,
        "regen" => ScenarioPreset::RegenBrake,
        "charge" | "charging" => ScenarioPreset::Charging,
        "alert" => ScenarioPreset::AlertBanner,
        "ota" => ScenarioPreset::OtaFlashing,
        _ => ScenarioPreset::CityCruise,
    }
}

fn run_validate(file: Option<PathBuf>) -> Result<(), String> {
    if let Some(p) = file {
        let bytes = fs::read(&p).map_err(|e| format!("读取失败 {}: {e}", p.display()))?;
        if p.extension().and_then(|s| s.to_str()) == Some("ztheme") {
            let pkg = unpack_ztheme_bytes(&bytes).map_err(|e| e.to_string())?;
            println!(
                "[OK] .ztheme valid: v{} id={} name={} layout={} canvas={} assets={}",
                pkg.theme.schema_version,
                pkg.theme.id,
                pkg.theme.name,
                pkg.theme.layout,
                pkg.theme.canvas_elements.len(),
                pkg.assets.len()
            );
        } else {
            let t: ThemeSpec = serde_json::from_slice(&bytes).map_err(|e| e.to_string())?;
            t.validate().map_err(|e| e.to_string())?;
            println!(
                "[OK] theme.json valid: v{} id={} name={} layout={} canvas={}",
                t.schema_version,
                t.id,
                t.name,
                t.layout,
                t.canvas_elements.len()
            );
        }
    } else {
        for t in ThemeSpec::preset_library() {
            t.validate().map_err(|e| e.to_string())?;
            println!(
                "[OK] preset validated: {:<18} v{} layout={:<14} widgets={} canvas={}",
                t.id,
                t.schema_version,
                t.layout,
                t.custom_widgets.len(),
                t.canvas_elements.len()
            );
        }
    }
    Ok(())
}

fn run_render_all(out: PathBuf) -> Result<(), String> {
    fs::create_dir_all(&out).map_err(|e| e.to_string())?;
    let mut fonts = FontBank::load_default();
    let presets = ThemeSpec::preset_library();
    let cruise = Ae5iTelemetry::from_preset(ScenarioPreset::CityCruise);

    for (idx, t) in presets.iter().enumerate() {
        let st = match t.id.as_str() {
            "track_pro_custom" | "apex_dial" | "canvas_horizon" | "canvas_mecha" => {
                let mut sp = Ae5iTelemetry::from_preset(ScenarioPreset::SportSprint);
                if t.id == "canvas_horizon" || t.id == "canvas_mecha" {
                    sp.speed_kmh = 74.0;
                    sp.power_w = 3250;
                    sp.peak_power_w = 4168;
                    sp.motor_rpm = 908;
                    sp.soc_pct = 82;
                    sp.range_km = 46.0;
                    sp.odo_km = 1286.0;
                    sp.avg_speed_kmh = 47.9;
                    sp.batt_voltage_v = 79.4;
                    sp.motor_temp_c = 41;
                    sp.batt_temp_c = 32.0;
                    sp.front_bar = 2.4;
                    sp.rear_bar = 2.6;
                    sp.driving_mode = 1;
                    sp.lamp_turn_left = false;
                }
                sp
            }
            "warp_hud" => Ae5iTelemetry::from_preset(ScenarioPreset::RegenBrake),
            "hypermi" => {
                let mut hm = Ae5iTelemetry::from_preset(ScenarioPreset::SportSprint);
                hm.speed_kmh = 55.0;
                hm.power_w = -1097;
                hm.peak_power_w = 3200;
                hm.soc_pct = 78;
                hm.range_km = 56.0;
                hm.trip_km = 12.6;
                hm.odo_km = 1286.0;
                hm.trip1_drive_h = 0;
                hm.trip1_drive_m = 20;
                hm.batt_voltage_v = 79.4;
                hm.batt_temp_c = 32.0;
                hm.front_bar = 2.4;
                hm.front_temp_c = 27;
                hm.rear_bar = 2.6;
                hm.rear_temp_c = 31;
                hm.lamp_turn_left = false;
                hm
            }
            _ => cruise.clone(),
        };
        let mut anim = ReactiveAnimState::default();
        anim.snap_to(&t.id, &st);
        let canvas = render_dashboard(t, &st, &anim, None, &mut fonts);
        let path = out.join(format!("{}_preview.png", t.id));
        canvas.save_png(&path)?;
        println!("[RENDER {}/{}] -> {}", idx + 1, presets.len(), path.display());
    }

    // Additional HyperMI showcase variants (boost dot-matrix, eco aurora, power curve)
    if let Some(hypermi) = presets.iter().find(|p| p.id == "hypermi") {
        let mut boost_st = Ae5iTelemetry::from_preset(ScenarioPreset::SportSprint);
        boost_st.speed_kmh = 75.0;
        boost_st.power_w = 4168;
        boost_st.peak_power_w = 4168;
        boost_st.soc_pct = 64;
        boost_st.range_km = 46.0;
        boost_st.trip_km = 12.6;
        boost_st.odo_km = 1286.0;
        boost_st.trip1_drive_h = 0;
        boost_st.trip1_drive_m = 20;
        boost_st.batt_voltage_v = 79.4;
        boost_st.batt_temp_c = 32.0;
        boost_st.lamp_turn_left = false;
        let mut anim = ReactiveAnimState::default();
        anim.snap_to(&hypermi.id, &boost_st);
        render_dashboard(hypermi, &boost_st, &anim, None, &mut fonts)
            .save_png(out.join("hypermi_boost_preview.png"))?;

        let mut eco_st = Ae5iTelemetry::from_preset(ScenarioPreset::CityCruise);
        eco_st.speed_kmh = 46.0;
        eco_st.power_w = 1226;
        eco_st.peak_power_w = 3200;
        eco_st.soc_pct = 78;
        eco_st.range_km = 56.0;
        eco_st.driving_mode = 0;
        eco_st.trip_km = 12.6;
        eco_st.odo_km = 1286.0;
        eco_st.trip1_drive_h = 0;
        eco_st.trip1_drive_m = 20;
        eco_st.batt_voltage_v = 79.4;
        eco_st.batt_temp_c = 32.0;
        anim.snap_to(&hypermi.id, &eco_st);
        render_dashboard(hypermi, &eco_st, &anim, None, &mut fonts)
            .save_png(out.join("hypermi_eco_preview.png"))?;

        let mut curve_st = eco_st.clone();
        curve_st.driving_mode = 1;
        curve_st.power_w = 1350;
        curve_st.min_regen_w = -820;
        curve_st.dash_info_page = 1;
        anim.snap_to(&hypermi.id, &curve_st);
        render_dashboard(hypermi, &curve_st, &anim, None, &mut fonts)
            .save_png(out.join("hypermi_curve_preview.png"))?;
        println!("[RENDER HYPERMI] -> boost / eco / curve previews saved");
    }

    // OTA progress overlay preview (using default HyperMI theme)
    let ota_st = Ae5iTelemetry::from_preset(ScenarioPreset::OtaFlashing);
    let default_theme = ThemeSpec::default();
    let mut ota_anim = ReactiveAnimState::default();
    ota_anim.snap_to(&default_theme.id, &ota_st);
    ota_anim.ota_wave_phase = 0.58;
    let ota_path = out.join("ota_progress_preview.png");
    render_dashboard(&default_theme, &ota_st, &ota_anim, None, &mut fonts).save_png(&ota_path)?;
    println!("[RENDER OTA] -> {}", ota_path.display());

    // Boot montage & v2 subview previews (all 7 animated styles)
    let boot_path = out.join("boot_anim_montage.png");
    render_boot_montage(&default_theme, &mut fonts).save_png(&boot_path)?;
    println!("[RENDER BOOT] -> {}", boot_path.display());

    let boot_styles = [
        ("hypermi_wings", "hypermi", None),
        ("cyber_ignition", "neon_cyber", None),
        ("mecha_reactor", "apex_dial", None),
        ("track_redline", "track_pro_custom", None),
        ("warp_starfield", "warp_hud", None),
        ("logo_pulse", "minimal_pure", None),
        ("minimal_fade", "daylight_clean", Some("#FFEDF3F8")),
    ];
    for (style, tid, bg_ov) in boot_styles {
        if let Some(base) = presets.iter().find(|p| p.id == tid) {
            let mut spec = base.clone();
            spec.boot_anim.style = style.into();
            if let Some(bg) = bg_ov {
                spec.boot_anim.bg_color = bg.into();
            }
            let p = out.join(format!("boot_{style}_montage.png"));
            render_boot_montage(&spec, &mut fonts).save_png(&p)?;
            println!("[RENDER BOOT] -> {}", p.display());
        }
    }

    let city = Ae5iTelemetry::from_preset(ScenarioPreset::CityCruise);
    let hm_menu_path = out.join("hypermi_home_menu_preview.png");
    render_home_menu_preview(&default_theme, &city, &mut fonts).save_png(&hm_menu_path)?;
    let hm_set_path = out.join("hypermi_settings_preview.png");
    render_settings_preview(&default_theme, &city, &mut fonts).save_png(&hm_set_path)?;
    println!("[RENDER CHROME] -> {} & {}", hm_menu_path.display(), hm_set_path.display());
    Ok(())
}

fn run_pack_all(out: PathBuf) -> Result<(), String> {
    fs::create_dir_all(&out).map_err(|e| e.to_string())?;
    let mut fonts = FontBank::load_default();
    let cruise = Ae5iTelemetry::from_preset(ScenarioPreset::CityCruise);
    for t in ThemeSpec::preset_library() {
        let st = if t.id == "hypermi" {
            let mut hm = Ae5iTelemetry::from_preset(ScenarioPreset::SportSprint);
            hm.speed_kmh = 55.0;
            hm.power_w = -1097;
            hm.peak_power_w = 3200;
            hm.soc_pct = 78;
            hm.range_km = 56.0;
            hm.trip_km = 12.6;
            hm.odo_km = 1286.0;
            hm.trip1_drive_h = 0;
            hm.trip1_drive_m = 20;
            hm.batt_voltage_v = 79.4;
            hm.batt_temp_c = 32.0;
            hm.lamp_turn_left = false;
            hm
        } else if t.id == "canvas_horizon" || t.id == "canvas_mecha" {
            let mut sp = Ae5iTelemetry::from_preset(ScenarioPreset::SportSprint);
            sp.speed_kmh = 74.0;
            sp.power_w = 3250;
            sp.peak_power_w = 4168;
            sp.motor_rpm = 908;
            sp.soc_pct = 82;
            sp.range_km = 46.0;
            sp.odo_km = 1286.0;
            sp.avg_speed_kmh = 47.9;
            sp.batt_voltage_v = 79.4;
            sp.motor_temp_c = 41;
            sp.batt_temp_c = 32.0;
            sp.front_bar = 2.4;
            sp.rear_bar = 2.6;
            sp.driving_mode = 1;
            sp.lamp_turn_left = false;
            sp
        } else {
            cruise.clone()
        };
        let mut anim = ReactiveAnimState::default();
        anim.snap_to(&t.id, &st);
        let pv = render_dashboard(&t, &st, &anim, None, &mut fonts).to_png_bytes()?;
        let assets = std::collections::BTreeMap::new();
        let pkg = build_ztheme_v3_bytes(&t, None, Some(&pv), None, &assets).map_err(|e| e.to_string())?;
        let p = out.join(format!("{}.ztheme", t.id));
        fs::write(&p, &pkg.zip_bytes).map_err(|e| e.to_string())?;
        println!(
            "[PACK] {} ({} B, md5={})",
            p.display(),
            pkg.zip_bytes.len(),
            pkg.md5_hex
        );
    }
    Ok(())
}

fn main() {
    let cli = Cli::parse();
    let res = match cli.cmd.unwrap_or(Cmd::Gui) {
        Cmd::Gui => return gui::launch_gui(),
        Cmd::Validate { file } => run_validate(file),
        Cmd::RenderAll { out } => run_render_all(out),
        Cmd::PackAll { out } => run_pack_all(out),
        Cmd::ListThemes { host, port } => list_themes(&host, port)
            .map(|resp| {
                println!("{}", serde_json::to_string_pretty(&resp).unwrap_or_default());
            })
            .map_err(|e| e.to_string()),
        Cmd::SelectTheme { host, port, id } => select_theme(&host, port, &id)
            .map(|()| println!("[OK] Selected active theme: {id}"))
            .map_err(|e| e.to_string()),
        Cmd::PushTheme {
            host,
            port,
            file,
            activate,
        } => {
            let bytes = match fs::read(&file) {
                Ok(b) => b,
                Err(e) => {
                    eprintln!("[ERR] Cannot read {}: {e}", file.display());
                    std::process::exit(1);
                }
            };
            match unpack_ztheme_bytes(&bytes) {
                Ok(pkg) => push_theme(&host, port, &pkg.theme.id, &bytes, activate)
                    .map(|md5| println!("[OK] Pushed theme '{}' md5={md5} activate={activate}", pkg.theme.id))
                    .map_err(|e| e.to_string()),
                Err(e) => Err(e.to_string()),
            }
        }
        Cmd::SimTelemetry { host, port, preset } => {
            let st = Ae5iTelemetry::from_preset(parse_preset(&preset));
            push_sim_telemetry(&host, port, &st)
                .map(|()| println!("[OK] Pushed simulated telemetry preset={preset}"))
                .map_err(|e| e.to_string())
        }
        Cmd::ResetTheme { host, port } => reset_theme(&host, port)
            .map(|()| println!("[OK] Reset active slot to factory default hypermi"))
            .map_err(|e| e.to_string()),
        Cmd::PreviewBoot { host, port } => preview_boot_anim(&host, port)
            .map(|()| println!("[OK] Triggered boot_anim playback on {host}:{port}"))
            .map_err(|e| e.to_string()),
        Cmd::ExportSchema { out } => serde_json::to_string_pretty(&ThemeSpec::builtin_hypermi())
            .map_err(|e| e.to_string())
            .and_then(|txt| fs::write(&out, txt).map_err(|e| e.to_string()))
            .map(|()| println!("[OK] Exported Schema v2 template -> {}", out.display())),
    };

    if let Err(err) = res {
        eprintln!("[ERROR] {err}");
        std::process::exit(1);
    }
}
