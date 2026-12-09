use crate::schema::{SchemaError, ThemeSpec};
use md5::{Digest, Md5};
use std::collections::BTreeMap;
use std::io::{Cursor, Read, Write};
use thiserror::Error;
use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipArchive, ZipWriter};

const MAX_CANVAS_ASSETS: usize = 16;
const MAX_CANVAS_ASSET_BYTES: usize = 512 * 1024;
const PNG_SIG: [u8; 8] = [0x89, b'P', b'N', b'G', b'\r', b'\n', 0x1A, b'\n'];

#[derive(Debug, Error)]
pub enum PackageError {
    #[error("主题校验失败: {0}")]
    Schema(#[from] SchemaError),
    #[error("JSON 序列化/解析失败: {0}")]
    Json(#[from] serde_json::Error),
    #[error("ZIP 读写失败: {0}")]
    Zip(#[from] zip::result::ZipError),
    #[error("IO 错误: {0}")]
    Io(#[from] std::io::Error),
    #[error("主题包缺少 theme.json")]
    MissingThemeJson,
    #[error("素材校验失败: {0}")]
    InvalidAsset(String),
}

pub struct BuiltThemePackage {
    pub zip_bytes: Vec<u8>,
    pub md5_hex: String,
    pub theme: ThemeSpec,
}

pub fn md5_hex(bytes: &[u8]) -> String {
    let mut h = Md5::new();
    h.update(bytes);
    let dig = h.finalize();
    dig.iter().map(|b| format!("{b:02x}")).collect()
}

pub fn build_ztheme_bytes(
    theme: &ThemeSpec,
    bg_png: Option<&[u8]>,
    preview_png: Option<&[u8]>,
) -> Result<BuiltThemePackage, PackageError> {
    build_ztheme_v2_bytes(theme, bg_png, preview_png, None)
}

pub fn build_ztheme_v2_bytes(
    theme: &ThemeSpec,
    bg_png: Option<&[u8]>,
    preview_png: Option<&[u8]>,
    boot_logo_png: Option<&[u8]>,
) -> Result<BuiltThemePackage, PackageError> {
    build_ztheme_v3_bytes(theme, bg_png, preview_png, boot_logo_png, &BTreeMap::new())
}

fn is_safe_asset_path(p: &str) -> bool {
    let Some(rest) = p.strip_prefix("assets/") else {
        return false;
    };
    rest.len() > 4
        && rest.len() <= 64
        && rest.ends_with(".png")
        && !rest.contains("..")
        && rest
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-' || b == b'.')
}

pub fn build_ztheme_v3_bytes(
    theme: &ThemeSpec,
    bg_png: Option<&[u8]>,
    preview_png: Option<&[u8]>,
    boot_logo_png: Option<&[u8]>,
    assets: &BTreeMap<String, Vec<u8>>,
) -> Result<BuiltThemePackage, PackageError> {
    theme.validate()?;
    if assets.len() > MAX_CANVAS_ASSETS {
        return Err(PackageError::InvalidAsset(format!(
            "assets 最多允许 {} 个 PNG，当前 {}",
            MAX_CANVAS_ASSETS,
            assets.len()
        )));
    }
    for (k, bytes) in assets {
        if !is_safe_asset_path(k) {
            return Err(PackageError::InvalidAsset(format!("非法素材路径 `{k}`")));
        }
        if bytes.len() > MAX_CANVAS_ASSET_BYTES {
            return Err(PackageError::InvalidAsset(format!(
                "`{k}` 大小 {}B 超过 512KiB 上限",
                bytes.len()
            )));
        }
        if !bytes.starts_with(&PNG_SIG) {
            return Err(PackageError::InvalidAsset(format!("`{k}` 不是有效 PNG")));
        }
    }

    let mut normalized = theme.clone();
    if normalized.layout == "custom_canvas"
        || !normalized.canvas_elements.is_empty()
        || !assets.is_empty()
    {
        if normalized.schema_version < 3 {
            normalized.schema_version = 3;
        }
    } else if normalized.schema_version < 2 {
        normalized.schema_version = 2;
    }
    let json_bytes = serde_json::to_vec_pretty(&normalized)?;

    let mut cur = Cursor::new(Vec::new());
    {
        let mut zw = ZipWriter::new(&mut cur);
        let opts = SimpleFileOptions::default().compression_method(CompressionMethod::Deflated);
        zw.start_file("theme.json", opts)?;
        zw.write_all(&json_bytes)?;
        if let Some(bg) = bg_png {
            zw.start_file("bg.png", opts)?;
            zw.write_all(bg)?;
        }
        if let Some(pv) = preview_png {
            zw.start_file("preview.png", opts)?;
            zw.write_all(pv)?;
        }
        if let Some(logo) = boot_logo_png {
            zw.start_file("boot_logo.png", opts)?;
            zw.write_all(logo)?;
        }
        for (path, bytes) in assets {
            zw.start_file(path, opts)?;
            zw.write_all(bytes)?;
        }
        zw.finish()?;
    }

    let zip_bytes = cur.into_inner();
    let md5_hex = md5_hex(&zip_bytes);
    Ok(BuiltThemePackage {
        zip_bytes,
        md5_hex,
        theme: normalized,
    })
}

pub struct UnpackedThemePackage {
    pub theme: ThemeSpec,
    pub bg_png: Option<Vec<u8>>,
    pub preview_png: Option<Vec<u8>>,
    pub boot_logo_png: Option<Vec<u8>>,
    pub assets: BTreeMap<String, Vec<u8>>,
}

pub fn unpack_ztheme_bytes(zip_bytes: &[u8]) -> Result<UnpackedThemePackage, PackageError> {
    let cur = Cursor::new(zip_bytes);
    let mut zr = ZipArchive::new(cur)?;

    let mut theme_opt: Option<ThemeSpec> = None;
    let mut bg_png = None;
    let mut preview_png = None;
    let mut boot_logo_png = None;
    let mut assets = BTreeMap::new();

    for i in 0..zr.len() {
        let mut f = zr.by_index(i)?;
        let full_name = f.name().to_string();
        let name = full_name.rsplit('/').next().unwrap_or(&full_name).to_string();
        let mut buf = Vec::new();
        f.read_to_end(&mut buf)?;
        if full_name == "theme.json" || name == "theme.json" {
            let t: ThemeSpec = serde_json::from_slice(&buf)?;
            t.validate()?;
            theme_opt = Some(t);
        } else if full_name == "bg.png" || name == "bg.png" {
            bg_png = Some(buf);
        } else if full_name == "preview.png" || name == "preview.png" {
            preview_png = Some(buf);
        } else if full_name == "boot_logo.png" || name == "boot_logo.png" {
            boot_logo_png = Some(buf);
        } else if is_safe_asset_path(&full_name) {
            assets.insert(full_name, buf);
        }
    }

    let theme = theme_opt.ok_or(PackageError::MissingThemeJson)?;
    Ok(UnpackedThemePackage {
        theme,
        bg_png,
        preview_png,
        boot_logo_png,
        assets,
    })
}
