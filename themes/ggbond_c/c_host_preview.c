/*
 * 纯 C99 迷你软件渲染宿主（MinGW gcc 单命令直编，零第三方库）
 *
 * 直接链接 theme_ggbond.c，完整实现 MiniDashHostApi（14 个基础原语），
 * 在内存中完成 1024x600 RGBA8888 软件光栅化并输出标准 PNG 文件。
 * 同时也作为车机 C 固件实现 MiniDashHostApi 胶水层的参考示例。
 *
 * 编译运行（Windows MinGW）：
 *   gcc -std=c99 -O2 -Wall -Wextra -Werror \
 *       themes/ggbond_c/c_host_preview.c themes/ggbond_c/theme_ggbond.c \
 *       -lgdi32 -lm -o ggbond_c_host.exe
 *   ./ggbond_c_host.exe themes/ggbond_c/c_host_preview.png
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "minidash_plugin_abi.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define CANVAS_W 1024
#define CANVAS_H 600
#define TEXT_DIB_W 1024
#define TEXT_DIB_H 240

struct MiniDashHostCtx {
    int      w;
    int      h;
    uint8_t *rgba;        /* active render target: w * h * 4, RGBA8888 */
    uint8_t *static_rgba; /* cached static layer:  w * h * 4, RGBA8888 */

    /* Offscreen GDI DIB used only for anti-aliased UTF-8 glyph rasterization */
    HDC      mem_dc;
    HBITMAP  dib_bmp;
    HBITMAP  old_bmp;
    uint32_t *dib_bits;
};

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }

static inline void blend_px(MiniDashHostCtx *c, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || a == 0) return;
    size_t idx = ((size_t)y * (size_t)c->w + (size_t)x) * 4u;
    if (a == 255) {
        c->rgba[idx + 0] = r;
        c->rgba[idx + 1] = g;
        c->rgba[idx + 2] = b;
        c->rgba[idx + 3] = 255;
        return;
    }
    uint32_t inv = 255u - (uint32_t)a;
    c->rgba[idx + 0] = (uint8_t)(((uint32_t)r * a + (uint32_t)c->rgba[idx + 0] * inv + 127u) / 255u);
    c->rgba[idx + 1] = (uint8_t)(((uint32_t)g * a + (uint32_t)c->rgba[idx + 1] * inv + 127u) / 255u);
    c->rgba[idx + 2] = (uint8_t)(((uint32_t)b * a + (uint32_t)c->rgba[idx + 2] * inv + 127u) / 255u);
    c->rgba[idx + 3] = 255;
}

static inline void unpack_argb(uint32_t argb, uint8_t *a, uint8_t *r, uint8_t *g, uint8_t *b) {
    *a = (uint8_t)((argb >> 24) & 0xFFu);
    *r = (uint8_t)((argb >> 16) & 0xFFu);
    *g = (uint8_t)((argb >> 8) & 0xFFu);
    *b = (uint8_t)(argb & 0xFFu);
}

static void host_clear_grad_v3(MiniDashHostCtx *c, uint32_t c_top, uint32_t c_mid, uint32_t c_bot) {
    uint8_t at, rt, gt, bt, am, rm, gm, bm, ab, rb, gb, bb;
    unpack_argb(c_top, &at, &rt, &gt, &bt);
    unpack_argb(c_mid, &am, &rm, &gm, &bm);
    unpack_argb(c_bot, &ab, &rb, &gb, &bb);
    (void)at; (void)am; (void)ab;

    for (int y = 0; y < c->h; ++y) {
        float t = (float)y / (float)(c->h > 1 ? c->h - 1 : 1);
        uint8_t r, g, b;
        if (t < 0.5f) {
            float k = t * 2.0f;
            r = (uint8_t)(rt + (rm - rt) * k + 0.5f);
            g = (uint8_t)(gt + (gm - gt) * k + 0.5f);
            b = (uint8_t)(bt + (bm - bt) * k + 0.5f);
        } else {
            float k = (t - 0.5f) * 2.0f;
            r = (uint8_t)(rm + (rb - rm) * k + 0.5f);
            g = (uint8_t)(gm + (gb - gm) * k + 0.5f);
            b = (uint8_t)(bm + (bb - bm) * k + 0.5f);
        }
        uint8_t *row = c->rgba + (size_t)y * (size_t)c->w * 4u;
        for (int x = 0; x < c->w; ++x) {
            row[x * 4 + 0] = r;
            row[x * 4 + 1] = g;
            row[x * 4 + 2] = b;
            row[x * 4 + 3] = 255;
        }
    }
}

static void host_fill_grad_h(MiniDashHostCtx *c, float x, float y, float w, float h, float rad_in,
                             uint32_t c_left, uint32_t c_right) {
    if (w <= 0.0f || h <= 0.0f) return;
    uint8_t al, rl, gl, bl, ar, rr, gr, br;
    unpack_argb(c_left,  &al, &rl, &gl, &bl);
    unpack_argb(c_right, &ar, &rr, &gr, &br);

    float rad = maxf(0.0f, minf(rad_in, minf(w * 0.5f, h * 0.5f)));
    int x0 = (int)floorf(x) - 1; if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(y) - 1; if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(x + w) + 1; if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(y + h) + 1; if (y1 > c->h) y1 = c->h;

    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float bx = w * 0.5f - rad;
    float by = h * 0.5f - rad;

    for (int py = y0; py < y1; ++py) {
        float fy = (float)py + 0.5f;
        float qy = fabsf(fy - cy) - by;
        for (int px = x0; px < x1; ++px) {
            float fx = (float)px + 0.5f;
            float qx = fabsf(fx - cx) - bx;
            float sdf = hypotf(maxf(qx, 0.0f), maxf(qy, 0.0f)) + minf(maxf(qx, qy), 0.0f) - rad;
            float cov = clampf(0.5f - sdf, 0.0f, 1.0f);
            if (cov > 0.0f) {
                float k = clampf((fx - x) / w, 0.0f, 1.0f);
                uint8_t r = (uint8_t)(rl + (rr - rl) * k + 0.5f);
                uint8_t g = (uint8_t)(gl + (gr - gl) * k + 0.5f);
                uint8_t b = (uint8_t)(bl + (br - bl) * k + 0.5f);
                uint8_t a = (uint8_t)((al + (ar - al) * k) * cov + 0.5f);
                blend_px(c, px, py, r, g, b, a);
            }
        }
    }
}

static void host_fill_round_rect(MiniDashHostCtx *c, float x, float y, float w, float h, float rad_in, uint32_t argb) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (w <= 0.0f || h <= 0.0f || ca == 0) return;

    float rad = maxf(0.0f, minf(rad_in, minf(w * 0.5f, h * 0.5f)));
    int x0 = (int)floorf(x) - 1; if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(y) - 1; if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(x + w) + 1; if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(y + h) + 1; if (y1 > c->h) y1 = c->h;

    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float bx = w * 0.5f - rad;
    float by = h * 0.5f - rad;

    for (int py = y0; py < y1; ++py) {
        float qy = fabsf(((float)py + 0.5f) - cy) - by;
        for (int px = x0; px < x1; ++px) {
            float qx = fabsf(((float)px + 0.5f) - cx) - bx;
            float sdf = hypotf(maxf(qx, 0.0f), maxf(qy, 0.0f)) + minf(maxf(qx, qy), 0.0f) - rad;
            float cov = clampf(0.5f - sdf, 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

static void host_stroke_round_rect(MiniDashHostCtx *c, float x, float y, float w, float h, float rad_in,
                                   float thickness, uint32_t argb) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (w <= 0.0f || h <= 0.0f || thickness <= 0.0f || ca == 0) return;

    float rad = maxf(0.0f, minf(rad_in, minf(w * 0.5f, h * 0.5f)));
    float half_t = thickness * 0.5f;
    int pad = (int)ceilf(half_t) + 1;
    int x0 = (int)floorf(x) - pad; if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(y) - pad; if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(x + w) + pad; if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(y + h) + pad; if (y1 > c->h) y1 = c->h;

    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float bx = w * 0.5f - rad;
    float by = h * 0.5f - rad;

    for (int py = y0; py < y1; ++py) {
        float qy = fabsf(((float)py + 0.5f) - cy) - by;
        for (int px = x0; px < x1; ++px) {
            float qx = fabsf(((float)px + 0.5f) - cx) - bx;
            float sdf = hypotf(maxf(qx, 0.0f), maxf(qy, 0.0f)) + minf(maxf(qx, qy), 0.0f) - rad;
            float cov = clampf(half_t + 0.5f - fabsf(sdf), 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

static void host_fill_circle(MiniDashHostCtx *c, float cx, float cy, float rad, uint32_t argb) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (rad <= 0.0f || ca == 0) return;

    int x0 = (int)floorf(cx - rad) - 1; if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(cy - rad) - 1; if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(cx + rad) + 1;  if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(cy + rad) + 1;  if (y1 > c->h) y1 = c->h;

    for (int py = y0; py < y1; ++py) {
        float dy = (float)py + 0.5f - cy;
        for (int px = x0; px < x1; ++px) {
            float dx = (float)px + 0.5f - cx;
            float d = sqrtf(dx * dx + dy * dy);
            float cov = clampf(rad + 0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

static void host_stroke_circle(MiniDashHostCtx *c, float cx, float cy, float rad, float thickness, uint32_t argb) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (rad <= 0.0f || thickness <= 0.0f || ca == 0) return;

    float half_t = thickness * 0.5f;
    int pad = (int)ceilf(half_t) + 1;
    int x0 = (int)floorf(cx - rad) - pad; if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(cy - rad) - pad; if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(cx + rad) + pad;  if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(cy + rad) + pad;  if (y1 > c->h) y1 = c->h;

    for (int py = y0; py < y1; ++py) {
        float dy = (float)py + 0.5f - cy;
        for (int px = x0; px < x1; ++px) {
            float dx = (float)px + 0.5f - cx;
            float d = sqrtf(dx * dx + dy * dy);
            float cov = clampf(half_t + 0.5f - fabsf(d - rad), 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

static void host_draw_line(MiniDashHostCtx *c, float x0, float y0, float x1, float y1, float thickness, uint32_t argb) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (thickness <= 0.0f || ca == 0) return;

    float half = thickness * 0.5f;
    int pad = (int)ceilf(half) + 2;
    int bx0 = (int)floorf(minf(x0, x1)) - pad; if (bx0 < 0) bx0 = 0;
    int by0 = (int)floorf(minf(y0, y1)) - pad; if (by0 < 0) by0 = 0;
    int bx1 = (int)ceilf(maxf(x0, x1)) + pad;  if (bx1 > c->w) bx1 = c->w;
    int by1 = (int)ceilf(maxf(y0, y1)) + pad;  if (by1 > c->h) by1 = c->h;

    float vx = x1 - x0;
    float vy = y1 - y0;
    float len_sq = maxf(vx * vx + vy * vy, 1e-6f);

    for (int py = by0; py < by1; ++py) {
        float fy = (float)py + 0.5f;
        for (int px = bx0; px < bx1; ++px) {
            float fx = (float)px + 0.5f;
            float t = clampf(((fx - x0) * vx + (fy - y0) * vy) / len_sq, 0.0f, 1.0f);
            float dx = fx - (x0 + t * vx);
            float dy = fy - (y0 + t * vy);
            float d = sqrtf(dx * dx + dy * dy);
            float cov = clampf(half + 0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

/* Analytical SDF arc — single pass per pixel, zero seam / double-blending on translucent glow arcs */
static void host_draw_arc(MiniDashHostCtx *c, float cx, float cy, float rad, float thickness,
                          float start_deg, float sweep_deg, uint32_t argb, uint8_t round_cap) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (sweep_deg <= 0.1f || rad <= 0.0f || thickness <= 0.0f || ca == 0) return;

    float half_t = thickness * 0.5f;
    int pad = (int)ceilf(half_t) + 2;
    int x0 = (int)floorf(cx - rad) - pad; if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(cy - rad) - pad; if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(cx + rad) + pad;  if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(cy + rad) + pad;  if (y1 > c->h) y1 = c->h;

    float s_rad = start_deg * (float)(M_PI / 180.0);
    float e_rad = (start_deg + sweep_deg) * (float)(M_PI / 180.0);
    float sx = cx + cosf(s_rad) * rad;
    float sy = cy + sinf(s_rad) * rad;
    float ex = cx + cosf(e_rad) * rad;
    float ey = cy + sinf(e_rad) * rad;

    for (int py = y0; py < y1; ++py) {
        float fy = (float)py + 0.5f;
        float dy = fy - cy;
        for (int px = x0; px < x1; ++px) {
            float fx = (float)px + 0.5f;
            float dx = fx - cx;
            float dist = sqrtf(dx * dx + dy * dy);
            if (fabsf(dist - rad) > half_t + 1.5f) continue;

            float ang = atan2f(dy, dx) * (float)(180.0 / M_PI);
            float rel = fmodf(ang - start_deg, 360.0f);
            if (rel < 0.0f) rel += 360.0f;

            float d;
            if (rel <= sweep_deg) {
                d = fabsf(dist - rad);
            } else if (round_cap) {
                float ds = hypotf(fx - sx, fy - sy);
                float de = hypotf(fx - ex, fy - ey);
                d = minf(ds, de);
            } else {
                float over_start = (360.0f - rel) * (float)(M_PI / 180.0) * dist;
                float over_end   = (rel - sweep_deg) * (float)(M_PI / 180.0) * dist;
                float ang_d = minf(over_start, over_end);
                float rad_d = maxf(0.0f, fabsf(dist - rad) - half_t);
                d = half_t + hypotf(ang_d, rad_d);
            }

            float cov = clampf(half_t + 0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

static void host_fill_triangle(MiniDashHostCtx *c, float x0, float y0, float x1, float y1,
                               float x2, float y2, uint32_t argb) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (ca == 0) return;

    int bx0 = (int)floorf(minf(x0, minf(x1, x2))) - 1; if (bx0 < 0) bx0 = 0;
    int by0 = (int)floorf(minf(y0, minf(y1, y2))) - 1; if (by0 < 0) by0 = 0;
    int bx1 = (int)ceilf(maxf(x0, maxf(x1, x2))) + 1;  if (bx1 > c->w) bx1 = c->w;
    int by1 = (int)ceilf(maxf(y0, maxf(y1, y2))) + 1;  if (by1 > c->h) by1 = c->h;

    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (fabsf(area) < 1e-4f) return;
    float sign = area > 0.0f ? 1.0f : -1.0f;

    float l0 = maxf(hypotf(x1 - x0, y1 - y0), 1e-4f);
    float l1 = maxf(hypotf(x2 - x1, y2 - y1), 1e-4f);
    float l2 = maxf(hypotf(x0 - x2, y0 - y2), 1e-4f);

    for (int py = by0; py < by1; ++py) {
        float fy = (float)py + 0.5f;
        for (int px = bx0; px < bx1; ++px) {
            float fx = (float)px + 0.5f;
            float d0 = ((x1 - x0) * (fy - y0) - (y1 - y0) * (fx - x0)) * sign / l0;
            float d1 = ((x2 - x1) * (fy - y1) - (y2 - y1) * (fx - x1)) * sign / l1;
            float d2 = ((x0 - x2) * (fy - y2) - (y0 - y2) * (fx - x2)) * sign / l2;
            float cov = clampf(minf(d0, minf(d1, d2)) + 0.5f, 0.0f, 1.0f);
            if (cov > 0.0f) {
                blend_px(c, px, py, r, g, b, (uint8_t)((float)ca * cov + 0.5f));
            }
        }
    }
}

static void host_draw_radial_glow(MiniDashHostCtx *c, float cx, float cy, float rad, uint32_t inner_argb) {
    uint8_t ca, r, g, b;
    unpack_argb(inner_argb, &ca, &r, &g, &b);
    if (rad <= 1.0f || ca == 0) return;

    int x0 = (int)floorf(cx - rad); if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(cy - rad); if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(cx + rad);  if (x1 > c->w) x1 = c->w;
    int y1 = (int)ceilf(cy + rad);  if (y1 > c->h) y1 = c->h;

    for (int py = y0; py < y1; ++py) {
        float ny = ((float)py + 0.5f - cy) / rad;
        float ny2 = ny * ny;
        if (ny2 >= 1.0f) continue;
        for (int px = x0; px < x1; ++px) {
            float nx = ((float)px + 0.5f - cx) / rad;
            float r2 = nx * nx + ny2;
            if (r2 >= 1.0f) continue;
            float t = 1.0f - sqrtf(r2);
            float falloff = t * t * (1.2f - 0.2f * t);
            uint8_t a = (uint8_t)clampf((float)ca * falloff + 0.5f, 0.0f, 255.0f);
            if (a > 0) blend_px(c, px, py, r, g, b, a);
        }
    }
}

static HFONT create_gdi_font(float px, uint8_t weight) {
    int fw = (weight == MD_FONT_HEAVY) ? FW_HEAVY
           : ((weight == MD_FONT_BOLD) ? FW_BOLD : FW_NORMAL);
    int h = -(int)floorf(px + 0.5f);
    if (h > -8) h = -8;
    return CreateFontW(
        h, 0, 0, 0, fw, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS,
        L"Microsoft YaHei"
    );
}

static float host_measure_text_w(MiniDashHostCtx *c, float px, uint8_t font_weight, const char *utf8_text) {
    if (!utf8_text || !utf8_text[0]) return 0.0f;
    WCHAR wbuf[256];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8_text, -1, wbuf, 256) - 1;
    if (wlen <= 0) return 0.0f;

    HFONT f = create_gdi_font(px, font_weight);
    HGDIOBJ old = SelectObject(c->mem_dc, f);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(c->mem_dc, wbuf, wlen, &sz);
    SelectObject(c->mem_dc, old);
    DeleteObject(f);
    return (float)sz.cx;
}

static void host_draw_text(MiniDashHostCtx *c, float x, float y, float px,
                           uint8_t font_weight, uint8_t align, uint8_t baseline_mid,
                           uint32_t argb, const char *utf8_text) {
    uint8_t ca, r, g, b;
    unpack_argb(argb, &ca, &r, &g, &b);
    if (!utf8_text || !utf8_text[0] || ca == 0) return;

    WCHAR wbuf[256];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8_text, -1, wbuf, 256) - 1;
    if (wlen <= 0) return;

    HFONT f = create_gdi_font(px, font_weight);
    HGDIOBJ old = SelectObject(c->mem_dc, f);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(c->mem_dc, wbuf, wlen, &sz);

    int rw = sz.cx + 16; if (rw > TEXT_DIB_W) rw = TEXT_DIB_W;
    int rh = sz.cy + 16; if (rh > TEXT_DIB_H) rh = TEXT_DIB_H;

    /* Clear only the active glyph box in the offscreen DIB */
    for (int py = 0; py < rh; ++py) {
        memset(c->dib_bits + (size_t)py * TEXT_DIB_W, 0, (size_t)rw * sizeof(uint32_t));
    }

    SetBkMode(c->mem_dc, TRANSPARENT);
    SetTextColor(c->mem_dc, RGB(255, 255, 255));
    TextOutW(c->mem_dc, 4, 4, wbuf, wlen);
    GdiFlush();

    /* Compute tight vertical glyph bounds so centered big speed sits optically dead-center */
    int min_y = rh, max_y = -1;
    for (int py = 0; py < rh; ++py) {
        const uint32_t *row = c->dib_bits + (size_t)py * TEXT_DIB_W;
        for (int px_i = 0; px_i < rw; ++px_i) {
            if ((row[px_i] & 0xFFu) > 8u) {
                if (py < min_y) min_y = py;
                if (py > max_y) max_y = py;
                break;
            }
        }
    }

    float dst_x = x;
    if (align == MD_ALIGN_CENTER)      dst_x = x - (float)sz.cx * 0.5f;
    else if (align == MD_ALIGN_RIGHT)  dst_x = x - (float)sz.cx;

    float dst_y = y;
    if (baseline_mid && max_y >= min_y) {
        float ink_mid = 0.5f * (float)(min_y + max_y);
        dst_y = y - (ink_mid - 4.0f);
    } else if (baseline_mid) {
        dst_y = y - (float)sz.cy * 0.5f;
    } else if (max_y >= min_y) {
        dst_y = y - (float)(min_y - 4);
    }

    int ix0 = (int)floorf(dst_x + 0.5f) - 4;
    int iy0 = (int)floorf(dst_y + 0.5f) - 4;

    for (int py = 0; py < rh; ++py) {
        const uint32_t *row = c->dib_bits + (size_t)py * TEXT_DIB_W;
        for (int px_i = 0; px_i < rw; ++px_i) {
            uint8_t cov = (uint8_t)(row[px_i] & 0xFFu);
            if (cov > 0) {
                uint8_t a = (uint8_t)(((uint32_t)cov * ca + 127u) / 255u);
                blend_px(c, ix0 + px_i, iy0 + py, r, g, b, a);
            }
        }
    }

    SelectObject(c->mem_dc, old);
    DeleteObject(f);
}

static int32_t host_find_sprite(MiniDashHostCtx *c, const char *name) {
    (void)c; (void)name;
    return -1; /* Fallback to built-in Five-Elements Star emblem */
}

static void host_draw_sprite_circle(MiniDashHostCtx *c, int32_t id, float cx, float cy, float r) {
    (void)c; (void)id; (void)cx; (void)cy; (void)r;
}

static void host_restore_static_rect(MiniDashHostCtx *c, int16_t x, int16_t y, int16_t w, int16_t h) {
    if (!c->static_rgba || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : (int)x;
    int y0 = y < 0 ? 0 : (int)y;
    int x1 = (int)x + (int)w; if (x1 > c->w) x1 = c->w;
    int y1 = (int)y + (int)h; if (y1 > c->h) y1 = c->h;
    if (x1 <= x0 || y1 <= y0) return;
    size_t row_bytes = (size_t)(x1 - x0) * 4u;
    for (int py = y0; py < y1; ++py) {
        size_t off = ((size_t)py * (size_t)c->w + (size_t)x0) * 4u;
        memcpy(c->rgba + off, c->static_rgba + off, row_bytes);
    }
}

/* ---------------- Zero-dependency standard PNG writer (uncompressed deflate) ---------------- */

static uint32_t crc32_calc(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
        }
    }
    return ~crc;
}

static void write_be32(FILE *fp, uint32_t v) {
    uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    fwrite(b, 1, 4, fp);
}

static void write_png_chunk(FILE *fp, const char type[4], const uint8_t *data, uint32_t len) {
    write_be32(fp, len);
    fwrite(type, 1, 4, fp);
    if (len > 0) fwrite(data, 1, len, fp);

    uint8_t *crc_buf = (uint8_t *)malloc(4u + (size_t)len);
    memcpy(crc_buf, type, 4);
    if (len > 0) memcpy(crc_buf + 4, data, len);
    uint32_t crc = crc32_calc(crc_buf, 4u + (size_t)len);
    free(crc_buf);
    write_be32(fp, crc);
}

static int save_rgba_png(const char *path, const uint8_t *rgba, int w, int h) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;

    static const uint8_t PNG_SIG[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    fwrite(PNG_SIG, 1, 8, fp);

    uint8_t ihdr[13] = {
        (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
        (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h,
        8, 6, 0, 0, 0 /* 8-bit RGBA */
    };
    write_png_chunk(fp, "IHDR", ihdr, 13);

    size_t row_bytes = 1u + (size_t)w * 4u;
    size_t raw_len = row_bytes * (size_t)h;
    size_t max_blocks = (raw_len + 65534u) / 65535u;
    size_t zcap = 2u + raw_len + max_blocks * 5u + 4u;

    uint8_t *raw = (uint8_t *)malloc(raw_len);
    uint8_t *zbuf = (uint8_t *)malloc(zcap);
    if (!raw || !zbuf) {
        free(raw); free(zbuf); fclose(fp);
        return -1;
    }

    uint32_t adler_s1 = 1u, adler_s2 = 0u;
    for (int y = 0; y < h; ++y) {
        uint8_t *dst = raw + (size_t)y * row_bytes;
        dst[0] = 0; /* Filter type: None */
        memcpy(dst + 1, rgba + (size_t)y * (size_t)w * 4u, (size_t)w * 4u);
        for (size_t i = 0; i < row_bytes; ++i) {
            adler_s1 = (adler_s1 + dst[i]) % 65521u;
            adler_s2 = (adler_s2 + adler_s1) % 65521u;
        }
    }

    size_t zpos = 0;
    zbuf[zpos++] = 0x78; /* zlib CMF */
    zbuf[zpos++] = 0x01; /* zlib FLG (check bits valid) */

    size_t off = 0;
    while (off < raw_len) {
        size_t chunk = raw_len - off;
        if (chunk > 65535u) chunk = 65535u;
        int is_last = (off + chunk == raw_len);
        uint16_t len16 = (uint16_t)chunk;
        uint16_t nlen16 = (uint16_t)(~len16);
        zbuf[zpos++] = is_last ? 0x01 : 0x00;
        zbuf[zpos++] = (uint8_t)(len16 & 0xFFu);
        zbuf[zpos++] = (uint8_t)(len16 >> 8);
        zbuf[zpos++] = (uint8_t)(nlen16 & 0xFFu);
        zbuf[zpos++] = (uint8_t)(nlen16 >> 8);
        memcpy(zbuf + zpos, raw + off, chunk);
        zpos += chunk;
        off += chunk;
    }

    uint32_t adler = (adler_s2 << 16) | adler_s1;
    zbuf[zpos++] = (uint8_t)(adler >> 24);
    zbuf[zpos++] = (uint8_t)(adler >> 16);
    zbuf[zpos++] = (uint8_t)(adler >> 8);
    zbuf[zpos++] = (uint8_t)adler;

    write_png_chunk(fp, "IDAT", zbuf, (uint32_t)zpos);
    write_png_chunk(fp, "IEND", NULL, 0);

    free(raw);
    free(zbuf);
    fclose(fp);
    return 0;
}

int main(int argc, char **argv) {
    const char *out_path = (argc > 1) ? argv[1] : "ggbond_c_host_preview.png";

    const MiniDashThemePlugin *plugin = minidash_theme_entry(MINIDASH_PLUGIN_ABI_VERSION);
    if (!plugin) {
        fprintf(stderr, "ABI version mismatch\n");
        return 1;
    }

    MiniDashHostCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.w = CANVAS_W;
    ctx.h = CANVAS_H;
    ctx.rgba        = (uint8_t *)calloc((size_t)CANVAS_W * CANVAS_H * 4u, 1u);
    ctx.static_rgba = (uint8_t *)calloc((size_t)CANVAS_W * CANVAS_H * 4u, 1u);

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = TEXT_DIB_W;
    bmi.bmiHeader.biHeight      = -TEXT_DIB_H; /* top-down */
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    ctx.mem_dc  = CreateCompatibleDC(NULL);
    ctx.dib_bmp = CreateDIBSection(ctx.mem_dc, &bmi, DIB_RGB_COLORS, (void **)&ctx.dib_bits, NULL, 0);
    ctx.old_bmp = (HBITMAP)SelectObject(ctx.mem_dc, ctx.dib_bmp);

    MiniDashHostApi api = {
        (uint32_t)sizeof(MiniDashHostApi),
        host_clear_grad_v3,
        host_fill_grad_h,
        host_fill_round_rect,
        host_stroke_round_rect,
        host_fill_circle,
        host_stroke_circle,
        host_draw_line,
        host_draw_arc,
        host_fill_triangle,
        host_draw_radial_glow,
        host_draw_text,
        host_measure_text_w,
        host_find_sprite,
        host_draw_sprite_circle,
        host_restore_static_rect
    };

    void *state_buf = calloc(1u, plugin->state_size ? plugin->state_size : 1u);
    if (plugin->on_init(state_buf, &ctx, &api) != 0) {
        fprintf(stderr, "on_init failed\n");
        return 1;
    }

    /* Verify on_init rejects invalid ABI struct_size / NULL pointers */
    MiniDashHostApi bad_api;
    memset(&bad_api, 0, sizeof(bad_api));
    bad_api.struct_size = 4u;
    if (plugin->on_init(state_buf, &ctx, &bad_api) == 0) {
        fprintf(stderr, "[ERR] on_init failed to reject malformed HostApi\n");
        return 1;
    }
    plugin->on_init(state_buf, &ctx, &api);

    MiniDashTelemetry t;
    memset(&t, 0, sizeof(t));
    t.now_ms            = 2400;
    t.dt_ms             = 16;
    t.screen_w          = CANVAS_W;
    t.screen_h          = CANVAS_H;
    t.speed_kmh         = 58.0f;
    t.max_speed_kmh     = 64.0f;
    t.avg_speed_kmh     = 36.0f;
    t.scale_max_kmh     = 100.0f;
    t.soc_pct           = 84;
    t.power_w           = 1900;
    t.peak_power_w      = 3200;
    t.batt_voltage_v    = 79.4f;
    t.batt_current_a    = 23.9f;
    t.batt_temp_c       = 32.0f;
    t.batt_vdiff_v      = 0.014f;
    t.motor_temp_c      = 48;
    t.odo_km            = 1286.0f;
    t.trip_km           = 12.6f;
    t.trip_duration_sec = 1260;
    t.range_km          = 60.0f;
    t.front_bar         = 2.4f;
    t.front_temp_c      = 27;
    t.rear_bar          = 2.6f;
    t.rear_temp_c       = 31;
    t.heading_deg       = 128;
    t.phone_batt_pct    = 86;
    t.gear              = 1;
    t.driving_mode      = 1;
    t.clock_hour        = 11;
    t.clock_min         = 19;
    t.date_month        = 12;
    t.date_day          = 7;
    t.weekday           = 1;
    t.flags = MD_FLAG_BLE_CONNECTED | MD_FLAG_SOC_VALID | MD_FLAG_RANGE_VALID |
              MD_FLAG_TPMS_F_VALID  | MD_FLAG_TPMS_R_VALID | MD_FLAG_PHONE_VALID |
              MD_FLAG_HDG_VALID     | MD_FLAG_RTC_VALID | MD_FLAG_POWER_VALID |
              MD_FLAG_SHOW_TIRE;

    /* Multi-frame full vs incremental pixel-exact 0-diffs audit */
    {
        const size_t fb_bytes = (size_t)CANVAS_W * CANVAS_H * 4u;
        uint8_t *inc_fb  = (uint8_t *)calloc(fb_bytes, 1u);
        uint8_t *full_fb = (uint8_t *)calloc(fb_bytes, 1u);
        void *st_inc  = calloc(1u, plugin->state_size ? plugin->state_size : 1u);
        void *st_full = calloc(1u, plugin->state_size ? plugin->state_size : 1u);
        plugin->on_init(st_inc,  &ctx, &api);
        plugin->on_init(st_full, &ctx, &api);

        struct {
            const char *name;
            float spd;
            int32_t pwr;
            int32_t soc;
            uint8_t gear;
            uint8_t mode;
            int32_t motor_temp;
            float batt_temp;
            float vdiff;
            uint8_t month;
            uint8_t day;
            uint32_t now_ms;
            uint32_t add_f;
            uint32_t del_f;
        } seq[] = {
            { "boost_95",     95.0f,  4200, 84, 1, 1,  48,  32.0f, 0.014f, 12, 7, 2560, 0, 0 },
            { "stop_0",        0.0f,     0, 84, 0, 0,  48,  32.0f, 0.014f, 12, 7, 2720, 0, 0 },
            { "regen_82_s36", 82.0f,  -950, 36, 1, 1,  48,  32.0f, 0.014f, 12, 7, 2880, 0, 0 },
            { "regen_82_s34", 82.0f,  -950, 34, 1, 1,  48,  32.0f, 0.014f, 12, 7, 3040, 0, 0 },
            { "low18_cruise", 18.0f,   600, 18, 1, 0,  48,  32.0f, 0.014f, 12, 7, 3200, MD_FLAG_CRUISE, 0 },
            { "fault_lean",    0.0f,     0, 18, 0, 0,  48,  32.0f, 0.014f, 12, 7, 3360, MD_FLAG_FAULT, MD_FLAG_SHOW_TIRE },
            { "cold_sentinel", 0.0f,     0, 62, 0, 0, -99, -99.0f, 0.0f,    0, 0, 3520, MD_FLAG_READY, MD_FLAG_PHONE_VALID | MD_FLAG_SHOW_TIRE },
            { "turn_l_on",    42.0f,  1400, 62, 1, 1,  35,  24.0f, 0.012f,  0, 0, 2400, MD_FLAG_TURN_LEFT | MD_FLAG_HIGH_BEAM | MD_FLAG_READY, MD_FLAG_PHONE_VALID },
            { "turn_l_off",   42.0f,  1400, 62, 1, 1,  35,  24.0f, 0.012f,  0, 0, 2800, MD_FLAG_TURN_LEFT | MD_FLAG_HIGH_BEAM | MD_FLAG_READY, MD_FLAG_PHONE_VALID },
            { "turn_r_stand",  0.0f,     0, 62, 0, 0,  35,  24.0f, 0.012f,  0, 0, 3200, MD_FLAG_TURN_RIGHT | MD_FLAG_SIDE_STAND, MD_FLAG_PHONE_VALID }
        };
        MiniDashTelemetry mt = t;
        uint32_t base_f = t.flags;

        uint8_t *saved_fb = ctx.rgba;
        ctx.rgba = ctx.static_rgba;
        plugin->on_render_static(st_inc, &ctx, &api, &mt);
        memcpy(inc_fb, ctx.static_rgba, fb_bytes);

        int n_seq = (int)(sizeof(seq) / sizeof(seq[0]));
        for (int i = 0; i < n_seq; ++i) {
            mt.now_ms         = seq[i].now_ms;
            mt.dt_ms          = 160;
            mt.speed_kmh      = seq[i].spd;
            mt.power_w        = seq[i].pwr;
            mt.soc_pct        = seq[i].soc;
            mt.gear           = seq[i].gear;
            mt.driving_mode   = seq[i].mode;
            mt.motor_temp_c   = seq[i].motor_temp;
            mt.batt_temp_c    = seq[i].batt_temp;
            mt.batt_vdiff_v   = seq[i].vdiff;
            mt.date_month     = seq[i].month;
            mt.date_day       = seq[i].day;
            mt.flags          = (base_f | seq[i].add_f) & ~seq[i].del_f;

            MiniDashRect dr[MINIDASH_MAX_DIRTY_RECTS];
            ctx.rgba = inc_fb;
            int nd = plugin->on_render_dynamic(st_inc, &ctx, &api, &mt, dr, MINIDASH_MAX_DIRTY_RECTS);

            ctx.rgba = full_fb;
            plugin->on_render(st_full, &ctx, &api, &mt);

            int diff_px = 0;
            int first_x = -1, first_y = -1;
            for (int py = 0; py < CANVAS_H; ++py) {
                for (int px = 0; px < CANVAS_W; ++px) {
                    size_t off = ((size_t)py * CANVAS_W + (size_t)px) * 4u;
                    if (memcmp(inc_fb + off, full_fb + off, 4u) != 0) {
                        if (diff_px == 0) { first_x = px; first_y = py; }
                        diff_px++;
                    }
                }
            }
            if (diff_px != 0) {
                fprintf(stderr, "[FAIL] C audit frame #%d (%s): %d pixel diffs (first at %d,%d)\n",
                        i, seq[i].name, diff_px, first_x, first_y);
                return 1;
            }
            printf("[PASS] C audit frame #%d (%-13s): dirty=%d, 0 pixel diffs\n", i, seq[i].name, nd);
        }

        /* Verify P-gear idle convergence yields dirty == 0 (allows 500ms sleep in firmware) */
        mt = t;
        mt.speed_kmh = 0.0f;
        mt.power_w = 0;
        mt.gear = 0;
        mt.driving_mode = 0;
        mt.flags = base_f & ~MD_FLAG_CHARGING;
        for (int step = 0; step < 12; ++step) {
            mt.now_ms += 160;
            mt.dt_ms = 160;
            MiniDashRect dr[MINIDASH_MAX_DIRTY_RECTS];
            ctx.rgba = inc_fb;
            plugin->on_render_dynamic(st_inc, &ctx, &api, &mt, dr, MINIDASH_MAX_DIRTY_RECTS);
            ctx.rgba = full_fb;
            plugin->on_render(st_full, &ctx, &api, &mt);
        }
        mt.now_ms += 16;
        mt.dt_ms = 16;
        {
            MiniDashRect dr[MINIDASH_MAX_DIRTY_RECTS];
            ctx.rgba = inc_fb;
            int nd_idle = plugin->on_render_dynamic(st_inc, &ctx, &api, &mt, dr, MINIDASH_MAX_DIRTY_RECTS);
            ctx.rgba = full_fb;
            plugin->on_render(st_full, &ctx, &api, &mt);
            if (nd_idle != 0) {
                fprintf(stderr, "[FAIL] C audit P-gear idle expected dirty=0, got %d\n", nd_idle);
                return 1;
            }
            printf("[PASS] C audit P-gear idle: dirty=%d (stationary lollipop stopped)\n", nd_idle);
        }

        /* Verify MD_FLAG_FORCE_REDRAW restores corrupted dynamic zones without calling on_render_static */
        for (int py = 180; py < 360; ++py) {
            for (int px = 380; px < 640; ++px) {
                size_t off = ((size_t)py * CANVAS_W + (size_t)px) * 4u;
                inc_fb[off + 0] = 255; inc_fb[off + 1] = 0; inc_fb[off + 2] = 255; inc_fb[off + 3] = 255;
            }
        }
        for (int py = 120; py < 220; ++py) {
            for (int px = 40; px < 240; ++px) {
                size_t off = ((size_t)py * CANVAS_W + (size_t)px) * 4u;
                inc_fb[off + 0] = 255; inc_fb[off + 1] = 0; inc_fb[off + 2] = 255; inc_fb[off + 3] = 255;
            }
        }
        mt.now_ms += 16;
        mt.dt_ms = 16;
        mt.flags |= MD_FLAG_FORCE_REDRAW;
        {
            MiniDashRect dr[MINIDASH_MAX_DIRTY_RECTS];
            ctx.rgba = inc_fb;
            int nd_force = plugin->on_render_dynamic(st_inc, &ctx, &api, &mt, dr, MINIDASH_MAX_DIRTY_RECTS);
            ctx.rgba = full_fb;
            plugin->on_render(st_full, &ctx, &api, &mt);
            int diff_px = 0;
            for (size_t off = 0; off < fb_bytes; off += 4u) {
                if (memcmp(inc_fb + off, full_fb + off, 4u) != 0) diff_px++;
            }
            if (nd_force != 7 || diff_px != 0) {
                fprintf(stderr, "[FAIL] C audit FORCE_REDRAW: nd=%d diffs=%d\n", nd_force, diff_px);
                return 1;
            }
            printf("[PASS] C audit FORCE_REDRAW: dirty=%d, 0 pixel diffs\n", nd_force);
        }
        mt.flags &= ~MD_FLAG_FORCE_REDRAW;

        ctx.rgba = saved_fb;
        free(st_inc); free(st_full);
        free(inc_fb); free(full_fb);
    }

    LARGE_INTEGER freq, t0, t1, t2, t3;
    QueryPerformanceFrequency(&freq);

    /* Pass 1: build cached static layer once (as firmware does on theme load) */
    uint8_t *back_fb = ctx.rgba;
    ctx.rgba = ctx.static_rgba;
    QueryPerformanceCounter(&t0);
    plugin->on_render_static(state_buf, &ctx, &api, &t);
    QueryPerformanceCounter(&t1);
    ctx.rgba = back_fb;
    memcpy(ctx.rgba, ctx.static_rgba, (size_t)CANVAS_W * CANVAS_H * 4u);

    /* Pass 2: initial dynamic paint (all 7 zones) */
    MiniDashRect dirty1[MINIDASH_MAX_DIRTY_RECTS];
    int n_dirty1 = plugin->on_render_dynamic(state_buf, &ctx, &api, &t, dirty1, MINIDASH_MAX_DIRTY_RECTS);
    QueryPerformanceCounter(&t2);

    /* Pass 3: incremental frame (only speed/power nudged — exercises restore_static_rect + dirty pruning) */
    t.now_ms   += 16;
    t.speed_kmh = 58.2f;
    t.power_w   = 1920;
    MiniDashRect dirty2[MINIDASH_MAX_DIRTY_RECTS];
    int n_dirty2 = plugin->on_render_dynamic(state_buf, &ctx, &api, &t, dirty2, MINIDASH_MAX_DIRTY_RECTS);
    QueryPerformanceCounter(&t3);

    double static_ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
    double init_ms   = (double)(t2.QuadPart - t1.QuadPart) * 1000.0 / (double)freq.QuadPart;
    double inc_ms    = (double)(t3.QuadPart - t2.QuadPart) * 1000.0 / (double)freq.QuadPart;

    int rc = save_rgba_png(out_path, ctx.rgba, CANVAS_W, CANVAS_H);
    if (rc == 0) {
        printf("[OK] Pure-C ABI v2 host rendered %s (%dx%d) -> %s\n",
               plugin->id, CANVAS_W, CANVAS_H, out_path);
        printf("     static=%.2f ms | frame1(dirty=%d)=%.2f ms | frame2_inc(dirty=%d)=%.2f ms\n",
               static_ms, n_dirty1, init_ms, n_dirty2, inc_ms);
        for (int i = 0; i < n_dirty2; ++i) {
            printf("     dirty2[%d] = (%d, %d, %dx%d)\n",
                   i, (int)dirty2[i].x, (int)dirty2[i].y, (int)dirty2[i].w, (int)dirty2[i].h);
        }
    } else {
        fprintf(stderr, "[ERR] Failed to save %s\n", out_path);
    }

    free(state_buf);
    SelectObject(ctx.mem_dc, ctx.old_bmp);
    DeleteObject(ctx.dib_bmp);
    DeleteDC(ctx.mem_dc);
    free(ctx.static_rgba);
    free(ctx.rgba);
    return rc == 0 ? 0 : 1;
}
