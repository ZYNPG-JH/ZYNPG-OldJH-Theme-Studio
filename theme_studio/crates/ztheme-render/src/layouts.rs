use crate::canvas::{Canvas, FontBank, TextAlign};
use std::collections::BTreeMap;
use std::f32::consts::PI;
use ztheme_core::anim::ReactiveAnimState;
use ztheme_core::schema::{parse_hex_rgba, CanvasElementSpec, CustomWidgetSpec, ThemeSpec};
use ztheme_core::telemetry::Ae5iTelemetry;

pub const DASH_W: usize = 1024;
pub const DASH_H: usize = 600;

struct Palette {
    bg_top: [u8; 4],
    bg_bottom: [u8; 4],
    surface: [u8; 4],
    text_primary: [u8; 4],
    text_muted: [u8; 4],
    cyan: [u8; 4],
    green: [u8; 4],
    orange: [u8; 4],
    red: [u8; 4],
    regen: [u8; 4],
    speed: [u8; 4],
    glow: [u8; 4],
}

fn col(s: &str, fb: [u8; 4]) -> [u8; 4] {
    parse_hex_rgba(s).unwrap_or(fb)
}

fn with_alpha(c: [u8; 4], a: u8) -> [u8; 4] {
    [c[0], c[1], c[2], a]
}

fn palette(spec: &ThemeSpec) -> Palette {
    Palette {
        bg_top: col(&spec.bg_top, [4, 7, 15, 255]),
        bg_bottom: col(&spec.bg_bottom, [9, 17, 32, 255]),
        surface: col(&spec.surface_fill, [14, 24, 42, 210]),
        text_primary: col(&spec.text_primary, [238, 246, 255, 255]),
        text_muted: col(&spec.text_muted, [140, 163, 192, 255]),
        cyan: col(&spec.accent_cyan, [30, 224, 255, 255]),
        green: col(&spec.accent_green, [57, 255, 136, 255]),
        orange: col(&spec.accent_orange, [255, 159, 67, 255]),
        red: col(&spec.accent_red, [255, 71, 87, 255]),
        regen: col(&spec.accent_regen, [0, 229, 255, 255]),
        speed: col(&spec.speed_color, [255, 255, 255, 255]),
        glow: col(&spec.speed_glow, [30, 224, 255, 255]),
    }
}

fn gear_str(gear: u8) -> &'static str {
    match gear {
        1 => "D",
        2 => "R",
        _ => "P",
    }
}

fn mode_str(mode: u8) -> &'static str {
    match mode {
        1 => "SPORT",
        2 => "STREET",
        3 => "ASSIST",
        _ => "ECO",
    }
}

fn resolve_bind(bind: &str, st: &Ae5iTelemetry, anim: &ReactiveAnimState) -> (f32, String) {
    match bind {
        "speed_kmh" => (anim.disp_speed, format!("{:.0}", anim.disp_speed.round())),
        "power_w" => (anim.disp_power, format!("{:+.1}", anim.disp_power / 1000.0)),
        "soc_pct" => (anim.disp_soc, format!("{:.0}", anim.disp_soc.round())),
        "batt_voltage_v" => (st.batt_voltage_v, format!("{:.1}", st.batt_voltage_v)),
        "batt_current_a" => (st.batt_current_a, format!("{:.1}", st.batt_current_a)),
        "motor_rpm" => (anim.disp_rpm, format!("{:.0}", anim.disp_rpm.round())),
        "motor_temp_c" => (st.motor_temp_c as f32, format!("{}", st.motor_temp_c)),
        "batt_temp_c" => (st.batt_temp_c, format!("{:.1}", st.batt_temp_c)),
        "odo_km" => (st.odo_km, format!("{:.1}", st.odo_km)),
        "trip_km" => (st.trip_km, format!("{:.1}", st.trip_km)),
        "range_km" => (st.range_km, format!("{:.0}", st.range_km)),
        "front_bar" => (st.front_bar, format!("{:.2}", st.front_bar)),
        "rear_bar" => (st.rear_bar, format!("{:.2}", st.rear_bar)),
        "batt_12v_v" => (st.batt_12v_v, format!("{:.1}", st.batt_12v_v)),
        "avg_speed_kmh" => (st.avg_speed_kmh, format!("{:.1}", st.avg_speed_kmh)),
        "max_speed_kmh" => (st.max_speed_kmh, format!("{:.1}", st.max_speed_kmh)),
        "clock" => (0.0, format!("{:02}:{:02}", st.clock_hour, st.clock_min)),
        "gear" => (st.gear as f32, gear_str(st.gear).to_string()),
        "driving_mode" => (st.driving_mode as f32, mode_str(st.driving_mode).to_string()),
        _ => (0.0, "--".to_string()),
    }
}

fn draw_turn_chevrons(
    c: &mut Canvas,
    cx: f32,
    cy: f32,
    left: bool,
    active: bool,
    phase: f32,
    pal: &Palette,
) {
    let lit = if active { (phase * 3.0).floor() as i32 % 3 } else { -1 };
    let dir = if left { -1.0 } else { 1.0 };
    for i in 0..3 {
        let off = dir * (i as f32 * 13.0);
        let col = if active && i <= lit {
            with_alpha(pal.green, 245)
        } else if active {
            with_alpha(pal.green, 90)
        } else {
            with_alpha(pal.text_muted, 42)
        };
        let x_tip = cx + off + dir * 7.0;
        let x_tail = cx + off - dir * 5.0;
        c.draw_line_aa(x_tail, cy - 8.0, x_tip, cy, 3.0, col);
        c.draw_line_aa(x_tip, cy, x_tail, cy + 8.0, 3.0, col);
    }
}

fn draw_top_bar(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    c.fill_round_rect(18.0, 12.0, 988.0, 56.0, 16.0, pal.surface);
    c.stroke_round_rect(18.0, 12.0, 988.0, 56.0, 16.0, 1.4, with_alpha(pal.cyan, 68));

    draw_turn_chevrons(c, 58.0, 40.0, true, st.lamp_turn_left, anim.turn_phase, pal);
    draw_turn_chevrons(c, 966.0, 40.0, false, st.lamp_turn_right, anim.turn_phase, pal);

    if spec.show_clock {
        let clk = if st.rtc_valid {
            format!("{:02}:{:02}", st.clock_hour, st.clock_min)
        } else {
            "--:--".to_string()
        };
        c.draw_text(fonts, 114.0, 27.0, 22.0, pal.text_primary, TextAlign::Left, true, &clk);
    }

    // Center brand + mode badge
    let mode_col = match st.driving_mode {
        1 => pal.orange,
        2 => pal.cyan,
        3 => pal.regen,
        _ => pal.green,
    };
    c.draw_text(fonts, 444.0, 27.0, 20.0, pal.text_primary, TextAlign::Right, true, "ZEEHO AE5i");
    c.fill_round_rect(462.0, 23.0, 96.0, 32.0, 10.0, with_alpha(mode_col, 42));
    c.stroke_round_rect(462.0, 23.0, 96.0, 32.0, 10.0, 1.5, mode_col);
    c.draw_text(
        fonts,
        510.0,
        29.0,
        17.0,
        mode_col,
        TextAlign::Center,
        true,
        mode_str(st.driving_mode),
    );

    // Status indicators (READY / SIDE STAND / CHARGE / BEAM)
    let mut bx = 576.0;
    let chips: [(&str, bool, [u8; 4]); 4] = [
        ("READY", st.lamp_ready, pal.green),
        ("边撑", st.lamp_side_stand, pal.orange),
        ("充电", st.lamp_charging, pal.cyan),
        ("远光", st.lamp_high_beam, pal.cyan),
    ];
    for (lbl, on, col_on) in chips {
        if on {
            c.fill_round_rect(bx, 25.0, 62.0, 28.0, 8.0, with_alpha(col_on, 46));
            c.stroke_round_rect(bx, 25.0, 62.0, 28.0, 8.0, 1.2, col_on);
            c.draw_text(fonts, bx + 31.0, 30.0, 14.0, col_on, TextAlign::Center, true, lbl);
        } else {
            c.draw_text(
                fonts,
                bx + 31.0,
                30.0,
                14.0,
                with_alpha(pal.text_muted, 85),
                TextAlign::Center,
                false,
                lbl,
            );
        }
        bx += 68.0;
    }

    // Gear badge on right
    let gcol = match st.gear {
        1 => pal.green,
        2 => pal.red,
        _ => pal.orange,
    };
    c.fill_round_rect(874.0, 21.0, 48.0, 36.0, 10.0, with_alpha(gcol, 48));
    c.stroke_round_rect(874.0, 21.0, 48.0, 36.0, 10.0, 1.8, gcol);
    c.draw_text(fonts, 898.0, 26.0, 23.0, gcol, TextAlign::Center, true, gear_str(st.gear));
}

fn draw_custom_widgets(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    for w in &spec.custom_widgets {
        draw_single_widget(c, fonts, w, st, anim, pal);
    }
}

fn draw_single_widget(
    c: &mut Canvas,
    fonts: &mut FontBank,
    w: &CustomWidgetSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    let accent = col(&w.color, pal.cyan);
    let (raw_val, txt_val) = resolve_bind(&w.bind, st, anim);
    let span = (w.max_val - w.min_val).max(1.0);
    let frac = ((raw_val - w.min_val) / span).clamp(0.0, 1.0);
    let kind = w.kind.to_ascii_lowercase();
    if kind == "bar" {
        c.fill_round_rect(w.x, w.y, w.w, w.h, 8.0, pal.surface);
        c.stroke_round_rect(w.x, w.y, w.w, w.h, 8.0, 1.2, with_alpha(accent, 110));
        let lbl = format!("{} {}{}", w.label, txt_val, w.unit);
        c.draw_text(fonts, w.x + 10.0, w.y + 4.0, w.font_size.max(12) as f32, pal.text_primary, TextAlign::Left, true, &lbl);
        let bw = (w.w - 20.0) * frac;
        c.fill_round_rect(w.x + 10.0, w.y + w.h - 10.0, w.w - 20.0, 5.0, 2.5, with_alpha(pal.text_muted, 60));
        c.fill_round_rect(w.x + 10.0, w.y + w.h - 10.0, bw.max(4.0), 5.0, 2.5, accent);
    } else if kind == "arc_mini" {
        let r = (w.w.min(w.h) * 0.44).max(18.0);
        let cx = w.x + w.w * 0.5;
        let cy = w.y + w.h * 0.52;
        c.fill_round_rect(w.x, w.y, w.w, w.h, 12.0, pal.surface);
        c.draw_thick_arc(cx, cy, r, 6.0, 135.0, 270.0, with_alpha(pal.text_muted, 55));
        c.draw_thick_arc(cx, cy, r, 6.0, 135.0, 270.0 * frac, accent);
        c.draw_text(fonts, cx, cy - 11.0, (w.font_size as f32).max(14.0), pal.text_primary, TextAlign::Center, true, &txt_val);
        c.draw_text(fonts, cx, cy + 12.0, 11.0, pal.text_muted, TextAlign::Center, false, &w.label);
    } else {
        // Default: pill / badge
        c.fill_round_rect(w.x, w.y, w.w, w.h, w.h * 0.5, pal.surface);
        c.stroke_round_rect(w.x, w.y, w.w, w.h, w.h * 0.5, 1.4, with_alpha(accent, 145));
        let lbl = format!("{}  {}{}", w.label, txt_val, w.unit);
        c.draw_text(
            fonts,
            w.x + w.w * 0.5,
            w.y + (w.h - w.font_size as f32) * 0.45,
            w.font_size.max(12) as f32,
            pal.text_primary,
            TextAlign::Center,
            true,
            &lbl,
        );
    }
}

fn draw_bottom_dock(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    pal: &Palette,
) {
    c.fill_round_rect(18.0, 526.0, 988.0, 56.0, 14.0, pal.surface);
    c.stroke_round_rect(18.0, 526.0, 988.0, 56.0, 14.0, 1.2, with_alpha(pal.cyan, 60));

    let mut cols: Vec<(&str, String)> = Vec::new();
    if spec.show_odo {
        cols.push(("TOTAL ODO", format!("{:.1} km", st.odo_km)));
        cols.push(("TRIP 1", format!("{:.1} km", st.trip_km)));
        cols.push(("续航", format!("{:.0} km", st.range_km)));
    }
    if spec.show_voltage {
        cols.push(("母线", format!("{:.1}V / {:.1}A", st.batt_voltage_v, st.batt_current_a)));
    }
    cols.push(("电机/电芯", format!("{}°C / {:.0}°C", st.motor_temp_c, st.batt_temp_c)));
    if spec.show_tpms {
        let fp = if st.front_tpms_valid { format!("{:.2}", st.front_bar) } else { "--".into() };
        let rp = if st.rear_tpms_valid { format!("{:.2}", st.rear_bar) } else { "--".into() };
        cols.push(("胎压 F/R", format!("{fp} / {rp} bar")));
    }

    let slot_w = 964.0 / cols.len().max(1) as f32;
    for (idx, (k, v)) in cols.iter().enumerate() {
        let cx = 30.0 + slot_w * (idx as f32 + 0.5);
        c.draw_text(fonts, cx, 533.0, 12.0, pal.text_muted, TextAlign::Center, false, k);
        c.draw_text(fonts, cx, 550.0, 16.0, pal.text_primary, TextAlign::Center, true, v);
    }
}

fn draw_alert_banner(c: &mut Canvas, fonts: &mut FontBank, st: &Ae5iTelemetry, pal: &Palette) {
    let text = if !st.alert_text.is_empty() {
        st.alert_text.as_str()
    } else if !st.toast_text.is_empty() {
        st.toast_text.as_str()
    } else {
        return;
    };
    let is_warn = !st.alert_text.is_empty();
    let accent = if is_warn { pal.orange } else { pal.cyan };
    c.fill_round_rect(252.0, 74.0, 520.0, 38.0, 12.0, with_alpha([18, 12, 8, 232], 235));
    c.stroke_round_rect(252.0, 74.0, 520.0, 38.0, 12.0, 1.8, accent);
    c.draw_text(fonts, 512.0, 82.0, 18.0, accent, TextAlign::Center, true, text);
}

fn draw_ota_overlay(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    let is_hypermi = spec.layout == "hypermi";
    let accent = if st.ota_stage >= 3 || st.ota_progress >= 90 {
        pal.green
    } else if is_hypermi {
        [0, 230, 118, 255]
    } else {
        pal.cyan
    };

    if is_hypermi {
        c.fill_rect(0.0, 0.0, DASH_W as f32, DASH_H as f32, [0, 0, 0, 212]);
        c.fill_round_rect(142.0, 108.0, 740.0, 384.0, 24.0, [12, 18, 28, 224]);
        c.stroke_round_rect(142.0, 108.0, 740.0, 384.0, 24.0, 1.2, [255, 255, 255, 48]);
        c.fill_round_rect(432.0, 112.0, 160.0, 3.0, 1.5, accent);
    } else {
        c.fill_rect(0.0, 0.0, DASH_W as f32, DASH_H as f32, [4, 7, 15, 224]);
        c.fill_round_rect(142.0, 108.0, 740.0, 384.0, 22.0, [13, 21, 38, 245]);
        c.stroke_round_rect(142.0, 108.0, 740.0, 384.0, 22.0, 2.0, pal.cyan);
    }

    c.draw_text(
        fonts,
        512.0,
        134.0,
        24.0,
        if is_hypermi { pal.text_primary } else { pal.cyan },
        TextAlign::Center,
        true,
        "MINIDASH V3 SOFTAP 固件升级中",
    );

    let stages = ["1 接收包体", "2 校验与刷写", "3 Boot/MCU", "4 完成重启"];
    for (idx, lbl) in stages.iter().enumerate() {
        let sx = 184.0 + idx as f32 * 168.0;
        let done = (idx as u8) + 1 < st.ota_stage;
        let cur = (idx as u8) + 1 == st.ota_stage;
        let col_s = if done {
            pal.green
        } else if cur {
            accent
        } else {
            with_alpha(pal.text_muted, 95)
        };
        let r_pill = if is_hypermi { 17.0 } else { 9.0 };
        c.fill_round_rect(sx, 184.0, 152.0, 34.0, r_pill, with_alpha(col_s, if is_hypermi && cur { 46 } else { 36 }));
        c.stroke_round_rect(sx, 184.0, 152.0, 34.0, r_pill, if cur { 1.6 } else { 1.1 }, col_s);
        c.draw_text(fonts, sx + 76.0, 192.0, 14.0, col_s, TextAlign::Center, true, lbl);
    }

    let pct = st.ota_progress.clamp(0, 100);
    c.draw_text(
        fonts,
        512.0,
        244.0,
        66.0,
        pal.text_primary,
        TextAlign::Center,
        true,
        &format!("{pct}%"),
    );

    // Animated shimmer progress bar
    let bx = 192.0;
    let by = 338.0;
    let bw = 640.0;
    let bh = 28.0;
    c.fill_round_rect(bx, by, bw, bh, 14.0, if is_hypermi { [20, 28, 42, 220] } else { [24, 38, 62, 255] });
    if is_hypermi {
        c.stroke_round_rect(bx, by, bw, bh, 14.0, 1.0, [255, 255, 255, 36]);
    }
    let fw = (bw * (pct as f32 / 100.0)).max(12.0);
    c.fill_round_rect(bx, by, fw, bh, 14.0, accent);
    let shimmer_x = bx + (fw - 54.0).max(0.0) * anim.ota_wave_phase;
    c.fill_round_rect(shimmer_x, by + 2.0, 54.0_f32.min(fw), bh - 4.0, 11.0, [255, 255, 255, 130]);

    let rx_mb = st.ota_bytes_rx as f32 / (1024.0 * 1024.0);
    let tot_mb = (st.ota_bytes_total.max(1) as f32) / (1024.0 * 1024.0);
    let spd_mbs = st.ota_speed_kbps / 1024.0;
    let stats = if st.ota_bytes_total > 0 {
        format!("{rx_mb:.1} / {tot_mb:.1} MB  |  {spd_mbs:.2} MB/s")
    } else {
        st.ota_status_text.clone()
    };
    c.draw_text(fonts, 512.0, 386.0, 19.0, pal.text_primary, TextAlign::Center, false, &stats);
    c.draw_text(
        fonts,
        512.0,
        422.0,
        17.0,
        pal.orange,
        TextAlign::Center,
        true,
        &format!("{}   [!] 刷写期间请勿关闭电门或断开电源", st.ota_status_text),
    );
}

fn render_neon_cyber(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    // Segmented top-center speed ramp
    if spec.show_speed_ramp {
        let segs = 36usize;
        let rx0 = 152.0;
        let seg_w = 16.0;
        let gap = 4.0;
        let eff_speed = anim.disp_speed.max(anim.boot_sweep * spec.ramp_max_speed as f32);
        let filled = ((eff_speed / spec.ramp_max_speed.max(1) as f32) * segs as f32)
            .round()
            .clamp(0.0, segs as f32) as usize;
        for i in 0..segs {
            let frac_s = (i as f32 / segs as f32) * spec.ramp_max_speed as f32;
            let base_c = if frac_s >= spec.ramp_red_speed as f32 {
                pal.red
            } else if frac_s >= spec.ramp_warn_speed as f32 {
                pal.orange
            } else {
                pal.cyan
            };
            let on = i < filled;
            let sx = rx0 + i as f32 * (seg_w + gap);
            let arch = -((i as f32 - segs as f32 * 0.5).abs() * 0.45);
            c.fill_round_rect(
                sx,
                104.0 - arch,
                seg_w,
                18.0,
                4.0,
                with_alpha(base_c, if on { 235 } else { 36 }),
            );
        }
    }

    // Center hero speed halo
    let spd_val = anim.disp_speed.max(anim.boot_sweep * spec.ramp_max_speed as f32);
    c.fill_circle(512.0, 290.0, 128.0, with_alpha(pal.glow, 18));
    c.draw_thick_arc(512.0, 290.0, 122.0, 4.0, 145.0, 250.0, with_alpha(pal.glow, 85));
    c.draw_text(
        fonts,
        512.0,
        204.0,
        122.0,
        pal.speed,
        TextAlign::Center,
        true,
        &format!("{:.0}", spd_val.round()),
    );
    c.draw_text(fonts, 512.0, 344.0, 20.0, pal.text_muted, TextAlign::Center, true, "km/h");

    // Peak hold badge
    if anim.peak_speed > 2.0 {
        c.draw_text(
            fonts,
            512.0,
            378.0,
            14.0,
            with_alpha(pal.cyan, 190),
            TextAlign::Center,
            false,
            &format!("PEAK {:.0} km/h", anim.peak_speed),
        );
    }

    // Left battery card
    if spec.show_battery_bars {
        c.fill_round_rect(28.0, 152.0, 256.0, 326.0, 18.0, pal.surface);
        c.stroke_round_rect(28.0, 152.0, 256.0, 326.0, 18.0, 1.5, with_alpha(pal.green, 88));
        c.draw_text(fonts, 52.0, 172.0, 16.0, pal.text_muted, TextAlign::Left, true, "BATTERY SOC");
        let soc_c = if anim.disp_soc <= 20.0 { pal.red } else { pal.green };
        c.draw_text(
            fonts,
            52.0,
            204.0,
            54.0,
            soc_c,
            TextAlign::Left,
            true,
            &format!("{:.0}%", anim.disp_soc.round()),
        );
        // 10 battery bar segments
        let filled_b = (anim.disp_soc / 10.0).ceil().clamp(0.0, 10.0) as usize;
        for b in 0..10 {
            let bx = 52.0 + b as f32 * 21.0;
            let on = b < filled_b;
            c.fill_round_rect(
                bx,
                282.0,
                15.0,
                34.0,
                4.0,
                with_alpha(soc_c, if on { 230 } else { 38 }),
            );
        }
        c.draw_text(
            fonts,
            52.0,
            344.0,
            17.0,
            pal.text_primary,
            TextAlign::Left,
            false,
            &format!("B1 {}%  ·  B2 {}%", st.batt1_soc, st.batt2_soc),
        );
        c.draw_text(
            fonts,
            52.0,
            378.0,
            16.0,
            pal.text_muted,
            TextAlign::Left,
            false,
            &format!("续航 {:.0} km  ·  {:.1}V", st.range_km, st.batt_voltage_v),
        );
        if st.lamp_charging {
            let pulse = (80.0 + 140.0 * (anim.charge_phase * PI * 2.0).sin().abs()) as u8;
            c.draw_text(
                fonts,
                52.0,
                420.0,
                16.0,
                with_alpha(pal.cyan, pulse),
                TextAlign::Left,
                true,
                &format!("⚡ CHARGING  ~{} min", st.charging_time_min),
            );
        } else {
            c.draw_text(
                fonts,
                52.0,
                420.0,
                16.0,
                pal.text_muted,
                TextAlign::Left,
                false,
                &format!("12V 小电瓶 {:.1}V", st.batt_12v_v),
            );
        }
    }

    // Right power arc card
    if spec.show_power_arc {
        c.fill_round_rect(740.0, 152.0, 256.0, 326.0, 18.0, pal.surface);
        c.stroke_round_rect(740.0, 152.0, 256.0, 326.0, 18.0, 1.5, with_alpha(pal.cyan, 88));
        let p_w = anim.disp_power;
        let is_regen = p_w < -30.0;
        let arc_c = if is_regen {
            pal.regen
        } else if p_w > spec.power_max_w as f32 * 0.72 {
            pal.orange
        } else {
            pal.cyan
        };
        let frac = if is_regen {
            (p_w / spec.power_min_w.min(-100) as f32).clamp(0.0, 1.0)
        } else {
            (p_w / spec.power_max_w.max(500) as f32).clamp(0.0, 1.0)
        }
        .max(anim.boot_sweep);
        c.draw_thick_arc(868.0, 286.0, 86.0, 14.0, 135.0, 270.0, with_alpha(pal.text_muted, 42));
        c.draw_thick_arc(868.0, 286.0, 86.0, 14.0, 135.0, 270.0 * frac, arc_c);
        c.draw_text(
            fonts,
            868.0,
            258.0,
            34.0,
            arc_c,
            TextAlign::Center,
            true,
            &format!("{:+.1}", p_w / 1000.0),
        );
        c.draw_text(
            fonts,
            868.0,
            302.0,
            15.0,
            pal.text_muted,
            TextAlign::Center,
            false,
            if is_regen { "kW REGEN" } else { "kW OUTPUT" },
        );
        c.draw_text(
            fonts,
            868.0,
            404.0,
            16.0,
            pal.text_primary,
            TextAlign::Center,
            false,
            &format!("{} RPM  ·  {}°C", anim.disp_rpm.round() as i32, st.motor_temp_c),
        );
        c.draw_text(
            fonts,
            868.0,
            436.0,
            15.0,
            pal.text_muted,
            TextAlign::Center,
            false,
            &format!("PEAK {:.1} kW", st.peak_power_w as f32 / 1000.0),
        );
    }
}

fn render_apex_dial(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    let spd_f = ((anim.disp_speed / spec.ramp_max_speed.max(1) as f32).clamp(0.0, 1.0))
        .max(anim.boot_sweep);
    // Big outer tachometer ring
    c.draw_thick_arc(512.0, 304.0, 198.0, 20.0, 140.0, 260.0, with_alpha(pal.text_muted, 34));
    c.draw_thick_arc(512.0, 304.0, 198.0, 20.0, 140.0, 260.0 * spd_f, pal.orange);
    // Inner cyan power ring
    let p_f = (anim.disp_power.abs() / spec.power_max_w.max(500) as f32).clamp(0.0, 1.0);
    c.draw_thick_arc(512.0, 304.0, 166.0, 9.0, 140.0, 260.0 * p_f, pal.cyan);

    // Dial tick marks
    for t in 0..=10 {
        let ang = (140.0 + t as f32 * 26.0) * PI / 180.0;
        let p0x = 512.0 + 180.0 * ang.cos();
        let p0y = 304.0 + 180.0 * ang.sin();
        let p1x = 512.0 + 212.0 * ang.cos();
        let p1y = 304.0 + 212.0 * ang.sin();
        c.draw_line_aa(p0x, p0y, p1x, p1y, 2.2, pal.text_muted);
    }

    c.draw_text(
        fonts,
        512.0,
        220.0,
        126.0,
        pal.speed,
        TextAlign::Center,
        true,
        &format!("{:.0}", anim.disp_speed.max(anim.boot_sweep * 100.0).round()),
    );
    c.draw_text(fonts, 512.0, 360.0, 19.0, pal.orange, TextAlign::Center, true, "KM/H · APEX DIAL");

    // Side wing cards
    c.fill_round_rect(26.0, 168.0, 224.0, 286.0, 16.0, pal.surface);
    c.stroke_round_rect(26.0, 168.0, 224.0, 286.0, 16.0, 1.5, with_alpha(pal.green, 92));
    c.draw_text(fonts, 48.0, 192.0, 15.0, pal.text_muted, TextAlign::Left, true, "ENERGY RESERVE");
    c.draw_text(fonts, 48.0, 226.0, 48.0, pal.green, TextAlign::Left, true, &format!("{:.0}%", anim.disp_soc.round()));
    c.draw_text(fonts, 48.0, 298.0, 17.0, pal.text_primary, TextAlign::Left, false, &format!("续航 {:.0} km", st.range_km));
    c.draw_text(fonts, 48.0, 334.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("母线 {:.1}V · {:.1}A", st.batt_voltage_v, st.batt_current_a));
    c.draw_text(fonts, 48.0, 372.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("最高 {:.1} km/h", st.max_speed_kmh));

    c.fill_round_rect(774.0, 168.0, 224.0, 286.0, 16.0, pal.surface);
    c.stroke_round_rect(774.0, 168.0, 224.0, 286.0, 16.0, 1.5, with_alpha(pal.orange, 92));
    c.draw_text(fonts, 796.0, 192.0, 15.0, pal.text_muted, TextAlign::Left, true, "MOTOR OUTPUT");
    c.draw_text(fonts, 796.0, 226.0, 44.0, pal.orange, TextAlign::Left, true, &format!("{:+.1}kW", anim.disp_power / 1000.0));
    c.draw_text(fonts, 796.0, 298.0, 17.0, pal.text_primary, TextAlign::Left, false, &format!("{} RPM", anim.disp_rpm.round() as i32));
    c.draw_text(fonts, 796.0, 334.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("电机温度 {}°C", st.motor_temp_c));
    c.draw_text(fonts, 796.0, 372.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("胎压 {:.2}/{:.2}", st.front_bar, st.rear_bar));
}

fn render_warp_hud(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    // Horizon perspective warp lines
    for i in 0..8 {
        let off = ((i as f32 / 8.0 + anim.warp_phase).fract()) * 210.0;
        let alpha = ((1.0 - off / 210.0) * 120.0) as u8;
        c.draw_line_aa(340.0 - off * 1.1, 310.0, 220.0 - off * 1.2, 460.0, 2.0, with_alpha(pal.cyan, alpha));
        c.draw_line_aa(684.0 + off * 1.1, 310.0, 804.0 + off * 1.2, 460.0, 2.0, with_alpha(pal.cyan, alpha));
    }
    // HUD brackets
    c.draw_thick_arc(512.0, 286.0, 152.0, 6.0, 148.0, 72.0, pal.cyan);
    c.draw_thick_arc(512.0, 286.0, 152.0, 6.0, 320.0, 72.0, pal.cyan);

    let spd_val = anim.disp_speed.max(anim.boot_sweep * spec.ramp_max_speed as f32);
    c.draw_text(fonts, 512.0, 198.0, 134.0, pal.speed, TextAlign::Center, true, &format!("{:.0}", spd_val.round()));
    c.draw_text(fonts, 512.0, 344.0, 18.0, pal.cyan, TextAlign::Center, true, "KM/H  //  WARP HUD");

    // Left / Right horizontal HUD wings
    let soc_f = (anim.disp_soc / 100.0).clamp(0.0, 1.0);
    c.fill_round_rect(36.0, 234.0, 232.0, 108.0, 14.0, pal.surface);
    c.draw_text(fonts, 54.0, 248.0, 14.0, pal.text_muted, TextAlign::Left, true, "SOC / 续航");
    c.draw_text(fonts, 54.0, 274.0, 32.0, pal.green, TextAlign::Left, true, &format!("{:.0}% · {:.0}km", anim.disp_soc.round(), st.range_km));
    c.fill_round_rect(54.0, 318.0, 196.0, 8.0, 4.0, with_alpha(pal.text_muted, 50));
    c.fill_round_rect(54.0, 318.0, 196.0 * soc_f, 8.0, 4.0, pal.green);

    let p_f = (anim.disp_power.abs() / spec.power_max_w.max(500) as f32).clamp(0.0, 1.0);
    let p_col = if anim.disp_power < 0.0 { pal.regen } else { pal.orange };
    c.fill_round_rect(756.0, 234.0, 232.0, 108.0, 14.0, pal.surface);
    c.draw_text(fonts, 774.0, 248.0, 14.0, pal.text_muted, TextAlign::Left, true, "实时功率 / 转速");
    c.draw_text(fonts, 774.0, 274.0, 30.0, p_col, TextAlign::Left, true, &format!("{:+.1} kW", anim.disp_power / 1000.0));
    c.fill_round_rect(774.0, 318.0, 196.0, 8.0, 4.0, with_alpha(pal.text_muted, 50));
    c.fill_round_rect(774.0, 318.0, 196.0 * p_f, 8.0, 4.0, p_col);
}

fn render_daylight_clean(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    // High-contrast clean cards
    c.fill_round_rect(28.0, 118.0, 286.0, 386.0, 20.0, pal.surface);
    c.stroke_round_rect(28.0, 118.0, 286.0, 386.0, 20.0, 1.6, with_alpha(pal.text_muted, 70));
    c.fill_round_rect(334.0, 118.0, 356.0, 386.0, 20.0, pal.surface);
    c.stroke_round_rect(334.0, 118.0, 356.0, 386.0, 20.0, 2.0, with_alpha(pal.cyan, 150));
    c.fill_round_rect(710.0, 118.0, 286.0, 386.0, 20.0, pal.surface);
    c.stroke_round_rect(710.0, 118.0, 286.0, 386.0, 20.0, 1.6, with_alpha(pal.text_muted, 70));

    let spd_val = anim.disp_speed.max(anim.boot_sweep * spec.ramp_max_speed as f32);
    c.draw_text(fonts, 512.0, 156.0, 17.0, pal.text_muted, TextAlign::Center, true, "VEHICLE SPEED");
    c.draw_text(fonts, 512.0, 198.0, 128.0, pal.speed, TextAlign::Center, true, &format!("{:.0}", spd_val.round()));
    c.draw_text(fonts, 512.0, 352.0, 22.0, pal.cyan, TextAlign::Center, true, "km/h");
    let spd_f = (spd_val / spec.ramp_max_speed.max(1) as f32).clamp(0.0, 1.0);
    c.fill_round_rect(376.0, 418.0, 272.0, 14.0, 7.0, with_alpha(pal.text_muted, 48));
    c.fill_round_rect(376.0, 418.0, (272.0 * spd_f).max(8.0), 14.0, 7.0, pal.cyan);

    c.draw_text(fonts, 54.0, 148.0, 16.0, pal.text_muted, TextAlign::Left, true, "BATTERY");
    c.draw_text(fonts, 54.0, 186.0, 58.0, pal.green, TextAlign::Left, true, &format!("{:.0}%", anim.disp_soc.round()));
    c.draw_text(fonts, 54.0, 286.0, 18.0, pal.text_primary, TextAlign::Left, false, &format!("续航 {:.0} km", st.range_km));
    c.draw_text(fonts, 54.0, 326.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("母线 {:.1}V / {:.1}A", st.batt_voltage_v, st.batt_current_a));
    c.draw_text(fonts, 54.0, 366.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("B1 {}% · B2 {}%", st.batt1_soc, st.batt2_soc));

    c.draw_text(fonts, 736.0, 148.0, 16.0, pal.text_muted, TextAlign::Left, true, "POWERTRAIN");
    let pc = if anim.disp_power < 0.0 { pal.regen } else { pal.orange };
    c.draw_text(fonts, 736.0, 186.0, 50.0, pc, TextAlign::Left, true, &format!("{:+.1} kW", anim.disp_power / 1000.0));
    c.draw_text(fonts, 736.0, 286.0, 18.0, pal.text_primary, TextAlign::Left, false, &format!("{} RPM · {}°C", anim.disp_rpm.round() as i32, st.motor_temp_c));
    c.draw_text(fonts, 736.0, 326.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("均速 {:.1} km/h", st.avg_speed_kmh));
    c.draw_text(fonts, 736.0, 366.0, 16.0, pal.text_muted, TextAlign::Left, false, &format!("胎压 {:.2} / {:.2}", st.front_bar, st.rear_bar));
}

fn render_minimal_pure(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    pal: &Palette,
) {
    let spd_val = anim.disp_speed.max(anim.boot_sweep * spec.ramp_max_speed as f32);
    c.draw_text(fonts, 512.0, 186.0, 142.0, pal.speed, TextAlign::Center, true, &format!("{:.0}", spd_val.round()));
    c.draw_text(fonts, 512.0, 344.0, 22.0, pal.text_muted, TextAlign::Center, false, "KM/H");

    // Slender bottom-center ribbons
    let soc_f = (anim.disp_soc / 100.0).clamp(0.0, 1.0);
    c.fill_round_rect(236.0, 412.0, 250.0, 10.0, 5.0, with_alpha(pal.text_muted, 50));
    c.fill_round_rect(236.0, 412.0, (250.0 * soc_f).max(6.0), 10.0, 5.0, pal.green);
    c.draw_text(fonts, 236.0, 430.0, 16.0, pal.text_primary, TextAlign::Left, true, &format!("SOC {:.0}% · {:.0} km", anim.disp_soc.round(), st.range_km));

    let p_f = (anim.disp_power.abs() / spec.power_max_w.max(500) as f32).clamp(0.0, 1.0);
    let pc = if anim.disp_power < 0.0 { pal.regen } else { pal.cyan };
    c.fill_round_rect(538.0, 412.0, 250.0, 10.0, 5.0, with_alpha(pal.text_muted, 50));
    c.fill_round_rect(538.0, 412.0, (250.0 * p_f).max(6.0), 10.0, 5.0, pc);
    c.draw_text(fonts, 788.0, 430.0, 16.0, pc, TextAlign::Right, true, &format!("{:+.1} kW · {} RPM", anim.disp_power / 1000.0, anim.disp_rpm.round() as i32));
}

#[inline]
fn hm_mid_y(cy: f32, px: f32) -> f32 {
    cy - px * 0.45
}

#[inline]
fn hm_smoothstep(t: f32) -> f32 {
    let x = t.clamp(0.0, 1.0);
    x * x * (3.0 - 2.0 * x)
}

fn hm_draw_outer_pillar(c: &mut Canvas, cx: f32, y: f32, w: f32, h: f32, rgb: [u8; 3]) {
    let r = w * 0.5;
    let x = cx - r;
    let cy = y + h * 0.5;
    c.draw_elliptical_glow(cx, cy, w * 4.2, h * 0.56, [0.0, y - 36.0, 1024.0, y + h + 36.0], rgb, 0.28);
    c.fill_round_rect(cx - w * 1.45, y - 5.0, w * 2.9, h + 10.0, w * 1.45, [rgb[0], rgb[1], rgb[2], 28]);
    c.fill_round_rect(cx - w * 0.90, y - 2.0, w * 1.8, h + 4.0, w * 0.90, [rgb[0], rgb[1], rgb[2], 92]);
    c.fill_round_rect(x, y, w, h, r, [rgb[0], rgb[1], rgb[2], 255]);
    let core_r = ((rgb[0] as f32 * 0.42) + 148.0).min(255.0) as u8;
    let core_g = ((rgb[1] as f32 * 0.42) + 148.0).min(255.0) as u8;
    let core_b = ((rgb[2] as f32 * 0.42) + 148.0).min(255.0) as u8;
    let inner_w = (w * 0.46).max(4.0);
    c.fill_round_rect(cx - inner_w * 0.5, y + 4.0, inner_w, h - 8.0, inner_w * 0.5, [core_r, core_g, core_b, 240]);
}

fn hm_draw_bottom_glow(c: &mut Canvas, stage_x: f32, _stage_top: f32, stage_w: f32, _stage_h: f32, mid_x: f32, bot_line_y: f32, rgb: [u8; 3], pulse: f32) {
    let x0 = (stage_x.floor() as i32).max(0);
    let x1 = ((stage_x + stage_w).ceil() as i32).min(c.width as i32);
    let y0 = 318i32;
    let y1 = c.height as i32;
    let glow_r = 273.0f32;
    let rx = glow_r * 1.68;
    let ry = glow_r * 0.72;
    let cy_g = bot_line_y + 12.0;
    let mesh_half = glow_r * 1.3;
    let inv_diag = 1.0f32 / (1.0f32 + 0.85f32 * 0.85f32).sqrt();
    let half_w = (stage_w * 0.5).max(1.0);

    for py_i in y0..y1 {
        let py = py_i as f32 + 0.5;
        let ny = (py - cy_g) / ry;
        let ny2 = ny * ny;
        let in_dock = py_i >= bot_line_y as i32;
        let dt = if in_dock { ((py - bot_line_y) / 91.0).clamp(0.0, 1.0) } else { 0.0 };
        let dock_fade = if in_dock { 0.72 * (1.0 - 0.58 * dt * dt) } else { 1.0 };
        let sheen = if in_dock { 0.055 * (1.0 - dt) * (1.0 - dt) } else { 0.0 };
        let is_rim = py_i == bot_line_y as i32;

        for px_i in x0..x1 {
            let px = px_i as f32 + 0.5;
            let mut ga = 0.0f32;
            let mut wa = 0.0f32;
            if ny2 < 1.0 {
                let nx = (px - mid_x) / rx;
                let r2 = nx * nx + ny2;
                if r2 < 1.0 {
                    let t = 1.0 - r2.sqrt();
                    let falloff = t * t * (1.2 - 0.2 * t);
                    ga = 0.76 * pulse * falloff * dock_fade;
                    let x_at_bot = px - (bot_line_y - py) * 0.85;
                    let m = (x_at_bot + 2048.0).rem_euclid(8.0);
                    let dline = m.min(8.0 - m) * inv_diag;
                    let m_cov = (1.0 - dline).max(0.0);
                    let dist_n = (px - mid_x).abs() / mesh_half;
                    if dist_n < 0.95 {
                        wa = 0.055 * (1.0 - dist_n * dist_n) * m_cov * (if in_dock { dock_fade * 0.65 } else { 1.0 });
                    }
                }
            }
            let rim = if is_rim {
                let edge_n = ((px - mid_x).abs() / half_w).clamp(0.0, 1.0);
                0.24 * (1.0 - edge_n * edge_n)
            } else {
                0.0
            };
            let white_a = wa + sheen + rim;
            let ta = (ga + white_a).clamp(0.0, 1.0);
            if ta > 0.002 {
                let r = ((rgb[0] as f32 * ga + 255.0 * white_a) / ta).clamp(0.0, 255.0) as u8;
                let g = ((rgb[1] as f32 * ga + 255.0 * white_a) / ta).clamp(0.0, 255.0) as u8;
                let b = ((rgb[2] as f32 * ga + 255.0 * white_a) / ta).clamp(0.0, 255.0) as u8;
                let a8 = (ta * 255.0).round().clamp(0.0, 255.0) as u8;
                c.blend_pixel(px_i, py_i, [r, g, b, a8]);
            }
        }
    }
}

fn hm_draw_dock_glass_sheen(c: &mut Canvas, stage_x: f32, stage_w: f32, mid_x: f32, bot_line_y: f32) {
    let x0 = (stage_x.floor() as i32).max(0);
    let x1 = ((stage_x + stage_w).ceil() as i32).min(c.width as i32);
    let y0 = bot_line_y as i32;
    let y1 = c.height as i32;
    let half_w = (stage_w * 0.5).max(1.0);
    for py_i in y0..y1 {
        let py = py_i as f32 + 0.5;
        let dt = ((py - bot_line_y) / 91.0).clamp(0.0, 1.0);
        let sheen = 0.055 * (1.0 - dt) * (1.0 - dt);
        let is_rim = py_i == y0;
        for px_i in x0..x1 {
            let px = px_i as f32 + 0.5;
            let rim = if is_rim {
                let edge_n = ((px - mid_x).abs() / half_w).clamp(0.0, 1.0);
                0.24 * (1.0 - edge_n * edge_n)
            } else {
                0.0
            };
            let ta = (sheen + rim).clamp(0.0, 1.0);
            if ta > 0.002 {
                c.blend_pixel(px_i, py_i, [255, 255, 255, (ta * 255.0).round() as u8]);
            }
        }
    }
}

fn hm_draw_golden_matrix(c: &mut Canvas, cx: f32, cy: f32, stage_w: f32, stage_h: f32, now_s: f32, alpha: f32) {
    let step = 24.0;
    let max_rx = (stage_w * 0.37).min(315.0);
    let max_ry = (stage_h * 0.56).min(238.0);
    let cols = (max_rx / step).floor() as i32;
    let rows = (max_ry / step).floor() as i32;
    for r in -rows..=rows {
        for col_i in -cols..=cols {
            let dx = col_i as f32 * step;
            let dy = r as f32 * step;
            let nx = dx / max_rx.max(1.0);
            let ny = dy / max_ry.max(1.0);
            let rad_sq = nx * nx + ny * ny;
            if rad_sq > 1.0 || rad_sq < 0.145 {
                continue;
            }
            let dist = rad_sq.sqrt();
            let wave = 0.55 + 0.45 * (dist * 7.2 - now_s * 9.0).sin();
            let edge_fade = hm_smoothstep(1.02 - dist);
            let center_clear = hm_smoothstep((dist - 0.36) / 0.24);
            let wing_damp = if ny.abs() < 0.28 && nx.abs() > 0.52 { 0.45 } else { 1.0 };
            let a = alpha * edge_fade * center_clear * wing_damp * (0.28 + 0.54 * wave);
            if a < 0.035 {
                continue;
            }
            let px = cx + dx;
            let py = cy + dy;
            let dot_r = 2.6 + 1.8 * wave;
            let tail_a = (a * 0.66 * 255.0).round().clamp(0.0, 255.0) as u8;
            let dot_a = ((a * 0.96).min(0.92) * 255.0).round().clamp(0.0, 255.0) as u8;
            c.draw_line_aa(px, py, px + nx * 6.4, py + ny * 6.4, dot_r * 1.4, [255, 156, 16, tail_a]);
            c.fill_circle(px, py, dot_r, [255, 224, 112, dot_a]);
        }
    }
}

fn hm_draw_battery_icon(c: &mut Canvas, cx: f32, cy: f32, col: [u8; 4]) {
    c.stroke_round_rect(cx - 10.0, cy - 6.0, 18.0, 12.0, 2.2, 1.5, col);
    c.fill_round_rect(cx + 8.5, cy - 2.6, 2.2, 5.2, 1.0, col);
    c.draw_line_aa(cx - 5.5, cy, cx - 2.0, cy, 1.4, col);
    c.draw_line_aa(cx + 1.5, cy, cx + 5.0, cy, 1.4, col);
    c.draw_line_aa(cx + 3.25, cy - 1.8, cx + 3.25, cy + 1.8, 1.4, col);
}

fn hm_draw_beam_icon(c: &mut Canvas, cx: f32, cy: f32, col: [u8; 4]) {
    c.draw_thick_arc(cx - 1.5, cy, 6.2, 1.6, -90.0, 180.0, col);
    c.draw_line_aa(cx - 1.5, cy - 6.2, cx - 1.5, cy + 6.2, 1.6, col);
    for dy in [-4.0f32, 0.0, 4.0] {
        c.draw_line_aa(cx - 8.5, cy + dy, cx - 3.8, cy + dy, 1.4, col);
    }
}

fn hm_draw_pos_lamp_icon(c: &mut Canvas, cx: f32, cy: f32, col: [u8; 4]) {
    c.fill_circle(cx, cy, 3.0, col);
    for dx in [-1.0f32, 1.0] {
        for dy in [-3.5f32, 0.0, 3.5] {
            c.draw_line_aa(cx + dx * 5.0, cy + dy * 0.7, cx + dx * 8.2, cy + dy * 1.1, 1.3, col);
        }
    }
}

fn hm_draw_bt_icon(c: &mut Canvas, cx: f32, cy: f32, col: [u8; 4]) {
    c.draw_line_aa(cx, cy - 7.5, cx, cy + 7.5, 1.6, col);
    c.draw_line_aa(cx, cy - 7.5, cx + 4.5, cy - 3.5, 1.5, col);
    c.draw_line_aa(cx + 4.5, cy - 3.5, cx - 4.0, cy + 3.5, 1.5, col);
    c.draw_line_aa(cx, cy + 7.5, cx + 4.5, cy + 3.5, 1.5, col);
    c.draw_line_aa(cx + 4.5, cy + 3.5, cx - 4.0, cy - 3.5, 1.5, col);
}

fn hm_draw_signal_bars(c: &mut Canvas, x: f32, base_y: f32, lit_bars: usize) {
    for i in 0..4 {
        let bh = 4.0 + i as f32 * 3.0;
        let bx = x + i as f32 * 4.2;
        let col = if i < lit_bars { [248, 250, 252, 235] } else { [255, 255, 255, 65] };
        c.fill_round_rect(bx, base_y - bh, 2.6, bh, 1.0, col);
    }
}

fn hm_draw_dock_icon(c: &mut Canvas, kind: usize, cx: f32, cy: f32, col: [u8; 4]) {
    match kind {
        0 => {
            c.stroke_round_rect(cx - 8.5, cy - 6.5, 17.0, 12.0, 3.0, 1.7, col);
            c.draw_line_aa(cx - 4.0, cy - 1.5, cx + 4.0, cy - 1.5, 1.5, col);
            c.draw_line_aa(cx - 4.0, cy + 2.0, cx + 1.5, cy + 2.0, 1.5, col);
        }
        1 => {
            c.fill_triangle(cx + 7.5, cy - 7.5, cx - 7.5, cy - 1.5, cx - 1.5, cy + 1.0, col);
            c.fill_triangle(cx + 7.5, cy - 7.5, cx - 1.5, cy + 1.0, cx + 1.0, cy + 7.5, col);
        }
        2 => {
            c.draw_thick_arc(cx, cy + 1.5, 8.2, 1.9, 145.0, 250.0, col);
            c.draw_line_aa(cx, cy + 1.5, cx + 4.5, cy - 3.8, 1.9, col);
            c.fill_circle(cx, cy + 1.5, 1.8, col);
        }
        3 => {
            c.fill_circle(cx - 3.5, cy + 4.5, 2.5, col);
            c.fill_circle(cx + 4.0, cy + 3.0, 2.5, col);
            c.draw_line_aa(cx - 1.5, cy + 4.5, cx - 1.5, cy - 5.5, 1.7, col);
            c.draw_line_aa(cx + 6.0, cy + 3.0, cx + 6.0, cy - 7.0, 1.7, col);
            c.draw_line_aa(cx - 1.5, cy - 5.5, cx + 6.0, cy - 7.0, 2.2, col);
        }
        _ => {
            for row in 0..3 {
                let ly = cy - 5.5 + row as f32 * 5.5;
                let kx = cx + if row == 1 { 3.5 } else { -3.5 };
                c.draw_line_aa(cx - 7.5, ly, cx + 7.5, ly, 1.6, col);
                c.fill_circle(kx, ly, 2.2, col);
            }
        }
    }
}

fn hm_draw_stacked_tag(c: &mut Canvas, fonts: &mut FontBank, x: f32, cy: f32, l1: &str, l2: &str, col: [u8; 4]) -> f32 {
    c.draw_text(fonts, x + 13.0, hm_mid_y(cy - 6.0, 10.5), 10.5, col, TextAlign::Center, true, l1);
    c.draw_text(fonts, x + 13.0, hm_mid_y(cy + 6.0, 10.5), 10.5, col, TextAlign::Center, true, l2);
    26.0
}

fn hm_draw_tire_readout(c: &mut Canvas, fonts: &mut FontBank, anchor_x: f32, mid_y: f32, pos_lbl: &str, valid: bool, bar: f32, temp_c: i32, align_right: bool) {
    let bar_str = if valid { format!("{bar:.1}") } else { "--".into() };
    let temp_str = if valid { format!("{temp_c}") } else { "--".into() };
    let is_warn = valid && (bar < 1.8 || bar > 3.2 || temp_c >= 75);
    let tag_s = 20.0;
    let w1 = fonts.measure_width(&bar_str, 18.0, true);
    let w2 = fonts.measure_width("bar", 12.0, false);
    let w3 = fonts.measure_width(&temp_str, 17.5, true);
    let w4 = fonts.measure_width("°C", 12.0, false);
    let total_w = tag_s + 6.0 + w1 + 3.0 + w2 + 9.0 + w3 + 2.0 + w4;
    let mut cur_x = if align_right { anchor_x - total_w } else { anchor_x };

    if is_warn {
        c.fill_round_rect(cur_x - 7.0, mid_y - 15.0, total_w + 14.0, 30.0, 8.0, [255, 59, 48, 56]);
        c.stroke_round_rect(cur_x - 7.0, mid_y - 15.0, total_w + 14.0, 30.0, 8.0, 1.2, [255, 69, 58, 184]);
    }
    let tag_bg = if is_warn { [229, 37, 42, 255] } else { [255, 255, 255, 36] };
    c.fill_round_rect(cur_x, mid_y - tag_s * 0.5, tag_s, tag_s, 4.5, tag_bg);
    c.draw_text(fonts, cur_x + tag_s * 0.5, hm_mid_y(mid_y, 12.0), 12.0, [255, 255, 255, 240], TextAlign::Center, true, pos_lbl);
    cur_x += tag_s + 6.0;

    let num_col = if is_warn { [255, 138, 128, 255] } else { [255, 255, 255, 255] };
    let unit_col = [208, 222, 236, 220];
    c.draw_text(fonts, cur_x, hm_mid_y(mid_y, 18.0), 18.0, num_col, TextAlign::Left, true, &bar_str);
    cur_x += w1 + 3.0;
    c.draw_text(fonts, cur_x, hm_mid_y(mid_y + 2.0, 12.0), 12.0, unit_col, TextAlign::Left, false, "bar");
    cur_x += w2 + 9.0;
    c.draw_text(fonts, cur_x, hm_mid_y(mid_y, 17.5), 17.5, num_col, TextAlign::Left, true, &temp_str);
    cur_x += w3 + 2.0;
    c.draw_text(fonts, cur_x, hm_mid_y(mid_y + 1.5, 12.0), 12.0, unit_col, TextAlign::Left, false, "°C");
}

fn render_hypermi(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    _pal: &Palette,
) {
    let stage_x = 60.0f32;
    let stage_w = 904.0f32;
    let mid_x = 512.0f32;
    let top_bar_y = 14.0f32;
    let top_bar_h = 64.0f32;
    let top_mid_y = top_bar_y + top_bar_h * 0.43;
    let stage_top = top_bar_y + top_bar_h + 4.0;
    let bot_line_y = 509.0f32;
    let stage_h = bot_line_y - stage_top;
    let mid_y = stage_top + stage_h * 0.475;

    let is_low_soc = st.soc_valid && st.soc_pct <= 20;
    let is_regen = anim.disp_power < -15.0;
    let is_park = st.gear == 0 && anim.disp_speed < 0.5;
    let low_pulse = if is_low_soc {
        0.46 + 0.54 * (0.5 + 0.5 * (anim.hypermi_time_s * 7.5).sin())
    } else {
        1.0
    };

    let glow_rgb = if st.lamp_fault || is_low_soc {
        [226, 28, 36]
    } else if st.driving_mode == 1 {
        [218, 24, 34]
    } else if st.driving_mode == 0 {
        [22, 184, 88]
    } else {
        [24, 108, 232]
    };

    if st.dash_info_page == 0 {
        hm_draw_bottom_glow(c, stage_x, stage_top, stage_w, stage_h, mid_x, bot_line_y, glow_rgb, low_pulse);
        if anim.hypermi_nitro_mix > 0.03 {
            hm_draw_golden_matrix(c, mid_x, mid_y, stage_w, stage_h, anim.hypermi_time_s, anim.hypermi_nitro_mix);
        }
    } else {
        hm_draw_dock_glass_sheen(c, stage_x, stage_w, mid_x, bot_line_y);
    }

    // Top Status Bar
    let mut cur_x = stage_x + 4.0;
    let bat_start_x = cur_x;
    let bat_col = if is_low_soc { [255, 69, 58, 255] } else { [248, 250, 252, 255] };
    hm_draw_battery_icon(c, cur_x + 10.0, top_mid_y, bat_col);
    cur_x += 27.0;

    let soc_str = if st.soc_valid { format!("{:.0}%", anim.disp_soc.round()) } else { "--%".into() };
    let soc_col = if is_low_soc { [255, 69, 58, 255] } else { [255, 255, 255, 255] };
    c.draw_text(fonts, cur_x, hm_mid_y(top_mid_y, 21.5), 21.5, soc_col, TextAlign::Left, true, &soc_str);
    cur_x += fonts.measure_width(&soc_str, 21.5, true) + 9.0;

    let rng_str = if st.range_valid { format!("{:.0}km", st.range_km) } else { "--km".into() };
    let rng_col = if is_low_soc { [255, 107, 107, 255] } else { [218, 232, 248, 235] };
    c.draw_text(fonts, cur_x, hm_mid_y(top_mid_y + 0.5, 19.0), 19.0, rng_col, TextAlign::Left, true, &rng_str);
    cur_x += fonts.measure_width(&rng_str, 19.0, true);

    let soc_bar_w = (cur_x - bat_start_x).max(96.0);
    let soc_bar_y = top_mid_y + 15.0;
    c.fill_round_rect(bat_start_x, soc_bar_y, soc_bar_w, 5.8, 2.9, [255, 255, 255, 56]);
    let soc_ratio = (anim.disp_soc / 100.0).clamp(0.0, 1.0);
    if st.soc_valid && soc_ratio > 0.01 {
        let fill_col = if is_low_soc { [255, 69, 58, (low_pulse * 255.0) as u8] } else { [60, 230, 105, 255] };
        c.fill_round_rect(bat_start_x, soc_bar_y, (soc_bar_w * soc_ratio).max(5.8), 5.8, 2.9, fill_col);
    }

    cur_x = bat_start_x + soc_bar_w + 15.0;
    let lamp_col = if st.live_cfcp { [60, 230, 105, 255] } else { [255, 255, 255, 76] };
    if !is_park {
        hm_draw_beam_icon(c, cur_x + 9.0, top_mid_y + 1.0, lamp_col);
        cur_x += 24.0;
    }
    hm_draw_pos_lamp_icon(c, cur_x + 11.0, top_mid_y + 1.0, lamp_col);
    cur_x += 28.0;

    let tcs_off = is_park || st.lamp_fault;
    cur_x += hm_draw_stacked_tag(c, fonts, cur_x, top_mid_y + 1.0, "TCS", if tcs_off { "OFF" } else { "ON" }, if tcs_off { [255, 69, 58, 255] } else { [248, 250, 252, 255] }) + 6.0;
    let _ = hm_draw_stacked_tag(c, fonts, cur_x, top_mid_y + 1.0, "ABS", "ON", [248, 250, 252, 255]);

    // Turn signals flanking center status
    if st.lamp_turn_left {
        let on = anim.turn_phase < 0.55;
        let tc = if on { [60, 230, 105, 255] } else { [60, 230, 105, 65] };
        c.fill_triangle(378.0, top_mid_y, 392.0, top_mid_y - 8.0, 392.0, top_mid_y + 8.0, tc);
    }
    if st.lamp_turn_right {
        let on = anim.turn_phase < 0.55;
        let tc = if on { [60, 230, 105, 255] } else { [60, 230, 105, 65] };
        c.fill_triangle(646.0, top_mid_y, 632.0, top_mid_y - 8.0, 632.0, top_mid_y + 8.0, tc);
    }

    if !is_park {
        let (ctag, ccol) = if st.lamp_fault {
            ("FAULT", [255, 69, 58, 255])
        } else if st.lamp_cruise {
            ("CRUISE", [56, 189, 248, 255])
        } else if !st.live_cfcp {
            ("GPS", [71, 166, 255, 255])
        } else {
            ("READY", [60, 230, 105, 255])
        };
        c.draw_text(fonts, mid_x, hm_mid_y(top_mid_y + 1.0, 21.0), 21.0, ccol, TextAlign::Center, true, ctag);
    }

    let mut right_x = stage_x + stage_w - 4.0;
    let clk_str = if st.rtc_valid { format!("{:02}:{:02}", st.clock_hour, st.clock_min) } else { "--:--".into() };
    c.draw_text(fonts, right_x, hm_mid_y(top_mid_y + 1.0, 21.5), 21.5, [255, 255, 255, 255], TextAlign::Right, true, &clk_str);
    right_x -= fonts.measure_width(&clk_str, 21.5, true) + 14.0;

    let temp_str = format!("{:.0}°", st.batt_temp_c);
    c.draw_text(fonts, right_x, hm_mid_y(top_mid_y + 1.0, 20.0), 20.0, [248, 250, 252, 255], TextAlign::Right, true, &temp_str);
    right_x -= fonts.measure_width(&temp_str, 20.0, true) + 14.0;

    hm_draw_signal_bars(c, right_x - 16.0, top_mid_y + 8.0, if st.live_cfcp { 4 } else { 2 });
    right_x -= 28.0;
    hm_draw_bt_icon(c, right_x - 6.0, top_mid_y + 1.0, if st.lamp_ble_key { [56, 152, 255, 255] } else { [255, 255, 255, 80] });

    if st.dash_info_page == 1 {
        // Page 1: Performance Power Telemetry Curve
        let side_w = 166.0f32;
        let side_x = stage_x + 6.0;
        let top_y = stage_top + 12.0;
        c.draw_text(fonts, side_x + 8.0, hm_mid_y(top_y + 12.0, 21.0), 21.0, [255, 255, 255, 255], TextAlign::Left, true, "性能与行程");
        let tabs = ["赛道工具", "实时功率", "行程能耗", "本次行程"];
        for (i, &lbl) in tabs.iter().enumerate() {
            let ty = top_y + 58.0 + i as f32 * 48.0;
            if i == 1 {
                c.fill_round_rect(side_x, ty - 18.0, side_w - 12.0, 36.0, 8.0, [44, 58, 78, 218]);
            }
            c.draw_text(fonts, side_x + 12.0, hm_mid_y(ty, 16.5), 16.5, if i == 1 { [255, 255, 255, 255] } else { [203, 214, 228, 210] }, TextAlign::Left, i == 1, lbl);
        }
        let spd_box_y = top_y + 250.0;
        let spd_box_h = (stage_top + stage_h - 12.0 - spd_box_y).max(82.0);
        c.fill_round_rect(side_x, spd_box_y, side_w - 12.0, spd_box_h, 10.0, [18, 24, 34, 232]);
        c.stroke_round_rect(side_x, spd_box_y, side_w - 12.0, spd_box_h, 10.0, 1.0, [255, 255, 255, 32]);
        let spd_cx = side_x + (side_w - 12.0) * 0.5;
        c.draw_text_wide(fonts, spd_cx, hm_mid_y(spd_box_y + spd_box_h * 0.42, 46.0), 46.0, 1.10, [255, 255, 255, 255], TextAlign::Center, true, &format!("{:.0}", anim.disp_speed.round()));
        c.draw_text(fonts, spd_cx, hm_mid_y(spd_box_y + spd_box_h * 0.78, 13.0), 13.0, [196, 214, 235, 210], TextAlign::Center, false, "km/h");

        let main_x = side_x + side_w + 16.0;
        let main_w = stage_x + stage_w - 6.0 - main_x;
        let tile_gap = 12.0;
        let tile_w = (main_w - tile_gap * 2.0) / 3.0;
        let tile_h = 84.0;
        let cur_p = anim.disp_power.round() as i32;
        let peak_out = st.peak_power_w.max(cur_p.max(0));
        let peak_reg = st.min_regen_w.min(cur_p.min(0));
        let tiles = [
            ("当前功率", format!("{cur_p}"), if cur_p < -15 { [52, 238, 142, 255] } else { [255, 255, 255, 255] }),
            ("峰值输出", format!("{peak_out}"), [255, 184, 77, 255]),
            ("峰值回收", format!("{peak_reg}"), [52, 238, 142, 255]),
        ];
        for (i, (lbl, val, col)) in tiles.iter().enumerate() {
            let tx = main_x + i as f32 * (tile_w + tile_gap);
            c.fill_round_rect(tx, top_y, tile_w, tile_h, 10.0, [18, 24, 34, 235]);
            c.stroke_round_rect(tx, top_y, tile_w, tile_h, 10.0, 1.0, [255, 255, 255, 32]);
            c.draw_text(fonts, tx + 14.0, hm_mid_y(top_y + 20.0, 14.5), 14.5, [214, 224, 236, 224], TextAlign::Left, true, lbl);
            let uw = fonts.measure_width("W", 15.0, true);
            c.draw_text(fonts, tx + tile_w - 14.0, hm_mid_y(top_y + 56.0, 15.0), 15.0, [222, 232, 244, 225], TextAlign::Right, true, "W");
            c.draw_text_wide(fonts, tx + tile_w - 14.0 - uw - 5.0, hm_mid_y(top_y + 54.0, 26.5), 26.5, 1.10, *col, TextAlign::Right, true, val);
            if *col != [255, 255, 255, 255] {
                c.fill_round_rect(tx + 14.0, top_y + tile_h - 4.0, 32.0, 2.5, 1.2, *col);
            }
        }

        let chart_y = top_y + tile_h + 14.0;
        let chart_h = (stage_top + stage_h - 12.0 - chart_y).max(90.0);
        c.fill_round_rect(main_x, chart_y, main_w, chart_h, 12.0, [15, 20, 29, 240]);
        c.stroke_round_rect(main_x, chart_y, main_w, chart_h, 12.0, 1.0, [255, 255, 255, 32]);
        c.draw_text(fonts, main_x + 16.0, hm_mid_y(chart_y + 22.0, 16.0), 16.0, [248, 250, 252, 255], TextAlign::Left, true, "实时功率曲线");

        let plot_x = main_x + 18.0;
        let plot_right = main_x + main_w - 64.0;
        let plot_w = (plot_right - plot_x).max(60.0);
        let plot_top = chart_y + 46.0;
        let plot_bot = chart_y + chart_h - 18.0;
        let zero_y = plot_top + (plot_bot - plot_top) * 0.66;
        c.draw_line_aa(plot_x, plot_top, plot_right, plot_top, 1.0, [255, 255, 255, 22]);
        c.draw_line_aa(plot_x, (plot_top + zero_y) * 0.5, plot_right, (plot_top + zero_y) * 0.5, 1.0, [255, 255, 255, 22]);
        c.draw_line_aa(plot_x, zero_y, plot_right, zero_y, 1.2, [255, 255, 255, 72]);

        for (lbl, ly, lcol) in [
            ("+100%", plot_top + 4.0, [203, 214, 228, 215]),
            ("+50%", (plot_top + zero_y) * 0.5, [203, 214, 228, 215]),
            ("0 W", zero_y, [203, 214, 228, 215]),
            ("-REG", plot_bot - 2.0, [52, 238, 142, 224]),
        ] {
            c.draw_text(fonts, main_x + main_w - 12.0, hm_mid_y(ly, 12.5), 12.5, lcol, TextAlign::Right, true, lbl);
        }

        if anim.power_history.len() >= 2 {
            let n = anim.power_history.len();
            let val_to_y = |v: f32| -> f32 {
                if v >= 0.0 {
                    zero_y - (v / 6500.0).clamp(0.0, 1.0) * (zero_y - plot_top)
                } else {
                    zero_y + (v.abs() / 2000.0).clamp(0.0, 1.0) * (plot_bot - zero_y)
                }
            };
            for i in 1..n {
                let x0 = plot_x + (plot_w * (i - 1) as f32) / (n - 1) as f32;
                let x1 = plot_x + (plot_w * i as f32) / (n - 1) as f32;
                let v0 = anim.power_history[i - 1];
                let v1 = anim.power_history[i];
                let y0 = val_to_y(v0);
                let y1 = val_to_y(v1);
                let fill_c = if v0 < -10.0 || v1 < -10.0 { [52, 238, 142, 56] } else { [56, 152, 255, 62] };
                c.fill_triangle(x0, zero_y, x0, y0, x1, y1, fill_c);
                c.fill_triangle(x0, zero_y, x1, y1, x1, zero_y, fill_c);
                let seg_col = if v0 < -10.0 || v1 < -10.0 { [52, 238, 142, 255] } else { [56, 152, 255, 255] };
                c.draw_line_aa(x0, y0, x1, y1, 2.8, seg_col);
            }
        }
    } else {
        // Page 0: SU7 Driving HUD Stage
        let eff_speed = anim.disp_speed.max(anim.boot_sweep * spec.ramp_max_speed as f32);
        if is_park {
            c.draw_text_wide(fonts, mid_x, hm_mid_y(mid_y + 2.0, 132.0), 132.0, 1.12, [255, 255, 255, 255], TextAlign::Center, true, "P");
        } else {
            let spd_str = format!("{:.0}", eff_speed.round());
            c.draw_text_wide(fonts, mid_x, hm_mid_y(mid_y - 10.0, 138.0), 138.0, 1.12, [255, 255, 255, 255], TextAlign::Center, true, &spd_str);
            c.draw_text(fonts, mid_x, hm_mid_y(mid_y + 76.0, 20.0), 20.0, [235, 242, 250, 235], TextAlign::Center, true, "km/h");
        }

        // Symmetrical curved scrolling speed brackets (hidden in ECO mode 0)
        if spec.show_speed_ramp && st.driving_mode != 0 {
            let ptr_col = if st.lamp_fault {
                [255, 69, 58, 255]
            } else if st.driving_mode == 1 || is_park {
                [255, 59, 48, 255]
            } else {
                [255, 255, 255, 255]
            };
            let vertex_off = 172.0f32;
            let arc_r = 320.0f32;
            let half_angle = 23.5f32;
            c.draw_thick_arc(mid_x + (arc_r - vertex_off), mid_y, arc_r, 2.8, 180.0 - half_angle, half_angle * 2.0, [248, 250, 252, 240]);
            c.draw_thick_arc(mid_x - (arc_r - vertex_off), mid_y, arc_r, 2.8, -half_angle, half_angle * 2.0, [248, 250, 252, 240]);

            let px_per_kmh = 7.8f32;
            let max_half_span = 104.0f32;
            let num_max_span = 86.0f32;
            let base_kmh = eff_speed.floor() as i32;
            for k in (base_kmh - 14)..=(base_kmh + 14) {
                let dy = (eff_speed - k as f32) * px_per_kmh;
                if dy.abs() > max_half_span {
                    continue;
                }
                let ty = mid_y + dy;
                let norm = dy.abs() / max_half_span;
                let fade = (1.0 - norm.powf(2.3)).clamp(0.24, 1.0);
                let is_major = k.rem_euclid(10) == 0;
                let is_five = !is_major && k.rem_euclid(5) == 0;
                let outer_off = if is_major { 128.0 } else if is_five { 124.0 } else { 121.0 };
                let lw = if is_major { 2.4 } else if is_five { 1.75 } else { 1.45 };
                let a = (fade * if is_major { 0.98 } else if is_five { 0.86 } else { 0.72 } * 255.0) as u8;
                let col = [241, 245, 249, a];
                c.draw_line_aa(mid_x - outer_off, ty, mid_x - 112.0, ty, lw, col);
                c.draw_line_aa(mid_x + 112.0, ty, mid_x + outer_off, ty, lw, col);
                if is_major && k >= 0 && dy.abs() <= num_max_span {
                    let nn = dy.abs() / num_max_span;
                    let nf = (1.0 - nn.powf(2.5)).clamp(0.30, 1.0);
                    let na = (nf * 0.96 * 255.0) as u8;
                    let kstr = format!("{k}");
                    c.draw_text(fonts, mid_x - 145.0, hm_mid_y(ty, 15.5), 15.5, [255, 255, 255, na], TextAlign::Center, true, &kstr);
                    c.draw_text(fonts, mid_x + 145.0, hm_mid_y(ty, 15.5), 15.5, [255, 255, 255, na], TextAlign::Center, true, &kstr);
                }
            }
            let ptr_outer = vertex_off - 1.0;
            let ptr_inner = 108.0;
            c.draw_line_aa(mid_x - ptr_outer, mid_y, mid_x - ptr_inner, mid_y, 3.6, ptr_col);
            c.draw_line_aa(mid_x + ptr_inner, mid_y, mid_x + ptr_outer, mid_y, 3.6, ptr_col);
            c.fill_triangle(mid_x - ptr_inner + 5.5, mid_y, mid_x - ptr_inner, mid_y - 3.8, mid_x - ptr_inner, mid_y + 3.8, ptr_col);
            c.fill_triangle(mid_x + ptr_inner - 5.5, mid_y, mid_x + ptr_inner, mid_y - 3.8, mid_x + ptr_inner, mid_y + 3.8, ptr_col);
        }

        // Left Frameless Trip Wing
        let left_x = 112.0f32;
        let wing_w = 204.0f32;
        let top_y = mid_y - 29.0;
        let bot_y = mid_y + 29.0;
        let trip_str = format!("{:.1}", st.trip_km);
        let tw = c.draw_text_wide(fonts, left_x, hm_mid_y(top_y, 31.0), 31.0, 1.12, [255, 255, 255, 255], TextAlign::Left, true, &trip_str);
        c.draw_text(fonts, left_x + tw + 6.0, hm_mid_y(top_y + 3.0, 16.5), 16.5, [222, 232, 244, 230], TextAlign::Left, true, "km");

        c.fill_round_rect(left_x, mid_y - 3.5, wing_w, 7.0, 3.5, [60, 70, 88, 255]);
        c.stroke_round_rect(left_x, mid_y - 3.5, wing_w, 7.0, 3.5, 1.0, [255, 255, 255, 30]);
        if st.soc_valid && soc_ratio > 0.01 {
            let fcol = if is_low_soc { [255, 69, 58, (low_pulse * 255.0) as u8] } else { [255, 255, 255, 255] };
            c.fill_round_rect(left_x, mid_y - 3.5, (wing_w * soc_ratio).max(7.0), 7.0, 3.5, fcol);
        }

        let mut lx = left_x;
        let hrs_s = format!("{}", st.trip1_drive_h);
        let mins_s = format!("{}", st.trip1_drive_m);
        lx += c.draw_text_wide(fonts, lx, hm_mid_y(bot_y, 27.0), 27.0, 1.12, [255, 255, 255, 255], TextAlign::Left, true, &hrs_s) + 5.0;
        c.draw_text(fonts, lx, hm_mid_y(bot_y + 2.5, 16.5), 16.5, [222, 232, 244, 224], TextAlign::Left, true, "h");
        lx += fonts.measure_width("h", 16.5, true) + 8.0;
        lx += c.draw_text_wide(fonts, lx, hm_mid_y(bot_y, 27.0), 27.0, 1.12, [255, 255, 255, 255], TextAlign::Left, true, &mins_s) + 5.0;
        c.draw_text(fonts, lx, hm_mid_y(bot_y + 2.5, 16.5), 16.5, [222, 232, 244, 224], TextAlign::Left, true, "min");
        if spec.show_voltage {
            c.draw_text(fonts, left_x, hm_mid_y(mid_y + 60.0, 15.5), 15.5, if is_low_soc { [255, 107, 107, 255] } else { [196, 214, 235, 220] }, TextAlign::Left, true, &format!("{:.1} V", st.batt_voltage_v));
        }

        // Right Frameless Power Wing
        let gear_cx = mid_x + 210.0;
        let gear_r = 20.5;
        let bar_x = gear_cx + gear_r + 16.0;
        let bar_w = 194.0f32;
        let bar_right = bar_x + bar_w;
        if is_park {
            c.draw_text(fonts, bar_right, hm_mid_y(top_y, 18.0), 18.0, [235, 242, 250, 235], TextAlign::Right, true, "行程能耗");
            c.fill_round_rect(bar_x, mid_y - 3.5, bar_w, 7.0, 3.5, [60, 70, 88, 255]);
            let uw = fonts.measure_width("Wh/km", 17.0, true);
            c.draw_text(fonts, bar_right, hm_mid_y(bot_y + 3.0, 17.0), 17.0, [222, 232, 244, 230], TextAlign::Right, true, "Wh/km");
            c.draw_text_wide(fonts, bar_right - uw - 6.0, hm_mid_y(bot_y, 31.0), 31.0, 1.12, [255, 255, 255, 255], TextAlign::Right, true, "0");
        } else {
            let gear_letter = if st.lamp_fault { "!" } else if st.lamp_cruise { "C" } else { gear_str(st.gear) };
            let ring_col = if st.lamp_fault {
                [255, 69, 58, 255]
            } else if st.lamp_cruise {
                [56, 189, 248, 255]
            } else if is_regen {
                [52, 238, 142, 255]
            } else {
                [248, 250, 252, 255]
            };
            c.fill_circle(gear_cx, mid_y, gear_r, [255, 255, 255, 16]);
            c.stroke_circle(gear_cx, mid_y, gear_r, 2.5, ring_col);
            c.draw_text(fonts, gear_cx, hm_mid_y(mid_y + 0.5, 21.0), 21.0, ring_col, TextAlign::Center, true, gear_letter);

            let cur_p = anim.disp_power;
            let high_thresh = (spec.power_max_w as f32 * 0.50).max(3200.0);
            let is_high = cur_p >= high_thresh;
            let p_title = if is_regen { "动能回收" } else if is_high { "高能输出" } else { "瞬时功率" };
            let t_col = if is_regen { [52, 238, 142, 255] } else if is_high { [255, 184, 77, 255] } else { [235, 242, 250, 235] };
            c.draw_text(fonts, bar_right, hm_mid_y(top_y, 18.0), 18.0, t_col, TextAlign::Right, true, p_title);

            // 66% Zero-Point Bidirectional Stepless Horizontal Power Bar
            c.fill_round_rect(bar_x, mid_y - 3.5, bar_w, 7.0, 3.5, [60, 70, 88, 255]);
            c.stroke_round_rect(bar_x, mid_y - 3.5, bar_w, 7.0, 3.5, 1.0, [255, 255, 255, 36]);
            let zero_x = bar_x + bar_w * 0.66;
            let dot_r = 3.8;
            c.fill_circle(zero_x, mid_y, dot_r + 1.5, [10, 14, 21, 255]);
            c.fill_circle(zero_x, mid_y, dot_r, [255, 255, 255, 255]);
            let gap = dot_r + 3.2;
            let active_h = 7.8;
            let active_r = active_h * 0.5;
            let sweep_boost = anim.boot_sweep * spec.power_max_w as f32;
            let eff_p = if cur_p.abs() < 12.0 && sweep_boost > 20.0 { sweep_boost } else { cur_p };
            if eff_p > 12.0 {
                let max_left = (zero_x - gap - bar_x).max(4.0);
                let ratio = (eff_p / spec.power_max_w.max(500) as f32).powf(0.86).clamp(0.05, 1.0);
                let fw = (max_left * ratio).max(active_h);
                let fcol = if eff_p >= high_thresh { [255, 184, 77, 255] } else { [255, 255, 255, 255] };
                c.fill_round_rect(zero_x - gap - fw, mid_y - active_r, fw, active_h, active_r, fcol);
            } else if eff_p < -12.0 {
                let max_right = (bar_x + bar_w - (zero_x + gap)).max(4.0);
                let ratio = (eff_p.abs() / spec.power_min_w.abs().max(200) as f32).powf(0.82).clamp(0.08, 1.0);
                let fw = (max_right * ratio).max(active_h);
                c.fill_round_rect(zero_x + gap - 2.0, mid_y - active_r - 2.0, fw + 4.0, active_h + 4.0, active_r + 2.0, [52, 238, 142, 70]);
                c.fill_round_rect(zero_x + gap, mid_y - active_r, fw, active_h, active_r, [52, 238, 142, 255]);
            }

            let p_str = format!("{}", cur_p.round() as i32);
            let v_col = if is_regen { [52, 238, 142, 255] } else if is_high { [255, 224, 153, 255] } else { [255, 255, 255, 255] };
            let u_col = if is_regen { [52, 238, 142, 225] } else { [222, 232, 244, 230] };
            let uw = fonts.measure_width("W", 17.0, true);
            c.draw_text(fonts, bar_right, hm_mid_y(bot_y + 3.0, 17.0), 17.0, u_col, TextAlign::Right, true, "W");
            c.draw_text_wide(fonts, bar_right - uw - 6.0, hm_mid_y(bot_y, 31.0), 31.0, 1.12, v_col, TextAlign::Right, true, &p_str);

            let peak_w = st.peak_power_w.max(cur_p.round() as i32);
            if peak_w > 100 {
                c.draw_text(fonts, bar_right, hm_mid_y(mid_y + 60.0, 15.0), 15.0, [196, 214, 235, 214], TextAlign::Right, true, &format!("峰值 {peak_w} W"));
            }
        }
    }

    // Transparent Frosted-Glass Bottom Dock Bar
    let bot_mid_y = bot_line_y + (600.0 - bot_line_y) * 0.50;

    let mut left_cur = stage_x + 4.0;
    let odo_s = format!("{:.1}", st.odo_km);
    c.draw_text(fonts, left_cur, hm_mid_y(bot_mid_y, 20.5), 20.5, [255, 255, 255, 255], TextAlign::Left, true, &odo_s);
    left_cur += fonts.measure_width(&odo_s, 20.5, true) + 3.5;
    c.draw_text(fonts, left_cur, hm_mid_y(bot_mid_y + 2.0, 13.5), 13.5, [210, 222, 236, 220], TextAlign::Left, true, "km");
    left_cur += fonts.measure_width("km", 13.5, true) + 20.0;
    if spec.show_tpms {
        hm_draw_tire_readout(c, fonts, left_cur, bot_mid_y, "前", st.front_tpms_valid, st.front_bar, st.front_temp_c, false);
    }

    let (mode_txt, mode_col, mode_bg, mode_bd) = if st.lamp_fault {
        ("故障", [255, 69, 58, 255], [255, 69, 58, 62], [255, 69, 58, 166])
    } else if st.lamp_cruise {
        ("巡航", [56, 189, 248, 255], [56, 189, 248, 46], [56, 189, 248, 122])
    } else if st.driving_mode == 0 {
        ("经济", [52, 238, 142, 255], [52, 238, 142, 42], [52, 238, 142, 118])
    } else if st.driving_mode == 2 || st.driving_mode == 3 {
        ("舒适", [71, 166, 255, 255], [71, 166, 255, 46], [71, 166, 255, 122])
    } else {
        ("运动", [255, 77, 79, 255], [255, 77, 79, 42], [255, 77, 79, 115])
    };
    let mode_tw = fonts.measure_width(mode_txt, 19.5, true);
    let mode_pw = mode_tw + 18.0;
    let mode_ph = 30.0;
    let mode_px = stage_x + stage_w - 4.0 - mode_pw;
    c.fill_round_rect(mode_px, bot_mid_y - mode_ph * 0.5, mode_pw, mode_ph, mode_ph * 0.5, mode_bg);
    c.stroke_round_rect(mode_px, bot_mid_y - mode_ph * 0.5, mode_pw, mode_ph, mode_ph * 0.5, 1.0, mode_bd);
    c.draw_text(fonts, mode_px + mode_pw * 0.5, hm_mid_y(bot_mid_y, 19.5), 19.5, mode_col, TextAlign::Center, true, mode_txt);

    if spec.show_tpms {
        hm_draw_tire_readout(c, fonts, mode_px - 18.0, bot_mid_y, "后", st.rear_tpms_valid, st.rear_bar, st.rear_temp_c, true);
    }

    let active_dock = if st.dash_info_page == 1 { 4 } else if st.dash_info_page == 2 { 0 } else { 2 };
    for i in 0..5 {
        let icx = mid_x + (i as f32 - 2.0) * 39.0;
        let is_act = i == active_dock;
        if is_act {
            c.fill_round_rect(icx - 15.5, bot_mid_y - 16.5, 31.0, 31.0, 7.5, [255, 255, 255, 56]);
            c.stroke_round_rect(icx - 15.5, bot_mid_y - 16.5, 31.0, 31.0, 7.5, 1.2, [255, 255, 255, 148]);
            c.fill_round_rect(icx - 6.0, bot_mid_y + 18.0, 12.0, 3.0, 1.5, [255, 255, 255, 255]);
        }
        hm_draw_dock_icon(c, i, icx, bot_mid_y - 1.0, if is_act { [255, 255, 255, 255] } else { [216, 226, 238, 190] });
    }

    // Outer Symmetric Ambient Light Pillars (drawn on top of stage)
    if spec.show_power_arc {
        let p_rgb = [
            anim.hypermi_pillar_rgb[0].round().clamp(0.0, 255.0) as u8,
            anim.hypermi_pillar_rgb[1].round().clamp(0.0, 255.0) as u8,
            anim.hypermi_pillar_rgb[2].round().clamp(0.0, 255.0) as u8,
        ];
        hm_draw_outer_pillar(c, 33.0, 81.0, 14.0, 435.0, p_rgb);
        hm_draw_outer_pillar(c, 991.0, 81.0, 14.0, 435.0, p_rgb);
    }
}

fn resolve_canvas_bind(
    bind: &str,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
) -> (f32, String, bool) {
    match bind {
        "" => (0.0, String::new(), false),
        "speed_kmh" => (anim.disp_speed, format!("{}", anim.disp_speed.round() as i32), false),
        "power_w" => (anim.disp_power, format!("{}", anim.disp_power.round() as i32), false),
        "soc_pct" => {
            let txt = if st.soc_valid {
                format!("{}", anim.disp_soc.round().clamp(0.0, 100.0) as i32)
            } else {
                "--".into()
            };
            (if st.soc_valid { anim.disp_soc } else { 0.0 }, txt, false)
        }
        "motor_rpm" => (anim.disp_rpm, format!("{}", anim.disp_rpm.max(0.0).round() as i32), false),
        "lamp_turn_left" => (if st.lamp_turn_left { 1.0 } else { 0.0 }, if st.lamp_turn_left { "左转".into() } else { String::new() }, true),
        "lamp_turn_right" => (if st.lamp_turn_right { 1.0 } else { 0.0 }, if st.lamp_turn_right { "右转".into() } else { String::new() }, true),
        "lamp_low_beam" => (if st.lamp_low_beam { 1.0 } else { 0.0 }, if st.lamp_low_beam { "近光".into() } else { String::new() }, true),
        "lamp_high_beam" => (if st.lamp_high_beam { 1.0 } else { 0.0 }, if st.lamp_high_beam { "远光".into() } else { String::new() }, true),
        "lamp_ready" => (if st.lamp_ready { 1.0 } else { 0.0 }, if st.lamp_ready { "READY".into() } else { String::new() }, true),
        "lamp_side_stand" => (if st.lamp_side_stand { 1.0 } else { 0.0 }, if st.lamp_side_stand { "边撑".into() } else { String::new() }, true),
        "lamp_charging" => (if st.lamp_charging { 1.0 } else { 0.0 }, if st.lamp_charging { "充电".into() } else { String::new() }, true),
        "lamp_abs_fault" => (0.0, String::new(), true),
        "lamp_fault" => (if st.lamp_fault { 1.0 } else { 0.0 }, if st.lamp_fault { "故障".into() } else { String::new() }, true),
        "lamp_low_batt" => {
            let low = st.soc_valid && st.soc_pct <= 20;
            (if low { 1.0 } else { 0.0 }, if low { "低电".into() } else { String::new() }, true)
        }
        "lamp_cruise" => (if st.lamp_cruise { 1.0 } else { 0.0 }, if st.lamp_cruise { "巡航".into() } else { String::new() }, true),
        "lamp_ble_key" => (if st.lamp_ble_key { 1.0 } else { 0.0 }, if st.lamp_ble_key { "蓝牙".into() } else { String::new() }, true),
        "auto_hold" => (if st.auto_hold { 1.0 } else { 0.0 }, if st.auto_hold { "HOLD".into() } else { String::new() }, true),
        _ => {
            let (v, s) = resolve_bind(bind, st, anim);
            (v, s, false)
        }
    }
}

fn eval_visible_when(expr: &str, st: &Ae5iTelemetry, anim: &ReactiveAnimState) -> bool {
    let mut s = expr.trim();
    if s.is_empty() {
        return true;
    }
    let mut negate = false;
    if let Some(rest) = s.strip_prefix('!') {
        negate = true;
        s = rest.trim();
    }
    for op in ["==", "!=", ">=", "<=", ">", "<"] {
        if let Some((lhs, rhs)) = s.split_once(op) {
            let (lv, _, _) = resolve_canvas_bind(lhs.trim(), st, anim);
            let rv: f32 = rhs.trim().parse().unwrap_or(0.0);
            let res = match op {
                "==" => (lv - rv).abs() < 0.05,
                "!=" => (lv - rv).abs() >= 0.05,
                ">=" => lv >= rv,
                "<=" => lv <= rv,
                ">" => lv > rv,
                _ => lv < rv,
            };
            return if negate { !res } else { res };
        }
    }
    let (v, _, _) = resolve_canvas_bind(s, st, anim);
    let truth = v > 0.5;
    if negate { !truth } else { truth }
}

fn pick_canvas_color(e: &CanvasElementSpec, val: f32, pal: &Palette) -> [u8; 4] {
    let red_col = col(&e.red_color, [0, 0, 0, 0]);
    if red_col[3] > 0 && val >= e.red_val {
        return red_col;
    }
    let warn_col = col(&e.warn_color, [0, 0, 0, 0]);
    if warn_col[3] > 0 && val >= e.warn_val {
        return warn_col;
    }
    col(&e.color, pal.cyan)
}

fn canvas_align(s: &str) -> TextAlign {
    match s {
        "center" => TextAlign::Center,
        "right" => TextAlign::Right,
        _ => TextAlign::Left,
    }
}

fn draw_canvas_element(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    e: &CanvasElementSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    assets: &BTreeMap<String, Vec<u8>>,
    pal: &Palette,
) {
    if !eval_visible_when(&e.visible_when, st, anim) {
        return;
    }
    let (val, val_txt, is_bool) = resolve_canvas_bind(&e.bind, st, anim);
    let has_bind = !e.bind.is_empty();
    let span = (e.max_val - e.min_val).max(0.001);
    let norm = if has_bind {
        ((val - e.min_val) / span).clamp(0.0, 1.0)
    } else {
        0.0
    };
    let draw_col = pick_canvas_color(e, val, pal);
    let bg_col = col(&e.bg_color, [0, 0, 0, 0]);
    let border_col = col(&e.border_color, [0, 0, 0, 0]);
    let r = e.radius.min(e.w.min(e.h) * 0.5).max(0.0);

    match e.kind.as_str() {
        "rect" => {
            if bg_col[3] > 0 {
                c.fill_round_rect(e.x, e.y, e.w, e.h, r, bg_col);
            } else if draw_col[3] > 0 && border_col[3] == 0 {
                c.fill_round_rect(e.x, e.y, e.w, e.h, r, draw_col);
            }
            if border_col[3] > 0 {
                c.stroke_round_rect(
                    e.x,
                    e.y,
                    e.w,
                    e.h,
                    r,
                    (e.thickness * 0.25 + 1.0).clamp(1.0, 6.0),
                    border_col,
                );
            }
        }
        "chamfer_rect" => {
            let fill_col = if bg_col[3] > 0 {
                bg_col
            } else if border_col[3] == 0 {
                draw_col
            } else {
                [0, 0, 0, 0]
            };
            let accent = if bg_col[3] > 0 { draw_col } else { [0, 0, 0, 0] };
            let ch = if e.radius > 0.5 { e.radius } else { 12.0 };
            c.fill_chamfer_rect(
                e.x,
                e.y,
                e.w,
                e.h,
                ch,
                e.thickness,
                fill_col,
                border_col,
                accent,
                e.vertical,
            );
        }
        "glow" => {
            if draw_col[3] == 0 {
                return;
            }
            let rx = (e.w * 0.5).max(4.0);
            let ry = (e.h * 0.5).max(4.0);
            let clip = [e.x, e.y, e.x + e.w, e.y + e.h];
            c.draw_elliptical_glow(
                e.x + e.w * 0.5,
                e.y + e.h * 0.5,
                rx,
                ry,
                clip,
                [draw_col[0], draw_col[1], draw_col[2]],
                draw_col[3] as f32 / 255.0,
            );
        }
        "line" => {
            let th = e.thickness.max(1.0);
            if e.w >= e.h && !e.vertical {
                let cy = e.y + e.h * 0.5;
                c.draw_line_aa(e.x, cy, e.x + e.w, cy, th, draw_col);
            } else {
                let cx = e.x + e.w * 0.5;
                c.draw_line_aa(cx, e.y, cx, e.y + e.h, th, draw_col);
            }
        }
        "circle" => {
            let cx = e.x + e.w * 0.5;
            let cy = e.y + e.h * 0.5;
            let cr = if e.radius > 1.0 {
                e.radius.min(e.w.min(e.h) * 0.5)
            } else {
                e.w.min(e.h) * 0.5
            };
            if bg_col[3] > 0 {
                c.fill_circle(cx, cy, cr, bg_col);
            }
            let st_w = (e.thickness * 0.35).max(1.0);
            if border_col[3] > 0 {
                c.stroke_circle(cx, cy, cr, st_w, border_col);
            } else if bg_col[3] == 0 && draw_col[3] > 0 {
                c.stroke_circle(cx, cy, cr, st_w, draw_col);
            }
        }
        "label" => {
            let txt = if !e.label.is_empty() {
                e.label.as_str()
            } else {
                e.unit.as_str()
            };
            if txt.is_empty() {
                return;
            }
            let px = (e.font_size as f32).clamp(12.0, 72.0);
            let align = canvas_align(&e.align);
            let tx = match align {
                TextAlign::Center => e.x + e.w * 0.5,
                TextAlign::Right => e.x + e.w,
                TextAlign::Left => e.x,
            };
            let ty = e.y + (e.h - px) * 0.5;
            c.draw_text(fonts, tx, ty, px, draw_col, align, false, txt);
        }
        "big_number" => {
            if bg_col[3] > 0 {
                c.fill_round_rect(e.x, e.y, e.w, e.h, r, bg_col);
            }
            let px = (e.font_size as f32).clamp(32.0, 170.0);
            let align = canvas_align(&e.align);
            let tx = match align {
                TextAlign::Center => e.x + e.w * 0.5,
                TextAlign::Right => e.x + e.w - 4.0,
                TextAlign::Left => e.x,
            };
            let has_sub = !e.unit.is_empty() || !e.label.is_empty();
            let cy_frac = if has_sub { 0.44 } else { 0.50 };
            let ty = e.y + e.h * cy_frac - px * 0.46;
            if e.glow {
                let gcol = if border_col[3] > 0 { border_col } else { pal.glow };
                c.draw_text_glow(fonts, tx, ty, px, 1.04, draw_col, gcol, align, &val_txt);
            } else {
                c.draw_text_wide(fonts, tx, ty, px, 1.04, draw_col, align, true, &val_txt);
            }
            if has_sub {
                let sub = if !e.label.is_empty() && !e.unit.is_empty() {
                    format!("{} · {}", e.label, e.unit)
                } else if !e.unit.is_empty() {
                    e.unit.clone()
                } else {
                    e.label.clone()
                };
                let sub_y = (ty + px * 0.88 + 6.0).min(e.y + e.h - 20.0);
                c.draw_text(fonts, e.x + e.w * 0.5, sub_y, 17.0, pal.text_muted, TextAlign::Center, false, &sub);
            }
        }
        "text" => {
            if bg_col[3] > 0 {
                c.fill_round_rect(e.x, e.y, e.w, e.h, r, bg_col);
            }
            let txt = if e.label.is_empty() {
                format!("{}{}", val_txt, e.unit)
            } else {
                format!("{} {}{}", e.label, val_txt, e.unit)
            };
            let px = (e.font_size as f32).clamp(12.0, 64.0);
            let align = canvas_align(&e.align);
            let tx = match align {
                TextAlign::Center => e.x + e.w * 0.5,
                TextAlign::Right => e.x + e.w - 4.0,
                TextAlign::Left => e.x + 4.0,
            };
            let ty = e.y + (e.h - px) * 0.5;
            c.draw_text(fonts, tx, ty, px, draw_col, align, true, &txt);
        }
        "pill" => {
            let bg = if bg_col[3] > 0 { bg_col } else { [14, 22, 34, 184] };
            let pr = if e.radius > 0.5 { r } else { e.h * 0.45 };
            c.fill_round_rect(e.x, e.y, e.w, e.h, pr, bg);
            if border_col[3] > 0 {
                c.stroke_round_rect(e.x, e.y, e.w, e.h, pr, 1.0, border_col);
            }
            c.fill_round_rect(e.x + 4.0, e.y + 5.0, 4.0, (e.h - 10.0).max(4.0), 2.0, draw_col);
            let txt = if e.label.is_empty() {
                format!("{}{}", val_txt, e.unit)
            } else {
                format!("{} {}{}", e.label, val_txt, e.unit)
            };
            let px = (e.font_size as f32).clamp(12.0, 32.0);
            c.draw_text(
                fonts,
                e.x + 15.0,
                e.y + (e.h - px) * 0.46,
                px,
                pal.text_primary,
                TextAlign::Left,
                true,
                &txt,
            );
        }
        "bar" => {
            let track = if bg_col[3] > 0 { bg_col } else { [24, 34, 50, 85] };
            let (bx, mut by, bw, mut bh) = (e.x, e.y, e.w, e.h);
            if !e.label.is_empty() && e.h >= 34.0 && !e.vertical {
                let hdr = format!("{} {}{}", e.label, val_txt, e.unit);
                c.draw_text(fonts, e.x + 2.0, e.y, 16.0, pal.text_primary, TextAlign::Left, true, &hdr);
                by += 21.0;
                bh = (e.h - 21.0).max(6.0);
            }
            let rr = r.max(2.0).min(bw * 0.5).min(bh * 0.5);
            c.fill_round_rect(bx, by, bw, bh, rr, track);
            if e.min_val < 0.0 && e.max_val > 0.0 && has_bind && !e.vertical {
                let zero_f = (0.0 - e.min_val) / span;
                let zx = bx + bw * zero_f;
                if val > 0.01 {
                    let pfrac = (val / e.max_val).clamp(0.0, 1.0);
                    let fw = ((bx + bw - zx) * pfrac).max(rr * 1.5).min(bw - (zx - bx));
                    c.fill_round_rect(zx, by, fw, bh, rr, draw_col);
                } else if val < -0.01 {
                    let nfrac = (val / e.min_val).clamp(0.0, 1.0);
                    let fw = ((zx - bx) * nfrac).max(rr * 1.5);
                    let ncol = if border_col[3] > 0 { border_col } else { [52, 238, 142, 255] };
                    c.fill_round_rect((zx - fw).max(bx), by, fw, bh, rr, ncol);
                }
                c.fill_round_rect(zx - 1.5, by - 1.0, 3.0, bh + 2.0, 1.5, [255, 255, 255, 238]);
            } else if norm > 0.01 {
                if e.vertical {
                    let fh = (bh * norm).max(rr * 2.0);
                    c.fill_round_rect(bx, by + bh - fh, bw, fh, rr, draw_col);
                } else {
                    let fw = (bw * norm).max(rr * 2.0);
                    c.fill_round_rect(bx, by, fw, bh, rr, draw_col);
                }
            }
        }
        "segmented_bar" => {
            let segs = e.segments.clamp(2, 64);
            let gap = 3.0;
            let track = if bg_col[3] > 0 { bg_col } else { [24, 36, 54, 68] };
            let mut lit_n = (norm * segs as f32 + 0.001).floor() as i32;
            if norm > 0.01 && lit_n == 0 {
                lit_n = 1;
            }
            if e.vertical {
                let seg_h = ((e.h - gap * (segs - 1) as f32) / segs as f32).max(2.0);
                for i in 0..segs {
                    let sy = e.y + e.h - (i + 1) as f32 * seg_h - i as f32 * gap;
                    let sfrac = (i as f32 + 0.5) / segs as f32;
                    let sval = e.min_val + span * sfrac;
                    let sc = if i < lit_n { pick_canvas_color(e, sval, pal) } else { track };
                    c.fill_round_rect(e.x, sy, e.w, seg_h, (seg_h * 0.35).min(3.0), sc);
                }
            } else {
                let seg_w = ((e.w - gap * (segs - 1) as f32) / segs as f32).max(2.0);
                for i in 0..segs {
                    let sx = e.x + i as f32 * (seg_w + gap);
                    let sfrac = (i as f32 + 0.5) / segs as f32;
                    let sval = e.min_val + span * sfrac;
                    let sc = if i < lit_n { pick_canvas_color(e, sval, pal) } else { track };
                    c.fill_round_rect(sx, e.y, seg_w, e.h, (seg_w * 0.35).min(3.0), sc);
                }
            }
        }
        "arc" | "segmented_arc" => {
            let cx = e.x + e.w * 0.5;
            let cy = e.y + e.h * 0.5;
            let r_out = if e.radius > 1.0 {
                e.radius.min(e.w.min(e.h) * 0.5)
            } else {
                e.w.min(e.h) * 0.5
            };
            let r_in = (r_out - e.thickness.max(3.0)).max(4.0);
            let track = if bg_col[3] > 0 { bg_col } else { [24, 36, 54, 68] };
            let sw = if e.sweep_angle.abs() < 1.0 {
                270.0
            } else {
                e.sweep_angle.clamp(-360.0, 360.0)
            };
            if e.kind == "arc" {
                let a0 = e.start_angle;
                let a1 = e.start_angle + sw;
                c.fill_arc_ring(cx, cy, r_in, r_out, a0, a1, track);
                if norm > 0.005 {
                    let af = a0 + sw * norm;
                    c.fill_arc_ring(cx, cy, r_in, r_out, a0, af, draw_col);
                }
            } else {
                let segs = e.segments.clamp(2, 64);
                let step = sw / segs as f32;
                let gap = if sw >= 0.0 { 1.0 } else { -1.0 } * (step.abs() * 0.28).min(3.6);
                let mut lit_n = (norm * segs as f32 + 0.001).floor() as i32;
                if norm > 0.01 && lit_n == 0 {
                    lit_n = 1;
                }
                for i in 0..segs {
                    let sa = e.start_angle + step * i as f32;
                    let sb = e.start_angle + step * (i + 1) as f32 - gap;
                    let sfrac = (i as f32 + 0.5) / segs as f32;
                    let sval = e.min_val + span * sfrac;
                    let sc = if i < lit_n { pick_canvas_color(e, sval, pal) } else { track };
                    c.fill_arc_ring(cx, cy, r_in, r_out, sa, sb, sc);
                }
            }
            if e.h >= 84.0 && has_bind && (!e.label.is_empty() || e.font_size >= 20) {
                let npx = if e.font_size >= 24 { 22.0 } else { 17.0 };
                c.draw_text(fonts, cx, cy - npx * 0.5, npx, pal.text_primary, TextAlign::Center, true, &val_txt);
                if !e.label.is_empty() {
                    c.draw_text(fonts, cx, cy + 14.0, 14.0, pal.text_muted, TextAlign::Center, false, &e.label);
                }
            }
        }
        "dial_ticks" => {
            let cx = e.x + e.w * 0.5;
            let cy = e.y + e.h * 0.5;
            let r_out = if e.radius > 1.0 {
                e.radius.min(e.w.min(e.h) * 0.5)
            } else {
                e.w.min(e.h) * 0.5
            };
            let segs = e.segments.clamp(4, 64);
            let sw = if e.sweep_angle.abs() < 1.0 {
                270.0
            } else {
                e.sweep_angle.clamp(-360.0, 360.0)
            };
            let track = if bg_col[3] > 0 { bg_col } else { [255, 255, 255, 68] };
            let end_i = if sw.abs() >= 359.5 { segs - 1 } else { segs };
            for i in 0..=end_i {
                let frac = i as f32 / segs as f32;
                let rad = (e.start_angle + sw * frac) * PI / 180.0;
                let is_major = (i % 5) == 0;
                let tlen = e.thickness.max(5.0) * if is_major { 1.55 } else { 1.0 };
                let r_in = (r_out - tlen).max(4.0);
                let lit = if has_bind { frac <= norm + 0.002 } else { true };
                let tc = if lit {
                    if has_bind { pick_canvas_color(e, e.min_val + span * frac, pal) } else { draw_col }
                } else {
                    track
                };
                let (ca, sa) = (rad.cos(), rad.sin());
                c.draw_line_aa(
                    cx + ca * r_in,
                    cy + sa * r_in,
                    cx + ca * r_out,
                    cy + sa * r_out,
                    if is_major { 2.6 } else { 1.4 },
                    tc,
                );
            }
        }
        "needle" => {
            let cx = e.x + e.w * 0.5;
            let cy = e.y + e.h * 0.5;
            let r_out = if e.radius > 1.0 {
                e.radius.min(e.w.min(e.h) * 0.5)
            } else {
                e.w.min(e.h) * 0.5
            };
            let deg = e.start_angle + norm * e.sweep_angle;
            let rad = deg * PI / 180.0;
            let dx = rad.cos();
            let dy = rad.sin();
            let nx = -dy;
            let ny = dx;
            let tip_r = (r_out - 4.0).max(8.0);
            let bw = (e.thickness * 0.45).max(2.0);
            let tail_r = (r_out * 0.22).min(16.0);
            c.fill_quad(
                cx - dx * tail_r + nx * bw,
                cy - dy * tail_r + ny * bw,
                cx + dx * tip_r + nx,
                cy + dy * tip_r + ny,
                cx + dx * tip_r - nx,
                cy + dy * tip_r - ny,
                cx - dx * tail_r - nx * bw,
                cy - dy * tail_r - ny * bw,
                draw_col,
            );
            c.fill_circle(cx, cy, (e.thickness * 0.85).max(5.0), draw_col);
            c.fill_circle(cx, cy, (e.thickness * 0.40).max(2.5), [255, 255, 255, 255]);
        }
        "telltale" => {
            let on = if is_bool { val > 0.5 } else { norm > 0.01 };
            if !on && bg_col[3] == 0 {
                return;
            }
            let bg = if on {
                if border_col[3] > 0 { border_col } else { with_alpha(draw_col, 56) }
            } else {
                bg_col
            };
            let fg = if on { draw_col } else { [122, 139, 160, 85] };
            let pr = if e.radius > 0.5 { r } else { e.h * 0.45 };
            c.fill_round_rect(e.x, e.y, e.w, e.h, pr, bg);
            let ic_r = (e.h * 0.36).min(11.0);
            c.fill_circle(e.x + 14.0 + ic_r * 0.4, e.y + e.h * 0.5, ic_r * 0.55, fg);
            let lbl = if !e.label.is_empty() {
                e.label.as_str()
            } else if !val_txt.is_empty() {
                val_txt.as_str()
            } else {
                e.bind.as_str()
            };
            if !lbl.is_empty() && e.w >= 54.0 {
                c.draw_text(
                    fonts,
                    e.x + 28.0 + ic_r * 0.6,
                    e.y + e.h * 0.5 - 8.5,
                    16.0,
                    if on { pal.text_primary } else { fg },
                    TextAlign::Left,
                    on,
                    lbl,
                );
            }
        }
        "curve" => {
            let bg = if bg_col[3] > 0 { bg_col } else { [13, 20, 32, 153] };
            c.fill_round_rect(e.x, e.y, e.w, e.h, r, bg);
            if border_col[3] > 0 {
                c.stroke_round_rect(e.x, e.y, e.w, e.h, r, 1.0, border_col);
            }
            let pad = 12.0;
            let gx0 = e.x + pad;
            let gy0 = e.y + if e.label.is_empty() { 12.0 } else { 28.0 };
            let gw = (e.w - pad * 2.0).max(20.0);
            let gh = ((e.y + e.h - 12.0) - gy0).max(16.0);
            if e.min_val < 0.0 && e.max_val > 0.0 {
                let zf = (0.0 - e.min_val) / span;
                let zy = gy0 + gh * (1.0 - zf);
                c.fill_rect(gx0, zy, gw, 1.0, [255, 255, 255, 54]);
            }
            let hist = &anim.power_history;
            let cnt = hist.len().max(2);
            let th = (e.thickness * 0.3).clamp(2.0, 5.0);
            let mut prev = (gx0, gy0 + gh * 0.5);
            for i in 0..cnt {
                let pv = hist.get(i).copied().unwrap_or(val);
                let nf = ((pv - e.min_val) / span).clamp(0.0, 1.0);
                let px = gx0 + (i as f32 / (cnt - 1) as f32) * gw;
                let py = gy0 + gh * (1.0 - nf);
                if i > 0 {
                    c.draw_line_aa(prev.0, prev.1, px, py, th, draw_col);
                }
                prev = (px, py);
            }
            c.fill_circle(prev.0, prev.1, 4.0, [255, 255, 255, 255]);
            if !e.label.is_empty() {
                let hdr = format!("{} {}{}", e.label, val_txt, e.unit);
                c.draw_text(fonts, gx0, e.y + 4.0, 16.0, pal.text_primary, TextAlign::Left, true, &hdr);
            }
        }
        "image" => {
            if let Some(png) = assets.get(&e.asset) {
                let rot = if has_bind && e.sweep_angle.abs() > 0.1 {
                    Some(e.start_angle + norm * e.sweep_angle)
                } else {
                    None
                };
                let clip = if has_bind && e.sweep_angle.abs() <= 0.1 {
                    Some(norm)
                } else {
                    None
                };
                c.blit_png_box(png, e.x, e.y, e.w, e.h, r, rot, clip);
            } else {
                let bg = if bg_col[3] > 0 { bg_col } else { [20, 30, 46, 51] };
                c.fill_round_rect(e.x, e.y, e.w, e.h, r, bg);
                let bd = if border_col[3] > 0 { border_col } else { draw_col };
                c.stroke_round_rect(e.x, e.y, e.w, e.h, r, 1.0, bd);
                let lbl = if !e.asset.is_empty() { &e.asset } else { "image" };
                c.draw_text(fonts, e.x + e.w * 0.5, e.y + e.h * 0.5 - 7.0, 13.0, pal.text_muted, TextAlign::Center, false, lbl);
            }
        }
        _ => {}
    }
    let _ = spec;
}

fn render_custom_canvas(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    assets: &BTreeMap<String, Vec<u8>>,
    pal: &Palette,
) {
    let mut order: Vec<usize> = (0..spec.canvas_elements.len()).collect();
    order.sort_by_key(|&i| (spec.canvas_elements[i].z_index, i));
    for idx in order {
        draw_canvas_element(c, fonts, spec, &spec.canvas_elements[idx], st, anim, assets, pal);
    }
}

pub fn render_dashboard(
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    bg_png: Option<&[u8]>,
    fonts: &mut FontBank,
) -> Canvas {
    render_dashboard_with_assets(spec, st, anim, bg_png, &BTreeMap::new(), fonts)
}

pub fn render_dashboard_with_assets(
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    anim: &ReactiveAnimState,
    bg_png: Option<&[u8]>,
    assets: &BTreeMap<String, Vec<u8>>,
    fonts: &mut FontBank,
) -> Canvas {
    let pal = palette(spec);
    let mut c = Canvas::new(DASH_W, DASH_H);
    c.clear_grad_v(pal.bg_top, pal.bg_bottom);

    if let Some(bg) = bg_png {
        c.blit_png_cover(bg, spec.wallpaper_alpha, spec.wallpaper_dim);
    }

    if spec.layout == "custom_canvas" {
        render_custom_canvas(&mut c, fonts, spec, st, anim, assets, &pal);
    } else if spec.layout == "hypermi" {
        render_hypermi(&mut c, fonts, spec, st, anim, &pal);
    } else {
        draw_top_bar(&mut c, fonts, spec, st, anim, &pal);

        match spec.layout.as_str() {
            "apex_dial" => render_apex_dial(&mut c, fonts, spec, st, anim, &pal),
            "warp_hud" => render_warp_hud(&mut c, fonts, spec, st, anim, &pal),
            "daylight_clean" => render_daylight_clean(&mut c, fonts, spec, st, anim, &pal),
            "minimal_pure" => render_minimal_pure(&mut c, fonts, spec, st, anim, &pal),
            _ => render_neon_cyber(&mut c, fonts, spec, st, anim, &pal),
        }
    }

    if spec.layout != "custom_canvas" {
        draw_custom_widgets(&mut c, fonts, spec, st, anim, &pal);
    }
    if spec.layout != "hypermi" && spec.layout != "custom_canvas" {
        draw_bottom_dock(&mut c, fonts, spec, st, &pal);
    }
    draw_alert_banner(&mut c, fonts, st, &pal);

    if st.ota_active {
        draw_ota_overlay(&mut c, fonts, spec, st, anim, &pal);
    }
    c
}

fn boot_is_light(c: [u8; 4]) -> bool {
    let lum = (77 * c[0] as u32 + 150 * c[1] as u32 + 29 * c[2] as u32) >> 8;
    lum >= 150
}

fn boot_fill_quad(
    c: &mut Canvas,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,
    x3: f32,
    y3: f32,
    color: [u8; 4],
) {
    c.fill_triangle(x0, y0, x1, y1, x2, y2, color);
    c.fill_triangle(x0, y0, x2, y2, x3, y3, color);
}

fn boot_scale_a(c: [u8; 4], base_a: u8, env: f32) -> [u8; 4] {
    [c[0], c[1], c[2], ((base_a as f32) * env).round().clamp(0.0, 255.0) as u8]
}

fn boot_draw_title(
    c: &mut Canvas,
    fonts: &mut FontBank,
    cx: f32,
    y_top: f32,
    text: &str,
    text_col: [u8; 4],
    glow_col: [u8; 4],
    glow_a: u8,
) {
    if glow_a > 0 {
        let gc = [glow_col[0], glow_col[1], glow_col[2], glow_a];
        c.draw_text_wide(fonts, cx - 2.0, y_top, 52.0, 1.08, gc, TextAlign::Center, true, text);
        c.draw_text_wide(fonts, cx + 2.0, y_top, 52.0, 1.08, gc, TextAlign::Center, true, text);
        c.draw_text_wide(fonts, cx, y_top - 2.0, 52.0, 1.08, gc, TextAlign::Center, true, text);
        c.draw_text_wide(fonts, cx, y_top + 2.0, 52.0, 1.08, gc, TextAlign::Center, true, text);
    }
    c.draw_text_wide(fonts, cx, y_top, 52.0, 1.08, text_col, TextAlign::Center, true, text);
}

fn boot_draw_progress(
    c: &mut Canvas,
    ease: f32,
    pri: [u8; 4],
    sec: [u8; 4],
    track: [u8; 4],
    env: f32,
    y: f32,
) {
    let bw = 368.0;
    let bx = (DASH_W as f32 - bw) * 0.5;
    c.fill_round_rect(bx, y, bw, 4.0, 2.0, boot_scale_a(track, 36, env));
    let fw = (bw * ease).max(8.0);
    c.fill_round_rect(bx, y, fw, 4.0, 2.0, boot_scale_a(pri, 232, env));
    if fw > 24.0 {
        c.fill_circle(bx + fw - 4.0, y + 2.0, 4.5, boot_scale_a(sec, 210, env));
    }
}

/// Renders one frame of the theme-defined boot animation for previewing inside Theme Studio.
pub fn render_boot_frame(progress: f32, spec: &ThemeSpec, fonts: &mut FontBank) -> Canvas {
    let pal = palette(spec);
    let mut c = Canvas::new(DASH_W, DASH_H);
    let bg = col(&spec.boot_anim.bg_color, pal.bg_top);
    c.clear_grad_v(bg, bg);

    let p = progress.clamp(0.0, 1.0);
    let inv = 1.0 - p;
    let ease = 1.0 - inv * inv * inv;
    let e4 = 1.0 - inv * inv * inv * inv;
    let env = if p < 0.14 {
        p / 0.14
    } else if p > 0.86 {
        ((1.0 - p) / 0.14).max(0.0)
    } else {
        1.0
    };

    let pri = col(&spec.boot_anim.primary_color, pal.cyan);
    let sec = col(&spec.boot_anim.secondary_color, pal.green);
    let light_bg = boot_is_light(bg);
    let title_col = if light_bg { [15, 23, 42, 255] } else { [255, 255, 255, 255] };
    let sub_col = if light_bg { [71, 85, 105, 255] } else { [208, 223, 238, 255] };
    let track_col = if light_bg { [15, 23, 42, 255] } else { [255, 255, 255, 255] };

    let logo = if spec.boot_anim.logo_text.trim().is_empty() {
        "ZEEHO AE5i"
    } else {
        spec.boot_anim.logo_text.as_str()
    };
    let sub = if spec.boot_anim.subtitle_text.trim().is_empty() {
        "HYPERMI COCKPIT · MINIDASH V4"
    } else {
        spec.boot_anim.subtitle_text.as_str()
    };

    let title_y = 212.0;
    let wing_y = 280.0;
    let sub_y = 312.0;

    match spec.boot_anim.style.as_str() {
        "none" => {
            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), pri, 0);
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(pri, 210, env), TextAlign::Center, true, "BOOT ANIM DISABLED");
        }
        "minimal_fade" => {
            let br_t = (p / 0.45).min(1.0);
            let br_col = boot_scale_a(pri, 145, env * br_t);
            let bl = 22.0 * (1.0 - (1.0 - br_t) * (1.0 - br_t));
            c.fill_round_rect(56.0, 44.0, bl, 2.0, 1.0, br_col);
            c.fill_round_rect(56.0, 44.0, 2.0, bl, 1.0, br_col);
            c.fill_round_rect(968.0 - bl, 44.0, bl, 2.0, 1.0, br_col);
            c.fill_round_rect(966.0, 44.0, 2.0, bl, 1.0, br_col);
            c.fill_round_rect(56.0, 554.0, bl, 2.0, 1.0, br_col);
            c.fill_round_rect(56.0, 556.0 - bl, 2.0, bl, 1.0, br_col);
            c.fill_round_rect(968.0 - bl, 554.0, bl, 2.0, 1.0, br_col);
            c.fill_round_rect(966.0, 556.0 - bl, 2.0, bl, 1.0, br_col);

            let blade_w = 24.0 + ease * 380.0;
            c.fill_round_rect(512.0 - blade_w * 0.5, wing_y, blade_w, 3.0, 1.5, boot_scale_a(pri, 210, env));
            if p > 0.18 && p < 0.85 {
                let gx = 512.0 + ((p - 0.18) / 0.67 - 0.5) * blade_w;
                c.fill_circle(gx, wing_y + 1.5, 4.0, boot_scale_a(pri, 225, env));
            }
            let dy = (1.0 - ease) * 14.0;
            boot_draw_title(
                &mut c,
                fonts,
                512.0,
                title_y + dy,
                logo,
                boot_scale_a(title_col, 255, env),
                pri,
                if light_bg { 0 } else { (42.0 * env) as u8 },
            );
            c.draw_text(fonts, 512.0, sub_y + dy * 0.5, 17.0, boot_scale_a(sub_col, 235, env), TextAlign::Center, false, sub);
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 512.0);
        }
        "cyber_ignition" => {
            let br_e = 1.0 - (1.0 - (p / 0.35).min(1.0)).powi(3);
            let inset = 12.0 * (1.0 - br_e);
            let bcol = boot_scale_a(pri, 210, env);
            c.fill_round_rect(38.0 + inset, 30.0 + inset, 34.0, 3.0, 1.0, bcol);
            c.fill_round_rect(38.0 + inset, 30.0 + inset, 3.0, 34.0, 1.0, bcol);
            c.fill_round_rect(952.0 - inset, 30.0 + inset, 34.0, 3.0, 1.0, bcol);
            c.fill_round_rect(983.0 - inset, 30.0 + inset, 3.0, 34.0, 1.0, bcol);
            c.fill_round_rect(38.0 + inset, 567.0 - inset, 34.0, 3.0, 1.0, bcol);
            c.fill_round_rect(38.0 + inset, 536.0 - inset, 3.0, 34.0, 1.0, bcol);
            c.fill_round_rect(952.0 - inset, 567.0 - inset, 34.0, 3.0, 1.0, bcol);
            c.fill_round_rect(983.0 - inset, 536.0 - inset, 3.0, 34.0, 1.0, bcol);

            let scols = [pri, [230, 240, 46, 255], sec];
            for (i, sc) in scols.iter().enumerate() {
                let sx = 108.0 + i as f32 * 20.0;
                boot_fill_quad(&mut c, sx + 8.0, 72.0, sx + 18.0, 72.0, sx + 10.0, 104.0, sx, 104.0, boot_scale_a(*sc, 235, env * br_e));
            }

            let arc_e = 1.0 - (1.0 - ((p - 0.08) / 0.70).clamp(0.0, 1.0)).powi(3);
            let deg0_out = 135.0 + p * 85.0;
            let sweep_out = 310.0 * arc_e;
            c.draw_thick_arc(512.0, 286.0, 214.0, 11.0, deg0_out, sweep_out, boot_scale_a(pri, 225, env));
            c.draw_thick_arc(512.0, 286.0, 187.0, 5.0, 45.0 - p * 110.0, -255.0 * arc_e, boot_scale_a(sec, 200, env));
            if arc_e > 0.03 {
                let tr = (deg0_out + sweep_out) * PI / 180.0;
                let tx = 512.0 + tr.cos() * 214.0;
                let ty = 286.0 + tr.sin() * 214.0;
                c.fill_circle(tx, ty, 7.0, boot_scale_a(pri, 170, env));
                c.fill_circle(tx, ty, 3.2, boot_scale_a([255, 255, 255, 255], 250, env));
            }

            let laser_hw = (40.0 + e4 * 390.0).min(416.0);
            c.fill_round_rect(512.0 - laser_hw, wing_y - 1.5, laser_hw * 2.0, 5.0, 2.5, boot_scale_a(pri, 140, env));
            c.fill_round_rect(512.0 - laser_hw * 0.85, wing_y, laser_hw * 1.7, 2.0, 1.0, boot_scale_a([255, 255, 255, 255], 240, env));

            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), pri, (86.0 * env) as u8);
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(sec, 235, env), TextAlign::Center, false, sub);
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 528.0);
        }
        "mecha_reactor" => {
            let sh = (1.0 - e4) * 26.0 * 0.25;
            let armor_fill = boot_scale_a([20, 30, 46, 255], 225, env);
            let armor_edge = boot_scale_a(pri, 215, env);
            boot_fill_quad(&mut c, 292.0, 20.0 - sh, 732.0, 20.0 - sh, 684.0, 50.0 - sh, 340.0, 50.0 - sh, armor_fill);
            c.fill_round_rect(356.0, 48.0 - sh, 312.0, 3.0, 1.5, armor_edge);
            boot_fill_quad(&mut c, 340.0, 550.0 + sh, 684.0, 550.0 + sh, 732.0, 580.0 + sh, 292.0, 580.0 + sh, armor_fill);
            c.fill_round_rect(356.0, 549.0 + sh, 312.0, 3.0, 1.5, armor_edge);

            let pist_w = 24.0 + ease * 150.0;
            c.fill_round_rect(276.0 - pist_w, 282.0, pist_w, 8.0, 3.0, boot_scale_a(pri, 200, env));
            c.fill_round_rect(276.0 - pist_w - 14.0, 274.0, 10.0, 24.0, 3.0, boot_scale_a(sec, 230, env));
            c.fill_round_rect(748.0, 282.0, pist_w, 8.0, 3.0, boot_scale_a(pri, 200, env));
            c.fill_round_rect(748.0 + pist_w + 4.0, 274.0, 10.0, 24.0, 3.0, boot_scale_a(sec, 230, env));
            if p > 0.35 {
                let mcol = boot_scale_a(sec, 220, env * ((p - 0.35) / 0.25).min(1.0));
                c.draw_text(fonts, 180.0, 310.0, 16.0, mcol, TextAlign::Center, false, "CORE LOCK");
                c.draw_text(fonts, 844.0, 310.0, 16.0, mcol, TextAlign::Center, false, "ARMED");
            }

            let lit = ((p * 15.0) as i32 + 1).min(12);
            for k in 0..12 {
                let d0 = -90.0 + k as f32 * 30.0 + 4.0;
                let active = k < lit;
                let scol = if active {
                    boot_scale_a(if k % 3 == 2 { sec } else { pri }, 235, env)
                } else {
                    boot_scale_a(pri, 38, env)
                };
                c.draw_thick_arc(512.0, 286.0, 212.0, 15.0, d0, 22.0, scol);
                c.draw_thick_arc(512.0, 286.0, 186.0, 7.0, d0 + 4.0, 14.0, boot_scale_a(if active { [255, 255, 255, 255] } else { pri }, if active { 185 } else { 28 }, env));
            }
            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), pri, (84.0 * env) as u8);
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(sub_col, 230, env), TextAlign::Center, false, sub);
            c.draw_text(fonts, 512.0, 352.0, 16.0, boot_scale_a(sec, 225, env), TextAlign::Center, false, "MECHA REACTOR · TORQUE READY");
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 524.0);
        }
        "track_redline" => {
            c.fill_round_rect(354.0, 32.0, 316.0, 44.0, 14.0, boot_scale_a([16, 22, 34, 255], 230, env));
            c.stroke_round_rect(354.0, 32.0, 316.0, 44.0, 14.0, 1.5, boot_scale_a(pri, 140, env));
            let lights_go = p >= 0.42;
            for i in 0..5 {
                let lx = 400.0 + i as f32 * 56.0;
                let lit = p >= 0.04 + i as f32 * 0.065;
                let col_led = if !lit {
                    boot_scale_a([43, 52, 68, 255], 220, env)
                } else {
                    boot_scale_a(if lights_go { sec } else { [255, 43, 56, 255] }, 245, env)
                };
                if lit {
                    c.fill_circle(lx, 54.0, 15.0, boot_scale_a(if lights_go { sec } else { [255, 43, 56, 255] }, 75, env));
                }
                c.fill_circle(lx, 54.0, 10.0, col_led);
            }

            for i in 0..3 {
                let sx = 166.0 + i as f32 * 18.0;
                let rx = 858.0 - i as f32 * 18.0;
                let cl = boot_scale_a(if i == 2 { [255, 43, 56, 255] } else { pri }, 210, env * ease);
                boot_fill_quad(&mut c, sx + 10.0, 226.0, sx + 20.0, 226.0, sx + 8.0, 278.0, sx - 2.0, 278.0, cl);
                boot_fill_quad(&mut c, rx - 10.0, 226.0, rx, 226.0, rx - 12.0, 278.0, rx - 22.0, 278.0, cl);
            }

            let sweep_ratio = if p < 0.54 {
                let sp = ((p - 0.12) / 0.42).clamp(0.0, 1.0);
                1.0 - (1.0 - sp) * (1.0 - sp)
            } else if p < 0.72 {
                let bp = (p - 0.54) / 0.18;
                1.0 - 0.88 * (bp * bp * (3.0 - 2.0 * bp))
            } else {
                0.12
            };
            let active_segs = (sweep_ratio * 24.0).round() as usize;
            for s in 0..24 {
                let bx = 104.0 + s as f32 * 34.0;
                let bh = 18.0 + s as f32 * 1.45;
                let by = 446.0 - bh;
                let seg_col = if s >= 19 {
                    [255, 43, 56, 255]
                } else if s >= 14 {
                    [255, 159, 28, 255]
                } else if s >= 9 {
                    sec
                } else {
                    pri
                };
                c.fill_round_rect(bx, by, 26.0, bh, 4.0, boot_scale_a(seg_col, if s < active_segs { 240 } else { 40 }, env));
            }
            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), [255, 43, 56, 255], (90.0 * env) as u8);
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(sub_col, 235, env), TextAlign::Center, false, sub);
            let kmh = (sweep_ratio * 120.0).round() as i32;
            c.draw_text(
                fonts,
                512.0,
                344.0,
                21.0,
                boot_scale_a(if lights_go { sec } else { [255, 75, 62, 255] }, 240, env),
                TextAlign::Center,
                true,
                &format!("REDLINE SWEEP  {:03} KM/H", kmh),
            );
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 526.0);
        }
        "warp_starfield" => {
            if !light_bg {
                c.draw_elliptical_glow(512.0, 286.0, 128.0, 128.0, [360.0, 150.0, 664.0, 422.0], [pri[0], pri[1], pri[2]], 0.36 * env);
            }
            let warp_vel = if p < 0.62 { 0.35 + 0.65 * ((p / 0.62) * PI).sin() } else { 0.18 };
            for i in 0..44usize {
                let h = ((i as u32).wrapping_mul(2654435761)) as f32 / u32::MAX as f32;
                let ang = (i as f32 / 44.0) * 2.0 * PI + (h - 0.5) * 0.09;
                let mul = 0.72 + ((i * 7) % 10) as f32 * 0.068;
                let travel = (h + p * 1.35 * mul) % 1.0;
                let r_head = 62.0 + travel * 380.0;
                let r_tail = (r_head - (8.0 + warp_vel * 52.0 * (0.3 + 0.7 * travel))).max(56.0);
                let ca = ang.cos();
                let sa = ang.sin();
                let col_s = boot_scale_a(if i % 3 == 0 { sec } else { pri }, (90.0 + 150.0 * travel) as u8, env);
                c.draw_line_aa(512.0 + ca * r_tail, 286.0 + sa * r_tail * 0.60, 512.0 + ca * r_head, 286.0 + sa * r_head * 0.60, 2.0, col_s);
            }
            for g in 0..3 {
                let gp = (p * 1.4 + g as f32 / 3.0) % 1.0;
                let rx = 95.0 + gp * 310.0;
                let ry = 60.0 + gp * 185.0;
                let gc = boot_scale_a(if g % 2 == 0 { pri } else { sec }, ((1.0 - gp) * 180.0) as u8, env);
                c.draw_line_aa(512.0, 286.0 - ry, 512.0 + rx, 286.0, 2.4, gc);
                c.draw_line_aa(512.0 + rx, 286.0, 512.0, 286.0 + ry, 2.4, gc);
                c.draw_line_aa(512.0, 286.0 + ry, 512.0 - rx, 286.0, 2.4, gc);
                c.draw_line_aa(512.0 - rx, 286.0, 512.0, 286.0 - ry, 2.4, gc);
            }
            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), pri, (94.0 * env) as u8);
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(sub_col, 235, env), TextAlign::Center, false, sub);
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 524.0);
        }
        "logo_pulse" => {
            if !light_bg {
                c.draw_elliptical_glow(512.0, 286.0, 126.0, 126.0, [380.0, 156.0, 644.0, 416.0], [pri[0], pri[1], pri[2]], 0.38 * env);
            }
            let pulse = (p * PI).sin().clamp(0.0, 1.0);
            for k in 0..4 {
                let rp = (p * 1.15 + k as f32 * 0.25) % 1.0;
                let rad = 76.0 + rp * 134.0;
                let ra = ((1.0 - rp) * (88.0 + 90.0 * pulse)) as u8;
                c.stroke_circle(512.0, 286.0, rad, 2.2, boot_scale_a(if k % 2 == 1 { sec } else { pri }, ra, env));
            }
            let tilt_cos = 0.9781f32;
            let tilt_sin = -0.2079f32;
            for orb in 0..2 {
                let base_ang = p * 2.4 * PI + if orb == 1 { PI } else { 0.0 };
                let ocol = if orb == 0 { pri } else { sec };
                for ti in (0..4).rev() {
                    let ta = base_ang - ti as f32 * 0.14;
                    let ex = ta.cos() * 214.0;
                    let ey = ta.sin() * 66.0;
                    let px = 512.0 + ex * tilt_cos - ey * tilt_sin;
                    let py = 286.0 + ex * tilt_sin + ey * tilt_cos;
                    let dr = if ti == 0 { 5.2 } else { 4.2 - ti as f32 * 0.8 };
                    c.fill_circle(px, py, dr, boot_scale_a(ocol, (235 - ti * 55) as u8, env));
                }
            }
            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), pri, if light_bg { 0 } else { (82.0 * env) as u8 });
            let lw = 240.0 * ease;
            c.fill_round_rect(512.0 - lw * 0.5, wing_y, lw, 2.5, 1.25, boot_scale_a(sec, 195, env));
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(sub_col, 235, env), TextAlign::Center, false, sub);
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 526.0);
        }
        _ => {
            // "hypermi_wings"
            let pillar_h = (412.0 * ease).max(28.0);
            let py = 300.0 - pillar_h * 0.5;
            hm_draw_outer_pillar(&mut c, 26.0, py, 14.0, pillar_h, [pri[0], pri[1], pri[2]]);
            hm_draw_outer_pillar(&mut c, 998.0, py, 14.0, pillar_h, [sec[0], sec[1], sec[2]]);

            let wing_w = 32.0 + ease * 336.0;
            let gap = 28.0;
            c.fill_round_rect(512.0 - gap - wing_w, wing_y - 3.0, wing_w, 7.0, 3.5, boot_scale_a(pri, 228, env));
            c.fill_round_rect(512.0 + gap, wing_y - 3.0, wing_w, 7.0, 3.5, boot_scale_a(sec, 228, env));
            c.fill_round_rect(512.0 - gap - wing_w * 0.68, wing_y + 8.0, wing_w * 0.68, 3.0, 1.5, boot_scale_a(pri, 140, env));
            c.fill_round_rect(512.0 + gap, wing_y + 8.0, wing_w * 0.68, 3.0, 1.5, boot_scale_a(sec, 140, env));
            let tl = 512.0 - gap - wing_w;
            let tr = 512.0 + gap + wing_w;
            let tip_l = boot_scale_a(pri, 210, env);
            let tip_r = boot_scale_a(sec, 210, env);
            boot_fill_quad(&mut c, tl - 16.0, wing_y - 6.0, tl - 6.0, wing_y - 6.0, tl + 2.0, wing_y + 4.0, tl - 8.0, wing_y + 4.0, tip_l);
            boot_fill_quad(&mut c, tr + 6.0, wing_y - 6.0, tr + 16.0, wing_y - 6.0, tr + 8.0, wing_y + 4.0, tr - 2.0, wing_y + 4.0, tip_r);
            if p > 0.24 && p < 0.84 {
                let gp = (p - 0.24) / 0.60;
                c.fill_circle(512.0 - gap - gp * wing_w, wing_y + 0.5, 5.0, boot_scale_a([255, 255, 255, 255], 220, env));
                c.fill_circle(512.0 + gap + gp * wing_w, wing_y + 0.5, 5.0, boot_scale_a([255, 255, 255, 255], 220, env));
            }
            let h_w = 560.0 * ease;
            c.fill_round_rect(512.0 - h_w * 0.5, 496.0, h_w, 2.0, 1.0, boot_scale_a(pri, 110, env));

            boot_draw_title(&mut c, fonts, 512.0, title_y, logo, boot_scale_a(title_col, 255, env), pri, if light_bg { 0 } else { (90.0 * env) as u8 });
            c.draw_text(fonts, 512.0, sub_y, 17.0, boot_scale_a(pri, 235, env), TextAlign::Center, false, sub);
            let pct_spd = (ease * 100.0).min(100.0) as i32;
            c.draw_text(
                fonts,
                512.0,
                348.0,
                16.0,
                boot_scale_a(sub_col, 215, env),
                TextAlign::Center,
                false,
                &format!("COCKPIT SELF-CHECK  {:03}%", pct_spd),
            );
            boot_draw_progress(&mut c, ease, pri, sec, track_col, env, 526.0);
        }
    }
    c
}

fn chrome_accent(spec: &ThemeSpec, st: &Ae5iTelemetry, pal: &Palette) -> [u8; 4] {
    if spec.ui_chrome.accent_mode == "fixed" {
        return col(&spec.ui_chrome.accent_fixed, pal.cyan);
    }
    match st.driving_mode {
        0 => pal.regen,
        1 => pal.red,
        _ => pal.cyan,
    }
}

fn draw_subview_shell(
    c: &mut Canvas,
    fonts: &mut FontBank,
    spec: &ThemeSpec,
    st: &Ae5iTelemetry,
    title: &str,
    back_label: &str,
    right_pill: Option<&str>,
    pal: &Palette,
) {
    let ch = &spec.ui_chrome;
    let bg = col(&ch.bg_color, pal.bg_top);
    c.clear_grad_v(bg, col(&ch.bg_color, pal.bg_bottom));

    if ch.show_bottom_glow {
        let acc = chrome_accent(spec, st, &pal);
        c.fill_rect(64.0, 516.0, 896.0, 84.0, [acc[0], acc[1], acc[2], 24]);
        c.fill_round_rect(100.0, 515.0, 824.0, 2.0, 1.0, [acc[0], acc[1], acc[2], 90]);
    }
    if ch.show_edge_pillars {
        let acc = chrome_accent(spec, st, &pal);
        hm_draw_outer_pillar(c, 16.0, 96.0, 10.0, 404.0, [acc[0], acc[1], acc[2]]);
        hm_draw_outer_pillar(c, 1008.0, 96.0, 10.0, 404.0, [acc[0], acc[1], acc[2]]);
    }

    let top_bg = col(&ch.topbar_bg, pal.surface);
    let border = col(&ch.card_border, [255, 255, 255, 42]);
    let acc = chrome_accent(spec, st, &pal);
    c.fill_rect(0.0, 0.0, DASH_W as f32, 76.0, top_bg);
    c.fill_rect(0.0, 76.0, DASH_W as f32, 1.0, border);

    // Back button pill
    c.fill_round_rect(28.0, 14.0, 120.0, 50.0, 16.0, [acc[0], acc[1], acc[2], 42]);
    c.stroke_round_rect(28.0, 14.0, 120.0, 50.0, 16.0, 1.2, [acc[0], acc[1], acc[2], 140]);
    c.draw_text(fonts, 88.0, 27.0, 17.0, pal.text_primary, TextAlign::Center, true, back_label);

    c.draw_text(fonts, 172.0, 27.0, 20.0, pal.text_primary, TextAlign::Left, true, title);

    if let Some(rp) = right_pill {
        c.fill_round_rect(838.0, 14.0, 158.0, 50.0, 16.0, [acc[0], acc[1], acc[2], 38]);
        c.stroke_round_rect(838.0, 14.0, 158.0, 50.0, 16.0, 1.2, [acc[0], acc[1], acc[2], 150]);
        c.draw_text(fonts, 917.0, 27.0, 16.0, pal.text_primary, TextAlign::Center, true, rp);
    }
}

/// Renders the v2 styled 2x5 Home Menu preview matching MiniDash UI_STATE_HOME_MENU.
pub fn render_home_menu_preview(spec: &ThemeSpec, st: &Ae5iTelemetry, fonts: &mut FontBank) -> Canvas {
    let pal = palette(spec);
    let mut c = Canvas::new(DASH_W, DASH_H);
    let ch = &spec.ui_chrome;
    draw_subview_shell(
        &mut c,
        fonts,
        spec,
        st,
        &ch.home_title,
        "< 返回仪表",
        Some("单槽主题同步"),
        &pal,
    );

    let tiles = [
        ("DASH", "返回仪表", "主HUD"),
        ("CarPlay", "无线CarPlay", "已就绪"),
        ("CarLife", "百度CarLife+", "WiFi/BLE"),
        ("ICCOA", "ICCOA Carlink", "小米/OPPO"),
        ("HiCar", "华为 HiCar", "分布式投屏"),
        ("EC", "亿连驾驶", "扫码互联"),
        ("THEME", "主题同步", "手机替换"),
        ("SET", "车辆设置", "亮度/单位"),
        ("OTA", "近场 OTA", "无线刷写"),
        ("DIAG", "系统诊断", "硬件/协议"),
    ];

    let card_bg = col(&ch.card_bg, pal.surface);
    let focus_bg = col(&ch.card_focus_bg, pal.surface);
    let border = col(&ch.card_border, [255, 255, 255, 42]);
    let rad = ch.card_radius.clamp(0.0, 32.0);
    let focused_idx = 0usize;

    for (i, (badge, title, sub)) in tiles.iter().enumerate() {
        let row = i / 5;
        let col_i = i % 5;
        let x = 36.0 + col_i as f32 * (176.0 + 18.0);
        let y = if row == 0 { 104.0 } else { 312.0 };
        let tcol = ch
            .home_tile_colors
            .get(i)
            .and_then(|s| parse_hex_rgba(s))
            .unwrap_or(pal.cyan);
        let is_focus = i == focused_idx;

        if is_focus {
            c.fill_round_rect(x - 4.0, y - 4.0, 184.0, 196.0, rad + 2.0, [tcol[0], tcol[1], tcol[2], 46]);
        }
        c.fill_round_rect(x, y, 176.0, 188.0, rad, if is_focus { focus_bg } else { card_bg });
        c.stroke_round_rect(
            x,
            y,
            176.0,
            188.0,
            rad,
            if is_focus { 2.0 } else { 1.0 },
            if is_focus { [tcol[0], tcol[1], tcol[2], 235] } else { border },
        );

        // Badge icon circle
        c.fill_circle(x + 88.0, y + 66.0, 28.0, [tcol[0], tcol[1], tcol[2], 48]);
        c.stroke_circle(x + 88.0, y + 66.0, 28.0, 1.5, [tcol[0], tcol[1], tcol[2], 190]);
        c.draw_text(fonts, x + 88.0, y + 55.0, 14.0, pal.text_primary, TextAlign::Center, true, badge);
        c.draw_text(fonts, x + 88.0, y + 114.0, 18.0, pal.text_primary, TextAlign::Center, true, title);
        c.draw_text(fonts, x + 88.0, y + 144.0, 13.0, pal.text_muted, TextAlign::Center, false, sub);
    }

    let dock_bg = col(&ch.dock_bg, [12, 18, 28, 120]);
    c.fill_round_rect(36.0, 524.0, 952.0, 52.0, 18.0, dock_bg);
    c.stroke_round_rect(36.0, 524.0, 952.0, 52.0, 18.0, 1.0, border);
    c.draw_text(
        fonts,
        512.0,
        539.0,
        15.0,
        pal.text_muted,
        TextAlign::Center,
        false,
        &format!("单主题槽位: {} ({})  ·  方向键移动焦点  ·  短按确认", spec.name, spec.id),
    );
    c
}

/// Renders the v2 styled Vehicle Settings preview matching MiniDash UI_STATE_SETTINGS.
pub fn render_settings_preview(spec: &ThemeSpec, st: &Ae5iTelemetry, fonts: &mut FontBank) -> Canvas {
    let pal = palette(spec);
    let mut c = Canvas::new(DASH_W, DASH_H);
    let ch = &spec.ui_chrome;
    draw_subview_shell(&mut c, fonts, spec, st, &ch.settings_title, "< 返回主页", None, &pal);

    let card_bg = col(&ch.card_bg, pal.surface);
    let focus_bg = col(&ch.card_focus_bg, pal.surface);
    let border = col(&ch.card_border, [255, 255, 255, 42]);
    let acc = chrome_accent(spec, st, &pal);
    let rad = ch.row_radius.clamp(0.0, 28.0);

    let rows = [
        ("屏幕背光亮度", "自动光感 / 20%..100%", "自动光感"),
        ("速度与里程单位", "切换 km/h 或 mph", "公制 km/h"),
        ("日夜自动换肤", "开关近光灯自动应用 day_palette", if spec.day_palette.enabled { "已启用" } else { "关闭" }),
        ("顶部性能 HUD", "显示实测 FPS / render / GC2D 状态", if spec.show_fps_hud { "开启" } else { "关闭" }),
        ("CarPlay 自动切入", "上电后台静默保活，按需切回", "开"),
        ("蓝牙配对管理", "清除已绑定手机配对记录", "已绑定 1 台"),
        ("清零小计与极速", "归零 Trip1 / Trip2 / 最高时速", "12.6 km"),
    ];

    for (idx, (title, desc, val)) in rows.iter().enumerate() {
        let y = 96.0 + idx as f32 * 60.0;
        let is_focus = idx == 2;
        c.fill_round_rect(36.0, y, 952.0, 52.0, rad, if is_focus { focus_bg } else { card_bg });
        c.stroke_round_rect(
            36.0,
            y,
            952.0,
            52.0,
            rad,
            if is_focus { 1.8 } else { 1.0 },
            if is_focus { [acc[0], acc[1], acc[2], 220] } else { border },
        );
        if is_focus {
            c.fill_round_rect(42.0, y + 11.0, 4.0, 30.0, 2.0, acc);
        }
        c.draw_text(fonts, 60.0, y + 9.0, 17.0, pal.text_primary, TextAlign::Left, true, title);
        c.draw_text(fonts, 60.0, y + 31.0, 13.0, pal.text_muted, TextAlign::Left, false, desc);
        c.draw_text(fonts, 962.0, y + 15.0, 16.0, acc, TextAlign::Right, true, val);
    }

    let dock_bg = col(&ch.dock_bg, [12, 18, 28, 120]);
    c.fill_round_rect(36.0, 524.0, 952.0, 52.0, 18.0, dock_bg);
    c.stroke_round_rect(36.0, 524.0, 952.0, 52.0, 18.0, 1.0, border);
    c.draw_text(
        fonts,
        512.0,
        539.0,
        15.0,
        pal.text_muted,
        TextAlign::Center,
        false,
        "二级界面样式由 theme.json ui_chrome 统一接管 · 当前风格可由手机端实时替换",
    );
    c
}

/// Renders a 4x3 montage grid of the boot animation frames (1024x600).
pub fn render_boot_montage(spec: &ThemeSpec, fonts: &mut FontBank) -> Canvas {
    let mut out = Canvas::new(DASH_W, DASH_H);
    out.clear_grad_v([8, 12, 22, 255], [4, 7, 15, 255]);
    let cols = 4usize;
    let rows = 3usize;
    let cell_w = DASH_W / cols;
    let cell_h = DASH_H / rows;
    for idx in 0..(cols * rows) {
        let frac = 0.06 + (idx as f32 / (cols * rows - 1) as f32) * 0.88;
        let fr = render_boot_frame(frac, spec, fonts);
        let ox = (idx % cols) * cell_w;
        let oy = (idx / cols) * cell_h;
        for y in 0..cell_h {
            let sy = y * DASH_H / cell_h;
            for x in 0..cell_w {
                let sx = x * DASH_W / cell_w;
                let si = (sy * DASH_W + sx) * 4;
                let di = ((oy + y) * DASH_W + (ox + x)) * 4;
                out.rgba[di..di + 4].copy_from_slice(&fr.rgba[si..si + 4]);
            }
        }
        out.stroke_round_rect(ox as f32 + 2.0, oy as f32 + 2.0, cell_w as f32 - 4.0, cell_h as f32 - 4.0, 4.0, 1.0, [30, 224, 255, 90]);
        let lbl = format!("F{:02} · {}%", idx + 1, (frac * 100.0).round() as i32);
        out.draw_text(fonts, ox as f32 + 10.0, oy as f32 + 8.0, 12.0, [200, 230, 255, 220], TextAlign::Left, true, &lbl);
    }
    out
}
