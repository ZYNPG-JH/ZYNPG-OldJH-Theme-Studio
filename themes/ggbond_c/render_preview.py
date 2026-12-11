#!/usr/bin/env python3
"""Render a 1024x600 preview PNG by loading compiled theme_ggbond (.so/.dll) via MiniDashHostApi."""
from __future__ import annotations

import argparse
import ctypes as ct
import math
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


MINIDASH_PLUGIN_ABI_VERSION = 0x00020001
MINIDASH_MAX_DIRTY_RECTS = 16

MD_ALIGN_LEFT = 0
MD_ALIGN_CENTER = 1
MD_ALIGN_RIGHT = 2

MD_FONT_REGULAR = 0
MD_FONT_BOLD = 1
MD_FONT_HEAVY = 2

MD_FLAG_BLE_CONNECTED = 1 << 0
MD_FLAG_SOC_VALID = 1 << 1
MD_FLAG_RANGE_VALID = 1 << 2
MD_FLAG_TPMS_F_VALID = 1 << 3
MD_FLAG_TPMS_R_VALID = 1 << 4
MD_FLAG_TURN_LEFT = 1 << 5
MD_FLAG_TURN_RIGHT = 1 << 6
MD_FLAG_CRUISE = 1 << 7
MD_FLAG_FAULT = 1 << 8
MD_FLAG_CHARGING = 1 << 9
MD_FLAG_PHONE_CHG = 1 << 10
MD_FLAG_PHONE_VALID = 1 << 11
MD_FLAG_HDG_VALID = 1 << 12
MD_FLAG_RTC_VALID = 1 << 13
MD_FLAG_POWER_VALID = 1 << 14
MD_FLAG_SHOW_TIRE = 1 << 15
MD_FLAG_FORCE_REDRAW = 1 << 16
MD_FLAG_HIGH_BEAM = 1 << 17
MD_FLAG_LOW_BEAM = 1 << 18
MD_FLAG_SIDE_STAND = 1 << 19
MD_FLAG_ABS_FAULT = 1 << 20
MD_FLAG_READY = 1 << 21
MD_FLAG_VDIFF_VALID = 1 << 22
MD_FLAG_CTRL_TEMP_VALID = 1 << 23
MD_FLAG_LEAN_VALID = 1 << 24


class MiniDashRect(ct.Structure):
    _fields_ = [
        ("x", ct.c_int16),
        ("y", ct.c_int16),
        ("w", ct.c_int16),
        ("h", ct.c_int16),
    ]


class MiniDashTelemetry(ct.Structure):
    _fields_ = [
        ("now_ms", ct.c_uint32),
        ("dt_ms", ct.c_uint32),
        ("screen_w", ct.c_uint16),
        ("screen_h", ct.c_uint16),
        ("speed_kmh", ct.c_float),
        ("max_speed_kmh", ct.c_float),
        ("avg_speed_kmh", ct.c_float),
        ("scale_max_kmh", ct.c_float),
        ("soc_pct", ct.c_int32),
        ("power_w", ct.c_int32),
        ("peak_power_w", ct.c_int32),
        ("batt_voltage_v", ct.c_float),
        ("batt_current_a", ct.c_float),
        ("batt_temp_c", ct.c_float),
        ("batt_vdiff_v", ct.c_float),
        ("motor_temp_c", ct.c_int32),
        ("controller_temp_c", ct.c_int32),
        ("lean_deg", ct.c_float),
        ("odo_km", ct.c_float),
        ("trip_km", ct.c_float),
        ("trip_duration_sec", ct.c_int32),
        ("range_km", ct.c_float),
        ("front_bar", ct.c_float),
        ("front_temp_c", ct.c_int32),
        ("rear_bar", ct.c_float),
        ("rear_temp_c", ct.c_int32),
        ("heading_deg", ct.c_int32),
        ("phone_batt_pct", ct.c_uint8),
        ("gear", ct.c_uint8),
        ("driving_mode", ct.c_uint8),
        ("clock_hour", ct.c_uint8),
        ("clock_min", ct.c_uint8),
        ("date_month", ct.c_uint8),
        ("date_day", ct.c_uint8),
        ("weekday", ct.c_uint8),
        ("flags", ct.c_uint32),
        ("accent_primary", ct.c_uint32),
        ("accent_gold", ct.c_uint32),
        ("callsign", ct.c_char * 48),
    ]


FN_CLEAR_GRAD_V3 = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_uint32, ct.c_uint32, ct.c_uint32)
FN_FILL_GRAD_H = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32, ct.c_uint32
)
FN_FILL_RRECT = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32
)
FN_STROKE_RRECT = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32
)
FN_FILL_CIRCLE = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32)
FN_STROKE_CIRCLE = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32)
FN_DRAW_LINE = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32
)
FN_DRAW_ARC = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32, ct.c_uint8
)
FN_FILL_TRI = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32
)
FN_RADIAL_GLOW = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_uint32)
FN_DRAW_TEXT = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_float, ct.c_float, ct.c_float, ct.c_uint8, ct.c_uint8, ct.c_uint8, ct.c_uint32, ct.c_char_p
)
FN_MEASURE_TEXT = ct.CFUNCTYPE(ct.c_float, ct.c_void_p, ct.c_float, ct.c_uint8, ct.c_char_p)
FN_FIND_SPRITE = ct.CFUNCTYPE(ct.c_int32, ct.c_void_p, ct.c_char_p)
FN_DRAW_SPRITE_CIRCLE = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_int32, ct.c_float, ct.c_float, ct.c_float)
FN_RESTORE_STATIC_RECT = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_int16, ct.c_int16, ct.c_int16, ct.c_int16)


class MiniDashHostApi(ct.Structure):
    _fields_ = [
        ("struct_size", ct.c_uint32),
        ("clear_grad_v3", FN_CLEAR_GRAD_V3),
        ("fill_grad_h", FN_FILL_GRAD_H),
        ("fill_round_rect", FN_FILL_RRECT),
        ("stroke_round_rect", FN_STROKE_RRECT),
        ("fill_circle", FN_FILL_CIRCLE),
        ("stroke_circle", FN_STROKE_CIRCLE),
        ("draw_line", FN_DRAW_LINE),
        ("draw_arc", FN_DRAW_ARC),
        ("fill_triangle", FN_FILL_TRI),
        ("draw_radial_glow", FN_RADIAL_GLOW),
        ("draw_text", FN_DRAW_TEXT),
        ("measure_text_w", FN_MEASURE_TEXT),
        ("find_sprite", FN_FIND_SPRITE),
        ("draw_sprite_circle", FN_DRAW_SPRITE_CIRCLE),
        ("restore_static_rect", FN_RESTORE_STATIC_RECT),
    ]


FN_ON_INIT = ct.CFUNCTYPE(ct.c_int, ct.c_void_p, ct.c_void_p, ct.POINTER(MiniDashHostApi))
FN_ON_RENDER = ct.CFUNCTYPE(
    None, ct.c_void_p, ct.c_void_p, ct.POINTER(MiniDashHostApi), ct.POINTER(MiniDashTelemetry)
)
FN_ON_RENDER_DYNAMIC = ct.CFUNCTYPE(
    ct.c_int,
    ct.c_void_p,
    ct.c_void_p,
    ct.POINTER(MiniDashHostApi),
    ct.POINTER(MiniDashTelemetry),
    ct.POINTER(MiniDashRect),
    ct.c_int,
)


class MiniDashThemePlugin(ct.Structure):
    _fields_ = [
        ("abi_version", ct.c_uint32),
        ("id", ct.c_char_p),
        ("name", ct.c_char_p),
        ("state_size", ct.c_uint32),
        ("on_init", FN_ON_INIT),
        ("on_render_static", FN_ON_RENDER),
        ("on_render_dynamic", FN_ON_RENDER_DYNAMIC),
        ("on_render", FN_ON_RENDER),
    ]


def argb_to_rgba(argb: int) -> tuple[int, int, int, int]:
    return ((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, (argb >> 24) & 0xFF)


def find_font_path(bold: bool) -> str | None:
    env_key = "ZTHEME_FONT_BOLD" if bold else "ZTHEME_FONT_MEDIUM"
    if os.environ.get(env_key) and Path(os.environ[env_key]).is_file():
        return os.environ[env_key]
    candidates = (
        [
            "fonts/Alibaba-PuHuiTi-Bold.ttf",
            r"C:\Windows\Fonts\msyhbd.ttc",
            r"C:\Windows\Fonts\arialbd.ttf",
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
            "/usr/share/fonts/truetype/noto/NotoSansCJK-Bold.ttc",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        ]
        if bold
        else [
            "fonts/Alibaba-PuHuiTi-Medium.ttf",
            r"C:\Windows\Fonts\msyh.ttc",
            r"C:\Windows\Fonts\arial.ttf",
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        ]
    )
    for p in candidates:
        if Path(p).is_file():
            return p
    return None


class PillowHost:
    def __init__(self, width: int = 1024, height: int = 600, hero_path: Path | None = None):
        self.ss = 2  # 2x supersampling for crisp anti-aliased preview
        self.w = width
        self.h = height
        # RGB base + RGBA ImageDraw ensures Pillow performs real alpha compositing
        self.img = Image.new("RGB", (width * self.ss, height * self.ss), (0, 0, 0))
        self.static_img: Image.Image | None = None
        self.draw = ImageDraw.Draw(self.img, "RGBA")
        self.font_reg = find_font_path(False)
        self.font_bold = find_font_path(True) or self.font_reg
        self.font_cache: dict[tuple[bool, int], ImageFont.FreeTypeFont | ImageFont.ImageFont] = {}
        self.sprites: dict[int, Image.Image] = {}
        self.hero_path = hero_path

    def _font(self, px: float, weight: int) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
        bold = weight >= MD_FONT_BOLD
        sz = max(8, int(round(px * self.ss)))
        key = (bold, sz)
        if key not in self.font_cache:
            fp = self.font_bold if bold else self.font_reg
            self.font_cache[key] = ImageFont.truetype(fp, sz) if fp else ImageFont.load_default()
        return self.font_cache[key]

    def _blend_overlay(self, overlay: Image.Image) -> None:
        self.img.paste(overlay, (0, 0), overlay)
        self.draw = ImageDraw.Draw(self.img, "RGBA")

    def build_api(self) -> tuple[MiniDashHostApi, list]:
        ss = self.ss

        def clear_grad_v3(_ctx, c_top, c_mid, c_bot):
            rt, gt, bt, _ = argb_to_rgba(c_top)
            rm, gm, bm, _ = argb_to_rgba(c_mid)
            rb, gb, bb, _ = argb_to_rgba(c_bot)
            H = self.h * ss
            W = self.w * ss
            for y in range(H):
                t = y / max(1, H - 1)
                if t < 0.5:
                    k = t * 2.0
                    c = (int(rt + (rm - rt) * k), int(gt + (gm - gt) * k), int(bt + (bm - bt) * k), 255)
                else:
                    k = (t - 0.5) * 2.0
                    c = (int(rm + (rb - rm) * k), int(gm + (gb - gm) * k), int(bm + (bb - bm) * k), 255)
                self.draw.line([(0, y), (W, y)], fill=c)

        def fill_grad_h(_ctx, x, y, w, h, r, c_left, c_right):
            if w <= 0 or h <= 0:
                return
            rl, gl, bl, al = argb_to_rgba(c_left)
            rr, gr, br, ar = argb_to_rgba(c_right)
            x0, y0 = int(round(x * ss)), int(round(y * ss))
            pw, ph = max(1, int(round(w * ss))), max(1, int(round(h * ss)))
            grad = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
            gd = ImageDraw.Draw(grad, "RGBA")
            for ix in range(pw):
                k = ix / max(1, pw - 1)
                c = (
                    int(rl + (rr - rl) * k),
                    int(gl + (gr - gl) * k),
                    int(bl + (br - bl) * k),
                    int(al + (ar - al) * k),
                )
                gd.line([(ix, 0), (ix, ph)], fill=c)
            mask = Image.new("L", (pw, ph), 0)
            ImageDraw.Draw(mask).rounded_rectangle([0, 0, pw - 1, ph - 1], radius=max(0, int(round(r * ss))), fill=255)
            grad.putalpha(mask)
            self.img.paste(grad, (x0, y0), grad)
            self.draw = ImageDraw.Draw(self.img, "RGBA")

        def fill_round_rect(_ctx, x, y, w, h, r, argb):
            if w <= 0 or h <= 0:
                return
            self.draw.rounded_rectangle(
                [x * ss, y * ss, (x + w) * ss, (y + h) * ss],
                radius=max(0.0, r * ss),
                fill=argb_to_rgba(argb),
            )

        def stroke_round_rect(_ctx, x, y, w, h, r, thick, argb):
            if w <= 0 or h <= 0 or thick <= 0:
                return
            self.draw.rounded_rectangle(
                [x * ss, y * ss, (x + w) * ss, (y + h) * ss],
                radius=max(0.0, r * ss),
                outline=argb_to_rgba(argb),
                width=max(1, int(round(thick * ss))),
            )

        def fill_circle(_ctx, cx, cy, r, argb):
            if r <= 0:
                return
            self.draw.ellipse(
                [(cx - r) * ss, (cy - r) * ss, (cx + r) * ss, (cy + r) * ss],
                fill=argb_to_rgba(argb),
            )

        def stroke_circle(_ctx, cx, cy, r, thick, argb):
            if r <= 0 or thick <= 0:
                return
            self.draw.ellipse(
                [(cx - r) * ss, (cy - r) * ss, (cx + r) * ss, (cy + r) * ss],
                outline=argb_to_rgba(argb),
                width=max(1, int(round(thick * ss))),
            )

        def draw_line(_ctx, x0, y0, x1, y1, thick, argb):
            if thick <= 0:
                return
            self.draw.line(
                [(x0 * ss, y0 * ss), (x1 * ss, y1 * ss)],
                fill=argb_to_rgba(argb),
                width=max(1, int(round(thick * ss))),
            )

        def draw_arc(_ctx, cx, cy, r, thick, start_deg, sweep_deg, argb, round_cap):
            if abs(sweep_deg) < 0.2 or r <= 0 or thick <= 0:
                return
            rgba = argb_to_rgba(argb)
            steps = max(24, min(240, int(abs(sweep_deg) * r / 80.0)))
            r_in = max(0.0, r - thick * 0.5)
            r_out = r + thick * 0.5
            outer_pts = []
            inner_pts = []
            for i in range(steps + 1):
                ang = math.radians(start_deg + sweep_deg * (i / steps))
                ca, sa = math.cos(ang), math.sin(ang)
                outer_pts.append(((cx + ca * r_out) * ss, (cy + sa * r_out) * ss))
                inner_pts.append(((cx + ca * r_in) * ss, (cy + sa * r_in) * ss))
            poly = outer_pts + list(reversed(inner_pts))
            if round_cap:
                # Draw ribbon + round endcaps on a temp layer so translucent arcs don't double-blend at caps
                ov = Image.new("RGBA", self.img.size, (0, 0, 0, 0))
                od = ImageDraw.Draw(ov, "RGBA")
                od.polygon(poly, fill=rgba)
                cap_r = thick * 0.5 * ss
                for deg in (start_deg, start_deg + sweep_deg):
                    ang = math.radians(deg)
                    px = (cx + math.cos(ang) * r) * ss
                    py = (cy + math.sin(ang) * r) * ss
                    od.ellipse([px - cap_r, py - cap_r, px + cap_r, py + cap_r], fill=rgba)
                self._blend_overlay(ov)
            else:
                self.draw.polygon(poly, fill=rgba)

        def fill_triangle(_ctx, x0, y0, x1, y1, x2, y2, argb):
            self.draw.polygon(
                [(x0 * ss, y0 * ss), (x1 * ss, y1 * ss), (x2 * ss, y2 * ss)],
                fill=argb_to_rgba(argb),
            )

        def draw_radial_glow(_ctx, cx, cy, r, inner_argb):
            if r <= 1:
                return
            ri, gi, bi, ai = argb_to_rgba(inner_argb)
            ov = Image.new("RGBA", self.img.size, (0, 0, 0, 0))
            od = ImageDraw.Draw(ov, "RGBA")
            rings = 28
            for i in range(rings, 0, -1):
                frac = i / rings
                rr = r * frac * ss
                falloff = (1.0 - frac) ** 1.6
                a = int(round(ai * falloff / 3.5))
                if a > 0:
                    od.ellipse(
                        [cx * ss - rr, cy * ss - rr, cx * ss + rr, cy * ss + rr],
                        fill=(ri, gi, bi, min(255, a)),
                    )
            self._blend_overlay(ov)

        def draw_text(_ctx, x, y, px, weight, align, baseline_mid, argb, utf8_bytes):
            if not utf8_bytes:
                return
            txt = utf8_bytes.decode("utf-8", errors="replace")
            font = self._font(px, weight)
            h_anc = "l" if align == MD_ALIGN_LEFT else ("m" if align == MD_ALIGN_CENTER else "r")
            v_anc = "m" if baseline_mid else "t"
            self.draw.text((x * ss, y * ss), txt, font=font, fill=argb_to_rgba(argb), anchor=f"{h_anc}{v_anc}")

        def measure_text_w(_ctx, px, weight, utf8_bytes):
            if not utf8_bytes:
                return 0.0
            txt = utf8_bytes.decode("utf-8", errors="replace")
            font = self._font(px, weight)
            return float(self.draw.textlength(txt, font=font)) / ss

        def find_sprite(_ctx, name_bytes):
            if not name_bytes or not self.hero_path or not self.hero_path.is_file():
                return -1
            if name_bytes.decode("utf-8", errors="replace") == "hero.png":
                self.sprites[1] = Image.open(self.hero_path).convert("RGBA")
                return 1
            return -1

        def draw_sprite_circle(_ctx, sprite_id, cx, cy, r):
            spr = self.sprites.get(sprite_id)
            if spr is None or r <= 0:
                return
            d = max(2, int(round(r * 2 * ss)))
            resized = spr.resize((d, d), Image.Resampling.LANCZOS)
            mask = Image.new("L", (d, d), 0)
            ImageDraw.Draw(mask).ellipse([0, 0, d - 1, d - 1], fill=255)
            resized.putalpha(Image.composite(resized.getchannel("A"), Image.new("L", (d, d), 0), mask))
            x0 = int(round((cx - r) * ss))
            y0 = int(round((cy - r) * ss))
            self.img.paste(resized, (x0, y0), resized)
            self.draw = ImageDraw.Draw(self.img, "RGBA")

        def restore_static_rect(_ctx, x, y, w, h):
            if self.static_img is None or w <= 0 or h <= 0:
                return
            box = (
                max(0, x * ss),
                max(0, y * ss),
                min(self.w * ss, (x + w) * ss),
                min(self.h * ss, (y + h) * ss),
            )
            if box[2] > box[0] and box[3] > box[1]:
                self.img.paste(self.static_img.crop(box), (box[0], box[1]))
                self.draw = ImageDraw.Draw(self.img, "RGBA")

        cbs = [
            FN_CLEAR_GRAD_V3(clear_grad_v3),
            FN_FILL_GRAD_H(fill_grad_h),
            FN_FILL_RRECT(fill_round_rect),
            FN_STROKE_RRECT(stroke_round_rect),
            FN_FILL_CIRCLE(fill_circle),
            FN_STROKE_CIRCLE(stroke_circle),
            FN_DRAW_LINE(draw_line),
            FN_DRAW_ARC(draw_arc),
            FN_FILL_TRI(fill_triangle),
            FN_RADIAL_GLOW(draw_radial_glow),
            FN_DRAW_TEXT(draw_text),
            FN_MEASURE_TEXT(measure_text_w),
            FN_FIND_SPRITE(find_sprite),
            FN_DRAW_SPRITE_CIRCLE(draw_sprite_circle),
            FN_RESTORE_STATIC_RECT(restore_static_rect),
        ]
        api = MiniDashHostApi(ct.sizeof(MiniDashHostApi), *cbs)
        return api, cbs

    def save(self, out_path: Path) -> None:
        out_path.parent.mkdir(parents=True, exist_ok=True)
        final = self.img.resize((self.w, self.h), Image.Resampling.LANCZOS)
        final.save(out_path, "PNG")


def compile_plugin(src: Path, tmp_dir: Path) -> Path:
    ext = ".dll" if os.name == "nt" else ".so"
    out = tmp_dir / f"layout_ggbond{ext}"
    cmd = ["gcc", "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-shared"]
    if os.name != "nt":
        cmd.append("-fPIC")
    cmd += [str(src), "-lm", "-o", str(out)]
    subprocess.run(cmd, check=True)
    return out


def make_base_telemetry() -> MiniDashTelemetry:
    t = MiniDashTelemetry()
    t.now_ms = 2400
    t.dt_ms = 16
    t.screen_w = 1024
    t.screen_h = 600
    t.speed_kmh = 58.0
    t.max_speed_kmh = 64.0
    t.avg_speed_kmh = 36.0
    t.scale_max_kmh = 100.0
    t.soc_pct = 84
    t.power_w = 1900
    t.peak_power_w = 3200
    t.batt_voltage_v = 79.4
    t.batt_current_a = 23.9
    t.batt_temp_c = 32.0
    t.batt_vdiff_v = 0.014
    t.motor_temp_c = 48
    t.odo_km = 1286.0
    t.trip_km = 12.6
    t.trip_duration_sec = 1260
    t.range_km = 60.0
    t.front_bar = 2.4
    t.front_temp_c = 27
    t.rear_bar = 2.6
    t.rear_temp_c = 31
    t.heading_deg = 128
    t.phone_batt_pct = 86
    t.gear = 1
    t.driving_mode = 1
    t.clock_hour = 11
    t.clock_min = 19
    t.date_month = 12
    t.date_day = 7
    t.weekday = 1
    t.flags = (
        MD_FLAG_BLE_CONNECTED
        | MD_FLAG_SOC_VALID
        | MD_FLAG_RANGE_VALID
        | MD_FLAG_TPMS_F_VALID
        | MD_FLAG_TPMS_R_VALID
        | MD_FLAG_PHONE_VALID
        | MD_FLAG_HDG_VALID
        | MD_FLAG_RTC_VALID
        | MD_FLAG_POWER_VALID
        | MD_FLAG_SHOW_TIRE
    )
    t.callsign = b"GG BOND \xc2\xb7 FIVE ELEMENTS"
    return t


def verify_incremental_equivalence(plugin: MiniDashThemePlugin, hero_path: Path | None) -> None:
    """Assert 0 pixel diffs between full-frame on_render() and incremental on_render_static()+on_render_dynamic()."""
    # 1. Verify ABI defensive guard in on_init()
    bad_api = MiniDashHostApi()
    bad_api.struct_size = 4
    tmp_state = ct.create_string_buffer(plugin.state_size)
    if plugin.on_init(tmp_state, None, ct.byref(bad_api)) == 0:
        raise AssertionError("on_init must reject truncated/NULL MiniDashHostApi")

    host_inc = PillowHost(1024, 600, hero_path)
    api_inc, _refs_inc = host_inc.build_api()
    state_inc = ct.create_string_buffer(plugin.state_size)
    if plugin.on_init(state_inc, None, ct.byref(api_inc)) != 0:
        raise AssertionError("on_init failed on valid host_inc")

    host_full = PillowHost(1024, 600, hero_path)
    api_full, _refs_full = host_full.build_api()
    state_full = ct.create_string_buffer(plugin.state_size)
    if plugin.on_init(state_full, None, ct.byref(api_full)) != 0:
        raise AssertionError("on_init failed on valid host_full")

    # Multi-frame stress scenarios: boost redline -> 0 stop -> regen -> low SOC -> fault -> cold sentinel -> turn signals
    scenarios = [
        ("boost_95",      dict(speed_kmh=95.0, power_w=4200, soc_pct=84, gear=1, driving_mode=1)),
        ("stop_0",        dict(speed_kmh=0.0,  power_w=0,    soc_pct=84, gear=0, driving_mode=0)),
        ("regen_82_s36",  dict(speed_kmh=82.0, power_w=-950, soc_pct=36, gear=1, driving_mode=1)),
        ("regen_82_s34",  dict(speed_kmh=82.0, power_w=-950, soc_pct=34, gear=1, driving_mode=1)),
        ("low18_cruise",  dict(speed_kmh=18.0, power_w=600,  soc_pct=18, gear=1, driving_mode=0, extra_flags=MD_FLAG_CRUISE)),
        ("fault_no_tpms", dict(speed_kmh=0.0,  power_w=0,    soc_pct=18, gear=0, driving_mode=0, extra_flags=MD_FLAG_FAULT, drop_flags=MD_FLAG_SHOW_TIRE)),
        ("cold_sentinel", dict(speed_kmh=0.0,  power_w=0,    soc_pct=62, gear=0, driving_mode=0, motor_temp_c=-99, batt_temp_c=-99.0, batt_vdiff_v=0.0, date_month=0, date_day=0, extra_flags=MD_FLAG_READY, drop_flags=MD_FLAG_PHONE_VALID | MD_FLAG_SHOW_TIRE)),
        ("turn_l_on",     dict(speed_kmh=42.0, power_w=1400, soc_pct=62, gear=1, driving_mode=1, now_ms=2400, motor_temp_c=35, batt_temp_c=24.0, batt_vdiff_v=0.012, date_month=0, date_day=0, extra_flags=MD_FLAG_TURN_LEFT | MD_FLAG_HIGH_BEAM | MD_FLAG_READY, drop_flags=MD_FLAG_PHONE_VALID)),
        ("turn_l_off",    dict(speed_kmh=42.0, power_w=1400, soc_pct=62, gear=1, driving_mode=1, now_ms=2800, motor_temp_c=35, batt_temp_c=24.0, batt_vdiff_v=0.012, date_month=0, date_day=0, extra_flags=MD_FLAG_TURN_LEFT | MD_FLAG_HIGH_BEAM | MD_FLAG_READY, drop_flags=MD_FLAG_PHONE_VALID)),
        ("turn_r_stand",  dict(speed_kmh=0.0,  power_w=0,    soc_pct=62, gear=0, driving_mode=0, now_ms=3200, motor_temp_c=35, batt_temp_c=24.0, batt_vdiff_v=0.012, date_month=0, date_day=0, extra_flags=MD_FLAG_TURN_RIGHT | MD_FLAG_SIDE_STAND, drop_flags=MD_FLAG_PHONE_VALID)),
    ]

    t = make_base_telemetry()
    base_flags = t.flags
    dirty = (MiniDashRect * MINIDASH_MAX_DIRTY_RECTS)()

    plugin.on_render_static(state_inc, None, ct.byref(api_inc), ct.byref(t))
    host_inc.static_img = host_inc.img.copy()

    for idx, (label, cfg) in enumerate(scenarios):
        t.now_ms = cfg.get("now_ms", t.now_ms + 160)
        t.dt_ms = 160
        t.speed_kmh = cfg["speed_kmh"]
        t.power_w = cfg["power_w"]
        t.soc_pct = cfg["soc_pct"]
        t.gear = cfg["gear"]
        t.driving_mode = cfg["driving_mode"]
        t.motor_temp_c = cfg.get("motor_temp_c", 48)
        t.batt_temp_c = cfg.get("batt_temp_c", 32.0)
        t.batt_vdiff_v = cfg.get("batt_vdiff_v", 0.014)
        t.date_month = cfg.get("date_month", 12)
        t.date_day = cfg.get("date_day", 7)
        t.flags = (base_flags | cfg.get("extra_flags", 0)) & ~cfg.get("drop_flags", 0)

        n_dirty = plugin.on_render_dynamic(state_inc, None, ct.byref(api_inc), ct.byref(t), dirty, MINIDASH_MAX_DIRTY_RECTS)
        if n_dirty < 0:
            raise AssertionError(f"on_render_dynamic returned error {n_dirty} on {label}")
        plugin.on_render(state_full, None, ct.byref(api_full), ct.byref(t))

        b_inc = host_inc.img.tobytes()
        b_full = host_full.img.tobytes()
        if b_inc != b_full:
            w_ss = host_inc.w * host_inc.ss
            diff_px = 0
            first_xy = None
            for p_off in range(0, len(b_inc), 3):
                if b_inc[p_off : p_off + 3] != b_full[p_off : p_off + 3]:
                    diff_px += 1
                    if first_xy is None:
                        p_idx = p_off // 3
                        first_xy = ((p_idx % w_ss) / host_inc.ss, (p_idx // w_ss) / host_inc.ss)
            raise AssertionError(
                f"Frame #{idx} ({label}) incremental vs full mismatch: {diff_px} pixels differ (first at {first_xy})"
            )
        print(f"[PASS] Frame #{idx} ({label:<14}): dirty={n_dirty}, 0 pixel diffs")

    # P-gear stationary convergence check (dirty == 0)
    t = make_base_telemetry()
    t.speed_kmh = 0.0
    t.power_w = 0
    t.gear = 0
    t.driving_mode = 0
    t.flags = base_flags & ~MD_FLAG_CHARGING
    for _ in range(12):
        t.now_ms += 160
        t.dt_ms = 160
        plugin.on_render_dynamic(state_inc, None, ct.byref(api_inc), ct.byref(t), dirty, MINIDASH_MAX_DIRTY_RECTS)
        plugin.on_render(state_full, None, ct.byref(api_full), ct.byref(t))
    t.now_ms += 16
    t.dt_ms = 16
    n_idle = plugin.on_render_dynamic(state_inc, None, ct.byref(api_inc), ct.byref(t), dirty, MINIDASH_MAX_DIRTY_RECTS)
    plugin.on_render(state_full, None, ct.byref(api_full), ct.byref(t))
    if n_idle != 0:
        raise AssertionError(f"P-gear idle expected dirty=0, got {n_idle}")
    print(f"[PASS] P-gear idle: dirty={n_idle} (stationary lollipop stopped)")

    # MD_FLAG_FORCE_REDRAW check: corrupt Zone 1 & Zone 2, then repaint without on_render_static
    ss = host_inc.ss
    host_inc.draw.rectangle([380 * ss, 180 * ss, 640 * ss, 360 * ss], fill=(255, 0, 255, 255))
    host_inc.draw.rectangle([40 * ss, 120 * ss, 240 * ss, 220 * ss], fill=(255, 0, 255, 255))
    t.now_ms += 16
    t.dt_ms = 16
    t.flags |= MD_FLAG_FORCE_REDRAW
    n_force = plugin.on_render_dynamic(state_inc, None, ct.byref(api_inc), ct.byref(t), dirty, MINIDASH_MAX_DIRTY_RECTS)
    plugin.on_render(state_full, None, ct.byref(api_full), ct.byref(t))
    if n_force != 7 or host_inc.img.tobytes() != host_full.img.tobytes():
        raise AssertionError(f"MD_FLAG_FORCE_REDRAW failed: n_force={n_force}, parity={host_inc.img.tobytes() == host_full.img.tobytes()}")
    print(f"[PASS] FORCE_REDRAW: dirty={n_force}, 0 pixel diffs")
    t.flags &= ~MD_FLAG_FORCE_REDRAW


def main() -> int:
    ap = argparse.ArgumentParser(description="Compile & render 1024x600 preview from theme_ggbond.c")
    ap.add_argument("--src", type=Path, default=Path(__file__).resolve().parent / "theme_ggbond.c")
    ap.add_argument("--lib", type=Path, default=None, help="Prebuilt .so/.dll path (skip gcc if given)")
    ap.add_argument("--hero", type=Path, default=None, help="Optional hero.png for center medal")
    ap.add_argument("--out", type=Path, default=Path(__file__).resolve().parent / "preview.png")
    ap.add_argument(
        "--verify-incremental",
        action="store_true",
        help="Run multi-frame full vs incremental 0-diffs equivalence test",
    )
    args = ap.parse_args()

    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as td:
        lib_path = args.lib if args.lib else compile_plugin(args.src, Path(td))
        dll = ct.CDLL(str(lib_path))
        dll.minidash_theme_entry.argtypes = [ct.c_uint32]
        dll.minidash_theme_entry.restype = ct.POINTER(MiniDashThemePlugin)

        plugin_ptr = dll.minidash_theme_entry(MINIDASH_PLUGIN_ABI_VERSION)
        if not plugin_ptr:
            raise RuntimeError("minidash_theme_entry returned NULL (ABI mismatch)")
        plugin = plugin_ptr.contents

        host = PillowHost(1024, 600, args.hero)
        api, _keep_refs = host.build_api()
        state_buf = ct.create_string_buffer(plugin.state_size)
        if plugin.on_init(state_buf, None, ct.byref(api)) != 0:
            raise RuntimeError("on_init failed")

        t = make_base_telemetry()

        # Exercise static layer caching + two dynamic passes (initial + incremental dirty rects)
        plugin.on_render_static(state_buf, None, ct.byref(api), ct.byref(t))
        host.static_img = host.img.copy()

        dirty = (MiniDashRect * MINIDASH_MAX_DIRTY_RECTS)()
        n1 = plugin.on_render_dynamic(state_buf, None, ct.byref(api), ct.byref(t), dirty, MINIDASH_MAX_DIRTY_RECTS)
        t.now_ms += 16
        t.speed_kmh = 58.2
        t.power_w = 1920
        n2 = plugin.on_render_dynamic(state_buf, None, ct.byref(api), ct.byref(t), dirty, MINIDASH_MAX_DIRTY_RECTS)
        host.save(args.out)
        print(f"[OK] Rendered {plugin.id.decode()} (ABI v2: init_dirty={n1}, inc_dirty={n2}) -> {args.out}")

        if args.verify_incremental:
            verify_incremental_equivalence(plugin, args.hero)
    return 0


if __name__ == "__main__":
    sys.exit(main())
