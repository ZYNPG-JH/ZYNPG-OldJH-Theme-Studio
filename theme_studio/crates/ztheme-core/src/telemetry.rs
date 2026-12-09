use serde::{Deserialize, Serialize};

/// Stock-aligned AE5i telemetry model mirroring `minidash/src/vehicle_state.h` and `kb/31`.
#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct Ae5iTelemetry {
    pub speed_kmh: f32,
    pub max_speed_kmh: f32,
    pub avg_speed_kmh: f32,

    pub soc_pct: i32,
    pub soc_valid: bool,
    pub batt1_soc: i32,
    pub batt2_soc: i32,

    pub power_w: i32,
    pub min_regen_w: i32,
    pub peak_power_w: i32,
    pub charging_time_min: i32,

    pub odo_km: f32,
    pub trip_km: f32,
    pub trip2_km: f32,
    pub range_km: f32,
    pub range_valid: bool,

    pub clock_hour: u8,
    pub clock_min: u8,
    pub rtc_valid: bool,

    pub front_bar: f32,
    pub front_temp_c: i32,
    pub front_tpms_valid: bool,
    pub rear_bar: f32,
    pub rear_temp_c: i32,
    pub rear_tpms_valid: bool,

    /// 0=P, 1=D, 2=R
    pub gear: u8,
    /// 0=ECO, 1=SPORT, 2=STREET, 3=ASSIST
    pub driving_mode: u8,
    pub auto_hold: bool,

    pub motor_rpm: i32,
    pub batt_voltage_v: f32,
    pub batt_current_a: f32,
    pub batt_12v_v: f32,
    pub batt_temp_c: f32,
    pub motor_temp_c: i32,
    pub trip1_drive_h: i32,
    pub trip1_drive_m: i32,

    // Telltales (0x2170951E)
    pub lamp_turn_left: bool,
    pub lamp_turn_right: bool,
    pub lamp_low_beam: bool,
    pub lamp_high_beam: bool,
    pub lamp_ready: bool,
    pub lamp_side_stand: bool,
    pub lamp_cruise: bool,
    pub lamp_charging: bool,
    pub lamp_fault: bool,
    pub lamp_ble_key: bool,

    // Riding / P-gear popups (0x21709605)
    pub alert_text: String,

    pub live_cfcp: bool,
    pub dash_info_page: u8,
    pub active_proto: u8,
    pub proj_session_connected: bool,

    // SoftAP OTA overlay simulation
    pub ota_active: bool,
    pub ota_stage: u8,
    pub ota_progress: i32,
    pub ota_bytes_rx: u64,
    pub ota_bytes_total: u64,
    pub ota_speed_kbps: f32,
    pub ota_status_text: String,

    pub toast_text: String,
}

impl Default for Ae5iTelemetry {
    fn default() -> Self {
        Self::city_cruise()
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ScenarioPreset {
    Parked,
    CityCruise,
    SportSprint,
    RegenBrake,
    Charging,
    AlertBanner,
    OtaFlashing,
}

impl ScenarioPreset {
    pub const ALL: [ScenarioPreset; 7] = [
        ScenarioPreset::Parked,
        ScenarioPreset::CityCruise,
        ScenarioPreset::SportSprint,
        ScenarioPreset::RegenBrake,
        ScenarioPreset::Charging,
        ScenarioPreset::AlertBanner,
        ScenarioPreset::OtaFlashing,
    ];

    pub fn label(self) -> &'static str {
        match self {
            Self::Parked => "P档驻车",
            Self::CityCruise => "城市巡航",
            Self::SportSprint => "SPORT冲刺",
            Self::RegenBrake => "动能回收",
            Self::Charging => "充电呼吸",
            Self::AlertBanner => "解P档警示",
            Self::OtaFlashing => "OTA刷写",
        }
    }
}

impl Ae5iTelemetry {
    pub fn from_preset(preset: ScenarioPreset) -> Self {
        let mut t = Self::city_cruise();
        match preset {
            ScenarioPreset::Parked => {
                t.speed_kmh = 0.0;
                t.power_w = 0;
                t.motor_rpm = 0;
                t.gear = 0;
                t.lamp_ready = false;
                t.lamp_side_stand = true;
                t.batt_current_a = 0.4;
            }
            ScenarioPreset::CityCruise => {}
            ScenarioPreset::SportSprint => {
                t.speed_kmh = 74.0;
                t.max_speed_kmh = 76.2;
                t.power_w = 3420;
                t.peak_power_w = 3680;
                t.driving_mode = 1;
                t.motor_rpm = 1120;
                t.batt_current_a = 65.4;
                t.lamp_turn_left = true;
                t.lamp_high_beam = true;
            }
            ScenarioPreset::RegenBrake => {
                t.speed_kmh = 52.0;
                t.power_w = -820;
                t.min_regen_w = -820;
                t.batt_current_a = -15.6;
                t.driving_mode = 2;
                t.motor_rpm = 780;
                t.lamp_cruise = true;
            }
            ScenarioPreset::Charging => {
                t.speed_kmh = 0.0;
                t.power_w = -640;
                t.gear = 0;
                t.lamp_ready = false;
                t.lamp_charging = true;
                t.charging_time_min = 42;
                t.soc_pct = 68;
                t.batt_current_a = -12.2;
            }
            ScenarioPreset::AlertBanner => {
                t.speed_kmh = 0.0;
                t.power_w = 0;
                t.gear = 0;
                t.lamp_ready = false;
                t.lamp_side_stand = true;
                t.alert_text = "解除 P 档失败，请检查边撑与坐垫".into();
            }
            ScenarioPreset::OtaFlashing => {
                t.speed_kmh = 0.0;
                t.power_w = 0;
                t.gear = 0;
                t.lamp_ready = false;
                t.ota_active = true;
                t.ota_stage = 1;
                t.ota_progress = 64;
                t.ota_bytes_rx = 82_418_073;
                t.ota_bytes_total = 128_094_208;
                t.ota_speed_kbps = 3420.0;
                t.ota_status_text = "正在接收固件 78.6 / 122.2 MB (3.34 MB/s)".into();
            }
        }
        t
    }

    pub fn city_cruise() -> Self {
        Self {
            speed_kmh: 46.0,
            max_speed_kmh: 64.5,
            avg_speed_kmh: 35.2,
            soc_pct: 82,
            soc_valid: true,
            batt1_soc: 84,
            batt2_soc: 80,
            power_w: 1680,
            min_regen_w: -720,
            peak_power_w: 3250,
            charging_time_min: -1,
            odo_km: 1234.5,
            trip_km: 28.9,
            trip2_km: 15.6,
            range_km: 66.0,
            range_valid: true,
            clock_hour: 16,
            clock_min: 14,
            rtc_valid: true,
            front_bar: 2.4,
            front_temp_c: 25,
            front_tpms_valid: true,
            rear_bar: 2.6,
            rear_temp_c: 30,
            rear_tpms_valid: true,
            gear: 1,
            driving_mode: 0,
            auto_hold: true,
            motor_rpm: 680,
            batt_voltage_v: 52.4,
            batt_current_a: 32.1,
            batt_12v_v: 13.4,
            batt_temp_c: 28.0,
            motor_temp_c: 41,
            trip1_drive_h: 1,
            trip1_drive_m: 24,
            lamp_turn_left: false,
            lamp_turn_right: false,
            lamp_low_beam: true,
            lamp_high_beam: false,
            lamp_ready: true,
            lamp_side_stand: false,
            lamp_cruise: false,
            lamp_charging: false,
            lamp_fault: false,
            lamp_ble_key: true,
            alert_text: String::new(),
            live_cfcp: true,
            dash_info_page: 0,
            active_proto: 1,
            proj_session_connected: true,
            ota_active: false,
            ota_stage: 0,
            ota_progress: 0,
            ota_bytes_rx: 0,
            ota_bytes_total: 128_094_208,
            ota_speed_kbps: 0.0,
            ota_status_text: "等待客户端连接热点推送升级包...".into(),
            toast_text: String::new(),
        }
    }
}
