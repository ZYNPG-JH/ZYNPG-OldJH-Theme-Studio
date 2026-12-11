/*
 * 理想星环 · 曜石鎏金 (com.zeewho.style.li-halo) — 纯 C99 零堆分配原生布局插件 (ABI v2.1)
 *
 * 移植自 zeewho-labs/themes/themes/com.zeewho.style.li-halo/theme.js
 * - 零 malloc / free，全部运行状态、阻尼色板、功率波形历史与 8 分区脏矩形缓存存放在固定结构体 LiHaloState 中
 * - 静态层预烘焙 (on_render_static) + 8 严格无重叠分区脏矩形增量刷新 (on_render_dynamic)
 * - 致敬理想 MEGA Home / L9 Livis 旗舰座舱美学：
 *   暖曜石纵深底幕 + 贯穿无断点星环光穹 + 精密钟表线性速尺与钻石光针 +
 *   巨幅温润象牙白车速 / P 档静谧座舱 + 双向零点液态功率轨 +
 *   双联曜石磨砂玻璃浮台（能源续航 / 行程丝绒功率波形 / 俯视双轮胎压雕塑）+
 *   中央同心星环呼吸核 + L9 Livis 双发丝铂金腰线底栏
 */

#include "minidash_plugin_abi.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define LI_POWER_HIST_LEN 36

/* ---------------- Math & Color Helpers ---------------- */

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Rgb8;

typedef struct {
    float r;
    float g;
    float b;
} RgbF;

typedef struct {
    Rgb8 halo_core;
    Rgb8 halo_mid;
    Rgb8 halo_wash;
    Rgb8 rim;
    Rgb8 accent;
    Rgb8 speed_ink;
    Rgb8 glass_top;
    Rgb8 glass_bot;
    uint8_t warm_high_ticks;
} LiPalette;

static const LiPalette kPalSport = {
    {255, 245, 234}, {240, 166, 108}, {214,  94,  66},
    {236, 186, 146}, {230, 118,  78}, {252, 246, 238},
    { 40,  26,  24}, { 15,  11,  11}, 1u
};

static const LiPalette kPalStreet = {
    {255, 251, 244}, {226, 208, 178}, {174, 152, 118},
    {236, 224, 204}, {216, 196, 162}, {253, 251, 246},
    { 33,  31,  29}, { 13,  12,  12}, 1u
};

static const LiPalette kPalEco = {
    {242, 252, 248}, {104, 204, 162}, { 44, 132, 100},
    {190, 218, 206}, { 68, 186, 142}, {245, 251, 248},
    { 20,  34,  29}, { 10,  15,  13}, 0u
};

static const LiPalette kPalAdBlue = {
    {240, 248, 255}, { 96, 178, 255}, { 44, 120, 212},
    {180, 216, 250}, { 77, 168, 255}, {244, 249, 255},
    { 22,  32,  46}, { 10,  14,  20}, 0u
};

static const LiPalette kPalSnowAmber = {
    {255, 247, 230}, {246, 176,  59}, {201, 120,  20},
    {250, 209, 132}, {245, 166,  35}, {255, 231, 184},
    { 38,  30,  19}, { 15,  12,   9}, 1u
};

static const LiPalette kPalGpsSilver = {
    {244, 248, 252}, {184, 200, 216}, {104, 124, 148},
    {206, 218, 232}, {152, 174, 198}, {244, 248, 252},
    { 26,  31,  38}, { 11,  13,  17}, 0u
};

static const Rgb8 kColRegen  = { 70, 201, 158};
static const Rgb8 kColAdBlue = { 77, 168, 255};
static const Rgb8 kColWarn   = {229,  83,  75};
static const Rgb8 kColCharge = { 62, 214, 144};

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }

static float roundf_k(float v) {
    return v >= 0.0f ? floorf(v + 0.5f) : ceilf(v - 0.5f);
}

static uint8_t clamp_u8(float v) {
    if (v <= 0.0f) return 0u;
    if (v >= 255.0f) return 255u;
    return (uint8_t)(v + 0.5f);
}

static uint32_t rgba_rgb(Rgb8 c, float alpha01) {
    return md_argb(clamp_u8(clampf(alpha01, 0.0f, 1.0f) * 255.0f), c.r, c.g, c.b);
}

static Rgb8 mix_rgb(Rgb8 a, Rgb8 b, float t) {
    float k = clampf(t, 0.0f, 1.0f);
    Rgb8 out;
    out.r = clamp_u8((float)a.r + ((float)b.r - (float)a.r) * k);
    out.g = clamp_u8((float)a.g + ((float)b.g - (float)a.g) * k);
    out.b = clamp_u8((float)a.b + ((float)b.b - (float)a.b) * k);
    return out;
}

static float dampf_eps(float cur, float target, float lambda, float dt, float eps) {
    if (fabsf(target - cur) <= eps) return target;
    float k = 1.0f - expf(-lambda * clampf(dt, 0.0f, 0.25f));
    float next = cur + (target - cur) * k;
    return fabsf(target - next) <= eps ? target : next;
}

static void damp_rgbf(RgbF *cur, Rgb8 target, float lambda, float dt) {
    cur->r = dampf_eps(cur->r, (float)target.r, lambda, dt, 0.35f);
    cur->g = dampf_eps(cur->g, (float)target.g, lambda, dt, 0.35f);
    cur->b = dampf_eps(cur->b, (float)target.b, lambda, dt, 0.35f);
}

static Rgb8 rgbf_to_rgb8(RgbF c) {
    Rgb8 out;
    out.r = clamp_u8(c.r);
    out.g = clamp_u8(c.g);
    out.b = clamp_u8(c.b);
    return out;
}

static uint32_t rgb8_pack(Rgb8 c) {
    return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | (uint32_t)c.b;
}

static float smoothstep01(float t) {
    float x = clampf(t, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

static uint32_t fnv1a_step(uint32_t h, uint32_t v) {
    h ^= (v & 0xFFu);         h *= 16777619u;
    h ^= ((v >> 8) & 0xFFu);  h *= 16777619u;
    h ^= ((v >> 16) & 0xFFu); h *= 16777619u;
    h ^= ((v >> 24) & 0xFFu); h *= 16777619u;
    return h;
}

static uint32_t fnv1a_str(uint32_t h, const char *s) {
    if (!s) return h;
    while (*s) {
        h ^= (uint8_t)(*s++);
        h *= 16777619u;
    }
    return h;
}

/* ---------------- ABI v2 / v2.1 Validation & Safe Extended Wrappers ---------------- */

static int validate_host_api(const MiniDashHostApi *api) {
    uint32_t min_base = (uint32_t)(offsetof(MiniDashHostApi, restore_static_rect) + sizeof(api->restore_static_rect));
    if (!api || api->struct_size < min_base) {
        return 0;
    }
    return api->clear_grad_v3 != NULL
        && api->fill_grad_h != NULL
        && api->fill_round_rect != NULL
        && api->stroke_round_rect != NULL
        && api->fill_circle != NULL
        && api->stroke_circle != NULL
        && api->draw_line != NULL
        && api->draw_arc != NULL
        && api->fill_triangle != NULL
        && api->draw_radial_glow != NULL
        && api->draw_text != NULL
        && api->measure_text_w != NULL;
}

static int has_v21_api(const MiniDashHostApi *api) {
    return api && api->struct_size >= (uint32_t)sizeof(MiniDashHostApi);
}

static void safe_set_clip(MiniDashHostCtx *ctx, const MiniDashHostApi *api, MiniDashRect r) {
    if (has_v21_api(api) && api->set_clip_rect) {
        api->set_clip_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

static void safe_clear_clip(MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (has_v21_api(api) && api->set_clip_rect) {
        api->set_clip_rect(ctx, 0, 0, 0, 0);
    }
}

static void safe_fill_grad_v(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             float x, float y, float w, float h, float r,
                             uint32_t c_top, uint32_t c_bot) {
    if (has_v21_api(api) && api->fill_grad_v) {
        api->fill_grad_v(ctx, x, y, w, h, r, c_top, c_bot);
    } else {
        uint8_t a = (uint8_t)(((c_top >> 24) + (c_bot >> 24)) >> 1);
        uint8_t rv = (uint8_t)((((c_top >> 16) & 0xFFu) + ((c_bot >> 16) & 0xFFu)) >> 1);
        uint8_t gv = (uint8_t)((((c_top >> 8) & 0xFFu) + ((c_bot >> 8) & 0xFFu)) >> 1);
        uint8_t bv = (uint8_t)(((c_top & 0xFFu) + (c_bot & 0xFFu)) >> 1);
        api->fill_round_rect(ctx, x, y, w, h, r, md_argb(a, rv, gv, bv));
    }
}

static void safe_elliptical_glow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 float cx, float cy, float rx, float ry,
                                 uint32_t inner_argb) {
    if (has_v21_api(api) && api->draw_elliptical_glow) {
        api->draw_elliptical_glow(ctx, cx, cy, rx, ry, 0.0f, inner_argb);
    } else {
        api->draw_radial_glow(ctx, cx, cy, minf(rx, ry), inner_argb);
    }
}

/* ---------------- Callsign & Options Parser ---------------- */

typedef struct {
    int  forced_mode;      /* -1 = follow vehicle, 0 = ECO, 1 = SPORT, 2 = STREET */
    int  forced_palette;   /* -1 = mode-linked, 0 = GOLD(street), 1 = JADE(eco), 2 = BLUE, 3 = AMBER */
    int  lead_zero;        /* [LEADZERO] */
    int  static_halo;      /* [STATIC_HALO] */
    char veh_name[48];
} LiOptions;

static char ascii_upper(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static int ci_eq_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (!a[i] || !b[i]) return 0;
        if (ascii_upper(a[i]) != ascii_upper(b[i])) return 0;
    }
    return 1;
}

static void parse_options(const char *raw_callsign, LiOptions *opt) {
    memset(opt, 0, sizeof(*opt));
    opt->forced_mode = -1;
    opt->forced_palette = -1;

    const char *src = (raw_callsign && raw_callsign[0]) ? raw_callsign : "ZEEHO AE5";
    char cleaned[48];
    size_t out_len = 0;
    const char *p = src;

    while (*p && out_len + 1 < sizeof(cleaned)) {
        if (*p == '[') {
            const char *end = strchr(p + 1, ']');
            if (end) {
                size_t tag_len = (size_t)(end - (p + 1));
                const char *tag = p + 1;
                if (tag_len == 3 && ci_eq_n(tag, "ECO", 3)) {
                    opt->forced_mode = 0;
                } else if (tag_len == 5 && ci_eq_n(tag, "SPORT", 5)) {
                    opt->forced_mode = 1;
                } else if (tag_len == 6 && ci_eq_n(tag, "STREET", 6)) {
                    opt->forced_mode = 2;
                } else if (tag_len == 4 && ci_eq_n(tag, "GOLD", 4)) {
                    opt->forced_palette = 0;
                } else if (tag_len == 4 && ci_eq_n(tag, "JADE", 4)) {
                    opt->forced_palette = 1;
                } else if (tag_len == 4 && ci_eq_n(tag, "BLUE", 4)) {
                    opt->forced_palette = 2;
                } else if (tag_len == 5 && ci_eq_n(tag, "AMBER", 5)) {
                    opt->forced_palette = 3;
                } else if (tag_len == 8 && ci_eq_n(tag, "LEADZERO", 8)) {
                    opt->lead_zero = 1;
                } else if (tag_len == 11 && ci_eq_n(tag, "STATIC_HALO", 11)) {
                    opt->static_halo = 1;
                }
                p = end + 1;
                continue;
            }
        }
        cleaned[out_len++] = *p++;
    }
    cleaned[out_len] = '\0';

    /* Trim leading/trailing spaces & collapse double spaces */
    size_t s = 0;
    while (cleaned[s] == ' ' || cleaned[s] == '\t') ++s;
    size_t e = out_len;
    while (e > s && (cleaned[e - 1] == ' ' || cleaned[e - 1] == '\t')) --e;

    size_t dst = 0;
    int prev_sp = 0;
    for (size_t i = s; i < e && dst + 1 < sizeof(opt->veh_name); ++i) {
        int is_sp = (cleaned[i] == ' ' || cleaned[i] == '\t');
        if (is_sp && prev_sp) continue;
        opt->veh_name[dst++] = is_sp ? ' ' : cleaned[i];
        prev_sp = is_sp;
    }
    opt->veh_name[dst] = '\0';
    if (opt->veh_name[0] == '\0') {
        snprintf(opt->veh_name, sizeof(opt->veh_name), "ZEEHO AE5");
    }
}

/* ---------------- Layout & Strictly Disjoint Dirty Zones ---------------- */

typedef struct {
    float W, H, u, sc;
    float pad_x, inner_x, inner_w, inner_r, mid_x;
    float top_h, bot_h, body_top, body_bot, body_h;

    /* Star Ring & Speed Ruler */
    float halo_span_w, arch_xl, arch_xr, halo_peak_y, halo_drop;
    float ruler_w, ruler_xl, ruler_xr, ruler_y;

    /* Central Hero Stage & Power Rail */
    float hero_top, wings_h, wings_top, hero_h;
    float speed_cy, power_rail_y, rail_w, rail_x;

    /* Bottom Twin Glass Wings & Center Halo Core */
    float wings_span_w, left_card_x, right_card_x, wing_w, core_gap_w;

    /* 8 Strictly Non-Overlapping Dirty Zones */
    MiniDashRect z_top;
    MiniDashRect z_halo;
    MiniDashRect z_hero;
    MiniDashRect z_power;
    MiniDashRect z_left_card;
    MiniDashRect z_center_orb;
    MiniDashRect z_right_card;
    MiniDashRect z_bot;
} LiLayout;

static MiniDashRect make_clamped_rect(float x, float y, float w, float h, float max_w, float max_h) {
    int ix0 = (int)floorf(x);
    int iy0 = (int)floorf(y);
    int ix1 = (int)ceilf(x + w);
    int iy1 = (int)ceilf(y + h);
    int mw = (int)max_w;
    int mh = (int)max_h;
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > mw) ix1 = mw;
    if (iy1 > mh) iy1 = mh;
    if (ix1 < ix0) ix1 = ix0;
    if (iy1 < iy0) iy1 = iy0;
    MiniDashRect r;
    r.x = (int16_t)ix0;
    r.y = (int16_t)iy0;
    r.w = (int16_t)(ix1 - ix0);
    r.h = (int16_t)(iy1 - iy0);
    return r;
}

static void push_dirty(MiniDashRect *out, int *count, int max_dirty, MiniDashRect r) {
    if (out && count && *count < max_dirty && r.w > 0 && r.h > 0) {
        out[*count] = r;
        (*count)++;
    }
}

static void compute_layout(const MiniDashTelemetry *t, LiLayout *L) {
    L->W = (float)(t->screen_w ? t->screen_w : 1024);
    L->H = (float)(t->screen_h ? t->screen_h : 600);
    L->u = minf(L->W / 1024.0f, L->H / 600.0f);

    L->pad_x   = roundf_k(clampf(L->W * 0.030f, 16.0f * L->u, 46.0f * L->u));
    L->inner_x = L->pad_x;
    L->inner_w = maxf(240.0f, L->W - L->pad_x * 2.0f);
    L->inner_r = L->inner_x + L->inner_w;
    L->mid_x   = L->W * 0.5f;

    L->top_h    = roundf_k(clampf(L->H * 0.086f, 34.0f, 56.0f * L->u));
    L->bot_h    = roundf_k(clampf(L->H * 0.094f, 38.0f, 60.0f * L->u));
    L->body_top = L->top_h;
    L->body_bot = L->H - L->bot_h;
    L->body_h   = maxf(160.0f, L->body_bot - L->body_top);
    L->sc       = minf(L->body_h / 490.0f, L->inner_w / 960.0f);

    /* Star Ring & Speed Ruler */
    L->halo_span_w = minf(L->inner_w * 0.92f, maxf(L->inner_w * 0.86f, L->H * 2.05f));
    L->arch_xl     = L->mid_x - L->halo_span_w * 0.5f;
    L->arch_xr     = L->mid_x + L->halo_span_w * 0.5f;
    L->halo_peak_y = L->body_top + roundf_k(L->body_h * 0.036f);
    L->halo_drop   = roundf_k(clampf(L->body_h * 0.048f, 14.0f * L->sc, 28.0f * L->sc));

    L->ruler_w  = minf(L->halo_span_w * 0.78f, maxf(420.0f * L->sc, L->inner_w * 0.70f));
    L->ruler_xl = L->mid_x - L->ruler_w * 0.5f;
    L->ruler_xr = L->mid_x + L->ruler_w * 0.5f;
    L->ruler_y  = L->halo_peak_y + roundf_k(clampf(L->body_h * 0.068f, 22.0f * L->sc, 36.0f * L->sc));

    /* Central Hero & Power Rail */
    L->wings_h   = roundf_k(clampf(L->body_h * 0.315f, 114.0f, 178.0f * L->u));
    L->wings_top = L->body_bot - L->wings_h - roundf_k(clampf(L->body_h * 0.024f, 6.0f, 14.0f * L->u));
    L->hero_top  = L->ruler_y + roundf_k(L->body_h * 0.055f);
    L->hero_h    = maxf(120.0f, L->wings_top - L->hero_top);
    L->speed_cy  = L->hero_top + L->hero_h * 0.40f;
    L->power_rail_y = L->hero_top + L->hero_h * 0.86f;
    L->rail_w    = roundf_k(clampf(L->inner_w * 0.52f, 300.0f * L->sc, 540.0f * L->sc));
    L->rail_x    = L->mid_x - L->rail_w * 0.5f;

    /* Bottom Dual Glass Wings & Center Emblem */
    L->wings_span_w = minf(L->inner_w, roundf_k(L->H * 2.18f));
    L->core_gap_w   = roundf_k(clampf(L->wings_span_w * 0.090f, 56.0f * L->u, 96.0f * L->u));
    L->wing_w       = roundf_k((L->wings_span_w - L->core_gap_w) * 0.5f);
    L->left_card_x  = L->mid_x - L->wings_span_w * 0.5f;
    L->right_card_x = L->left_card_x + L->wing_w + L->core_gap_w;

    /* Compute strictly non-overlapping integer dirty zone bands */
    float y_top_end   = roundf_k(L->top_h);                           /* ~52 */
    float y_halo_end  = roundf_k(L->ruler_y + 44.0f * L->sc);         /* ~148 */
    float y_pwr_start = roundf_k(L->power_rail_y - 34.0f * L->sc);    /* ~309 */
    float y_pwr_end   = roundf_k(L->wings_top - 4.0f * L->u);         /* ~373 */
    float y_card_top  = y_pwr_end;                                    /* ~373 */
    float y_bot_start = roundf_k(L->body_bot - 4.0f * L->u);          /* ~540 */
    float y_card_bot  = y_bot_start;                                  /* ~540 */

    float x_lcard_end = roundf_k(L->left_card_x + L->wing_w + 5.0f * L->u);
    float x_rcard_beg = roundf_k(L->right_card_x - 5.0f * L->u);
    if (x_lcard_end > x_rcard_beg - 40.0f) {
        float m = roundf_k(L->mid_x);
        x_lcard_end = m - 24.0f;
        x_rcard_beg = m + 24.0f;
    }

    L->z_top        = make_clamped_rect(0.0f, 0.0f, L->W, y_top_end, L->W, L->H);
    L->z_halo       = make_clamped_rect(0.0f, y_top_end, L->W, y_halo_end - y_top_end, L->W, L->H);
    L->z_hero       = make_clamped_rect(0.0f, y_halo_end, L->W, y_pwr_start - y_halo_end, L->W, L->H);
    L->z_power      = make_clamped_rect(L->rail_x - 36.0f * L->sc, y_pwr_start,
                                        L->rail_w + 72.0f * L->sc, y_pwr_end - y_pwr_start, L->W, L->H);
    L->z_left_card  = make_clamped_rect(0.0f, y_card_top, x_lcard_end, y_card_bot - y_card_top, L->W, L->H);
    L->z_center_orb = make_clamped_rect(x_lcard_end, y_card_top, x_rcard_beg - x_lcard_end, y_card_bot - y_card_top, L->W, L->H);
    L->z_right_card = make_clamped_rect(x_rcard_beg, y_card_top, L->W - x_rcard_beg, y_card_bot - y_card_top, L->W, L->H);
    L->z_bot        = make_clamped_rect(0.0f, y_bot_start, L->W, L->H - y_bot_start, L->W, L->H);
}

/* ---------------- Persistent Plugin State (Zero Heap) ---------------- */

typedef struct {
    int     inited;
    int     need_full;
    int     skip_restore;

    float   smooth_speed;
    float   smooth_power;
    float   smooth_soc;
    float   park_mix;
    float   cruise_mix;
    float   regen_mix;
    float   boost_mix;
    float   unfurl_prog;
    float   breath_factor;
    float   orb_pulse;
    int     was_park;

    RgbF    c_core;
    RgbF    c_mid;
    RgbF    c_wash;
    RgbF    c_rim;
    RgbF    c_accent;
    RgbF    c_pwr_text;

    float   power_hist[LI_POWER_HIST_LEN];
    int     hist_head;
    float   hist_timer;

    /* Per-zone quantized hash keys */
    uint32_t key_top;
    uint32_t key_halo;
    uint32_t key_hero;
    uint32_t key_power;
    uint32_t key_left_card;
    uint32_t key_center_orb;
    uint32_t key_right_card;
    uint32_t key_bot;
} LiHaloState;

typedef struct {
    Rgb8 core;
    Rgb8 mid;
    Rgb8 wash;
    Rgb8 rim;
    Rgb8 accent;
    Rgb8 pwr_text;
    Rgb8 speed_ink;
    Rgb8 glass_top;
    Rgb8 glass_bot;
    uint8_t warm_high_ticks;
} DynColors;

/* ---------------- Palette & Helper Logic ---------------- */

static const LiPalette *resolve_palette(int mode_id, int forced_palette, int ble_on) {
    if (forced_palette == 0) return &kPalStreet;
    if (forced_palette == 1) return &kPalEco;
    if (forced_palette == 2) return &kPalAdBlue;
    if (forced_palette == 3) return &kPalSnowAmber;
    if (!ble_on && mode_id < 0) return &kPalGpsSilver;
    if (mode_id == 0) return &kPalEco;
    if (mode_id == 2) return &kPalStreet;
    return &kPalSport;
}

static Rgb8 resolve_power_ink(int has_power, int is_regen, int is_charging, float power_w, const LiPalette *pal) {
    if (!has_power) return pal->rim;
    if (is_charging) return (Rgb8){154, 246, 206};
    if (is_regen)    return (Rgb8){ 96, 224, 178};
    if (power_w >= 3800.0f) return (Rgb8){255, 222, 162};
    return (Rgb8){252, 246, 238};
}

static const char *compass_dir_zh(int deg) {
    static const char *kDirs[8] = {"北", "东北", "东", "东南", "南", "西南", "西", "西北"};
    int d = ((deg % 360) + 360) % 360;
    int idx = ((d + 22) / 45) & 7;
    return kDirs[idx];
}

static void seed_power_history(LiHaloState *st, float cur_power, int is_regen, int is_charging) {
    for (int i = 0; i < LI_POWER_HIST_LEN; ++i) {
        float t = (float)i / (float)(LI_POWER_HIST_LEN - 1);
        float v = 0.0f;
        if (is_charging) {
            float chg = fabsf(cur_power);
            v = -chg * (0.45f + 0.55f * t);
        } else if (is_regen) {
            v = (t < 0.30f)
                ? (360.0f * (1.0f - t / 0.30f))
                : (cur_power * clampf((t - 0.30f) / 0.55f, 0.0f, 1.0f));
        } else {
            float base = maxf(0.0f, cur_power);
            float wave = 0.06f * sinf(t * 14.0f) * (1.0f - 0.5f * t);
            v = base * clampf(0.28f + 0.72f * t + wave, 0.0f, 1.0f);
        }
        st->power_hist[i] = v;
    }
    st->hist_head = 0;
    st->hist_timer = 0.0f;
}

static float get_hist_sample(const LiHaloState *st, int idx) {
    int pos = (st->hist_head + idx) % LI_POWER_HIST_LEN;
    return st->power_hist[pos];
}

static void push_hist_sample(LiHaloState *st, float val) {
    st->power_hist[st->hist_head] = val;
    st->hist_head = (st->hist_head + 1) % LI_POWER_HIST_LEN;
}

static void maybe_restore(const LiHaloState *st, MiniDashHostCtx *ctx,
                          const MiniDashHostApi *api, MiniDashRect r) {
    if (!st->skip_restore && api->restore_static_rect && r.w > 0 && r.h > 0) {
        api->restore_static_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

/* ---------------- Reusable Luxury Drawing Primitives ---------------- */

/* Fading symmetric horizontal hairline (fade-in -> bright center -> fade-out) */
static void draw_fading_hline(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float x, float y, float w, float h,
                              Rgb8 edge_rgb, Rgb8 center_rgb,
                              float a_edge, float a_mid, float a_center) {
    if (w < 8.0f) return;
    float q = w * 0.25f;
    float r = h * 0.5f;
    uint32_t c0 = rgba_rgb(edge_rgb, a_edge);
    uint32_t c1 = rgba_rgb(edge_rgb, a_mid);
    uint32_t c2 = rgba_rgb(center_rgb, a_center);
    api->fill_grad_h(ctx, x,          y, q,          h, r, c0, c1);
    api->fill_grad_h(ctx, x + q,      y, q,          h, 0.0f, c1, c2);
    api->fill_grad_h(ctx, x + q * 2.0f, y, q,        h, 0.0f, c2, c1);
    api->fill_grad_h(ctx, x + q * 3.0f, y, w - q * 3.0f, h, r, c1, c0);
}

/* Fading vertical hairline divider inside obsidian cards */
static void draw_fading_vline(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float x, float y, float h, Rgb8 rgb, float peak_a) {
    float half = h * 0.5f;
    uint32_t c0 = rgba_rgb(rgb, 0.0f);
    uint32_t c1 = rgba_rgb(rgb, peak_a);
    safe_fill_grad_v(ctx, api, x, y,        1.0f, half, 0.0f, c0, c1);
    safe_fill_grad_v(ctx, api, x, y + half, 1.0f, half, 0.0f, c1, c0);
}

/* 4-Layer Obsidian Frosted Glass Panel */
static void draw_obsidian_glass_panel(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      float x, float y, float w, float h, float radius,
                                      const DynColors *col, Rgb8 highlight_rgb) {
    float r = minf(radius, minf(w, h) * 0.42f);

    /* 1) Vertical warm obsidian glass body */
    safe_fill_grad_v(ctx, api, x, y, w, h, r,
                     rgba_rgb(col->glass_top, 0.78f),
                     rgba_rgb(col->glass_bot, 0.90f));

    /* 2) Top 38% subtle 3500K warm inner reflection */
    safe_fill_grad_v(ctx, api, x + 2.0f, y + 1.5f, w - 4.0f, h * 0.38f, maxf(0.0f, r - 2.0f),
                     rgba_rgb(col->core, 0.048f),
                     rgba_rgb(col->core, 0.0f));

    /* 3) Ultra-fine subtle perimeter rim */
    api->stroke_round_rect(ctx, x, y, w, h, r, 1.0f, rgba_rgb(highlight_rgb, 0.13f));

    /* 4) Signature 1.2px champagne platinum top-edge highlight */
    float inset = minf(r * 0.78f, w * 0.12f);
    float top_w = maxf(24.0f, w - inset * 2.0f);
    draw_fading_hline(ctx, api, x + inset, y, top_w, 1.3f,
                      highlight_rgb, col->core, 0.03f, 0.46f, 0.58f);
}

/* Smoked Obsidian Status Pill (right-aligned at right_x) */
static float draw_smoked_pill_right(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    float right_x, float cy, float sc,
                                    const char *text, Rgb8 accent_rgb, float eff_alpha) {
    float px = maxf(10.5f, roundf_k(11.5f * sc));
    float tw = api->measure_text_w(ctx, px, MD_FONT_BOLD, text);
    float dot_r = maxf(2.1f, 2.5f * sc);
    float pill_h = maxf(18.0f, roundf_k(20.0f * sc));
    float pill_w = tw + dot_r * 2.0f + 18.0f * sc;
    float x = right_x - pill_w;

    api->fill_round_rect(ctx, x, cy - pill_h * 0.5f, pill_w, pill_h, pill_h * 0.5f,
                         rgba_rgb(accent_rgb, 0.16f * eff_alpha));
    api->stroke_round_rect(ctx, x, cy - pill_h * 0.5f, pill_w, pill_h, pill_h * 0.5f, 0.9f,
                           rgba_rgb(accent_rgb, 0.54f * eff_alpha));
    api->fill_circle(ctx, x + 8.0f * sc + dot_r, cy, dot_r,
                     rgba_rgb(accent_rgb, 0.96f * eff_alpha));
    Rgb8 ink = mix_rgb(accent_rgb, (Rgb8){255, 252, 246}, 0.58f);
    api->draw_text(ctx, x + 12.0f * sc + dot_r * 2.0f, cy, px,
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(ink, 0.96f * eff_alpha), text);
    return pill_w;
}

/* Sleek vertical phone/vehicle battery icon (matches upstream theme.js) */
static void draw_sleek_battery_icon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    float cx, float cy, float sc, float ratio, uint32_t col) {
    api->fill_round_rect(ctx, cx - 2.0f * sc, cy - 7.0f * sc, 4.0f * sc, 1.6f * sc, 0.7f * sc, col);
    api->stroke_round_rect(ctx, cx - 4.5f * sc, cy - 5.4f * sc, 9.0f * sc, 11.4f * sc, 1.8f * sc, 1.2f * sc, col);
    float fh = maxf(1.6f * sc, 7.8f * sc * clampf(ratio, 0.0f, 1.0f));
    api->fill_round_rect(ctx, cx - 2.5f * sc, cy + 4.2f * sc - fh, 5.0f * sc, fh, 0.8f * sc, col);
}

/* 4 ascending sleek signal bars */
static void draw_sleek_signal_bars(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                   float x, float base_y, float sc, int lit_count, Rgb8 rim) {
    float bw = maxf(1.8f, 2.2f * sc);
    float step = 3.8f * sc;
    for (int i = 0; i < 4; ++i) {
        float bh = (3.6f + (float)i * 2.5f) * sc;
        uint32_t c = rgba_rgb(rim, (i < lit_count) ? 0.86f : 0.22f);
        api->fill_round_rect(ctx, x + (float)i * step, base_y - bh, bw, bh, 0.9f * sc, c);
    }
}

/* Turn signal arrow chevron */
static void draw_turn_chevron(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float cx, float cy, int dir, int lit, float sc) {
    Rgb8 c = {68, 224, 134};
    uint32_t col = rgba_rgb(c, lit ? 0.98f : 0.22f);
    if (lit) {
        api->draw_radial_glow(ctx, cx, cy, 13.0f * sc, rgba_rgb(c, 0.30f));
    }
    float s = 6.5f * sc;
    float d = (float)dir;
    api->fill_triangle(ctx,
                       cx + d * s * 1.15f, cy,
                       cx - d * s * 0.55f, cy - s * 0.88f,
                       cx - d * s * 0.55f, cy + s * 0.88f,
                       col);
    api->fill_round_rect(ctx,
                         (dir > 0) ? (cx - s * 1.25f) : (cx + s * 0.35f),
                         cy - s * 0.32f,
                         s * 0.95f, s * 0.64f, 1.2f * sc, col);
}

/* ---------------- Star Ring Optical Geometry ---------------- */

static float arch_center_y(float x, float xL, float xR, float peak_y, float drop) {
    float t = clampf((x - xL) / maxf(1.0f, xR - xL), 0.0f, 1.0f);
    float u = 2.0f * t - 1.0f;
    return peak_y + drop * u * u;
}

static float arch_bottom_y(float x, float xL, float xR, float peak_y, float drop, float h_center, float h_tip) {
    float t = clampf((x - xL) / maxf(1.0f, xR - xL), 0.0f, 1.0f);
    float u = 2.0f * t - 1.0f;
    float cy = peak_y + drop * u * u;
    float half_h = h_center - (h_center - h_tip) * u * u;
    return cy + half_h;
}

/*
 * Seamless Panoramic Star Ring Halo Dome:
 * Uses analytically anti-aliased concentric circular arcs (matching the shallow
 * parabolic dome to < 0.08 px) so there are ZERO polygon segment seams, creating
 * a genuine thick-wall optical light-guide tube with tapered glowing wing tips,
 * speed-locked specular crown bloom, and high-boost champagne ripples.
 */
static void draw_panoramic_star_ring(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     const LiLayout *L, const DynColors *col,
                                     float cursor_x, float unfurl_prog, float park_mix,
                                     float cruise_mix, float regen_mix, float boost_mix,
                                     float breath_factor, float warn_pulse,
                                     int is_fault, int is_charging, int static_halo,
                                     float ripple_phase) {
    float sc = L->sc;
    float unfurl_ease = smoothstep01(unfurl_prog);
    float span_scale = 0.72f + 0.28f * unfurl_ease;
    float cur_w = L->halo_span_w * span_scale;
    float half_w = cur_w * 0.5f;
    float peak_y = L->halo_peak_y;
    float drop = L->halo_drop;
    float cxL = L->mid_x - half_w;
    float cxR = L->mid_x + half_w;

    /* Exact circular arc passing through (-half_w, peak_y+drop), (0, peak_y), (+half_w, peak_y+drop) */
    float radius = (half_w * half_w + drop * drop) / maxf(2.0f, 2.0f * drop);
    float arc_cy = peak_y + radius;
    float half_deg = atan2f(half_w, radius - drop) * (float)(180.0 / M_PI);

    float intensity = breath_factor * (is_fault ? warn_pulse : 1.0f);
    Rgb8 wash_rgb = is_fault ? kColWarn : col->wash;
    Rgb8 mid_rgb  = is_fault ? mix_rgb(kColWarn, (Rgb8){255, 210, 196}, 0.32f) : col->mid;
    Rgb8 wing_rgb = (regen_mix > 0.05f)
        ? mix_rgb(wash_rgb, kColRegen, regen_mix * 0.85f)
        : (is_charging ? mix_rgb(wash_rgb, kColCharge, 0.55f) : wash_rgb);
    Rgb8 center_mid = (!is_fault && cruise_mix > 0.02f)
        ? mix_rgb(mid_rgb, kColAdBlue, cruise_mix * 0.92f)
        : mid_rgb;
    Rgb8 center_core = (!is_fault && cruise_mix > 0.02f)
        ? mix_rgb(col->core, (Rgb8){214, 240, 255}, cruise_mix * 0.85f)
        : col->core;

    /* Layer 1: Wide 3500K dome ambient wash (vertical radius stays strictly inside z_halo) */
    safe_elliptical_glow(ctx, api, L->mid_x, peak_y + drop * 0.24f,
                         cur_w * 0.46f, minf(22.0f * sc, maxf(14.0f, peak_y - (float)L->z_halo.y + 4.0f)),
                         rgba_rgb(center_mid, 0.22f * intensity));

    /*
     * Layer 2: Naturally tapered feathered outer halo mantle.
     * Widest sweeps are razor-thin while thick atmospheric glows stay near the crown,
     * eliminating blunt round-cap artifacts at the left/right wing tips.
     */
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 19.0f * sc,
                  270.0f - half_deg * 0.44f, half_deg * 0.88f,
                  rgba_rgb(wash_rgb, 0.065f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 14.5f * sc,
                  270.0f - half_deg * 0.56f, half_deg * 1.12f,
                  rgba_rgb(wash_rgb, 0.085f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 10.5f * sc,
                  270.0f - half_deg * 0.68f, half_deg * 1.36f,
                  rgba_rgb(wash_rgb, 0.115f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 6.8f * sc,
                  270.0f - half_deg * 0.78f, half_deg * 1.56f,
                  rgba_rgb(wing_rgb, 0.14f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 3.8f * sc,
                  270.0f - half_deg * 0.88f, half_deg * 1.76f,
                  rgba_rgb(wing_rgb, 0.17f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 1.8f * sc,
                  270.0f - half_deg * 0.98f, half_deg * 1.96f,
                  rgba_rgb(wing_rgb, 0.20f * intensity), 1);

    /* Layer 3: Thick-wall optical light-guide main body (smoothly tapered toward both tips) */
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 1.4f * sc,
                  270.0f - half_deg * 0.94f, half_deg * 1.88f,
                  rgba_rgb(wing_rgb, 0.42f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 2.8f * sc,
                  270.0f - half_deg * 0.84f, half_deg * 1.68f,
                  rgba_rgb(mid_rgb, 0.62f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 4.2f * sc,
                  270.0f - half_deg * 0.68f, half_deg * 1.36f,
                  rgba_rgb(center_mid, 0.76f * intensity), 1);

    /* Layer 4: Seamless silky 3500K filament core */
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 1.15f * sc,
                  270.0f - half_deg * 0.82f, half_deg * 1.64f,
                  rgba_rgb(col->core, 0.76f * intensity), 1);
    api->draw_arc(ctx, L->mid_x, arc_cy, radius, 1.95f * sc,
                  270.0f - half_deg * 0.58f, half_deg * 1.16f,
                  rgba_rgb(center_core, 0.96f * intensity), 1);

    /* Speed-tracking specular crown bloom locked 100% vertically to speed cursor X */
    if (park_mix < 0.92f) {
        float spot_x = clampf(cursor_x, cxL + cur_w * 0.06f, cxR - cur_w * 0.06f);
        float spot_y = arch_center_y(spot_x, cxL, cxR, peak_y, drop);
        float spot_a = 0.60f * intensity * (1.0f - park_mix);
        float max_ry = maxf(6.0f, spot_y - (float)L->z_halo.y - 1.0f);
        safe_elliptical_glow(ctx, api, spot_x, spot_y,
                             maxf(34.0f, 58.0f * sc), minf(16.0f * sc, max_ry),
                             rgba_rgb(center_core, spot_a * 0.72f));
        safe_elliptical_glow(ctx, api, spot_x, spot_y,
                             maxf(16.0f, 26.0f * sc), minf(7.5f * sc, max_ry),
                             rgba_rgb(center_core, spot_a));
    }

    /* P -> D wing-unfurl twin specular sweep */
    if (unfurl_prog < 0.99f) {
        float sw_a = sinf(unfurl_prog * (float)M_PI) * 0.72f;
        float off = unfurl_prog * 0.46f;
        float ts[2] = { 0.5f - off, 0.5f + off };
        for (int i = 0; i < 2; ++i) {
            float sx = cxL + ts[i] * cur_w;
            float sy = arch_center_y(sx, cxL, cxR, peak_y, drop);
            float max_ry = maxf(5.0f, sy - (float)L->z_halo.y - 1.0f);
            safe_elliptical_glow(ctx, api, sx, sy, 36.0f * sc, minf(11.0f * sc, max_ry),
                                 rgba_rgb(col->core, sw_a));
        }
    }

    /* High-boost subtle optical champagne ripples */
    if (boost_mix > 0.05f && !static_halo) {
        for (int k = 0; k < 2; ++k) {
            float ph = fmodf(ripple_phase + (float)k * 0.5f, 1.0f);
            float ra = sinf(ph * (float)M_PI) * 0.16f * boost_mix;
            if (ra < 0.015f) continue;
            float r_peak = peak_y + (4.0f + ph * 13.0f) * sc;
            float r_drop = drop + ph * 3.5f * sc;
            float rw = maxf(80.0f, half_w - 14.0f * sc);
            float rr = (rw * rw + r_drop * r_drop) / maxf(2.0f, 2.0f * r_drop);
            float r_deg = atan2f(rw, rr - r_drop) * (float)(180.0 / M_PI);
            api->draw_arc(ctx, L->mid_x, r_peak + rr, rr, 1.3f * sc,
                          270.0f - r_deg * 0.85f, r_deg * 1.70f,
                          rgba_rgb(col->rim, ra), 1);
        }
    }
}

/* Precision Horology Linear Speed Ruler + Optical Needle & Diamond Cursor */
static void draw_precision_speed_ruler(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                       const LiLayout *L, const DynColors *col,
                                       float speed_val, float scale_max, float park_mix,
                                       float cruise_mix, float unfurl_prog, int is_fault) {
    float sc = L->sc;
    float xL = L->ruler_xl;
    float w  = L->ruler_w;
    float y  = L->ruler_y;
    float ruler_a = 1.0f - 0.78f * park_mix;
    float ratio = clampf(speed_val / maxf(40.0f, scale_max), 0.0f, 1.0f);
    float cursor_x = xL + w * ratio;

    Rgb8 active_col = is_fault
        ? kColWarn
        : (cruise_mix > 0.35f ? mix_rgb(col->rim, kColAdBlue, cruise_mix) : col->rim);

    /* Base horology hairline track */
    draw_fading_hline(ctx, api, xL, y - 0.6f, w, 1.2f,
                      col->rim, col->rim, 0.05f * ruler_a, 0.22f * ruler_a, 0.22f * ruler_a);

    /* Achieved speed champagne progress ribbon */
    float fill_w = maxf(0.0f, cursor_x - xL);
    if (fill_w > 2.0f && park_mix < 0.95f) {
        float da = ruler_a * (1.0f - park_mix);
        float lh = maxf(1.8f, 2.4f * sc);
        float split = fill_w * 0.62f;
        api->fill_grad_h(ctx, xL, y - lh * 0.5f, split, lh, lh * 0.5f,
                         rgba_rgb(col->wash, 0.22f * da), rgba_rgb(col->mid, 0.78f * da));
        api->fill_grad_h(ctx, xL + split, y - lh * 0.5f, fill_w - split, lh, lh * 0.5f,
                         rgba_rgb(col->mid, 0.78f * da), rgba_rgb(col->core, 0.96f * da));
    }

    /* Precision graduated ticks (minor 5 / mid 10 / major 20) */
    int smax = (int)roundf_k(maxf(40.0f, scale_max));
    int minor_step = (smax > 140) ? 10 : 5;
    int major_step = (smax > 140) ? 30 : 20;
    float lbl_px = maxf(10.0f, roundf_k(11.0f * sc));
    char num_buf[16];

    for (int v = 0; v <= smax; v += minor_step) {
        float tv = (float)v / (float)smax;
        float tx = xL + w * tv;
        int is_major = ((v % major_step) == 0) || (v == smax);
        int is_mid   = (!is_major) && ((v % (minor_step * 2)) == 0);
        int is_high  = (tv >= 0.80f);
        int is_lit   = (park_mix < 0.5f) && ((float)v <= speed_val + 0.5f);
        float near_c = (park_mix < 0.5f) ? maxf(0.0f, 1.0f - fabsf(tx - cursor_x) / (56.0f * sc)) : 0.0f;

        float tick_h = (is_major ? 8.5f : (is_mid ? 5.8f : 3.6f)) * sc;
        float tick_w = (is_major ? 1.35f : 0.85f) * sc;
        uint32_t tcol;
        if (is_high && is_lit) {
            Rgb8 hc = col->warm_high_ticks ? (Rgb8){232, 120, 88} : active_col;
            tcol = rgba_rgb(hc, (0.78f + 0.22f * near_c) * ruler_a);
        } else if (is_lit) {
            tcol = rgba_rgb(active_col, (0.56f + 0.40f * near_c) * ruler_a);
        } else if (is_high && col->warm_high_ticks) {
            tcol = rgba_rgb((Rgb8){220, 118, 92}, 0.30f * ruler_a);
        } else {
            tcol = rgba_rgb(col->rim, (is_major ? 0.30f : 0.16f) * ruler_a);
        }

        api->draw_line(ctx, tx, y + 1.6f * sc, tx, y + 1.6f * sc + tick_h, tick_w, tcol);

        if (is_major && (v < smax || (smax % major_step) == 0)) {
            uint32_t lcol = is_lit
                ? rgba_rgb(col->core, (0.58f + 0.40f * near_c) * ruler_a)
                : rgba_rgb(col->rim, 0.38f * ruler_a);
            snprintf(num_buf, sizeof(num_buf), "%d", v);
            api->draw_text(ctx, tx, y + tick_h + 6.0f * sc, lbl_px,
                           MD_FONT_REGULAR, MD_ALIGN_CENTER, 0, lcol, num_buf);
        }
    }

    /* Optical needle connecting Star Ring arch bottom to diamond cursor */
    if (park_mix < 0.92f) {
        float ca = 1.0f - park_mix;
        float span_scale = 0.72f + 0.28f * smoothstep01(unfurl_prog);
        float cur_w = L->halo_span_w * span_scale;
        float axL = L->mid_x - cur_w * 0.5f;
        float axR = L->mid_x + cur_w * 0.5f;
        float arch_bot = arch_bottom_y(cursor_x, axL, axR, L->halo_peak_y, L->halo_drop,
                                       maxf(2.6f, 4.1f * sc), maxf(0.6f, 0.9f * sc));
        float top_y = minf(y - 6.0f * sc, arch_bot - 0.5f * sc);
        float beam_h = maxf(6.0f, y - top_y);
        float half_bh = beam_h * 0.5f;

        safe_fill_grad_v(ctx, api, cursor_x - 0.65f, top_y, 1.3f, half_bh, 0.0f,
                         rgba_rgb(col->core, 0.74f * ca), rgba_rgb(col->core, 0.24f * ca));
        safe_fill_grad_v(ctx, api, cursor_x - 0.65f, top_y + half_bh, 1.3f, half_bh, 0.0f,
                         rgba_rgb(col->core, 0.24f * ca), rgba_rgb(col->core, 0.80f * ca));

        /* Crisp 4-point faceted diamond pointer */
        float dr = maxf(3.4f, 4.6f * sc);
        uint32_t dcol = rgba_rgb(col->core, 0.98f * ca);
        api->fill_triangle(ctx, cursor_x, y - dr * 1.15f,
                           cursor_x + dr * 0.85f, y,
                           cursor_x - dr * 0.85f, y, dcol);
        api->fill_triangle(ctx, cursor_x, y + dr * 1.15f,
                           cursor_x + dr * 0.85f, y,
                           cursor_x - dr * 0.85f, y, dcol);
    }
}

/* ---------------- Hero Stage: Speed / P-Gear Home + Gear Column + Mode Pill ---------------- */

static void draw_tactile_gear_column(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     float right_edge_x, float cy, float sc,
                                     const DynColors *col, int ble_on, uint8_t gear,
                                     int is_fault, float cruise_mix, float base_a) {
    if (!ble_on) {
        float pw = maxf(46.0f, roundf_k(54.0f * sc));
        float ph = maxf(23.0f, roundf_k(27.0f * sc));
        float px = right_edge_x - pw;
        api->fill_round_rect(ctx, px, cy - ph * 0.5f, pw, ph, ph * 0.5f, rgba_rgb(col->rim, 0.10f * base_a));
        api->stroke_round_rect(ctx, px, cy - ph * 0.5f, pw, ph, ph * 0.5f, 1.0f, rgba_rgb(col->rim, 0.32f * base_a));
        api->draw_text(ctx, px + pw * 0.5f, cy, maxf(11.5f, roundf_k(13.5f * sc)),
                       MD_FONT_BOLD, MD_ALIGN_CENTER, 1, rgba_rgb(col->core, 0.88f * base_a), "GPS");
        return;
    }

    static const char *kGears[3] = {"P", "D", "R"};
    int active_idx = (gear <= 2u) ? (int)gear : 1;
    float box_w  = maxf(26.0f, roundf_k(32.0f * sc));
    float item_h = maxf(19.0f, roundf_k(24.0f * sc));
    float gap_y  = maxf(4.0f, roundf_k(5.5f * sc));
    float tot_h  = item_h * 3.0f + gap_y * 2.0f;
    float start_y = cy - tot_h * 0.5f;
    float px = right_edge_x - box_w;

    api->fill_round_rect(ctx, px - 3.5f * sc, start_y - 4.5f * sc,
                         box_w + 7.0f * sc, tot_h + 9.0f * sc, 10.0f * sc,
                         md_argb(clamp_u8(148.0f * base_a), 12, 11, 10));
    api->stroke_round_rect(ctx, px - 3.5f * sc, start_y - 4.5f * sc,
                           box_w + 7.0f * sc, tot_h + 9.0f * sc, 10.0f * sc, 1.0f,
                           rgba_rgb(col->rim, 0.16f * base_a));

    for (int i = 0; i < 3; ++i) {
        float iy = start_y + (float)i * (item_h + gap_y);
        if (i == active_idx) {
            Rgb8 pill_rgb = is_fault
                ? kColWarn
                : (cruise_mix > 0.4f ? kColAdBlue : col->mid);
            Rgb8 top_rgb = mix_rgb(pill_rgb, col->core, 0.34f);
            safe_fill_grad_v(ctx, api, px, iy, box_w, item_h, 6.0f * sc,
                             rgba_rgb(top_rgb, 0.96f * base_a),
                             rgba_rgb(pill_rgb, 0.90f * base_a));
            api->draw_text(ctx, px + box_w * 0.5f, iy + item_h * 0.5f, maxf(13.5f, roundf_k(15.5f * sc)),
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                           md_argb(clamp_u8(255.0f * base_a), 18, 15, 13), kGears[i]);
        } else {
            api->draw_text(ctx, px + box_w * 0.5f, iy + item_h * 0.5f, maxf(11.5f, roundf_k(13.5f * sc)),
                           MD_FONT_REGULAR, MD_ALIGN_CENTER, 1,
                           rgba_rgb(col->rim, 0.28f * base_a), kGears[i]);
        }
    }
}

static void draw_right_unit_and_mode(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     float left_edge_x, float cy, float sc,
                                     const DynColors *col, int mode_id, int ble_on,
                                     int is_fault, int is_cruise, float base_a) {
    api->draw_text(ctx, left_edge_x + 2.0f * sc, cy - 17.0f * sc, maxf(15.0f, roundf_k(17.0f * sc)),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.84f * base_a), "km/h");

    float py = cy + 17.0f * sc;
    float pill_h = maxf(23.0f, roundf_k(27.0f * sc));

    if (!is_fault && !is_cruise && !ble_on && mode_id < 0) {
        float pw = maxf(44.0f, roundf_k(50.0f * sc));
        api->fill_round_rect(ctx, left_edge_x, py - pill_h * 0.5f, pw, pill_h, pill_h * 0.5f,
                             rgba_rgb(col->rim, 0.08f * base_a));
        api->stroke_round_rect(ctx, left_edge_x, py - pill_h * 0.5f, pw, pill_h, pill_h * 0.5f, 0.9f,
                               rgba_rgb(col->rim, 0.26f * base_a));
        api->draw_text(ctx, left_edge_x + pw * 0.5f, py, maxf(13.0f, roundf_k(14.5f * sc)),
                       MD_FONT_BOLD, MD_ALIGN_CENTER, 1, rgba_rgb(col->rim, 0.64f * base_a), "--");
        return;
    }

    const char *label = (mode_id == 0) ? "经济" : ((mode_id == 2) ? "街道" : "运动");
    Rgb8 dot_rgb = col->mid;
    Rgb8 bd_rgb  = col->rim;
    Rgb8 txt_rgb = col->core;

    if (is_fault) {
        label   = "故障";
        dot_rgb = kColWarn;
        bd_rgb  = kColWarn;
        txt_rgb = (Rgb8){255, 198, 194};
    } else if (is_cruise) {
        label   = "定速巡航";
        dot_rgb = kColAdBlue;
        bd_rgb  = kColAdBlue;
        txt_rgb = (Rgb8){214, 238, 255};
    }

    float m_px = maxf(13.5f, roundf_k(15.0f * sc));
    float tw = api->measure_text_w(ctx, m_px, MD_FONT_BOLD, label);
    float dot_r = maxf(2.7f, 3.3f * sc);
    float pw = tw + dot_r * 2.0f + 24.0f * sc;

    api->fill_round_rect(ctx, left_edge_x, py - pill_h * 0.5f, pw, pill_h, pill_h * 0.5f,
                         rgba_rgb(dot_rgb, 0.14f * base_a));
    api->stroke_round_rect(ctx, left_edge_x, py - pill_h * 0.5f, pw, pill_h, pill_h * 0.5f, 0.95f,
                           rgba_rgb(bd_rgb, 0.38f * base_a));
    api->fill_circle(ctx, left_edge_x + 10.5f * sc + dot_r, py, dot_r,
                     rgba_rgb(dot_rgb, 0.95f * base_a));
    api->draw_text(ctx, left_edge_x + 15.5f * sc + dot_r * 2.0f, py, m_px,
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(txt_rgb, 0.94f * base_a), label);
}

/* ---------------- Bidirectional Zero-Point Liquid Power Rail ---------------- */

static void draw_power_rail(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            const LiLayout *L, const DynColors *col,
                            int is_park, int is_charging, int is_regen, int has_power,
                            float smooth_power, int32_t peak_power_w, float boost_mix,
                            float charge_wave_t, int ble_on) {
    float sc = L->sc;
    float x  = L->rail_x;
    float w  = L->rail_w;
    float cy = L->power_rail_y;
    float rail_h = maxf(4.8f, 6.0f * sc);
    float r = rail_h * 0.5f;
    float lbl_y = cy - maxf(16.0f, 19.0f * sc);
    char buf[32];

    /* P-gear state: 5C charging bar OR trip energy groove */
    if (is_park) {
        if (is_charging) {
            api->draw_text(ctx, x, lbl_y, maxf(13.5f, roundf_k(15.0f * sc)),
                           MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(kColCharge, 0.95f), "充电功率");
            float abs_w = has_power ? fabsf(smooth_power) : 0.0f;
            const char *unit_s = (abs_w >= 10000.0f) ? " kW" : " W";
            float u_px = maxf(13.0f, roundf_k(14.0f * sc));
            float u_w = api->measure_text_w(ctx, u_px, MD_FONT_BOLD, unit_s);
            api->draw_text(ctx, x + w, lbl_y + 1.0f * sc, u_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                           rgba_rgb(kColCharge, 0.82f), unit_s);
            if (!has_power) snprintf(buf, sizeof(buf), "--");
            else if (abs_w >= 10000.0f) snprintf(buf, sizeof(buf), "%.1f", abs_w * 0.001f);
            else snprintf(buf, sizeof(buf), "%d", (int)roundf_k(abs_w));
            api->draw_text(ctx, x + w - u_w, lbl_y, 21.0f * sc, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                           md_argb(250, 174, 250, 214), buf);

            api->fill_round_rect(ctx, x, cy - r, w, rail_h, r, md_argb(22, 255, 250, 240));
            api->stroke_round_rect(ctx, x, cy - r, w, rail_h, r, 0.8f, rgba_rgb(kColCharge, 0.24f));
            float cr = has_power ? clampf(powf(abs_w / 3200.0f, 0.78f), 0.14f, 0.96f) : 0.28f;
            float fw = maxf(rail_h, w * cr);
            api->fill_grad_h(ctx, x, cy - r, fw, rail_h, r,
                             md_argb(190, 32, 146, 98), md_argb(250, 188, 255, 224));
            float wx = x + fw * clampf(charge_wave_t, 0.0f, 1.0f);
            api->draw_radial_glow(ctx, wx, cy, maxf(10.0f, 15.0f * sc), md_argb(155, 224, 255, 238));
            return;
        }

        api->draw_text(ctx, x, lbl_y, maxf(13.0f, roundf_k(14.0f * sc)),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.64f), "行程能耗");
        float u_px = maxf(12.0f, roundf_k(12.5f * sc));
        float u_w = api->measure_text_w(ctx, u_px, MD_FONT_REGULAR, " Wh/km");
        api->draw_text(ctx, x + w, lbl_y + 1.0f * sc, u_px, MD_FONT_REGULAR, MD_ALIGN_RIGHT, 1,
                       rgba_rgb(col->rim, 0.68f), " Wh/km");
        api->draw_text(ctx, x + w - u_w, lbl_y, 20.0f * sc, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       rgba_rgb(col->speed_ink, 0.92f), "--");

        api->fill_round_rect(ctx, x, cy - r, w, rail_h, r, md_argb(20, 255, 250, 240));
        api->stroke_round_rect(ctx, x, cy - r, w, rail_h, r, 0.8f, rgba_rgb(col->rim, 0.15f));
        return;
    }

    /* Driving state: title + peak watermark left, live power right */
    const char *title = is_regen ? "动能回收" : "实时功率";
    uint32_t title_col = is_regen ? rgba_rgb(kColRegen, 0.95f) : rgba_rgb(col->rim, 0.74f);
    float t_px = maxf(13.5f, roundf_k(15.0f * sc));
    api->draw_text(ctx, x, lbl_y, t_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, title_col, title);

    int32_t eff_peak = peak_power_w;
    if (has_power && (int32_t)roundf_k(smooth_power) > eff_peak) {
        eff_peak = (int32_t)roundf_k(smooth_power);
    }
    if (ble_on && has_power && !is_regen && eff_peak > 100) {
        float tw = api->measure_text_w(ctx, t_px, MD_FONT_BOLD, title);
        float p_px = maxf(11.5f, roundf_k(12.5f * sc));
        if (eff_peak >= 10000) snprintf(buf, sizeof(buf), "峰值 %.1f kW", (float)eff_peak * 0.001f);
        else                   snprintf(buf, sizeof(buf), "峰值 %d W", (int)eff_peak);
        api->draw_text(ctx, x + tw + 11.0f * sc, lbl_y + 1.0f * sc, p_px,
                       MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.46f), buf);
    }

    int use_kw = has_power && (fabsf(smooth_power) >= 10000.0f);
    const char *unit_s = use_kw ? " kW" : " W";
    float u_px = maxf(13.0f, roundf_k(14.5f * sc));
    float u_w = api->measure_text_w(ctx, u_px, MD_FONT_BOLD, unit_s);
    api->draw_text(ctx, x + w, lbl_y + 1.5f * sc, u_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   is_regen ? rgba_rgb(kColRegen, 0.90f) : rgba_rgb(col->rim, 0.78f), unit_s);

    if (!has_power) {
        snprintf(buf, sizeof(buf), "--");
    } else if (use_kw) {
        snprintf(buf, sizeof(buf), "%.1f", smooth_power * 0.001f);
    } else {
        int pw_i = (int)roundf_k(smooth_power);
        if (pw_i > -5 && pw_i < 5) pw_i = 0;
        snprintf(buf, sizeof(buf), "%d", pw_i);
    }
    api->draw_text(ctx, x + w - u_w, lbl_y, 22.0f * sc, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   rgba_rgb(col->pwr_text, 0.98f), buf);

    /* Optical glass rail groove */
    api->fill_round_rect(ctx, x, cy - r, w, rail_h, r, md_argb(20, 255, 250, 240));
    api->stroke_round_rect(ctx, x, cy - r, w, rail_h, r, 0.8f, rgba_rgb(col->rim, 0.15f));

    /* Zero-point anchor at 32% (left 32% regen jade, right 68% drive champagne gold) */
    float zero_x = x + w * 0.32f;
    float zero_gap = maxf(4.5f, 5.5f * sc);

    if (has_power && smooth_power > 15.0f) {
        float max_r = maxf(8.0f, (x + w) - (zero_x + zero_gap));
        float pr = clampf(powf(smooth_power / 6500.0f, 0.85f), 0.04f, 1.0f);
        float fw = maxf(rail_h, max_r * pr);
        Rgb8 tip_rgb = (smooth_power >= 3800.0f)
            ? mix_rgb(col->mid, (Rgb8){255, 214, 146}, 0.55f)
            : col->core;
        float split = fw * 0.58f;
        api->fill_grad_h(ctx, zero_x + zero_gap, cy - r, split, rail_h, r,
                         rgba_rgb(col->wash, 0.72f), rgba_rgb(col->mid, 0.94f));
        api->fill_grad_h(ctx, zero_x + zero_gap + split - r, cy - r, fw - split + r, rail_h, r,
                         rgba_rgb(col->mid, 0.94f), rgba_rgb(tip_rgb, 0.98f));
        api->draw_radial_glow(ctx, zero_x + zero_gap + fw - 1.0f, cy,
                              minf(17.0f * sc, (10.5f + 6.5f * boost_mix) * sc),
                              rgba_rgb(tip_rgb, 0.44f + 0.24f * boost_mix));
    } else if (has_power && smooth_power < -15.0f && !is_charging) {
        float max_l = maxf(8.0f, (zero_x - zero_gap) - x);
        float pr = clampf(powf(fabsf(smooth_power) / 1800.0f, 0.82f), 0.06f, 1.0f);
        float fw = maxf(rail_h, max_l * pr);
        float fx = zero_x - zero_gap - fw;
        api->fill_grad_h(ctx, fx, cy - r, fw, rail_h, r,
                         md_argb(250, 168, 246, 216), md_argb(150, 32, 130, 98));
        api->draw_radial_glow(ctx, fx + 1.0f, cy, minf(15.0f * sc, 13.0f * sc),
                              rgba_rgb(kColRegen, 0.54f));
    }

    /* Zero-point platinum anchor bead */
    api->fill_circle(ctx, zero_x, cy, maxf(2.7f, 3.5f * sc), md_argb(255, 11, 10, 10));
    api->fill_circle(ctx, zero_x, cy, maxf(1.8f, 2.3f * sc),
                     has_power ? rgba_rgb(col->core, 0.94f) : rgba_rgb(col->rim, 0.36f));
}

/* ---------------- Bottom Left Wing: Energy & Range ---------------- */

static void draw_left_energy_wing(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                  const LiLayout *L, const DynColors *col,
                                  int has_soc, int has_range, int has_volt,
                                  int is_low_soc, int is_charging, float soc_ratio,
                                  int soc_i, int range_i, float volt_v,
                                  float warn_pulse, float chg_wave_t) {
    float x = L->left_card_x;
    float y = L->wings_top;
    float w = L->wing_w;
    float h = L->wings_h;
    float sc = L->sc;
    float r = maxf(12.0f, roundf_k(18.0f * L->u));
    char buf[32];

    Rgb8 panel_rim = is_low_soc ? kColWarn : (is_charging ? kColCharge : col->rim);
    draw_obsidian_glass_panel(ctx, api, x, y, w, h, r, col, panel_rim);

    float pad_x = roundf_k(clampf(w * 0.060f, 14.0f * sc, 26.0f * sc));
    float pad_y = roundf_k(clampf(h * 0.125f, 12.0f * sc, 22.0f * sc));
    float content_w = maxf(100.0f, w - pad_x * 2.0f);
    float header_y = y + pad_y + 4.0f * sc;

    /* Header row */
    api->draw_text(ctx, x + pad_x, header_y, maxf(13.0f, roundf_k(14.5f * sc)),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.66f), "电能与续航");

    float right_cur = x + w - pad_x;
    float v_px = maxf(14.0f, roundf_k(15.5f * sc));
    if (has_volt) snprintf(buf, sizeof(buf), "%.1f V", volt_v);
    else          snprintf(buf, sizeof(buf), "-- V");
    uint32_t v_col = is_low_soc ? rgba_rgb(kColWarn, 0.94f) : rgba_rgb(col->rim, 0.82f);
    api->draw_text(ctx, right_cur, header_y, v_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, v_col, buf);
    right_cur -= api->measure_text_w(ctx, v_px, MD_FONT_BOLD, buf) + 10.0f * sc;

    if (is_low_soc || is_charging) {
        draw_smoked_pill_right(ctx, api, right_cur, header_y, sc,
                               is_low_soc ? "低电" : "充电",
                               is_low_soc ? kColWarn : kColCharge,
                               is_low_soc ? warn_pulse : 1.0f);
    }

    /* Mid dual metric stage */
    float main_y = y + h * 0.45f;
    float cap_y  = y + h * 0.68f;
    float split_x = x + pad_x + content_w * 0.47f;
    draw_fading_vline(ctx, api, split_x, y + h * 0.25f, h * 0.48f, col->rim, 0.24f);

    float num_px  = 40.0f * sc;
    float unit_px = 16.0f * sc;
    float cap_px  = 12.0f * sc;

    /* Left column: SOC % */
    if (has_soc) snprintf(buf, sizeof(buf), "%d", soc_i);
    else         snprintf(buf, sizeof(buf), "--");
    uint32_t soc_col = is_low_soc ? rgba_rgb(kColWarn, 0.98f) : rgba_rgb(col->speed_ink, 0.99f);
    api->draw_text(ctx, x + pad_x, main_y, num_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, soc_col, buf);
    float soc_w = api->measure_text_w(ctx, num_px, MD_FONT_BOLD, buf);
    api->draw_text(ctx, x + pad_x + soc_w + 5.0f * sc, main_y + 8.0f * sc, unit_px,
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   is_low_soc ? rgba_rgb(kColWarn, 0.84f) : rgba_rgb(col->rim, 0.72f), "%");
    api->draw_text(ctx, x + pad_x, cap_y, cap_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   rgba_rgb(col->rim, 0.52f), "剩余电量");

    /* Right column: Estimated Range km */
    float range_x = split_x + roundf_k(clampf(content_w * 0.06f, 12.0f * sc, 24.0f * sc));
    if (has_range) snprintf(buf, sizeof(buf), "%d", range_i);
    else           snprintf(buf, sizeof(buf), "--");
    Rgb8 rng_rgb = is_low_soc ? kColWarn : mix_rgb(col->core, col->mid, 0.38f);
    api->draw_text(ctx, range_x, main_y, num_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   rgba_rgb(rng_rgb, 0.98f), buf);
    float rng_w = api->measure_text_w(ctx, num_px, MD_FONT_BOLD, buf);
    api->draw_text(ctx, range_x + rng_w + 5.0f * sc, main_y + 8.0f * sc, unit_px,
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.74f), "km");
    api->draw_text(ctx, range_x, cap_y, cap_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   rgba_rgb(col->rim, 0.52f), "预计续航");

    /* Bottom continuous SOC bar with luminous tip */
    float bar_h = maxf(4.4f, 5.4f * sc);
    float bar_y = y + h - pad_y - bar_h * 0.5f;
    float bar_r = bar_h * 0.5f;
    api->fill_round_rect(ctx, x + pad_x, bar_y - bar_r, content_w, bar_h, bar_r,
                         md_argb(24, 255, 250, 242));

    if (has_soc && soc_ratio > 0.01f) {
        float fw = maxf(bar_h, content_w * soc_ratio);
        Rgb8 bl = col->wash;
        Rgb8 bm = col->mid;
        Rgb8 br = col->core;
        float a = is_low_soc ? warn_pulse : 1.0f;
        if (is_low_soc) {
            bl = (Rgb8){180, 44, 42};
            bm = kColWarn;
            br = (Rgb8){255, 118, 108};
        } else if (is_charging) {
            bl = (Rgb8){36, 152, 102};
            bm = kColCharge;
            br = (Rgb8){148, 252, 198};
        }
        float split = fw * 0.65f;
        api->fill_grad_h(ctx, x + pad_x, bar_y - bar_r, split, bar_h, bar_r,
                         rgba_rgb(bl, 0.80f * a), rgba_rgb(bm, 0.94f * a));
        api->fill_grad_h(ctx, x + pad_x + split - bar_r, bar_y - bar_r, fw - split + bar_r, bar_h, bar_r,
                         rgba_rgb(bm, 0.94f * a), rgba_rgb(br, 0.98f * a));
        if (is_charging) {
            float wx = x + pad_x + fw * clampf(chg_wave_t, 0.0f, 1.0f);
            api->draw_radial_glow(ctx, wx, bar_y, maxf(9.0f, 14.0f * sc), md_argb(175, 220, 255, 236));
        } else {
            api->draw_radial_glow(ctx, x + pad_x + fw - 1.0f, bar_y, maxf(6.0f, 9.0f * sc),
                                  rgba_rgb(br, 0.34f * a));
        }
    }
}

/* ---------------- Center Concentric Breathing Halo Emblem ---------------- */

static void draw_center_halo_emblem(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    const LiLayout *L, const DynColors *col,
                                    int is_fault, int is_charging, int is_cruise,
                                    int is_regen, int is_park, int ble_on,
                                    float pulse) {
    float cx = L->mid_x;
    float cy = L->wings_top + L->wings_h * 0.50f;
    float sc = L->sc;
    float max_r = L->core_gap_w * 0.42f;
    float r = minf(max_r, maxf(15.0f, 21.5f * sc));

    Rgb8 core_rgb = col->mid;
    const char *sub_label = NULL;
    if (is_fault) {
        core_rgb = kColWarn;
        sub_label = "告警";
    } else if (is_charging) {
        core_rgb = kColCharge;
        sub_label = "充电";
    } else if (is_cruise) {
        core_rgb = kColAdBlue;
        sub_label = "智驾";
    } else if (is_regen) {
        core_rgb = kColRegen;
        sub_label = "回收";
    } else if (is_park) {
        core_rgb = col->mid;
        sub_label = "待机";
    } else if (!ble_on) {
        core_rgb = col->rim;
        sub_label = "GPS";
    }

    float orb_y = sub_label ? (cy - 6.0f * sc) : cy;
    float whisper_r = r * (1.14f + 0.10f * pulse);
    float outer_r   = r * (0.88f + 0.10f * pulse);
    float mid_r     = r * (0.58f + 0.08f * pulse);
    float pearl_r   = maxf(3.2f, r * 0.21f);

    float glow_r = minf(whisper_r * 1.25f, (float)(L->z_center_orb.w) * 0.48f);
    api->draw_radial_glow(ctx, cx, orb_y, glow_r, rgba_rgb(core_rgb, 0.18f + 0.10f * pulse));
    api->stroke_circle(ctx, cx, orb_y, whisper_r, 0.75f, rgba_rgb(core_rgb, 0.10f + 0.05f * pulse));
    api->stroke_circle(ctx, cx, orb_y, outer_r,   maxf(0.9f, 1.05f * sc), rgba_rgb(core_rgb, 0.22f + 0.10f * pulse));
    api->stroke_circle(ctx, cx, orb_y, mid_r,     maxf(1.1f, 1.35f * sc),
                       rgba_rgb(mix_rgb(core_rgb, col->core, 0.45f), 0.40f + 0.18f * pulse));
    api->draw_radial_glow(ctx, cx, orb_y, pearl_r * 2.6f,
                          rgba_rgb(mix_rgb(core_rgb, col->core, 0.65f), 0.42f + 0.16f * pulse));
    api->fill_circle(ctx, cx, orb_y, pearl_r,
                     rgba_rgb(mix_rgb(core_rgb, col->core, 0.78f), 0.90f + 0.08f * pulse));

    if (sub_label) {
        api->draw_text(ctx, cx, orb_y + r + 15.0f * sc, maxf(10.5f, roundf_k(11.5f * sc)),
                       MD_FONT_REGULAR, MD_ALIGN_CENTER, 1,
                       rgba_rgb(mix_rgb(core_rgb, col->core, 0.35f), 0.80f), sub_label);
    }
}

/* ---------------- Bottom Right Wing: Trip + Sparkline + Twin-Tire Sculpture ---------------- */

static void draw_velvet_power_curve(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    float x, float y, float w, float h, float sc,
                                    const LiHaloState *st, const DynColors *col, int is_charging) {
    if (w < 40.0f || h < 10.0f) return;
    float zero_y = y + h * 0.78f;
    api->draw_line(ctx, x, zero_y, x + w, zero_y, 0.8f, rgba_rgb(col->rim, 0.13f));

    float last_val = get_hist_sample(st, LI_POWER_HIST_LEN - 1);
    Rgb8 area_rgb = is_charging ? kColCharge : (last_val < -15.0f ? kColRegen : col->mid);
    uint32_t area_col = rgba_rgb(area_rgb, 0.16f);

    float prev_x = x;
    float prev_y = zero_y;
    for (int i = 0; i < LI_POWER_HIST_LEN; ++i) {
        float px = x + (w * (float)i) / (float)(LI_POWER_HIST_LEN - 1);
        float val = get_hist_sample(st, i);
        float py = (val >= 0.0f)
            ? (zero_y - clampf(val / 6200.0f, 0.0f, 1.0f) * (zero_y - y))
            : (zero_y + clampf(fabsf(val) / 1800.0f, 0.0f, 1.0f) * (y + h - zero_y));
        if (i > 0) {
            /* Fill shaded area quad under segment */
            api->fill_triangle(ctx, prev_x, zero_y, prev_x, prev_y, px, py, area_col);
            api->fill_triangle(ctx, prev_x, zero_y, px, py, px, zero_y, area_col);

            float v0 = get_hist_sample(st, i - 1);
            Rgb8 seg_rgb = is_charging
                ? kColCharge
                : ((v0 < -15.0f || val < -15.0f) ? kColRegen : col->rim);
            float fade = 0.28f + 0.64f * ((float)i / (float)LI_POWER_HIST_LEN);
            api->draw_line(ctx, prev_x, prev_y, px, py, maxf(1.2f, 1.5f * sc),
                           rgba_rgb(seg_rgb, fade * 0.82f));
        }
        prev_x = px;
        prev_y = py;
    }

    Rgb8 tip_rgb = is_charging ? kColCharge : (last_val < -15.0f ? kColRegen : col->core);
    api->fill_circle(ctx, prev_x, prev_y, maxf(2.0f, 2.5f * sc), rgba_rgb(tip_rgb, 0.96f));
}

static void draw_sculpted_wheel(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float cx, float cy, float w, float h,
                                int is_warn, int has_val, const DynColors *col, float warn_pulse) {
    float r = w * 0.48f;
    if (is_warn) {
        api->draw_radial_glow(ctx, cx, cy, maxf(w, h) * 0.95f,
                              rgba_rgb(kColWarn, 0.46f * warn_pulse));
    }
    uint32_t fill_col = is_warn
        ? rgba_rgb(kColWarn, 0.62f * warn_pulse)
        : (has_val ? md_argb(226, 14, 13, 12) : md_argb(166, 18, 19, 22));
    uint32_t stroke_col = is_warn
        ? rgba_rgb((Rgb8){255, 160, 152}, 0.96f)
        : (has_val ? rgba_rgb(col->rim, 0.84f) : rgba_rgb(col->rim, 0.30f));
    api->fill_round_rect(ctx, cx - w * 0.5f, cy - h * 0.5f, w, h, r, fill_col);
    api->stroke_round_rect(ctx, cx - w * 0.5f, cy - h * 0.5f, w, h, r, 1.2f, stroke_col);
}

static void draw_tire_metric_row(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 float line_from_x, float x, float cy, float max_w, float sc,
                                 const char *pos_tag, int bar_valid, float bar_v, int temp_c,
                                 int is_warn, const DynColors *col, float warn_pulse) {
    float line_end_x = x - 5.0f * sc;
    uint32_t line_col = is_warn ? rgba_rgb(kColWarn, 0.74f) : rgba_rgb(col->rim, 0.30f);
    if (line_end_x > line_from_x + 2.0f) {
        api->draw_line(ctx, line_from_x, cy, line_end_x, cy, 0.9f, line_col);
        api->fill_circle(ctx, line_end_x, cy, maxf(1.3f, 1.6f * sc), line_col);
    }

    if (is_warn) {
        float ph = maxf(23.0f, 26.0f * sc);
        api->fill_round_rect(ctx, x - 3.0f * sc, cy - ph * 0.5f, max_w + 5.0f * sc, ph, 7.0f * sc,
                             rgba_rgb(kColWarn, 0.18f * warn_pulse));
        api->stroke_round_rect(ctx, x - 3.0f * sc, cy - ph * 0.5f, max_w + 5.0f * sc, ph, 7.0f * sc, 0.9f,
                               rgba_rgb(kColWarn, 0.62f * warn_pulse));
    }

    float cur_x = x + 1.0f * sc;
    float tag_px = maxf(11.5f, roundf_k(12.5f * sc));
    api->draw_text(ctx, cur_x, cy, tag_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   is_warn ? rgba_rgb((Rgb8){255, 188, 182}, 0.96f) : rgba_rgb(col->rim, 0.60f), pos_tag);
    cur_x += api->measure_text_w(ctx, tag_px, MD_FONT_REGULAR, pos_tag) + 5.0f * sc;

    char buf[24];
    if (bar_valid) snprintf(buf, sizeof(buf), "%.1f", bar_v);
    else           snprintf(buf, sizeof(buf), "--");
    float num_px = 20.5f * sc;
    api->draw_text(ctx, cur_x, cy, num_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   is_warn ? rgba_rgb((Rgb8){255, 132, 124}, 0.98f) : rgba_rgb(col->speed_ink, 0.98f), buf);
    cur_x += api->measure_text_w(ctx, num_px, MD_FONT_BOLD, buf) + 3.0f * sc;

    float unit_px = maxf(10.5f, roundf_k(11.5f * sc));
    api->draw_text(ctx, cur_x, cy + 2.0f * sc, unit_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   is_warn ? rgba_rgb((Rgb8){255, 168, 160}, 0.86f) : rgba_rgb(col->rim, 0.58f), "bar");

    if (bar_valid && temp_c > -50 && temp_c < 150) {
        snprintf(buf, sizeof(buf), "%d°", temp_c);
        api->draw_text(ctx, x + max_w, cy, maxf(11.5f, roundf_k(12.5f * sc)),
                       MD_FONT_REGULAR, MD_ALIGN_RIGHT, 1, rgba_rgb(col->rim, 0.64f), buf);
    }
}

static void draw_right_trip_tire_wing(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      const LiLayout *L, const LiHaloState *st,
                                      const DynColors *col, float trip_km,
                                      int trip_dur_sec, int avg_kmh, int has_power,
                                      int is_charging, int show_tire,
                                      int f_valid, float f_bar, int f_temp, int f_warn,
                                      int r_valid, float r_bar, int r_temp, int r_warn,
                                      float warn_pulse) {
    float x = L->right_card_x;
    float y = L->wings_top;
    float w = L->wing_w;
    float h = L->wings_h;
    float sc = L->sc;
    float r = maxf(12.0f, roundf_k(18.0f * L->u));
    int any_tire_warn = f_warn || r_warn;
    char buf[48];

    draw_obsidian_glass_panel(ctx, api, x, y, w, h, r, col, any_tire_warn ? kColWarn : col->rim);

    float pad_x = roundf_k(clampf(w * 0.058f, 13.0f * sc, 24.0f * sc));
    float pad_y = roundf_k(clampf(h * 0.125f, 12.0f * sc, 22.0f * sc));
    float content_w = maxf(100.0f, w - pad_x * 2.0f);
    float header_y = y + pad_y + 4.0f * sc;
    float trip_zone_w = show_tire ? roundf_k(content_w * 0.49f) : content_w;

    /* Left half: Trip distance + duration + avg + velvet power curve */
    api->draw_text(ctx, x + pad_x, header_y, maxf(13.0f, roundf_k(14.5f * sc)),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.66f), "本次行程");

    float main_y = y + h * 0.45f;
    float sub_y  = y + h * 0.68f;
    float dist_px = 38.0f * sc;
    snprintf(buf, sizeof(buf), "%.1f", maxf(0.0f, trip_km));
    api->draw_text(ctx, x + pad_x, main_y, dist_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   rgba_rgb(col->speed_ink, 0.99f), buf);
    float dw = api->measure_text_w(ctx, dist_px, MD_FONT_BOLD, buf);
    api->draw_text(ctx, x + pad_x + dw + 5.0f * sc, main_y + 8.0f * sc, 16.0f * sc,
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.74f), "km");

    int tot_min = trip_dur_sec > 0 ? (trip_dur_sec / 60) : 0;
    int hrs = tot_min / 60;
    int mins = tot_min % 60;
    if (avg_kmh >= 0) {
        snprintf(buf, sizeof(buf), "%dh %02dm · 均 %d", hrs, mins, avg_kmh);
    } else {
        snprintf(buf, sizeof(buf), "%dh %02dm", hrs, mins);
    }
    api->draw_text(ctx, x + pad_x, sub_y, maxf(11.5f, roundf_k(12.5f * sc)),
                   MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, rgba_rgb(col->rim, 0.72f), buf);

    if (has_power) {
        float curve_bot = y + h - pad_y;
        float curve_top_lim = sub_y + maxf(11.0f, 12.5f * sc);
        float curve_h = maxf(12.0f, minf(20.0f * sc, curve_bot - curve_top_lim));
        float curve_y = curve_bot - curve_h;
        float curve_w = maxf(48.0f, trip_zone_w - (show_tire ? 12.0f * sc : 0.0f));
        if (curve_h >= 10.0f) {
            draw_velvet_power_curve(ctx, api, x + pad_x, curve_y, curve_w, curve_h, sc, st, col, is_charging);
        }
    }

    /* Right half: Minimalist industrial top-down twin-tire sculpture */
    if (show_tire) {
        float split_x = x + pad_x + trip_zone_w + 2.0f * sc;
        draw_fading_vline(ctx, api, split_x, y + h * 0.22f, h * 0.58f, col->rim, 0.22f);

        float tz_x = split_x + 11.0f * sc;
        float tz_w = maxf(70.0f, (x + w - pad_x) - tz_x);

        api->draw_text(ctx, tz_x, header_y, maxf(13.0f, roundf_k(14.5f * sc)),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       any_tire_warn ? rgba_rgb(kColWarn, 0.95f) : rgba_rgb(col->rim, 0.66f), "双轮胎压");

        float diag_top = y + pad_y + 22.0f * sc;
        float diag_h   = maxf(58.0f, (y + h - pad_y) - diag_top);
        float bike_cx  = tz_x + maxf(16.0f * sc, minf(22.0f * sc, tz_w * 0.15f));
        float front_y  = diag_top + diag_h * 0.23f;
        float rear_y   = diag_top + diag_h * 0.80f;

        float fw_w = maxf(6.0f, 7.6f * sc);
        float fw_h = maxf(14.0f, 18.5f * sc);
        float rw_w = maxf(7.2f, 9.2f * sc);
        float rw_h = maxf(16.0f, 20.5f * sc);

        /* Streamlined teardrop body silhouette (2 symmetric triangles + subtle outline) */
        float bt_y = front_y + fw_h * 0.40f;
        float bb_y = rear_y - rw_h * 0.40f;
        float bm_y = bt_y + (bb_y - bt_y) * 0.42f;
        float b_hw = maxf(5.5f, 7.2f * sc);
        uint32_t body_fill = rgba_rgb(col->rim, 0.09f);
        uint32_t body_strk = rgba_rgb(col->rim, 0.34f);

        api->fill_triangle(ctx, bike_cx, bt_y, bike_cx + b_hw, bm_y, bike_cx - b_hw, bm_y, body_fill);
        api->fill_triangle(ctx, bike_cx - b_hw, bm_y, bike_cx + b_hw, bm_y, bike_cx + rw_w * 0.36f, bb_y, body_fill);
        api->fill_triangle(ctx, bike_cx - b_hw, bm_y, bike_cx + rw_w * 0.36f, bb_y, bike_cx - rw_w * 0.36f, bb_y, body_fill);

        api->draw_line(ctx, bike_cx, bt_y, bike_cx + b_hw, bm_y, 0.9f, body_strk);
        api->draw_line(ctx, bike_cx + b_hw, bm_y, bike_cx + rw_w * 0.36f, bb_y, 0.9f, body_strk);
        api->draw_line(ctx, bike_cx, bt_y, bike_cx - b_hw, bm_y, 0.9f, body_strk);
        api->draw_line(ctx, bike_cx - b_hw, bm_y, bike_cx - rw_w * 0.36f, bb_y, 0.9f, body_strk);

        /* Arched handlebar behind front wheel (never crosses front tire capsule) */
        float bar_y = front_y + fw_h * 0.54f;
        float bar_span = maxf(10.0f, 13.0f * sc);
        api->draw_line(ctx, bike_cx - bar_span, bar_y + 2.8f * sc, bike_cx, bar_y - 0.6f * sc,
                       maxf(1.2f, 1.45f * sc), rgba_rgb(col->rim, 0.54f));
        api->draw_line(ctx, bike_cx, bar_y - 0.6f * sc, bike_cx + bar_span, bar_y + 2.8f * sc,
                       maxf(1.2f, 1.45f * sc), rgba_rgb(col->rim, 0.54f));

        /* Front & rear tire capsules */
        draw_sculpted_wheel(ctx, api, bike_cx, front_y, fw_w, fw_h, f_warn, f_valid, col, warn_pulse);
        draw_sculpted_wheel(ctx, api, bike_cx, rear_y,  rw_w, rw_h, r_warn, r_valid, col, warn_pulse);

        /* Clean external leader lines + readouts */
        float ro_x = bike_cx + bar_span + 10.0f * sc;
        float ro_w = maxf(58.0f, (tz_x + tz_w) - ro_x);
        draw_tire_metric_row(ctx, api, bike_cx + fw_w * 0.5f + 3.5f * sc, ro_x, front_y, ro_w, sc,
                             "前", f_valid, f_bar, f_temp, f_warn, col, warn_pulse);
        draw_tire_metric_row(ctx, api, bike_cx + rw_w * 0.5f + 3.5f * sc, ro_x, rear_y, ro_w, sc,
                             "后", r_valid, r_bar, r_temp, r_warn, col, warn_pulse);
    }
}

/* ---------------- Plugin Lifecycle Callbacks ---------------- */

static int li_halo_init(void *state_ptr, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    (void)ctx;
    if (!state_ptr || !validate_host_api(api)) {
        return -1;
    }
    LiHaloState *st = (LiHaloState *)state_ptr;
    memset(st, 0, sizeof(*st));
    st->need_full = 1;
    st->unfurl_prog = 1.0f;
    st->breath_factor = 1.0f;
    st->orb_pulse = 0.5f;
    return 0;
}

/*
 * Static Layer (mode-invariant warm obsidian depth canvas + subtle Nappa corner weave):
 * Mode/state-dependent glows, cards, Star Ring, and telemetry live strictly inside the
 * 8 disjoint dynamic zones so full-frame and incremental rendering achieve 0 pixel diffs.
 */
static void li_halo_render_static(void *state_ptr, MiniDashHostCtx *ctx,
                                  const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    LiHaloState *st = (LiHaloState *)state_ptr;
    LiLayout L;
    compute_layout(t, &L);

    /* 1. Deep warm obsidian 3-stop vertical gradient backdrop */
    api->clear_grad_v3(ctx,
                       md_argb(255, 14, 10, 10),
                       md_argb(255, 24, 16, 15),
                       md_argb(255,  8,  6,  7));

    /* 2. Seamless warm 3500K overhead ambient dome wash spanning across top/halo/hero */
    safe_elliptical_glow(ctx, api, L.mid_x, L.H * 0.21f,
                         L.W * 0.58f, L.H * 0.36f,
                         md_argb(30, 214, 118, 78));

    /* 3. Subtle Nappa leather diagonal diamond mesh in lower outer corners (~2.5% alpha) */
    float tex_w = roundf_k(L.W * 0.17f);
    float tex_h = roundf_k(L.H * 0.30f);
    float step  = maxf(24.0f, roundf_k(30.0f * L.u));
    uint32_t mesh_col = md_argb(7, 236, 186, 146);

    MiniDashRect ml = make_clamped_rect(0.0f, L.H - tex_h, tex_w, tex_h, L.W, L.H);
    safe_set_clip(ctx, api, ml);
    for (float d = -tex_h; d < tex_w + tex_h; d += step) {
        api->draw_line(ctx, d, L.H, d + tex_h * 0.72f, L.H - tex_h, 0.9f, mesh_col);
        api->draw_line(ctx, d + tex_h * 0.72f, L.H, d, L.H - tex_h, 0.9f, mesh_col);
    }

    MiniDashRect mr = make_clamped_rect(L.W - tex_w, L.H - tex_h, tex_w, tex_h, L.W, L.H);
    safe_set_clip(ctx, api, mr);
    for (float d = -tex_h; d < tex_w + tex_h; d += step) {
        float x0 = L.W - d;
        float x1 = L.W - (d + tex_h * 0.72f);
        api->draw_line(ctx, x0, L.H, x1, L.H - tex_h, 0.9f, mesh_col);
        api->draw_line(ctx, x1, L.H, x0, L.H - tex_h, 0.9f, mesh_col);
    }
    safe_clear_clip(ctx, api);

    st->need_full = 1;
}

static int li_halo_render_dynamic(void *state_ptr, MiniDashHostCtx *ctx,
                                  const MiniDashHostApi *api, const MiniDashTelemetry *t,
                                  MiniDashRect *dirty_out, int max_dirty) {
    if (!state_ptr || !t || !validate_host_api(api)) return -1;
    LiHaloState *st = (LiHaloState *)state_ptr;
    LiLayout L;
    compute_layout(t, &L);

    LiOptions opt;
    parse_options(t->callsign, &opt);

    float dt = (t->dt_ms > 0u) ? clampf((float)t->dt_ms * 0.001f, 0.001f, 0.25f) : 0.016f;
    float now_sec = (float)t->now_ms * 0.001f;
    int dirty_count = 0;

    int ble_on      = (t->flags & MD_FLAG_BLE_CONNECTED) != 0u;
    int has_soc     = (t->flags & MD_FLAG_SOC_VALID) != 0u;
    int has_range   = (t->flags & MD_FLAG_RANGE_VALID) != 0u;
    int has_power   = (t->flags & MD_FLAG_POWER_VALID) != 0u;
    int has_volt    = (t->batt_voltage_v > 5.0f);
    int is_charging = (t->flags & MD_FLAG_CHARGING) != 0u;
    int is_cruise   = (t->flags & MD_FLAG_CRUISE) != 0u;
    int is_fault    = (t->flags & MD_FLAG_FAULT) != 0u;
    int abs_err     = (t->flags & MD_FLAG_ABS_FAULT) != 0u;
    int any_fault   = is_fault || abs_err;
    int stand_on    = (t->flags & MD_FLAG_SIDE_STAND) != 0u;
    int hi_beam     = (t->flags & MD_FLAG_HIGH_BEAM) != 0u;
    int lo_beam     = (t->flags & MD_FLAG_LOW_BEAM) != 0u;
    int turn_l      = (t->flags & MD_FLAG_TURN_LEFT) != 0u;
    int turn_r      = (t->flags & MD_FLAG_TURN_RIGHT) != 0u;
    int show_tire   = (t->flags & MD_FLAG_SHOW_TIRE) != 0u;

    float raw_speed = maxf(0.0f, t->speed_kmh);
    float scale_max = maxf(40.0f, t->scale_max_kmh > 1.0f ? t->scale_max_kmh : 100.0f);
    float raw_soc   = has_soc ? clampf((float)t->soc_pct, 0.0f, 100.0f) : 0.0f;
    float raw_power = has_power ? (float)t->power_w : 0.0f;

    int is_low_soc  = has_soc && (t->soc_pct <= 20);
    int is_park     = (ble_on && t->gear == 0u && raw_speed < 0.5f);
    int is_regen    = has_power && (raw_power < -15.0f) && !is_charging;

    int tpms_f_ok   = (t->flags & MD_FLAG_TPMS_F_VALID) != 0u;
    int tpms_r_ok   = (t->flags & MD_FLAG_TPMS_R_VALID) != 0u;
    int f_tire_warn = tpms_f_ok && (t->front_bar < 1.8f || t->front_bar > 3.2f);
    int r_tire_warn = tpms_r_ok && (t->rear_bar  < 1.8f || t->rear_bar  > 3.2f);
    int any_tire_warn = f_tire_warn || r_tire_warn;

    /* Resolve driving mode: 0=ECO, 1=SPORT, 2=STREET, unknown -> SPORT */
    int mode_id = opt.forced_mode;
    if (mode_id < 0) {
        if (!ble_on) {
            mode_id = -1;
        } else if (t->driving_mode == 0u) {
            mode_id = 0;
        } else if (t->driving_mode == 2u) {
            mode_id = 2;
        } else {
            mode_id = 1;
        }
    }
    const LiPalette *pal = resolve_palette(mode_id, opt.forced_palette, ble_on);
    Rgb8 pwr_ink_tgt = resolve_power_ink(has_power, is_regen, is_charging, raw_power, pal);

    float spd_boost = (raw_speed >= 68.0f) ? clampf((raw_speed - 68.0f) / 24.0f, 0.0f, 1.0f) : 0.0f;
    float pwr_boost = has_power ? clampf((raw_power - 3200.0f) / 1800.0f, 0.0f, 1.0f) : 0.0f;
    float boost_tgt = (!is_park && !is_regen && !any_fault && !is_charging) ? maxf(spd_boost, pwr_boost) : 0.0f;

    /* Stationary P-gear idle convergence check (allows dirty_count == 0 & is_animating == false) */
    int is_idle_park = (t->gear == 0u && raw_speed < 0.05f && fabsf(raw_power) < 5.0f &&
                        !is_charging && !any_fault && !is_low_soc && !any_tire_warn &&
                        !turn_l && !turn_r);

    if (!st->inited) {
        st->smooth_speed = raw_speed;
        st->smooth_power = raw_power;
        st->smooth_soc   = raw_soc;
        st->park_mix     = is_park ? 1.0f : 0.0f;
        st->cruise_mix   = is_cruise ? 1.0f : 0.0f;
        st->regen_mix    = is_regen ? 1.0f : 0.0f;
        st->boost_mix    = boost_tgt;
        st->unfurl_prog  = 1.0f;
        st->was_park     = is_park;
        st->breath_factor = 1.0f;
        st->orb_pulse     = 0.5f;
        st->c_core     = (RgbF){(float)pal->halo_core.r, (float)pal->halo_core.g, (float)pal->halo_core.b};
        st->c_mid      = (RgbF){(float)pal->halo_mid.r,  (float)pal->halo_mid.g,  (float)pal->halo_mid.b};
        st->c_wash     = (RgbF){(float)pal->halo_wash.r, (float)pal->halo_wash.g, (float)pal->halo_wash.b};
        st->c_rim      = (RgbF){(float)pal->rim.r,       (float)pal->rim.g,       (float)pal->rim.b};
        st->c_accent   = (RgbF){(float)pal->accent.r,    (float)pal->accent.g,    (float)pal->accent.b};
        st->c_pwr_text = (RgbF){(float)pwr_ink_tgt.r,    (float)pwr_ink_tgt.g,    (float)pwr_ink_tgt.b};
        seed_power_history(st, raw_power, is_regen, is_charging);
        st->inited = 1;
    } else {
        st->smooth_speed = dampf_eps(st->smooth_speed, raw_speed, 14.0f, dt, 0.04f);
        st->smooth_power = dampf_eps(st->smooth_power, raw_power, 12.5f, dt, 1.0f);
        st->smooth_soc   = dampf_eps(st->smooth_soc,   raw_soc,    9.0f, dt, 0.08f);
        st->park_mix     = dampf_eps(st->park_mix, is_park ? 1.0f : 0.0f, 11.5f, dt, 0.008f);
        st->cruise_mix   = dampf_eps(st->cruise_mix, is_cruise ? 1.0f : 0.0f, 7.0f, dt, 0.008f);
        st->regen_mix    = dampf_eps(st->regen_mix,  is_regen  ? 1.0f : 0.0f, 8.0f, dt, 0.008f);
        st->boost_mix    = dampf_eps(st->boost_mix,  boost_tgt, 6.0f, dt, 0.008f);

        if (st->was_park && !is_park) {
            st->unfurl_prog = 0.0f;
        }
        st->was_park = is_park;
        if (st->unfurl_prog < 1.0f) {
            st->unfurl_prog = minf(1.0f, st->unfurl_prog + dt / 0.72f);
        }

        damp_rgbf(&st->c_core,     pal->halo_core, 7.5f, dt);
        damp_rgbf(&st->c_mid,      pal->halo_mid,  7.5f, dt);
        damp_rgbf(&st->c_wash,     pal->halo_wash, 7.5f, dt);
        damp_rgbf(&st->c_rim,      pal->rim,       7.5f, dt);
        damp_rgbf(&st->c_accent,   pal->accent,    7.5f, dt);
        damp_rgbf(&st->c_pwr_text, pwr_ink_tgt,   10.0f, dt);
    }

    /* Update power sparkline history while active (frozen in idle park for dirty=0) */
    if (has_power && !is_idle_park) {
        st->hist_timer += dt;
        if (st->hist_timer >= 0.14f) {
            st->hist_timer = 0.0f;
            push_hist_sample(st, st->smooth_power);
        }
    }

    /* Settle breathing & orb pulse cleanly in stationary P-gear or [STATIC_HALO] */
    if (opt.static_halo || is_idle_park) {
        st->breath_factor = dampf_eps(st->breath_factor, 1.0f, 10.0f, dt, 0.006f);
        st->orb_pulse     = dampf_eps(st->orb_pulse,     0.5f, 10.0f, dt, 0.006f);
    } else {
        float period = is_cruise ? 3.2f : 3.8f;
        float b_tgt = 0.86f + 0.14f * (0.5f + 0.5f * sinf((now_sec / period) * (float)(2.0 * M_PI)));
        float o_tgt = 0.5f + 0.5f * sinf(now_sec * 2.1f);
        st->breath_factor = b_tgt;
        st->orb_pulse     = o_tgt;
    }

    /* Quantize continuous values so hash keys and drawn visuals match 100% */
    int q_speed_10  = (int)roundf_k(st->smooth_speed * 10.0f);
    float q_speed   = (float)q_speed_10 * 0.1f;
    int speed_int   = (int)roundf_k(st->smooth_speed);
    int q_power     = (int)roundf_k(st->smooth_power);
    int q_soc_10    = (int)roundf_k(st->smooth_soc * 10.0f);
    float q_soc_rat = clampf((float)q_soc_10 * 0.001f, 0.0f, 1.0f);
    int q_soc_int   = (int)roundf_k(st->smooth_soc);

    int q_park      = (int)roundf_k(st->park_mix * 50.0f);
    float d_park    = (float)q_park * 0.02f;
    int q_cruise    = (int)roundf_k(st->cruise_mix * 50.0f);
    float d_cruise  = (float)q_cruise * 0.02f;
    int q_regen     = (int)roundf_k(st->regen_mix * 50.0f);
    float d_regen   = (float)q_regen * 0.02f;
    int q_boost     = (int)roundf_k(st->boost_mix * 50.0f);
    float d_boost   = (float)q_boost * 0.02f;
    int q_unfurl    = (int)roundf_k(st->unfurl_prog * 50.0f);
    float d_unfurl  = (float)q_unfurl * 0.02f;
    int q_breath    = (int)roundf_k(st->breath_factor * 40.0f);
    float d_breath  = (float)q_breath * 0.025f;
    int q_orb       = (int)roundf_k(st->orb_pulse * 32.0f);
    float d_orb     = (float)q_orb / 32.0f;

    int q_warn_p    = (any_fault || is_low_soc || any_tire_warn)
                    ? (int)roundf_k((0.56f + 0.44f * (0.5f + 0.5f * sinf(now_sec * 5.2f))) * 24.0f)
                    : 24;
    float d_warn_p  = (float)q_warn_p / 24.0f;

    int q_ripple    = (d_boost > 0.05f && !opt.static_halo)
                    ? ((int)floorf(fmodf(now_sec * 0.95f, 1.0f) * 32.0f) & 31)
                    : 0;
    float d_ripple  = (float)q_ripple / 32.0f;

    int q_chg_wave  = is_charging
                    ? ((int)floorf(fmodf(now_sec * 0.80f, 1.0f) * 32.0f) & 31)
                    : 0;
    float d_chg_wave = (float)q_chg_wave / 32.0f;

    int blink_on    = ((t->now_ms / 400u) & 1u) == 0u;

    DynColors col;
    col.core            = rgbf_to_rgb8(st->c_core);
    col.mid             = rgbf_to_rgb8(st->c_mid);
    col.wash            = rgbf_to_rgb8(st->c_wash);
    col.rim             = rgbf_to_rgb8(st->c_rim);
    col.accent          = rgbf_to_rgb8(st->c_accent);
    col.pwr_text        = rgbf_to_rgb8(st->c_pwr_text);
    col.speed_ink       = pal->speed_ink;
    col.glass_top       = pal->glass_top;
    col.glass_bot       = pal->glass_bot;
    col.warm_high_ticks = pal->warm_high_ticks;

    uint32_t pal_hash = 2166136261u;
    pal_hash = fnv1a_step(pal_hash, rgb8_pack(col.core));
    pal_hash = fnv1a_step(pal_hash, rgb8_pack(col.mid));
    pal_hash = fnv1a_step(pal_hash, rgb8_pack(col.wash));
    pal_hash = fnv1a_step(pal_hash, rgb8_pack(col.rim));
    pal_hash = fnv1a_step(pal_hash, rgb8_pack(col.glass_top) ^ (rgb8_pack(col.glass_bot) << 1));

    int force = st->need_full || ((t->flags & MD_FLAG_FORCE_REDRAW) != 0u);
    char buf[64];

    /* ======================== Zone 0: Top Luxury Eyebrow Bar ======================== */
    int has_phone   = (t->flags & MD_FLAG_PHONE_VALID) != 0u;
    int top_bat_ok  = has_phone ? 1 : has_soc;
    int top_bat_pct = has_phone ? (int)t->phone_batt_pct : (int)t->soc_pct;
    if (top_bat_pct < 0) top_bat_pct = 0;
    if (top_bat_pct > 100) top_bat_pct = 100;
    int top_bat_chg = has_phone ? ((t->flags & MD_FLAG_PHONE_CHG) != 0u) : is_charging;
    int rtc_ok      = (t->flags & MD_FLAG_RTC_VALID) != 0u;

    uint32_t turn_bits = (uint32_t)((turn_l ? (blink_on ? 2u : 1u) : 0u)
                                  | ((turn_r ? (blink_on ? 2u : 1u) : 0u) << 2));
    uint32_t top_flags = (uint32_t)(ble_on | (rtc_ok << 1) | (any_fault << 2) | (is_charging << 3)
                                  | (is_cruise << 4) | (is_park << 5) | (top_bat_ok << 6)
                                  | (top_bat_chg << 7) | (hi_beam << 8) | (lo_beam << 9)
                                  | (stand_on << 10) | (abs_err << 11));

    uint32_t k_top = 2166136261u;
    k_top = fnv1a_step(k_top, pal_hash);
    k_top = fnv1a_step(k_top, (turn_bits << 16) | top_flags);
    k_top = fnv1a_step(k_top, ((uint32_t)t->clock_hour << 24) | ((uint32_t)t->clock_min << 16)
                            | ((uint32_t)top_bat_pct << 8) | (uint32_t)(any_fault ? q_warn_p : 0));
    k_top = fnv1a_str(k_top, opt.veh_name);

    if (force || k_top != st->key_top) {
        maybe_restore(st, ctx, api, L.z_top);
        safe_set_clip(ctx, api, L.z_top);

        float sc = L.sc;
        float mid_y = L.top_h * 0.52f;
        float cur_x = L.inner_x;

        /* Left: BLE/GPS smoked capsule + vehicle name */
        Rgb8 src_rgb = ble_on ? col.mid : kColAdBlue;
        const char *src_txt = ble_on ? "BLE" : "GPS";
        float b_px = maxf(10.5f, roundf_k(11.5f * sc));
        float b_tw = api->measure_text_w(ctx, b_px, MD_FONT_BOLD, src_txt);
        float b_h  = maxf(19.0f, roundf_k(22.0f * sc));
        float b_w  = b_tw + 21.0f * sc;
        api->fill_round_rect(ctx, cur_x, mid_y - b_h * 0.5f, b_w, b_h, b_h * 0.5f, rgba_rgb(src_rgb, 0.14f));
        api->stroke_round_rect(ctx, cur_x, mid_y - b_h * 0.5f, b_w, b_h, b_h * 0.5f, 0.9f, rgba_rgb(src_rgb, 0.38f));
        api->fill_circle(ctx, cur_x + 8.0f * sc, mid_y, maxf(2.3f, 2.8f * sc), rgba_rgb(src_rgb, 0.95f));
        api->draw_text(ctx, cur_x + 14.0f * sc, mid_y, b_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       rgba_rgb(mix_rgb(src_rgb, col.core, 0.45f), 0.94f), src_txt);
        cur_x += b_w + 11.0f * sc;

        api->draw_text(ctx, cur_x, mid_y, maxf(13.0f, roundf_k(14.5f * sc)),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_rgb(col.rim, 0.68f), opt.veh_name);
        cur_x += api->measure_text_w(ctx, maxf(13.0f, roundf_k(14.5f * sc)), MD_FONT_BOLD, opt.veh_name) + 12.0f * sc;

        /* Compact top telltales (high beam / low beam / side stand / ABS) tucked left of center */
        typedef struct { const char *lbl; Rgb8 c; } TellItem;
        TellItem tells[4];
        int tcnt = 0;
        if (hi_beam)  tells[tcnt++] = (TellItem){"HI",    kColAdBlue};
        else if (lo_beam) tells[tcnt++] = (TellItem){"LO", kColCharge};
        if (stand_on) tells[tcnt++] = (TellItem){"STAND", (Rgb8){245, 166, 35}};
        if (abs_err)  tells[tcnt++] = (TellItem){"ABS",   kColWarn};
        for (int i = 0; i < tcnt && cur_x + 42.0f * sc < L.mid_x - 118.0f * sc; ++i) {
            float tp = maxf(10.0f, roundf_k(11.0f * sc));
            float tw = api->measure_text_w(ctx, tp, MD_FONT_BOLD, tells[i].lbl) + 14.0f * sc;
            float th = 18.0f * sc;
            api->fill_round_rect(ctx, cur_x, mid_y - th * 0.5f, tw, th, th * 0.5f, rgba_rgb(tells[i].c, 0.18f));
            api->stroke_round_rect(ctx, cur_x, mid_y - th * 0.5f, tw, th, th * 0.5f, 0.85f, rgba_rgb(tells[i].c, 0.58f));
            api->draw_text(ctx, cur_x + tw * 0.5f, mid_y, tp, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                           rgba_rgb(mix_rgb(tells[i].c, col.core, 0.45f), 0.96f), tells[i].lbl);
            cur_x += tw + 6.0f * sc;
        }

        /* Center: Turn arrows + HH:MM + status badge */
        if (turn_l) draw_turn_chevron(ctx, api, L.mid_x - 110.0f * sc, mid_y, -1, blink_on, sc);
        if (turn_r) draw_turn_chevron(ctx, api, L.mid_x + 136.0f * sc, mid_y,  1, blink_on, sc);

        if (rtc_ok) snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned)t->clock_hour, (unsigned)t->clock_min);
        else        snprintf(buf, sizeof(buf), "--:--");
        float clk_px = 20.0f * sc;
        api->draw_text(ctx, L.mid_x, mid_y, clk_px, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                       rgba_rgb(col.speed_ink, 0.98f), buf);
        float clk_w = api->measure_text_w(ctx, clk_px, MD_FONT_BOLD, buf);

        const char *st_lbl = "READY";
        Rgb8 st_rgb = col.mid;
        if (any_fault)       { st_lbl = "FAULT";     st_rgb = kColWarn;   }
        else if (is_charging){ st_lbl = "CHARGING";  st_rgb = kColCharge; }
        else if (is_cruise)  { st_lbl = "AD CRUISE"; st_rgb = kColAdBlue; }
        else if (is_park)    { st_lbl = "PARK";      st_rgb = col.rim;    }
        else if (!ble_on)    { st_lbl = "GPS";       st_rgb = col.rim;    }

        float st_x = L.mid_x + clk_w * 0.5f + 13.0f * sc;
        float st_a = any_fault ? d_warn_p : 0.90f;
        api->fill_circle(ctx, st_x, mid_y, maxf(2.2f, 2.6f * sc), rgba_rgb(st_rgb, st_a));
        api->draw_text(ctx, st_x + 7.0f * sc, mid_y, maxf(10.5f, roundf_k(11.5f * sc)),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       rgba_rgb(mix_rgb(st_rgb, col.core, 0.35f), st_a), st_lbl);

        /* Right: signal bars + sleek battery icon + % */
        float right_cur = L.inner_r;
        if (top_bat_ok) {
            int p_low = (top_bat_pct <= 20);
            uint32_t p_col = p_low ? rgba_rgb(kColWarn, 0.96f)
                                   : (top_bat_chg ? rgba_rgb(kColCharge, 0.94f) : rgba_rgb(col.rim, 0.84f));
            snprintf(buf, sizeof(buf), "%d%%", top_bat_pct);
            float pb_px = maxf(13.5f, roundf_k(15.0f * sc));
            api->draw_text(ctx, right_cur, mid_y, pb_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, p_col, buf);
            float pb_w = api->measure_text_w(ctx, pb_px, MD_FONT_BOLD, buf);
            float icon_x = right_cur - pb_w - 11.0f * sc;
            draw_sleek_battery_icon(ctx, api, icon_x, mid_y, sc, (float)top_bat_pct * 0.01f, p_col);
            right_cur = icon_x - 16.0f * sc;
        }
        int sig_bars = ble_on ? 4 : 2;
        draw_sleek_signal_bars(ctx, api, right_cur - 16.0f * sc, mid_y + 5.0f * sc, sc, sig_bars, col.rim);

        safe_clear_clip(ctx, api);
        st->key_top = k_top;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_top);
    }

    /* ======================== Zone 1: Star Ring Halo Dome + Precision Speed Ruler ======================== */
    uint32_t k_halo = 2166136261u;
    k_halo = fnv1a_step(k_halo, pal_hash);
    k_halo = fnv1a_step(k_halo, (uint32_t)((q_speed_10 << 12) ^ (int)roundf_k(scale_max)));
    k_halo = fnv1a_step(k_halo, (uint32_t)((q_park << 24) | (q_cruise << 16) | (q_regen << 8) | q_boost));
    k_halo = fnv1a_step(k_halo, (uint32_t)((q_unfurl << 24) | (q_breath << 16) | (q_warn_p << 8) | q_ripple));
    k_halo = fnv1a_step(k_halo, (uint32_t)(any_fault | (is_charging << 1) | (opt.static_halo << 2) | (col.warm_high_ticks << 3)));

    if (force || k_halo != st->key_halo) {
        maybe_restore(st, ctx, api, L.z_halo);
        safe_set_clip(ctx, api, L.z_halo);

        float spd_ratio = clampf(q_speed / maxf(40.0f, scale_max), 0.0f, 1.0f);
        float cursor_x = L.ruler_xl + L.ruler_w * spd_ratio;

        draw_panoramic_star_ring(ctx, api, &L, &col, cursor_x, d_unfurl, d_park,
                                 d_cruise, d_regen, d_boost, d_breath, d_warn_p,
                                 any_fault, is_charging, opt.static_halo, d_ripple);
        draw_precision_speed_ruler(ctx, api, &L, &col, q_speed, scale_max, d_park,
                                   d_cruise, d_unfurl, any_fault);

        safe_clear_clip(ctx, api);
        st->key_halo = k_halo;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_halo);
    }

    /* ======================== Zone 2: Central Hero Speed / P-Gear Home + Flanks ======================== */
    uint32_t k_hero = 2166136261u;
    k_hero = fnv1a_step(k_hero, pal_hash);
    k_hero = fnv1a_step(k_hero, (uint32_t)((speed_int << 12) | ((int)t->gear << 8) | (mode_id + 4)));
    k_hero = fnv1a_step(k_hero, (uint32_t)((q_park << 20) | (q_cruise << 12) | (q_breath << 4)));
    k_hero = fnv1a_step(k_hero, (uint32_t)(ble_on | (any_fault << 1) | (is_cruise << 2)
                                         | (is_charging << 3) | (opt.lead_zero << 4)));

    if (force || k_hero != st->key_hero) {
        maybe_restore(st, ctx, api, L.z_hero);
        safe_set_clip(ctx, api, L.z_hero);

        float sc = L.sc;
        float cy = L.speed_cy;

        /* Subtle warm focal backlight strictly inside z_hero */
        float max_ry = minf(cy - (float)L.z_hero.y - 2.0f, (float)(L.z_hero.y + L.z_hero.h) - cy - 2.0f);
        safe_elliptical_glow(ctx, api, L.mid_x, cy, 200.0f * sc, maxf(16.0f, minf(70.0f * sc, max_ry)),
                             rgba_rgb(col.wash, 0.11f));

        /* P-Gear Home Sanctuary Mode */
        if (d_park > 0.005f) {
            float pa = d_park;
            float shift_y = -(1.0f - d_park) * 18.0f * sc;
            float pcy = cy - 10.0f * sc + shift_y;
            Rgb8 ring_rgb = is_charging ? kColCharge : col.rim;
            float ring_r = maxf(34.0f, minf(L.hero_h * 0.21f, 44.0f * sc));

            api->draw_radial_glow(ctx, L.mid_x, pcy, minf(ring_r * 1.40f, max_ry),
                                  rgba_rgb(ring_rgb, 0.12f * d_breath * pa));
            api->stroke_circle(ctx, L.mid_x, pcy, ring_r, maxf(1.2f, 1.4f * sc), rgba_rgb(ring_rgb, 0.42f * pa));
            api->stroke_circle(ctx, L.mid_x, pcy, ring_r + 7.5f * sc, maxf(0.8f, 1.0f * sc),
                               rgba_rgb(ring_rgb, 0.15f * d_breath * pa));
            api->draw_text(ctx, L.mid_x, pcy + 2.0f * sc, 52.0f * sc, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                           rgba_rgb(col.speed_ink, 0.98f * pa), "P");

            const char *cap = is_charging ? "超充进行中" : "驻车待机 · 安静座舱";
            api->draw_text(ctx, L.mid_x, pcy + ring_r + 18.0f * sc, maxf(13.0f, roundf_k(14.5f * sc)),
                           MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                           rgba_rgb(is_charging ? kColCharge : col.rim, 0.80f * pa), cap);
        }

        /* Driving Mode: Giant Warm-Ivory Speed + Left P/D/R + Right km/h & Mode Pill */
        if (d_park < 0.995f) {
            float da = 1.0f - d_park;
            float shift_y = d_park * 18.0f * sc;
            float dcy = cy + shift_y;
            float spd_px = 132.0f * sc;
            float rendered_w = 0.0f;

            if (opt.lead_zero) {
                char dig[4];
                int clamped = speed_int < 0 ? 0 : (speed_int > 999 ? 999 : speed_int);
                snprintf(dig, sizeof(dig), "%03d", clamped);
                float dw = api->measure_text_w(ctx, spd_px, MD_FONT_HEAVY, "8");
                float step_x = dw + 2.0f * sc;
                rendered_w = step_x * 3.0f;
                float start_x = L.mid_x - rendered_w * 0.5f;
                int lead_active = 1;
                for (int i = 0; i < 3; ++i) {
                    char ch_s[2] = { dig[i], '\0' };
                    int is_ghost = (lead_active && i < 2 && dig[i] == '0');
                    if (dig[i] != '0') lead_active = 0;
                    float dx = start_x + ((float)i + 0.5f) * step_x;
                    if (!is_ghost) {
                        api->draw_text(ctx, dx, dcy + 4.0f * sc, spd_px, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                                       md_argb(clamp_u8(120.0f * da), 0, 0, 0), ch_s);
                    }
                    uint32_t dcol = is_ghost
                        ? rgba_rgb(col.rim, 0.20f * da)
                        : rgba_rgb(col.speed_ink, 0.99f * da);
                    api->draw_text(ctx, dx, dcy, spd_px, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, dcol, ch_s);
                }
            } else {
                snprintf(buf, sizeof(buf), "%d", speed_int < 0 ? 0 : speed_int);
                rendered_w = api->measure_text_w(ctx, spd_px, MD_FONT_HEAVY, buf);
                /* Sculpted subtle drop shadow for depth */
                api->draw_text(ctx, L.mid_x, dcy + 4.0f * sc, spd_px, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                               md_argb(clamp_u8(120.0f * da), 0, 0, 0), buf);
                api->draw_text(ctx, L.mid_x, dcy, spd_px, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                               rgba_rgb(col.speed_ink, 0.99f * da), buf);
            }

            float half_sw = maxf(84.0f * sc, rendered_w * 0.5f);
            float flank_gap = roundf_k(clampf(30.0f * sc, 20.0f * sc, 42.0f * sc));

            draw_tactile_gear_column(ctx, api, L.mid_x - half_sw - flank_gap, dcy, sc,
                                     &col, ble_on, t->gear, any_fault, d_cruise, da);
            draw_right_unit_and_mode(ctx, api, L.mid_x + half_sw + flank_gap, dcy, sc,
                                     &col, mode_id, ble_on, any_fault, is_cruise, da);
        }

        safe_clear_clip(ctx, api);
        st->key_hero = k_hero;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_hero);
    }

    /* ======================== Zone 3: Bidirectional Zero-Point Liquid Power Rail ======================== */
    uint32_t k_pwr = 2166136261u;
    k_pwr = fnv1a_step(k_pwr, pal_hash ^ rgb8_pack(col.pwr_text));
    k_pwr = fnv1a_step(k_pwr, (uint32_t)(has_power ? q_power : -999999));
    k_pwr = fnv1a_step(k_pwr, (uint32_t)(ble_on ? t->peak_power_w : -1));
    k_pwr = fnv1a_step(k_pwr, (uint32_t)((q_boost << 16) | (q_chg_wave << 8)
                                       | (is_park << 4) | (is_charging << 3) | (is_regen << 2)
                                       | (has_power << 1) | ble_on));

    if (force || k_pwr != st->key_power) {
        maybe_restore(st, ctx, api, L.z_power);
        safe_set_clip(ctx, api, L.z_power);

        draw_power_rail(ctx, api, &L, &col, is_park, is_charging, is_regen, has_power,
                        (float)q_power, t->peak_power_w, d_boost, d_chg_wave, ble_on);

        safe_clear_clip(ctx, api);
        st->key_power = k_pwr;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_power);
    }

    /* ======================== Zone 4: Left Obsidian Card (Energy & Range) ======================== */
    int range_i  = has_range ? (int)roundf_k(maxf(0.0f, t->range_km)) : -1;
    int volt_10  = has_volt  ? (int)roundf_k(t->batt_voltage_v * 10.0f) : -1;

    uint32_t k_left = 2166136261u;
    k_left = fnv1a_step(k_left, pal_hash);
    k_left = fnv1a_step(k_left, (uint32_t)(((q_soc_10 << 12) ^ (q_soc_int << 4)) ^ ((has_soc << 1) | has_range)));
    k_left = fnv1a_step(k_left, (uint32_t)((range_i << 16) ^ volt_10));
    k_left = fnv1a_step(k_left, (uint32_t)((q_warn_p << 16) | (q_chg_wave << 8)
                                         | (is_low_soc << 2) | (is_charging << 1) | has_volt));

    if (force || k_left != st->key_left_card) {
        maybe_restore(st, ctx, api, L.z_left_card);
        safe_set_clip(ctx, api, L.z_left_card);

        draw_left_energy_wing(ctx, api, &L, &col, has_soc, has_range, has_volt,
                              is_low_soc, is_charging, q_soc_rat, q_soc_int, range_i,
                              (float)volt_10 * 0.1f, d_warn_p, d_chg_wave);

        safe_clear_clip(ctx, api);
        st->key_left_card = k_left;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_left_card);
    }

    /* ======================== Zone 5: Center Concentric Halo Emblem ======================== */
    uint32_t k_orb = 2166136261u;
    k_orb = fnv1a_step(k_orb, pal_hash);
    k_orb = fnv1a_step(k_orb, (uint32_t)((q_orb << 16) | (any_fault << 5) | (is_charging << 4)
                                       | (is_cruise << 3) | (is_regen << 2) | (is_park << 1) | ble_on));

    if (force || k_orb != st->key_center_orb) {
        maybe_restore(st, ctx, api, L.z_center_orb);
        safe_set_clip(ctx, api, L.z_center_orb);

        draw_center_halo_emblem(ctx, api, &L, &col, any_fault, is_charging, is_cruise,
                                is_regen, is_park, ble_on, d_orb);

        safe_clear_clip(ctx, api);
        st->key_center_orb = k_orb;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_center_orb);
    }

    /* ======================== Zone 6: Right Obsidian Card (Trip & Twin-Tire) ======================== */
    int trip_10  = (int)roundf_k(maxf(0.0f, t->trip_km) * 10.0f);
    int dur_min  = (t->trip_duration_sec > 0) ? (t->trip_duration_sec / 60) : 0;
    int avg_i    = (t->avg_speed_kmh >= 0.1f) ? (int)roundf_k(t->avg_speed_kmh) : -1;
    int f_bar_10 = tpms_f_ok ? (int)roundf_k(t->front_bar * 10.0f) : -1;
    int r_bar_10 = tpms_r_ok ? (int)roundf_k(t->rear_bar  * 10.0f) : -1;
    int f_tmp_i  = tpms_f_ok ? (int)t->front_temp_c : -999;
    int r_tmp_i  = tpms_r_ok ? (int)t->rear_temp_c  : -999;

    uint32_t hist_hash = 2166136261u;
    if (has_power) {
        for (int i = 0; i < LI_POWER_HIST_LEN; ++i) {
            int qv = (int)roundf_k(get_hist_sample(st, i) * 0.04f);
            hist_hash = fnv1a_step(hist_hash, (uint32_t)(qv + 1000));
        }
    }

    uint32_t k_right = 2166136261u;
    k_right = fnv1a_step(k_right, pal_hash);
    k_right = fnv1a_step(k_right, hist_hash);
    k_right = fnv1a_step(k_right, (uint32_t)((trip_10 << 12) ^ dur_min));
    k_right = fnv1a_step(k_right, (uint32_t)((avg_i + 10) << 16) ^ (uint32_t)((f_bar_10 + 10) << 8) ^ (uint32_t)(r_bar_10 + 10));
    k_right = fnv1a_step(k_right, (uint32_t)(((f_tmp_i + 300) << 16) ^ (r_tmp_i + 300)));
    k_right = fnv1a_step(k_right, (uint32_t)(((any_tire_warn ? q_warn_p : 0) << 16)
                                           | (show_tire << 5) | (has_power << 4) | (is_charging << 3)
                                           | (f_tire_warn << 2) | (r_tire_warn << 1) | tpms_f_ok | (tpms_r_ok << 6)));

    if (force || k_right != st->key_right_card) {
        maybe_restore(st, ctx, api, L.z_right_card);
        safe_set_clip(ctx, api, L.z_right_card);

        draw_right_trip_tire_wing(ctx, api, &L, st, &col,
                                  (float)trip_10 * 0.1f, dur_min * 60, avg_i,
                                  has_power, is_charging, show_tire,
                                  tpms_f_ok, (float)f_bar_10 * 0.1f, f_tmp_i, f_tire_warn,
                                  tpms_r_ok, (float)r_bar_10 * 0.1f, r_tmp_i, r_tire_warn,
                                  d_warn_p);

        safe_clear_clip(ctx, api);
        st->key_right_card = k_right;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_right_card);
    }

    /* ======================== Zone 7: Bottom L9 Livis Double Platinum Waistline Bar ======================== */
    int odo_10   = (int)roundf_k(maxf(0.0f, t->odo_km) * 10.0f);
    int m_ok     = (t->motor_temp_c > -80);
    int b_ok     = (t->batt_temp_c > -39.5f);
    int m_i      = m_ok ? (int)t->motor_temp_c : -999;
    int b_i      = b_ok ? (int)roundf_k(t->batt_temp_c) : -999;
    int vdf_ok   = ((t->flags & MD_FLAG_VDIFF_VALID) != 0u) || (t->batt_vdiff_v > 0.0005f);
    int vdf_mv   = vdf_ok ? (int)roundf_k((t->batt_vdiff_v > 5.0f) ? t->batt_vdiff_v : (t->batt_vdiff_v * 1000.0f)) : -1;
    int hdg_ok   = (t->flags & MD_FLAG_HDG_VALID) != 0u;
    int hdg_deg  = hdg_ok ? (((t->heading_deg % 360) + 360) % 360) : -1;

    uint32_t k_bot = 2166136261u;
    k_bot = fnv1a_step(k_bot, pal_hash);
    k_bot = fnv1a_step(k_bot, (uint32_t)odo_10);
    k_bot = fnv1a_step(k_bot, (uint32_t)(((m_i + 300) << 16) ^ (b_i + 300)));
    k_bot = fnv1a_step(k_bot, (uint32_t)(((vdf_mv + 2) << 12) ^ (hdg_deg + 2)));

    if (force || k_bot != st->key_bot) {
        maybe_restore(st, ctx, api, L.z_bot);
        safe_set_clip(ctx, api, L.z_bot);

        float sc = L.sc;
        float wy = L.body_bot;

        /* L9 Livis signature double platinum hairline (primary + companion) */
        draw_fading_hline(ctx, api, L.inner_x, wy, L.inner_w, 1.0f,
                          col.rim, col.core, 0.02f, 0.36f, 0.48f);
        draw_fading_hline(ctx, api, L.inner_x + L.inner_w * 0.06f, wy + 3.5f,
                          L.inner_w * 0.88f, 0.7f,
                          col.rim, col.core, 0.0f, 0.16f, 0.20f);

        float mid_y = wy + L.bot_h * 0.55f;
        float lbl_px = maxf(11.5f, roundf_k(12.2f * sc));
        float val_px = maxf(14.0f, roundf_k(15.5f * sc));
        uint32_t lbl_col = rgba_rgb(col.rim, 0.54f);
        uint32_t val_col = rgba_rgb(col.core, 0.92f);
        float slot_w = L.inner_w * 0.25f;

        /* 1) 总里程 ODO */
        float c0 = L.inner_x;
        api->draw_text(ctx, c0, mid_y + 0.5f * sc, lbl_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, lbl_col, "总里程 ");
        c0 += api->measure_text_w(ctx, lbl_px, MD_FONT_REGULAR, "总里程 ");
        snprintf(buf, sizeof(buf), "%.1f", (float)odo_10 * 0.1f);
        api->draw_text(ctx, c0, mid_y, val_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, val_col, buf);
        c0 += api->measure_text_w(ctx, val_px, MD_FONT_BOLD, buf);
        api->draw_text(ctx, c0, mid_y + 0.5f * sc, lbl_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, lbl_col, " km");

        /* 2) 机/电 温度 */
        float c1 = L.inner_x + slot_w;
        api->draw_text(ctx, c1, mid_y + 0.5f * sc, lbl_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, lbl_col, "机/电 ");
        c1 += api->measure_text_w(ctx, lbl_px, MD_FONT_REGULAR, "机/电 ");
        char ms[16], bs[16];
        if (m_ok) snprintf(ms, sizeof(ms), "%d°", m_i);
        else      snprintf(ms, sizeof(ms), "--");
        if (b_ok) snprintf(bs, sizeof(bs), "%d°", b_i);
        else      snprintf(bs, sizeof(bs), "--");
        snprintf(buf, sizeof(buf), "%s / %s", ms, bs);
        int temp_warn = (m_ok && m_i >= 85) || (b_ok && b_i >= 55);
        api->draw_text(ctx, c1, mid_y, val_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       temp_warn ? rgba_rgb(kColWarn, 0.96f) : val_col, buf);

        /* 3) 压差 ΔXXmV (refined 4-tier luxury semantic colors) */
        float c2 = L.inner_x + slot_w * 2.0f;
        api->draw_text(ctx, c2, mid_y + 0.5f * sc, lbl_px, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, lbl_col, "压差 ");
        c2 += api->measure_text_w(ctx, lbl_px, MD_FONT_REGULAR, "压差 ");
        if (vdf_ok && vdf_mv >= 0) {
            uint32_t vd_col;
            int vd_warn = 0;
            if (vdf_mv <= 20)      vd_col = md_argb(255,  90, 196, 154); /* #5AC49A */
            else if (vdf_mv <= 45) vd_col = md_argb(255, 104, 180, 240); /* #68B4F0 */
            else if (vdf_mv <= 75) vd_col = md_argb(255, 232, 176,  84); /* #E8B054 */
            else                 { vd_col = md_argb(255, 229,  83,  75); vd_warn = 1; }
            snprintf(buf, sizeof(buf), "Δ%dmV", vdf_mv);
            if (vd_warn) {
                float vw = api->measure_text_w(ctx, val_px, MD_FONT_BOLD, buf);
                float ph = maxf(20.0f, roundf_k(val_px + 6.0f * sc));
                api->fill_round_rect(ctx, c2 - 5.0f * sc, mid_y - ph * 0.5f, vw + 10.0f * sc, ph, 5.0f * sc,
                                     rgba_rgb(kColWarn, 0.22f));
                api->stroke_round_rect(ctx, c2 - 5.0f * sc, mid_y - ph * 0.5f, vw + 10.0f * sc, ph, 5.0f * sc, 0.9f,
                                       rgba_rgb(kColWarn, 0.65f));
            }
            api->draw_text(ctx, c2, mid_y, val_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, vd_col, buf);
        } else {
            api->draw_text(ctx, c2, mid_y, val_px, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, val_col, "--");
        }

        /* 4) 航向 (right-aligned) */
        if (hdg_ok) snprintf(buf, sizeof(buf), "%s %d°", compass_dir_zh(hdg_deg), hdg_deg);
        else        snprintf(buf, sizeof(buf), "--");
        api->draw_text(ctx, L.inner_r, mid_y, val_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, val_col, buf);
        float hw = api->measure_text_w(ctx, val_px, MD_FONT_BOLD, buf);
        api->draw_text(ctx, L.inner_r - hw - 3.0f * sc, mid_y + 0.5f * sc, lbl_px,
                       MD_FONT_REGULAR, MD_ALIGN_RIGHT, 1, lbl_col, "航向 ");

        safe_clear_clip(ctx, api);
        st->key_bot = k_bot;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_bot);
    }

    st->need_full = 0;
    return dirty_count;
}

static void li_halo_render_full(void *state_ptr, MiniDashHostCtx *ctx,
                                const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    LiHaloState *st = (LiHaloState *)state_ptr;
    li_halo_render_static(st, ctx, api, t);
    st->skip_restore = 1;
    li_halo_render_dynamic(st, ctx, api, t, NULL, 0);
    st->skip_restore = 0;
}

static const MiniDashThemePlugin kLiHaloPlugin = {
    MINIDASH_PLUGIN_ABI_VERSION,
    "li_halo",
    "理想星环 · 曜石鎏金",
    (uint32_t)sizeof(LiHaloState),
    li_halo_init,
    li_halo_render_static,
    li_halo_render_dynamic,
    li_halo_render_full
};

MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver) {
    if (host_abi_ver != MINIDASH_PLUGIN_ABI_VERSION) {
        return NULL;
    }
    return &kLiHaloPlugin;
}
