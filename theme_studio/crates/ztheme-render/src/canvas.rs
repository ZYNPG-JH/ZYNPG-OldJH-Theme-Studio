use fontdue::{Font, FontSettings};
use std::collections::HashMap;
use std::f32::consts::PI;
use std::fs;
use std::io::Cursor;
use std::path::Path;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TextAlign {
    Left,
    Center,
    Right,
}

#[derive(Hash, PartialEq, Eq, Clone, Copy)]
struct GlyphKey {
    ch: char,
    px_x10: u32,
    bold: bool,
}

struct CachedGlyph {
    metrics: fontdue::Metrics,
    bitmap: Vec<u8>,
}

pub struct FontBank {
    bold: Option<Font>,
    medium: Option<Font>,
    cache: HashMap<GlyphKey, CachedGlyph>,
}

impl Default for FontBank {
    fn default() -> Self {
        Self::load_default()
    }
}

impl FontBank {
    pub fn load_default() -> Self {
        let mut bold_candidates: Vec<String> = Vec::new();
        if let Ok(p) = std::env::var("ZTHEME_FONT_BOLD") {
            bold_candidates.push(p);
        }
        bold_candidates.extend([
            "fonts/Alibaba-PuHuiTi-Bold.ttf".into(),
            r"C:\Windows\Fonts\msyhbd.ttc".into(),
            r"C:\Windows\Fonts\arialbd.ttf".into(),
            r"C:\Windows\Fonts\segoeui.ttf".into(),
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc".into(),
            "/usr/share/fonts/truetype/noto/NotoSansCJK-Bold.ttc".into(),
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf".into(),
            "/System/Library/Fonts/PingFang.ttc".into(),
            "/System/Library/Fonts/Helvetica.ttc".into(),
        ]);
        let mut med_candidates: Vec<String> = Vec::new();
        if let Ok(p) = std::env::var("ZTHEME_FONT_MEDIUM") {
            med_candidates.push(p);
        }
        med_candidates.extend([
            "fonts/Alibaba-PuHuiTi-Medium.ttf".into(),
            "fonts/Alibaba-PuHuiTi-Regular.ttf".into(),
            r"C:\Windows\Fonts\msyh.ttc".into(),
            r"C:\Windows\Fonts\arial.ttf".into(),
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc".into(),
            "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc".into(),
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf".into(),
            "/System/Library/Fonts/PingFang.ttc".into(),
            "/System/Library/Fonts/Helvetica.ttc".into(),
        ]);
        let load_first = |paths: &[String]| -> Option<Font> {
            for p in paths {
                if let Ok(bytes) = fs::read(p) {
                    if let Ok(f) = Font::from_bytes(bytes, FontSettings::default()) {
                        return Some(f);
                    }
                }
            }
            None
        };
        let bold = load_first(&bold_candidates);
        let medium = load_first(&med_candidates).or_else(|| {
            bold_candidates
                .iter()
                .find_map(|p| fs::read(p).ok().and_then(|b| Font::from_bytes(b, FontSettings::default()).ok()))
        });
        Self {
            bold,
            medium,
            cache: HashMap::new(),
        }
    }

    pub fn from_font_bytes(bold_bytes: Option<&[u8]>, med_bytes: Option<&[u8]>) -> Self {
        let bold = bold_bytes.and_then(|b| Font::from_bytes(b, FontSettings::default()).ok());
        let medium = med_bytes.and_then(|b| Font::from_bytes(b, FontSettings::default()).ok());
        Self {
            bold,
            medium,
            cache: HashMap::new(),
        }
    }

    fn rasterize(&mut self, ch: char, px: f32, bold: bool) -> Option<&CachedGlyph> {
        let key = GlyphKey {
            ch,
            px_x10: (px * 10.0).round() as u32,
            bold,
        };
        if !self.cache.contains_key(&key) {
            let font = if bold {
                self.bold.as_ref().or(self.medium.as_ref())
            } else {
                self.medium.as_ref().or(self.bold.as_ref())
            }?;
            let (metrics, bitmap) = font.rasterize(ch, px);
            self.cache.insert(key, CachedGlyph { metrics, bitmap });
        }
        self.cache.get(&key)
    }

    pub fn measure_width(&mut self, text: &str, px: f32, bold: bool) -> f32 {
        let mut w = 0.0f32;
        for ch in text.chars() {
            if let Some(g) = self.rasterize(ch, px, bold) {
                w += g.metrics.advance_width;
            } else {
                w += px * 0.55;
            }
        }
        w
    }
}

pub struct Canvas {
    pub width: usize,
    pub height: usize,
    pub rgba: Vec<u8>,
}

impl Canvas {
    pub fn new(width: usize, height: usize) -> Self {
        Self {
            width,
            height,
            rgba: vec![0; width * height * 4],
        }
    }

    #[inline]
    pub fn blend_pixel(&mut self, x: i32, y: i32, color: [u8; 4]) {
        if x < 0 || y < 0 || x >= self.width as i32 || y >= self.height as i32 || color[3] == 0 {
            return;
        }
        let idx = ((y as usize) * self.width + (x as usize)) * 4;
        let a = color[3] as f32 / 255.0;
        let inv = 1.0 - a;
        self.rgba[idx] = (color[0] as f32 * a + self.rgba[idx] as f32 * inv).round() as u8;
        self.rgba[idx + 1] = (color[1] as f32 * a + self.rgba[idx + 1] as f32 * inv).round() as u8;
        self.rgba[idx + 2] = (color[2] as f32 * a + self.rgba[idx + 2] as f32 * inv).round() as u8;
        self.rgba[idx + 3] = 255;
    }

    pub fn clear_grad_v(&mut self, top: [u8; 4], bottom: [u8; 4]) {
        let h = self.height.max(2) as f32;
        for y in 0..self.height {
            let t = y as f32 / (h - 1.0);
            let r = (top[0] as f32 * (1.0 - t) + bottom[0] as f32 * t).round() as u8;
            let g = (top[1] as f32 * (1.0 - t) + bottom[1] as f32 * t).round() as u8;
            let b = (top[2] as f32 * (1.0 - t) + bottom[2] as f32 * t).round() as u8;
            let row = y * self.width * 4;
            for x in 0..self.width {
                let i = row + x * 4;
                self.rgba[i] = r;
                self.rgba[i + 1] = g;
                self.rgba[i + 2] = b;
                self.rgba[i + 3] = 255;
            }
        }
    }

    pub fn blit_png_cover(&mut self, png_bytes: &[u8], alpha: f32, dim: f32) {
        let Ok(dec) = png::Decoder::new(Cursor::new(png_bytes)).read_info() else {
            return;
        };
        let mut reader = dec;
        let mut buf = vec![0; reader.output_buffer_size()];
        let Ok(info) = reader.next_frame(&mut buf) else {
            return;
        };
        let sw = info.width as usize;
        let sh = info.height as usize;
        if sw == 0 || sh == 0 {
            return;
        }
        let channels = match info.color_type {
            png::ColorType::Rgba => 4,
            png::ColorType::Rgb => 3,
            png::ColorType::GrayscaleAlpha => 2,
            png::ColorType::Grayscale => 1,
            _ => return,
        };
        let src = &buf[..info.buffer_size()];
        let eff_alpha = alpha.clamp(0.0, 1.0) * (1.0 - dim.clamp(0.0, 0.95));
        for y in 0..self.height {
            let sy = (y * sh / self.height).min(sh - 1);
            for x in 0..self.width {
                let sx = (x * sw / self.width).min(sw - 1);
                let si = (sy * sw + sx) * channels;
                let (r, g, b, sa) = match channels {
                    4 => (src[si], src[si + 1], src[si + 2], src[si + 3] as f32 / 255.0),
                    3 => (src[si], src[si + 1], src[si + 2], 1.0),
                    2 => (src[si], src[si], src[si], src[si + 1] as f32 / 255.0),
                    _ => (src[si], src[si], src[si], 1.0),
                };
                let a = (eff_alpha * sa * 255.0).round().clamp(0.0, 255.0) as u8;
                self.blend_pixel(x as i32, y as i32, [r, g, b, a]);
            }
        }
    }

    pub fn fill_rect(&mut self, x: f32, y: f32, w: f32, h: f32, color: [u8; 4]) {
        if w <= 0.0 || h <= 0.0 || color[3] == 0 {
            return;
        }
        let x0 = (x.floor() as i32).max(0);
        let y0 = (y.floor() as i32).max(0);
        let x1 = ((x + w).ceil() as i32).min(self.width as i32);
        let y1 = ((y + h).ceil() as i32).min(self.height as i32);
        for py in y0..y1 {
            for px in x0..x1 {
                self.blend_pixel(px, py, color);
            }
        }
    }

    pub fn fill_round_rect(&mut self, x: f32, y: f32, w: f32, h: f32, r: f32, color: [u8; 4]) {
        if w <= 0.0 || h <= 0.0 || color[3] == 0 {
            return;
        }
        let rad = r.min(w * 0.5).min(h * 0.5).max(0.0);
        let x0 = (x.floor() as i32 - 1).max(0);
        let y0 = (y.floor() as i32 - 1).max(0);
        let x1 = ((x + w).ceil() as i32 + 1).min(self.width as i32);
        let y1 = ((y + h).ceil() as i32 + 1).min(self.height as i32);
        for py in y0..y1 {
            let fy = py as f32 + 0.5;
            for px in x0..x1 {
                let fx = px as f32 + 0.5;
                let qx = (fx - (x + w * 0.5)).abs() - (w * 0.5 - rad);
                let qy = (fy - (y + h * 0.5)).abs() - (h * 0.5 - rad);
                let sdf = qx.max(0.0).hypot(qy.max(0.0)) + qx.max(qy).min(0.0) - rad;
                let cov = (0.5 - sdf).clamp(0.0, 1.0);
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    pub fn stroke_round_rect(
        &mut self,
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        r: f32,
        thickness: f32,
        color: [u8; 4],
    ) {
        if w <= 0.0 || h <= 0.0 || thickness <= 0.0 || color[3] == 0 {
            return;
        }
        let rad = r.min(w * 0.5).min(h * 0.5).max(0.0);
        let half_t = thickness * 0.5;
        let pad = half_t.ceil() as i32 + 1;
        let x0 = (x.floor() as i32 - pad).max(0);
        let y0 = (y.floor() as i32 - pad).max(0);
        let x1 = ((x + w).ceil() as i32 + pad).min(self.width as i32);
        let y1 = ((y + h).ceil() as i32 + pad).min(self.height as i32);
        for py in y0..y1 {
            let fy = py as f32 + 0.5;
            for px in x0..x1 {
                let fx = px as f32 + 0.5;
                let qx = (fx - (x + w * 0.5)).abs() - (w * 0.5 - rad);
                let qy = (fy - (y + h * 0.5)).abs() - (h * 0.5 - rad);
                let sdf = (qx.max(0.0).hypot(qy.max(0.0))) + qx.max(qy).min(0.0) - rad;
                let cov = (half_t + 0.5 - sdf.abs()).clamp(0.0, 1.0);
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    pub fn fill_circle(&mut self, cx: f32, cy: f32, r: f32, color: [u8; 4]) {
        if r <= 0.0 || color[3] == 0 {
            return;
        }
        let x0 = ((cx - r).floor() as i32 - 1).max(0);
        let y0 = ((cy - r).floor() as i32 - 1).max(0);
        let x1 = ((cx + r).ceil() as i32 + 1).min(self.width as i32);
        let y1 = ((cy + r).ceil() as i32 + 1).min(self.height as i32);
        for py in y0..y1 {
            let dy = py as f32 + 0.5 - cy;
            for px in x0..x1 {
                let dx = px as f32 + 0.5 - cx;
                let d = (dx * dx + dy * dy).sqrt();
                let cov = (r + 0.5 - d).clamp(0.0, 1.0);
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    pub fn draw_line_aa(&mut self, x1: f32, y1: f32, x2: f32, y2: f32, thickness: f32, color: [u8; 4]) {
        if thickness <= 0.0 || color[3] == 0 {
            return;
        }
        let half = thickness * 0.5;
        let pad = half.ceil() as i32 + 2;
        let bx0 = (x1.min(x2).floor() as i32 - pad).max(0);
        let by0 = (y1.min(y2).floor() as i32 - pad).max(0);
        let bx1 = (x1.max(x2).ceil() as i32 + pad).min(self.width as i32);
        let by1 = (y1.max(y2).ceil() as i32 + pad).min(self.height as i32);
        let vx = x2 - x1;
        let vy = y2 - y1;
        let len_sq = (vx * vx + vy * vy).max(1e-6);
        for py in by0..by1 {
            let fy = py as f32 + 0.5;
            for px in bx0..bx1 {
                let fx = px as f32 + 0.5;
                let t = (((fx - x1) * vx + (fy - y1) * vy) / len_sq).clamp(0.0, 1.0);
                let dx = fx - (x1 + t * vx);
                let dy = fy - (y1 + t * vy);
                let d = (dx * dx + dy * dy).sqrt();
                let cov = (half + 0.5 - d).clamp(0.0, 1.0);
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    /// Draws an anti-aliased circular arc using degrees clockwise from 3 o'clock (canvas coords: +y down).
    pub fn draw_thick_arc(
        &mut self,
        cx: f32,
        cy: f32,
        r: f32,
        thickness: f32,
        start_deg: f32,
        sweep_deg: f32,
        color: [u8; 4],
    ) {
        if sweep_deg.abs() < 0.2 || r <= 0.0 || thickness <= 0.0 || color[3] == 0 {
            return;
        }
        let steps = ((r * (sweep_deg.abs() * PI / 180.0)) / 2.2).ceil().clamp(8.0, 240.0) as usize;
        let mut prev_x = cx + r * (start_deg * PI / 180.0).cos();
        let mut prev_y = cy + r * (start_deg * PI / 180.0).sin();
        for i in 1..=steps {
            let ang = (start_deg + sweep_deg * (i as f32 / steps as f32)) * PI / 180.0;
            let nx = cx + r * ang.cos();
            let ny = cy + r * ang.sin();
            self.draw_line_aa(prev_x, prev_y, nx, ny, thickness, color);
            prev_x = nx;
            prev_y = ny;
        }
    }

    pub fn draw_text(
        &mut self,
        fonts: &mut FontBank,
        x: f32,
        y: f32,
        px: f32,
        color: [u8; 4],
        align: TextAlign,
        bold: bool,
        text: &str,
    ) {
        if text.is_empty() || color[3] == 0 {
            return;
        }
        let total_w = fonts.measure_width(text, px, bold);
        let mut pen_x = match align {
            TextAlign::Left => x,
            TextAlign::Center => x - total_w * 0.5,
            TextAlign::Right => x - total_w,
        };
        let baseline_y = y + px * 0.82;
        for ch in text.chars() {
            let Some(g) = fonts.rasterize(ch, px, bold) else {
                pen_x += px * 0.55;
                continue;
            };
            let gx = (pen_x + g.metrics.xmin as f32).round() as i32;
            let gy = (baseline_y - g.metrics.height as f32 - g.metrics.ymin as f32).round() as i32;
            let gw = g.metrics.width;
            let gh = g.metrics.height;
            for row in 0..gh {
                for col in 0..gw {
                    let cov = g.bitmap[row * gw + col];
                    if cov > 0 {
                        let a = ((cov as u16 * color[3] as u16) / 255) as u8;
                        self.blend_pixel(gx + col as i32, gy + row as i32, [color[0], color[1], color[2], a]);
                    }
                }
            }
            pen_x += g.metrics.advance_width;
        }
    }

    pub fn draw_text_wide(
        &mut self,
        fonts: &mut FontBank,
        x: f32,
        y: f32,
        px: f32,
        stretch_x: f32,
        color: [u8; 4],
        align: TextAlign,
        bold: bool,
        text: &str,
    ) -> f32 {
        if text.is_empty() || color[3] == 0 {
            return 0.0;
        }
        let sx = stretch_x.clamp(0.75, 1.5);
        let raw_w = fonts.measure_width(text, px, bold);
        let scaled_w = raw_w * sx;
        let mut pen_x = match align {
            TextAlign::Left => x,
            TextAlign::Center => x - scaled_w * 0.5,
            TextAlign::Right => x - scaled_w,
        };
        let baseline_y = y + px * 0.82;
        for ch in text.chars() {
            let Some(g) = fonts.rasterize(ch, px, bold) else {
                pen_x += px * 0.55 * sx;
                continue;
            };
            let gx = (pen_x + g.metrics.xmin as f32 * sx).round() as i32;
            let gy = (baseline_y - g.metrics.height as f32 - g.metrics.ymin as f32).round() as i32;
            let gw = g.metrics.width;
            let gh = g.metrics.height;
            let dw = ((gw as f32) * sx).round().max(1.0) as usize;
            if gw > 0 && gh > 0 {
                for row in 0..gh {
                    for dcol in 0..dw {
                        let scol_f = (dcol as f32 + 0.5) / sx - 0.5;
                        let s0 = (scol_f.floor() as isize).clamp(0, gw as isize - 1) as usize;
                        let s1 = (s0 + 1).min(gw - 1);
                        let frac = (scol_f - s0 as f32).clamp(0.0, 1.0);
                        let c0 = g.bitmap[row * gw + s0] as f32;
                        let c1 = g.bitmap[row * gw + s1] as f32;
                        let cov = (c0 * (1.0 - frac) + c1 * frac).round() as u8;
                        if cov > 0 {
                            let a = ((cov as u16 * color[3] as u16) / 255) as u8;
                            self.blend_pixel(gx + dcol as i32, gy + row as i32, [color[0], color[1], color[2], a]);
                        }
                    }
                }
            }
            pen_x += g.metrics.advance_width * sx;
        }
        scaled_w
    }

    pub fn fill_triangle(
        &mut self,
        x0: f32,
        y0: f32,
        x1: f32,
        y1: f32,
        x2: f32,
        y2: f32,
        color: [u8; 4],
    ) {
        if color[3] == 0 {
            return;
        }
        let bx0 = (x0.min(x1).min(x2).floor() as i32 - 1).max(0);
        let by0 = (y0.min(y1).min(y2).floor() as i32 - 1).max(0);
        let bx1 = (x0.max(x1).max(x2).ceil() as i32 + 1).min(self.width as i32);
        let by1 = (y0.max(y1).max(y2).ceil() as i32 + 1).min(self.height as i32);
        let area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if area.abs() < 1e-4 {
            return;
        }
        let sign = if area > 0.0 { 1.0 } else { -1.0 };
        let edge_dist = |ax: f32, ay: f32, bx: f32, by: f32, px: f32, py: f32| -> f32 {
            let len = (bx - ax).hypot(by - ay).max(1e-4);
            ((bx - ax) * (py - ay) - (by - ay) * (px - ax)) * sign / len
        };
        for py in by0..by1 {
            let fy = py as f32 + 0.5;
            for px in bx0..bx1 {
                let fx = px as f32 + 0.5;
                let d0 = edge_dist(x0, y0, x1, y1, fx, fy);
                let d1 = edge_dist(x1, y1, x2, y2, fx, fy);
                let d2 = edge_dist(x2, y2, x0, y0, fx, fy);
                let dmin = d0.min(d1).min(d2);
                let cov = (dmin + 0.5).clamp(0.0, 1.0);
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    pub fn stroke_circle(&mut self, cx: f32, cy: f32, r: f32, thickness: f32, color: [u8; 4]) {
        if r <= 0.0 || thickness <= 0.0 || color[3] == 0 {
            return;
        }
        let half_t = thickness * 0.5;
        let pad = half_t.ceil() as i32 + 1;
        let x0 = ((cx - r).floor() as i32 - pad).max(0);
        let y0 = ((cy - r).floor() as i32 - pad).max(0);
        let x1 = ((cx + r).ceil() as i32 + pad).min(self.width as i32);
        let y1 = ((cy + r).ceil() as i32 + pad).min(self.height as i32);
        for py in y0..y1 {
            let dy = py as f32 + 0.5 - cy;
            for px in x0..x1 {
                let dx = px as f32 + 0.5 - cx;
                let d = (dx * dx + dy * dy).sqrt();
                let cov = (half_t + 0.5 - (d - r).abs()).clamp(0.0, 1.0);
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    pub fn draw_elliptical_glow(
        &mut self,
        cx: f32,
        cy: f32,
        rx: f32,
        ry: f32,
        clip: [f32; 4],
        rgb: [u8; 3],
        peak_alpha: f32,
    ) {
        if rx <= 1.0 || ry <= 1.0 || peak_alpha <= 0.0 {
            return;
        }
        let x0 = (clip[0].floor() as i32).max((cx - rx).floor() as i32).max(0);
        let y0 = (clip[1].floor() as i32).max((cy - ry).floor() as i32).max(0);
        let x1 = (clip[2].ceil() as i32).min((cx + rx).ceil() as i32).min(self.width as i32);
        let y1 = (clip[3].ceil() as i32).min((cy + ry).ceil() as i32).min(self.height as i32);
        for py in y0..y1 {
            let ny = (py as f32 + 0.5 - cy) / ry;
            let ny2 = ny * ny;
            if ny2 >= 1.0 {
                continue;
            }
            for px in x0..x1 {
                let nx = (px as f32 + 0.5 - cx) / rx;
                let r2 = nx * nx + ny2;
                if r2 >= 1.0 {
                    continue;
                }
                let t = 1.0 - r2.sqrt();
                let falloff = t * t * (1.2 - 0.2 * t);
                let a = (peak_alpha * falloff * 255.0).round().clamp(0.0, 255.0) as u8;
                if a > 0 {
                    self.blend_pixel(px, py, [rgb[0], rgb[1], rgb[2], a]);
                }
            }
        }
    }

    pub fn to_png_bytes(&self) -> Result<Vec<u8>, String> {
        let mut out = Vec::new();
        {
            let mut enc = png::Encoder::new(&mut out, self.width as u32, self.height as u32);
            enc.set_color(png::ColorType::Rgba);
            enc.set_depth(png::BitDepth::Eight);
            let mut writer = enc.write_header().map_err(|e| e.to_string())?;
            writer.write_image_data(&self.rgba).map_err(|e| e.to_string())?;
        }
        Ok(out)
    }

    pub fn save_png(&self, path: impl AsRef<Path>) -> Result<(), String> {
        let bytes = self.to_png_bytes()?;
        if let Some(parent) = path.as_ref().parent() {
            fs::create_dir_all(parent).map_err(|e| e.to_string())?;
        }
        fs::write(path, bytes).map_err(|e| e.to_string())
    }
}
