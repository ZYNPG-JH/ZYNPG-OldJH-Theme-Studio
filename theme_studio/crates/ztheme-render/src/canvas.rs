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
        let bold_candidates = [
            r"C:\Windows\Fonts\arialbd.ttf",
            r"C:\Windows\Fonts\segoeui.ttf",
        ];
        let med_candidates = [
            r"C:\Windows\Fonts\arial.ttf",
        ];
        let load_first = |paths: &[&str]| -> Option<Font> {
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

    pub fn fill_quad(&mut self, x0: f32, y0: f32, x1: f32, y1: f32, x2: f32, y2: f32, x3: f32, y3: f32, color: [u8; 4]) {
        self.fill_triangle(x0, y0, x1, y1, x2, y2, color);
        self.fill_triangle(x0, y0, x2, y2, x3, y3, color);
    }

    pub fn fill_arc_ring(
        &mut self,
        cx: f32,
        cy: f32,
        r_in: f32,
        r_out: f32,
        start_deg: f32,
        end_deg: f32,
        color: [u8; 4],
    ) {
        if r_out <= r_in || color[3] == 0 {
            return;
        }
        let a_lo = start_deg.min(end_deg);
        let a_hi = start_deg.max(end_deg);
        let sweep = a_hi - a_lo;
        if sweep < 0.2 {
            return;
        }
        let full = sweep >= 359.5;
        let pad = 2;
        let x0 = ((cx - r_out).floor() as i32 - pad).max(0);
        let y0 = ((cy - r_out).floor() as i32 - pad).max(0);
        let x1 = ((cx + r_out).ceil() as i32 + pad).min(self.width as i32);
        let y1 = ((cy + r_out).ceil() as i32 + pad).min(self.height as i32);

        for py in y0..y1 {
            let dy = py as f32 + 0.5 - cy;
            for px in x0..x1 {
                let dx = px as f32 + 0.5 - cx;
                let r = (dx * dx + dy * dy).sqrt();
                let cov_r = (r - (r_in - 0.5)).clamp(0.0, 1.0).min((r_out + 0.5 - r).clamp(0.0, 1.0));
                if cov_r <= 0.0 {
                    continue;
                }
                let cov = if full {
                    cov_r
                } else {
                    let mut deg = dy.atan2(dx) * 180.0 / PI;
                    while deg < a_lo {
                        deg += 360.0;
                    }
                    while deg >= a_lo + 360.0 {
                        deg -= 360.0;
                    }
                    if deg <= a_hi {
                        let edge_aa = (1.1 * (r.max(1.0) * PI / 180.0)).max(0.4);
                        let d0 = (deg - a_lo) * (r * PI / 180.0);
                        let d1 = (a_hi - deg) * (r * PI / 180.0);
                        let cov_a = (d0 / edge_aa + 0.5).clamp(0.0, 1.0).min((d1 / edge_aa + 0.5).clamp(0.0, 1.0));
                        cov_r * cov_a
                    } else {
                        0.0
                    }
                };
                if cov > 0.0 {
                    let a = ((color[3] as f32) * cov).round() as u8;
                    self.blend_pixel(px, py, [color[0], color[1], color[2], a]);
                }
            }
        }
    }

    pub fn draw_text_glow(
        &mut self,
        fonts: &mut FontBank,
        x: f32,
        y: f32,
        px: f32,
        stretch_x: f32,
        text_col: [u8; 4],
        glow_col: [u8; 4],
        align: TextAlign,
        text: &str,
    ) {
        if glow_col[3] > 0 {
            let layers = [(8.0, 0.10), (5.0, 0.16), (2.5, 0.24)];
            for (r, mul) in layers {
                let ga = ((glow_col[3] as f32) * mul).round().clamp(1.0, 255.0) as u8;
                let gc = [glow_col[0], glow_col[1], glow_col[2], ga];
                for (ox, oy) in [(-r, 0.0), (r, 0.0), (0.0, -r), (0.0, r)] {
                    self.draw_text_wide(fonts, x + ox, y + oy, px, stretch_x, gc, align, true, text);
                }
            }
        }
        self.draw_text_wide(fonts, x, y, px, stretch_x, text_col, align, true, text);
    }

    pub fn blit_png_box(
        &mut self,
        png_bytes: &[u8],
        dx: f32,
        dy: f32,
        dw: f32,
        dh: f32,
        radius: f32,
        rot_deg: Option<f32>,
        clip_frac: Option<f32>,
    ) {
        if dw <= 1.0 || dh <= 1.0 {
            return;
        }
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
        let rad = radius.min(dw * 0.5).min(dh * 0.5).max(0.0);
        let x0 = (dx.floor() as i32).max(0);
        let y0 = (dy.floor() as i32).max(0);
        let clip_w = clip_frac.map(|f| dw * f.clamp(0.0, 1.0)).unwrap_or(dw);
        let x1 = ((dx + clip_w).ceil() as i32).min(self.width as i32);
        let y1 = ((dy + dh).ceil() as i32).min(self.height as i32);

        let cx = dx + dw * 0.5;
        let cy = dy + dh * 0.5;
        let (cos_r, sin_r, is_rot) = if let Some(deg) = rot_deg {
            let r = deg * PI / 180.0;
            (r.cos(), r.sin(), true)
        } else {
            (1.0, 0.0, false)
        };

        for py in y0..y1 {
            let fy = py as f32 + 0.5;
            for px in x0..x1 {
                let fx = px as f32 + 0.5;
                let mask_cov = if rad > 0.5 {
                    let qx = (fx - cx).abs() - (dw * 0.5 - rad);
                    let qy = (fy - cy).abs() - (dh * 0.5 - rad);
                    let sdf = qx.max(0.0).hypot(qy.max(0.0)) + qx.max(qy).min(0.0) - rad;
                    (0.5 - sdf).clamp(0.0, 1.0)
                } else {
                    1.0
                };
                if mask_cov <= 0.0 {
                    continue;
                }
                if is_rot {
                    let lx = fx - cx;
                    let ly = fy - cy;
                    let rx = lx * cos_r + ly * sin_r;
                    let ry = -lx * sin_r + ly * cos_r;
                    let u = (rx / dw + 0.5) * sw as f32 - 0.5;
                    let v = (ry / dh + 0.5) * sh as f32 - 0.5;
                    let u0 = u.floor() as isize;
                    let v0 = v.floor() as isize;
                    if u0 < -1 || u0 >= sw as isize || v0 < -1 || v0 >= sh as isize {
                        continue;
                    }
                    let fu = u - u0 as f32;
                    let fv = v - v0 as f32;
                    let sample = |sx: isize, sy: isize| -> [u8; 4] {
                        if sx < 0 || sx >= sw as isize || sy < 0 || sy >= sh as isize {
                            return [0, 0, 0, 0];
                        }
                        let si = (sy as usize * sw + sx as usize) * channels;
                        match channels {
                            4 => [src[si], src[si + 1], src[si + 2], src[si + 3]],
                            3 => [src[si], src[si + 1], src[si + 2], 255],
                            2 => [src[si], src[si], src[si], src[si + 1]],
                            _ => [src[si], src[si], src[si], 255],
                        }
                    };
                    let c00 = sample(u0, v0);
                    let c10 = sample(u0 + 1, v0);
                    let c01 = sample(u0, v0 + 1);
                    let c11 = sample(u0 + 1, v0 + 1);
                    let w00 = (1.0 - fu) * (1.0 - fv);
                    let w10 = fu * (1.0 - fv);
                    let w01 = (1.0 - fu) * fv;
                    let w11 = fu * fv;
                    let fa = c00[3] as f32 * w00 + c10[3] as f32 * w10 + c01[3] as f32 * w01 + c11[3] as f32 * w11;
                    let a = (fa * mask_cov).round().clamp(0.0, 255.0) as u8;
                    if a == 0 {
                        continue;
                    }
                    let a00 = c00[3] as f32 * w00;
                    let a10 = c10[3] as f32 * w10;
                    let a01 = c01[3] as f32 * w01;
                    let a11 = c11[3] as f32 * w11;
                    let asum = a00 + a10 + a01 + a11;
                    if asum <= 1e-4 {
                        continue;
                    }
                    let mix_ch = |k: usize| -> u8 {
                        ((c00[k] as f32 * a00 + c10[k] as f32 * a10 + c01[k] as f32 * a01 + c11[k] as f32 * a11) / asum)
                            .round()
                            .clamp(0.0, 255.0) as u8
                    };
                    self.blend_pixel(px, py, [mix_ch(0), mix_ch(1), mix_ch(2), a]);
                } else {
                    let u = (fx - dx) / dw;
                    let v = (fy - dy) / dh;
                    if u < 0.0 || u >= 1.0 || v < 0.0 || v >= 1.0 {
                        continue;
                    }
                    let sx = ((u * sw as f32) as usize).min(sw - 1);
                    let sy = ((v * sh as f32) as usize).min(sh - 1);
                    let si = (sy * sw + sx) * channels;
                    let mut col = match channels {
                        4 => [src[si], src[si + 1], src[si + 2], src[si + 3]],
                        3 => [src[si], src[si + 1], src[si + 2], 255],
                        2 => [src[si], src[si], src[si], src[si + 1]],
                        _ => [src[si], src[si], src[si], 255],
                    };
                    col[3] = ((col[3] as f32) * mask_cov).round().clamp(0.0, 255.0) as u8;
                    self.blend_pixel(px, py, col);
                }
            }
        }
    }

    #[allow(clippy::too_many_arguments)]
    pub fn fill_chamfer_rect(
        &mut self,
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        chamfer: f32,
        thickness: f32,
        fill_col: [u8; 4],
        border_col: [u8; 4],
        accent_col: [u8; 4],
        flip_right: bool,
    ) {
        if w <= 2.0 || h <= 2.0 {
            return;
        }
        let hx = w * 0.5;
        let hy = h * 0.5;
        let cx = x + hx;
        let cy = y + hy;
        let c = chamfer.clamp(4.0, hx.min(hy) * 0.7);
        let bd_th = (thickness * 0.25 + 1.0).clamp(1.0, 6.0);
        let half_t = bd_th * 0.5;
        let x0 = ((x - half_t).floor() as i32 - 1).max(0);
        let y0 = ((y - half_t).floor() as i32 - 1).max(0);
        let x1 = ((x + w + half_t).ceil() as i32 + 1).min(self.width as i32);
        let y1 = ((y + h + half_t).ceil() as i32 + 1).min(self.height as i32);

        for py in y0..y1 {
            let ay = (py as f32 + 0.5 - cy).abs();
            for px in x0..x1 {
                let ax = (px as f32 + 0.5 - cx).abs();
                let sdf = (ax - hx).max(ay - hy).max(((ax - (hx - c)) + (ay - hy)) * 0.70710678);
                if fill_col[3] > 0 {
                    let cov = (0.5 - sdf).clamp(0.0, 1.0);
                    if cov > 0.0 {
                        let a = ((fill_col[3] as f32) * cov).round() as u8;
                        self.blend_pixel(px, py, [fill_col[0], fill_col[1], fill_col[2], a]);
                    }
                }
                if border_col[3] > 0 {
                    let bcov = (half_t + 0.5 - sdf.abs()).clamp(0.0, 1.0);
                    if bcov > 0.0 {
                        let a = ((border_col[3] as f32) * bcov).round() as u8;
                        self.blend_pixel(px, py, [border_col[0], border_col[1], border_col[2], a]);
                    }
                }
            }
        }
        if accent_col[3] > 0 && w >= 48.0 && h >= 48.0 {
            let lw = (thickness * 0.35).clamp(2.0, 5.0);
            let leg = (h * 0.26).min(32.0);
            let bar_h = (h * 0.20).min(24.0);
            if !flip_right {
                self.draw_line_aa(x + c, y + 0.5, x + 0.5, y + c, lw, accent_col);
                self.draw_line_aa(x + 0.5, y + c, x + 0.5, y + leg, lw, accent_col);
                self.fill_round_rect(x, y + h - bar_h - 10.0, lw, bar_h, lw * 0.5, accent_col);
            } else {
                self.draw_line_aa(x + w - c, y + 0.5, x + w - 0.5, y + c, lw, accent_col);
                self.draw_line_aa(x + w - 0.5, y + c, x + w - 0.5, y + leg, lw, accent_col);
                self.fill_round_rect(x + w - lw, y + h - bar_h - 10.0, lw, bar_h, lw * 0.5, accent_col);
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
