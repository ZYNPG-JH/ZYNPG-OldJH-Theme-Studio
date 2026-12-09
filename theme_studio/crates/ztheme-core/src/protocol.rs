use crate::package::md5_hex;
use crate::telemetry::Ae5iTelemetry;
use serde::{Deserialize, Serialize};
use std::io::{Read, Write};
use std::net::{Shutdown, TcpStream};
use std::time::Duration;
use thiserror::Error;

pub const MSG_WALLPAPER_START: u32 = 0x10000043;
pub const MSG_WALLPAPER_START_ACK: u32 = 0x80000043;
pub const MSG_WALLPAPER_DATA: u32 = 0x10000044;
pub const MSG_WALLPAPER_END: u32 = 0x10000045;
pub const MSG_WALLPAPER_END_ACK: u32 = 0x80000045;
pub const MSG_WALLPAPER_VERIFY: u32 = 0x10000046;
pub const MSG_WALLPAPER_VERIFY_ACK: u32 = 0x80000046;

pub const MSG_THEME_LIST_REQ: u32 = 0x10000051;
pub const MSG_THEME_LIST_ACK: u32 = 0x80000051;
pub const MSG_THEME_SELECT_REQ: u32 = 0x10000052;
pub const MSG_THEME_SELECT_ACK: u32 = 0x80000052;
pub const MSG_THEME_PUSH_START: u32 = 0x10000053;
pub const MSG_THEME_PUSH_START_ACK: u32 = 0x80000053;
pub const MSG_THEME_PUSH_DATA: u32 = 0x10000054;
pub const MSG_THEME_PUSH_END: u32 = 0x10000055;
pub const MSG_THEME_PUSH_END_ACK: u32 = 0x80000055;
pub const MSG_THEME_DELETE_REQ: u32 = 0x10000056;
pub const MSG_THEME_DELETE_ACK: u32 = 0x80000056;
pub const MSG_THEME_SIM_TELEMETRY: u32 = 0x10000057;
pub const MSG_THEME_SIM_TELEMETRY_ACK: u32 = 0x80000057;
pub const MSG_THEME_PREVIEW_BOOT: u32 = 0x10000058;
pub const MSG_THEME_PREVIEW_BOOT_ACK: u32 = 0x80000058;

#[derive(Debug, Error)]
pub enum ProtoError {
    #[error("网络连接或读写失败: {0}")]
    Io(#[from] std::io::Error),
    #[error("JSON 解析错误: {0}")]
    Json(#[from] serde_json::Error),
    #[error("车机拒绝请求 ({0})")]
    Rejected(String),
}

#[derive(Debug, Clone, Deserialize, Serialize)]
pub struct RemoteThemeSummary {
    pub id: String,
    pub name: String,
    pub layout: String,
    #[serde(default)]
    pub author: String,
    #[serde(default)]
    pub builtin: bool,
    #[serde(default)]
    pub has_bg: bool,
}

#[derive(Debug, Clone, Deserialize, Serialize)]
pub struct RemoteThemeListResponse {
    pub code: i32,
    pub active_id: String,
    #[serde(default)]
    pub mode: String,
    #[serde(default)]
    pub schema_version: u32,
    #[serde(default)]
    pub firmware: String,
    #[serde(default)]
    pub themes: Vec<RemoteThemeSummary>,
}

fn connect_with_timeout(host: &str, port: u16, timeout: Duration) -> Result<TcpStream, ProtoError> {
    use std::net::ToSocketAddrs;
    let addr = format!("{host}:{port}")
        .to_socket_addrs()?
        .next()
        .ok_or_else(|| std::io::Error::new(std::io::ErrorKind::InvalidInput, "invalid address"))?;
    let s = TcpStream::connect_timeout(&addr, timeout)?;
    s.set_nodelay(true)?;
    s.set_read_timeout(Some(Duration::from_secs(20)))?;
    s.set_write_timeout(Some(Duration::from_secs(20)))?;
    Ok(s)
}

pub fn write_msg_frame(s: &mut TcpStream, flag0: u8, flag1: u8, msg_type: u32, body: &[u8]) -> Result<(), ProtoError> {
    let mut hdr = [0u8; 10];
    hdr[0] = flag0;
    hdr[1] = flag1;
    hdr[2..6].copy_from_slice(&msg_type.to_be_bytes());
    hdr[6..10].copy_from_slice(&(body.len() as u32).to_be_bytes());
    s.write_all(&hdr)?;
    if !body.is_empty() {
        s.write_all(body)?;
    }
    s.flush()?;
    Ok(())
}

pub fn read_msg_frame(s: &mut TcpStream) -> Result<(u8, u8, u32, Vec<u8>), ProtoError> {
    let mut hdr = [0u8; 10];
    s.read_exact(&mut hdr)?;
    let msg_type = u32::from_be_bytes([hdr[2], hdr[3], hdr[4], hdr[5]]);
    let body_len = u32::from_be_bytes([hdr[6], hdr[7], hdr[8], hdr[9]]) as usize;
    if body_len > 16 * 1024 * 1024 {
        return Err(ProtoError::Rejected(format!("frame too large: {body_len}")));
    }
    let mut body = vec![0u8; body_len];
    if body_len > 0 {
        s.read_exact(&mut body)?;
    }
    Ok((hdr[0], hdr[1], msg_type, body))
}

pub fn list_themes(host: &str, port: u16) -> Result<RemoteThemeListResponse, ProtoError> {
    let mut s = connect_with_timeout(host, port, Duration::from_secs(5))?;
    write_msg_frame(&mut s, 0, 2, MSG_THEME_LIST_REQ, b"{}")?;
    let (_f0, _f1, rtype, body) = read_msg_frame(&mut s)?;
    if rtype != MSG_THEME_LIST_ACK {
        return Err(ProtoError::Rejected(format!("unexpected msg 0x{rtype:08x}")));
    }
    let resp: RemoteThemeListResponse = serde_json::from_slice(&body)?;
    Ok(resp)
}

pub fn select_theme(host: &str, port: u16, id: &str) -> Result<(), ProtoError> {
    let mut s = connect_with_timeout(host, port, Duration::from_secs(5))?;
    let payload = serde_json::json!({ "id": id }).to_string();
    write_msg_frame(&mut s, 0, 2, MSG_THEME_SELECT_REQ, payload.as_bytes())?;
    let (_f0, _f1, _rtype, body) = read_msg_frame(&mut s)?;
    let val: serde_json::Value = serde_json::from_slice(&body)?;
    if val.get("code").and_then(|v| v.as_i64()).unwrap_or(3) != 0 {
        return Err(ProtoError::Rejected(String::from_utf8_lossy(&body).to_string()));
    }
    Ok(())
}

pub fn push_theme(
    host: &str,
    port: u16,
    id: &str,
    zip_bytes: &[u8],
    activate: bool,
) -> Result<String, ProtoError> {
    let md5 = md5_hex(zip_bytes);
    let mut s = connect_with_timeout(host, port, Duration::from_secs(5))?;
    let start_json = serde_json::json!({
        "id": id,
        "fileSize": zip_bytes.len(),
        "md5": md5,
        "activate": if activate { "true" } else { "false" },
    })
    .to_string();
    write_msg_frame(&mut s, 0, 2, MSG_THEME_PUSH_START, start_json.as_bytes())?;
    let (_f0, _f1, _rt, ack_body) = read_msg_frame(&mut s)?;
    let ack: serde_json::Value = serde_json::from_slice(&ack_body)?;
    if ack.get("code").and_then(|v| v.as_i64()).unwrap_or(3) != 0 {
        return Err(ProtoError::Rejected(String::from_utf8_lossy(&ack_body).to_string()));
    }

    for chunk in zip_bytes.chunks(32 * 1024) {
        write_msg_frame(&mut s, 0, 0, MSG_THEME_PUSH_DATA, chunk)?;
    }

    write_msg_frame(&mut s, 0, 2, MSG_THEME_PUSH_END, b"{}")?;
    let (_f0, _f1, _rt2, end_body) = read_msg_frame(&mut s)?;
    let end_val: serde_json::Value = serde_json::from_slice(&end_body)?;
    if end_val.get("code").and_then(|v| v.as_i64()).unwrap_or(3) != 0 {
        return Err(ProtoError::Rejected(String::from_utf8_lossy(&end_body).to_string()));
    }
    Ok(md5)
}

pub fn push_sim_telemetry(host: &str, port: u16, t: &Ae5iTelemetry) -> Result<(), ProtoError> {
    let mut s = connect_with_timeout(host, port, Duration::from_secs(3))?;
    let body = serde_json::json!({
        "speed_kmh": t.speed_kmh,
        "power_w": t.power_w,
        "soc_pct": t.soc_pct,
        "batt_voltage_v": t.batt_voltage_v,
        "gear": t.gear,
        "driving_mode": t.driving_mode,
        "front_bar": if t.front_tpms_valid { t.front_bar } else { 0.0 },
        "rear_bar": if t.rear_tpms_valid { t.rear_bar } else { 0.0 },
    })
    .to_string();
    write_msg_frame(&mut s, 0, 2, MSG_THEME_SIM_TELEMETRY, body.as_bytes())?;
    let _ = read_msg_frame(&mut s)?;
    Ok(())
}

pub fn reset_theme(host: &str, port: u16) -> Result<(), ProtoError> {
    let mut s = connect_with_timeout(host, port, Duration::from_secs(5))?;
    write_msg_frame(&mut s, 0, 2, MSG_THEME_DELETE_REQ, br#"{"id":"active"}"#)?;
    let (_f0, _f1, _rtype, body) = read_msg_frame(&mut s)?;
    let val: serde_json::Value = serde_json::from_slice(&body)?;
    if val.get("code").and_then(|v| v.as_i64()).unwrap_or(3) != 0 {
        return Err(ProtoError::Rejected(String::from_utf8_lossy(&body).to_string()));
    }
    Ok(())
}

pub fn preview_boot_anim(host: &str, port: u16) -> Result<(), ProtoError> {
    let mut s = connect_with_timeout(host, port, Duration::from_secs(5))?;
    write_msg_frame(&mut s, 0, 2, MSG_THEME_PREVIEW_BOOT, b"{}")?;
    let (_f0, _f1, _rtype, body) = read_msg_frame(&mut s)?;
    let val: serde_json::Value = serde_json::from_slice(&body)?;
    if val.get("code").and_then(|v| v.as_i64()).unwrap_or(3) != 0 {
        return Err(ProtoError::Rejected(String::from_utf8_lossy(&body).to_string()));
    }
    Ok(())
}

/// Pushes a 128 MB OTA image to AE5i `:10086` with SHUT_WR + EOF + fresh-socket `OTA` trigger.
pub fn push_ota_pack<F: FnMut(u64, u64)>(
    host: &str,
    port: u16,
    pack_bytes: &[u8],
    trigger_ota: bool,
    mut on_progress: F,
) -> Result<(), ProtoError> {
    let mut s = connect_with_timeout(host, port, Duration::from_secs(5))?;
    let size_le = (pack_bytes.len() as u64).to_le_bytes();
    s.write_all(&size_le)?;
    s.flush()?;
    std::thread::sleep(Duration::from_millis(1000));

    let mut name_buf = [0u8; 32];
    let fname = b"GEMINI_PACK.BIN";
    name_buf[..fname.len()].copy_from_slice(fname);
    s.write_all(&name_buf)?;
    s.flush()?;
    std::thread::sleep(Duration::from_millis(1000));

    let total = pack_bytes.len() as u64;
    let mut sent = 0u64;
    for chunk in pack_bytes.chunks(256 * 1024) {
        s.write_all(chunk)?;
        sent += chunk.len() as u64;
        on_progress(sent, total);
    }
    s.flush()?;
    s.shutdown(Shutdown::Write)?;

    let mut sink = [0u8; 256];
    let _ = s.read(&mut sink);
    drop(s);

    if trigger_ota {
        std::thread::sleep(Duration::from_millis(600));
        let mut s2 = connect_with_timeout(host, port, Duration::from_secs(5))?;
        s2.write_all(b"OTA")?;
        s2.flush()?;
    }
    Ok(())
}
