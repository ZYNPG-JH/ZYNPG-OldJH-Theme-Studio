use crate::schema::{SchemaError, ThemeSpec};
use md5::{Digest, Md5};
use std::io::{Cursor, Read, Write};
use thiserror::Error;
use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipArchive, ZipWriter};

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
    theme.validate()?;
    let mut normalized = theme.clone();
    if normalized.schema_version < 2 {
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
}

pub fn unpack_ztheme_bytes(zip_bytes: &[u8]) -> Result<UnpackedThemePackage, PackageError> {
    let cur = Cursor::new(zip_bytes);
    let mut zr = ZipArchive::new(cur)?;

    let mut theme_opt: Option<ThemeSpec> = None;
    let mut bg_png = None;
    let mut preview_png = None;
    let mut boot_logo_png = None;

    for i in 0..zr.len() {
        let mut f = zr.by_index(i)?;
        let name = f.name().rsplit('/').next().unwrap_or(f.name()).to_string();
        let mut buf = Vec::new();
        f.read_to_end(&mut buf)?;
        if name == "theme.json" {
            let t: ThemeSpec = serde_json::from_slice(&buf)?;
            t.validate()?;
            theme_opt = Some(t);
        } else if name == "bg.png" {
            bg_png = Some(buf);
        } else if name == "preview.png" {
            preview_png = Some(buf);
        } else if name == "boot_logo.png" {
            boot_logo_png = Some(buf);
        }
    }

    let theme = theme_opt.ok_or(PackageError::MissingThemeJson)?;
    Ok(UnpackedThemePackage {
        theme,
        bg_png,
        preview_png,
        boot_logo_png,
    })
}
