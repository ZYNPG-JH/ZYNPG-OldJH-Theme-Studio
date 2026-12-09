use crate::telemetry::Ae5iTelemetry;

#[inline]
pub fn exp_ease(cur: f32, target: f32, dt: f32, tau: f32) -> f32 {
    let a = 1.0 - (-dt / tau.max(0.01)).exp();
    cur + (target - cur) * a
}

/// NinebotDash-inspired dt-decoupled motion and boot-sweep state bus.
#[derive(Debug, Clone)]
pub struct ReactiveAnimState {
    pub initialized: bool,
    pub active_theme_id: String,
    pub boot_elapsed_s: f32,
    pub boot_done: bool,
    pub boot_sweep: f32,
    pub theme_fade: f32,

    pub disp_speed: f32,
    pub disp_power: f32,
    pub disp_soc: f32,
    pub disp_rpm: f32,
    pub peak_speed: f32,
    pub peak_hold_s: f32,

    pub turn_phase: f32,
    pub energy_phase: f32,
    pub charge_phase: f32,
    pub warp_phase: f32,
    pub ota_wave_phase: f32,

    pub hypermi_pillar_rgb: [f32; 3],
    pub hypermi_nitro_mix: f32,
    pub hypermi_time_s: f32,
    pub power_history: Vec<f32>,
    pub hist_sample_timer: f32,
}

fn hypermi_is_full_boost(st: &Ae5iTelemetry) -> bool {
    let is_regen = st.power_w < -15;
    let is_park = st.gear == 0 && st.speed_kmh < 0.5;
    !is_regen && !is_park && (st.power_w >= 3200 || st.speed_kmh >= 85.0)
}

fn hypermi_target_pillar_rgb(st: &Ae5iTelemetry, power_w: f32) -> [f32; 3] {
    let is_low_soc = st.soc_valid && st.soc_pct <= 20;
    let is_regen = power_w < -15.0;
    let is_park = st.gear == 0 && st.speed_kmh < 0.5;
    let is_full_boost = !is_regen && !is_park && (power_w >= 3200.0 || st.speed_kmh >= 85.0);
    if is_low_soc {
        [255.0, 48.0, 48.0]
    } else if is_regen {
        [0.0, 232.0, 96.0]
    } else if is_full_boost {
        [184.0, 51.0, 255.0]
    } else if is_park {
        [255.0, 218.0, 92.0]
    } else if power_w > 380.0 {
        let t = ((power_w - 380.0) / 2200.0).clamp(0.0, 1.0);
        [
            56.0 + (24.0 - 56.0) * t,
            184.0 + (96.0 - 184.0) * t,
            255.0,
        ]
    } else {
        [64.0, 188.0, 255.0]
    }
}

fn seed_power_history(cur_power: f32) -> Vec<f32> {
    let base = [0.0, 220.0, 480.0, 620.0, 540.0, 420.0, 980.0, 1850.0, 2400.0, 1650.0, 1180.0, 1450.0];
    let mut out = Vec::with_capacity(24);
    for (i, &b) in base.iter().enumerate() {
        let t = i as f32 / (base.len() as f32);
        out.push(b * (1.0 - t * 0.45) + cur_power * (t * 0.45));
    }
    for i in 0..12 {
        let t = (i + 1) as f32 / 12.0;
        let wave = (i as f32 * 0.7).sin() * 140.0 * (1.0 - t);
        out.push((base[base.len() - 1] * (1.0 - t) + cur_power * t) + wave);
    }
    out
}

impl Default for ReactiveAnimState {
    fn default() -> Self {
        Self {
            initialized: false,
            active_theme_id: String::new(),
            boot_elapsed_s: 1.4,
            boot_done: true,
            boot_sweep: 0.0,
            theme_fade: 1.0,
            disp_speed: 0.0,
            disp_power: 0.0,
            disp_soc: 0.0,
            disp_rpm: 0.0,
            peak_speed: 0.0,
            peak_hold_s: 0.0,
            turn_phase: 0.0,
            energy_phase: 0.0,
            charge_phase: 0.0,
            warp_phase: 0.0,
            ota_wave_phase: 0.0,
            hypermi_pillar_rgb: [56.0, 182.0, 255.0],
            hypermi_nitro_mix: 0.0,
            hypermi_time_s: 0.0,
            power_history: seed_power_history(1680.0),
            hist_sample_timer: 0.0,
        }
    }
}

impl ReactiveAnimState {
    pub fn trigger_boot_sweep(&mut self) {
        self.boot_elapsed_s = 0.0;
        self.boot_done = false;
        self.boot_sweep = 0.0;
    }

    pub fn snap_to(&mut self, theme_id: &str, st: &Ae5iTelemetry) {
        self.initialized = true;
        self.active_theme_id = theme_id.to_string();
        self.boot_done = true;
        self.boot_sweep = 0.0;
        self.theme_fade = 1.0;
        self.disp_speed = st.speed_kmh;
        self.disp_power = st.power_w as f32;
        self.disp_soc = if st.soc_valid { st.soc_pct as f32 } else { 0.0 };
        self.disp_rpm = st.motor_rpm as f32;
        self.peak_speed = st.speed_kmh;
        self.peak_hold_s = 0.0;
        self.hypermi_pillar_rgb = hypermi_target_pillar_rgb(st, st.power_w as f32);
        self.hypermi_nitro_mix = if hypermi_is_full_boost(st) { 1.0 } else { 0.0 };
        self.power_history = seed_power_history(st.power_w as f32);
        self.hist_sample_timer = 0.0;
    }

    pub fn step(
        &mut self,
        theme_id: &str,
        enable_animations: bool,
        show_boot_sweep: bool,
        dt: f32,
        st: &Ae5iTelemetry,
    ) {
        if !self.initialized {
            self.snap_to(theme_id, st);
            return;
        }
        if self.active_theme_id != theme_id {
            self.active_theme_id = theme_id.to_string();
            self.theme_fade = 0.0;
        }

        if !enable_animations {
            self.disp_speed = st.speed_kmh;
            self.disp_power = st.power_w as f32;
            self.disp_soc = if st.soc_valid { st.soc_pct as f32 } else { 0.0 };
            self.disp_rpm = st.motor_rpm as f32;
            self.boot_sweep = 0.0;
            self.boot_done = true;
            self.theme_fade = 1.0;
            self.hypermi_pillar_rgb = hypermi_target_pillar_rgb(st, st.power_w as f32);
            self.hypermi_nitro_mix = if hypermi_is_full_boost(st) { 1.0 } else { 0.0 };
            return;
        }

        let safe_dt = dt.clamp(0.0, 0.25);
        self.disp_speed = exp_ease(self.disp_speed, st.speed_kmh, safe_dt, 0.14);
        self.disp_power = exp_ease(self.disp_power, st.power_w as f32, safe_dt, 0.16);
        let tsoc = if st.soc_valid { st.soc_pct as f32 } else { 0.0 };
        self.disp_soc = exp_ease(self.disp_soc, tsoc, safe_dt, 0.30);
        self.disp_rpm = exp_ease(self.disp_rpm, st.motor_rpm as f32, safe_dt, 0.15);
        self.theme_fade = (self.theme_fade + safe_dt / 0.28).min(1.0);

        if st.speed_kmh >= self.peak_speed {
            self.peak_speed = st.speed_kmh;
            self.peak_hold_s = 0.0;
        } else {
            self.peak_hold_s += safe_dt;
            if self.peak_hold_s > 1.8 {
                self.peak_speed = exp_ease(self.peak_speed, st.speed_kmh, safe_dt, 0.45);
            }
        }

        if show_boot_sweep && !self.boot_done {
            self.boot_elapsed_s += safe_dt;
            if self.boot_elapsed_s < 0.55 {
                let u = (self.boot_elapsed_s / 0.55).clamp(0.0, 1.0);
                self.boot_sweep = 1.0 - (1.0 - u) * (1.0 - u);
            } else if self.boot_elapsed_s < 1.20 {
                let u = ((self.boot_elapsed_s - 0.55) / 0.65).clamp(0.0, 1.0);
                self.boot_sweep = 1.0 - u * u * (3.0 - 2.0 * u);
            } else {
                self.boot_sweep = 0.0;
                self.boot_done = true;
            }
        } else {
            self.boot_sweep = 0.0;
            self.boot_done = true;
        }

        self.turn_phase = (self.turn_phase + safe_dt * 1.8).fract();
        let e_rate = 0.8 + (self.disp_power.abs() / 1800.0).min(2.5);
        self.energy_phase = (self.energy_phase + safe_dt * e_rate).fract();
        self.charge_phase = (self.charge_phase + safe_dt * 0.7).fract();
        let w_rate = 0.4 + (self.disp_speed / 20.0).min(4.0);
        self.warp_phase = (self.warp_phase + safe_dt * w_rate).fract();
        self.ota_wave_phase = (self.ota_wave_phase + safe_dt * 1.15).fract();

        self.hypermi_time_s += safe_dt;
        let nitro_tgt = if hypermi_is_full_boost(st) { 1.0 } else { 0.0 };
        self.hypermi_nitro_mix = exp_ease(self.hypermi_nitro_mix, nitro_tgt, safe_dt, 0.14);
        let p_tgt = hypermi_target_pillar_rgb(st, self.disp_power);
        for ch in 0..3 {
            self.hypermi_pillar_rgb[ch] = exp_ease(self.hypermi_pillar_rgb[ch], p_tgt[ch], safe_dt, 0.14);
        }
        self.hist_sample_timer += safe_dt;
        if self.hist_sample_timer >= 0.12 {
            self.hist_sample_timer = 0.0;
            self.power_history.push(self.disp_power);
            if self.power_history.len() > 64 {
                self.power_history.remove(0);
            }
        }
    }
}
