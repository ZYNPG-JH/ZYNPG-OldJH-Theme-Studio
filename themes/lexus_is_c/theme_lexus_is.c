/*
 * 雷克萨斯 IS · 机械滑移表盘 (com.zeewho.style.lexus-is) — 纯 C99 零堆分配布局插件 (ABI v2.1)
 *
 * 移植自 zeewho-labs/themes/themes/com.zeewho.style.lexus-is/theme.js
 * - 零 malloc / free，全部运行状态与 9 分区脏矩形缓存存放在固定结构体 LexusState 中
 * - 静态层预烘焙 3D 拉丝钛合金精密滚花表圈、上下金属滑轨与梯形滑块、底盘微纹理与弧槽底轨
 * - 动态层采用 9 个严格无重叠分区脏矩形增量刷新，P 档静止自动收敛至 dirty_count == 0
 * - 支持三档模式配色 (ECO 冰蓝 / SPORT 炽红 / STREET 冷白)、材质标签 ([TITANIUM]/[GUNMETAL]/[CHAMPAGNE])
 *   与表环指标切换 ([SPD]/[PWR])
 */

#include "minidash_plugin_abi.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEG2RAD(d) ((d) * (float)(M_PI / 180.0))

/* Dial angular geometry (6 o'clock open notch, 264 deg sweep) */
#define IS_START_DEG 138.0f
#define IS_SWEEP_DEG 264.0f
#define IS_END_DEG   402.0f

/* Wing curved arc geometry (mirror symmetric +-30 deg around horizontal) */
#define SOC_START_DEG 150.0f
#define SOC_END_DEG   210.0f
#define PWR_TOP_DEG   (-30.0f)
#define PWR_ZERO_DEG  11.0f
#define PWR_BOT_DEG   30.0f

#define LEXUS_MODE_FOLLOW (-1)
#define LEXUS_MODE_ECO    0
#define LEXUS_MODE_SPORT  1
#define LEXUS_MODE_STREET 2

#define METAL_TITANIUM  0
#define METAL_GUNMETAL  1
#define METAL_CHAMPAGNE 2

typedef struct {
    uint8_t r, g, b;
} Rgb8;

typedef struct {
    Rgb8 hi;
    Rgb8 bright;
    Rgb8 mid;
    Rgb8 shadow;
    Rgb8 deep;
    Rgb8 bounce;
    Rgb8 knurl_hi;
    Rgb8 knurl_lo;
    Rgb8 line;
} MetalFinish;

typedef struct {
    int         id;
    const char *plaque;
    Rgb8        ring;
    Rgb8        ring_core;
    Rgb8        halo;
    Rgb8        needle;
    Rgb8        wing;
    Rgb8        cavity;
} ModePalette;

typedef struct {
    int  forced_mode;
    int  metal_finish;
    int  metric_power;
    char veh_name[32];
} LexusOptions;

typedef struct {
    float W, H, u;
    float pad_x, top_h, bot_h;
    float body_x, body_y, body_w, body_h, body_r, body_b;
    float cx, cy, R;
    float rail_y_top, rail_y_bot;

    /* 9 strictly disjoint dirty rects */
    MiniDashRect z_top;
    MiniDashRect z_left_soc;
    MiniDashRect z_left_trip;
    MiniDashRect z_soc_arc;
    MiniDashRect z_dial;
    MiniDashRect z_pwr_arc;
    MiniDashRect z_right_pwr;
    MiniDashRect z_right_tpms;
    MiniDashRect z_bot;
} LexusLayout;

typedef struct {
    int      inited;
    int      need_full;
    int      skip_restore;

    float    smooth_speed;
    float    smooth_power;
    float    smooth_soc;
    float    smooth_needle_frac;
    float    peak_frac;
    float    peak_hold_sec;
    float    redline_mix;
    int      power_use_kw;

    float    ring_rgb[3];
    float    halo_rgb[3];
    float    needle_rgb[3];
    float    wing_rgb[3];
    float    cavity_rgb[3];

    /* Quantized FNV-1a cache keys for 9 disjoint zones */
    uint32_t key_top;
    uint32_t key_left_soc;
    uint32_t key_left_trip;
    uint32_t key_soc_arc;
    uint32_t key_dial;
    uint32_t key_pwr_arc;
    uint32_t key_right_pwr;
    uint32_t key_right_tpms;
    uint32_t key_bot;
} LexusState;

/* ---------------- Palettes ---------------- */

static const MetalFinish kMetals[3] = {
    /* 0: Brushed Titanium Silver (拉丝钛银) */
    {
        {238, 243, 250}, {199, 210, 224}, {127, 140, 157},
        {43, 51, 63},    {20, 25, 34},    {114, 126, 144},
        {221, 229, 240}, {24, 30, 39},    {152, 164, 182}
    },
    /* 1: Obsidian Gunmetal (曜石枪灰) */
    {
        {168, 180, 198}, {118, 130, 149}, {68, 77, 92},
        {24, 29, 38},    {11, 14, 20},    {62, 72, 88},
        {140, 153, 174}, {14, 18, 24},    {104, 116, 135}
    },
    /* 2: Champagne Platinum (香槟铂金) */
    {
        {248, 239, 224}, {215, 201, 179}, {150, 136, 114},
        {55, 49, 39},    {27, 23, 18},    {126, 114, 95},
        {232, 220, 200}, {34, 30, 24},    {181, 167, 144}
    }
};

static const ModePalette kModes[3] = {
    /* 0: ECO (冰蓝) */
    {
        LEXUS_MODE_ECO, "ECO · 经济",
        {50, 164, 255}, {158, 226, 255}, {28, 124, 232},
        {122, 217, 255}, {75, 184, 255}, {8, 19, 38}
    },
    /* 1: SPORT (F SPORT 炽红) */
    {
        LEXUS_MODE_SPORT, "SPORT · 运动",
        {247, 250, 255}, {255, 255, 255}, {230, 30, 43},
        {255, 38, 48}, {238, 243, 250}, {8, 8, 12}
    },
    /* 2: STREET (冷白) */
    {
        LEXUS_MODE_STREET, "STREET · 街道",
        {220, 230, 242}, {255, 255, 255}, {148, 169, 196},
        {255, 59, 48}, {230, 237, 245}, {11, 16, 24}
    }
};

static const Rgb8 kRedlineRgb     = {255, 36, 52};
static const Rgb8 kRedlineDeepRgb = {230, 30, 43};
static const Rgb8 kRegenRgb       = {40, 224, 160};
static const Rgb8 kLowSocRgb      = {255, 59, 48};
static const Rgb8 kOrangeWarnRgb  = {255, 159, 67};

/* ---------------- Math, Color & Hash Helpers ---------------- */

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float roundf_l(float v) { return floorf(v + 0.5f); }

static float dampf(float cur, float target, float lambda, float dt) {
    if (fabsf(target - cur) < 1e-3f) return target;
    float k = 1.0f - expf(-lambda * clampf(dt, 0.0f, 0.25f));
    float next = cur + (target - cur) * k;
    return fabsf(target - next) < 1e-3f ? target : next;
}

static void damp_rgb3(float cur[3], Rgb8 target, float lambda, float dt) {
    float tr = (float)target.r;
    float tg = (float)target.g;
    float tb = (float)target.b;
    cur[0] = dampf(cur[0], tr, lambda, dt);
    cur[1] = dampf(cur[1], tg, lambda, dt);
    cur[2] = dampf(cur[2], tb, lambda, dt);
    if (fabsf(cur[0] - tr) < 0.25f) cur[0] = tr;
    if (fabsf(cur[1] - tg) < 0.25f) cur[1] = tg;
    if (fabsf(cur[2] - tb) < 0.25f) cur[2] = tb;
}

static Rgb8 rgb3_to_rgb8(const float c[3]) {
    Rgb8 o;
    o.r = (uint8_t)clampf(roundf_l(c[0]), 0.0f, 255.0f);
    o.g = (uint8_t)clampf(roundf_l(c[1]), 0.0f, 255.0f);
    o.b = (uint8_t)clampf(roundf_l(c[2]), 0.0f, 255.0f);
    return o;
}

static Rgb8 mix_rgb8(Rgb8 a, Rgb8 b, float t) {
    float k = clampf(t, 0.0f, 1.0f);
    Rgb8 o;
    o.r = (uint8_t)clampf(roundf_l((float)a.r + ((float)b.r - (float)a.r) * k), 0.0f, 255.0f);
    o.g = (uint8_t)clampf(roundf_l((float)a.g + ((float)b.g - (float)a.g) * k), 0.0f, 255.0f);
    o.b = (uint8_t)clampf(roundf_l((float)a.b + ((float)b.b - (float)a.b) * k), 0.0f, 255.0f);
    return o;
}

static uint32_t rgb8_argb(Rgb8 c, float alpha01) {
    uint8_t a = (uint8_t)clampf(roundf_l(clampf(alpha01, 0.0f, 1.0f) * 255.0f), 0.0f, 255.0f);
    return md_argb(a, c.r, c.g, c.b);
}

static uint32_t float_bits(float v) {
    uint32_t u = 0;
    if (v == 0.0f) v = 0.0f;
    memcpy(&u, &v, sizeof(u));
    return u;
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

static MiniDashRect make_rect_i(int x0, int y0, int x1, int y1, int mw, int mh) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > mw) x1 = mw;
    if (y1 > mh) y1 = mh;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    MiniDashRect r;
    r.x = (int16_t)x0;
    r.y = (int16_t)y0;
    r.w = (int16_t)(x1 - x0);
    r.h = (int16_t)(y1 - y0);
    return r;
}

/* ---------------- Host API Capability Guards (ABI v2 + v2.1) ---------------- */

static int validate_host_api(const MiniDashHostApi *api) {
    uint32_t min_base = (uint32_t)(offsetof(MiniDashHostApi, restore_static_rect)
                                   + sizeof(api->restore_static_rect));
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

static int has_v21_clip(const MiniDashHostApi *api) {
    return api->struct_size >= (uint32_t)sizeof(MiniDashHostApi) && api->set_clip_rect != NULL;
}

static int has_v21_grad_v(const MiniDashHostApi *api) {
    return api->struct_size >= (uint32_t)sizeof(MiniDashHostApi) && api->fill_grad_v != NULL;
}

static int has_v21_elliptical_glow(const MiniDashHostApi *api) {
    return api->struct_size >= (uint32_t)sizeof(MiniDashHostApi) && api->draw_elliptical_glow != NULL;
}

static void zone_clip_begin(MiniDashHostCtx *ctx, const MiniDashHostApi *api, MiniDashRect r) {
    if (has_v21_clip(api)) {
        api->set_clip_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

static void zone_clip_end(MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (has_v21_clip(api)) {
        api->set_clip_rect(ctx, 0, 0, 0, 0);
    }
}

static void maybe_restore(const LexusState *st, MiniDashHostCtx *ctx,
                          const MiniDashHostApi *api, MiniDashRect r) {
    if (!st->skip_restore && api->restore_static_rect && r.w > 0 && r.h > 0) {
        api->restore_static_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

static void push_dirty(MiniDashRect *out, int *cnt, int max_dirty, MiniDashRect r) {
    if (out && cnt && *cnt < max_dirty && r.w > 0 && r.h > 0) {
        out[(*cnt)++] = r;
    }
}

/* ---------------- Option & Telemetry Parsing ---------------- */

static int contains_token_ci(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 0;
    size_t nlen = strlen(needle);
    for (size_t i = 0; hay[i]; ++i) {
        size_t j = 0;
        while (j < nlen && hay[i + j]) {
            char a = hay[i + j];
            char b = needle[j];
            if (a >= 'a' && a <= 'z') a = (char)(a - 'a' + 'A');
            if (b >= 'a' && b <= 'z') b = (char)(b - 'a' + 'A');
            if (a != b) break;
            ++j;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

static void parse_options(const MiniDashTelemetry *t, LexusOptions *opt) {
    memset(opt, 0, sizeof(*opt));
    opt->forced_mode  = LEXUS_MODE_FOLLOW;
    opt->metal_finish = METAL_TITANIUM;
    opt->metric_power = 0;

    const char *raw = (t && t->callsign[0]) ? t->callsign : "ZEEHO AE5";

    if (contains_token_ci(raw, "[ECO]"))         opt->forced_mode = LEXUS_MODE_ECO;
    else if (contains_token_ci(raw, "[SPORT]"))  opt->forced_mode = LEXUS_MODE_SPORT;
    else if (contains_token_ci(raw, "[STREET]")) opt->forced_mode = LEXUS_MODE_STREET;

    if (contains_token_ci(raw, "[GUNMETAL]"))       opt->metal_finish = METAL_GUNMETAL;
    else if (contains_token_ci(raw, "[CHAMPAGNE]")) opt->metal_finish = METAL_CHAMPAGNE;
    else if (contains_token_ci(raw, "[TITANIUM]"))  opt->metal_finish = METAL_TITANIUM;

    if (contains_token_ci(raw, "[PWR]"))      opt->metric_power = 1;
    else if (contains_token_ci(raw, "[SPD]")) opt->metric_power = 0;

    /* Extract clean vehicle name stripping [...] tags */
    size_t out_i = 0;
    int in_br = 0;
    for (size_t i = 0; raw[i] && out_i + 1 < sizeof(opt->veh_name); ++i) {
        if (raw[i] == '[') { in_br = 1; continue; }
        if (raw[i] == ']') { in_br = 0; continue; }
        if (!in_br) opt->veh_name[out_i++] = raw[i];
    }
    while (out_i > 0 && opt->veh_name[out_i - 1] == ' ') --out_i;
    size_t lead = 0;
    while (lead < out_i && opt->veh_name[lead] == ' ') ++lead;
    if (lead > 0) {
        memmove(opt->veh_name, opt->veh_name + lead, out_i - lead);
        out_i -= lead;
    }
    opt->veh_name[out_i] = '\0';
    if (opt->veh_name[0] == '\0') {
        snprintf(opt->veh_name, sizeof(opt->veh_name), "ZEEHO AE5");
    }
}

static int resolve_mode_id(const MiniDashTelemetry *t, const LexusOptions *opt) {
    if (opt->forced_mode != LEXUS_MODE_FOLLOW) return opt->forced_mode;
    switch (t->driving_mode) {
        case 0:  return LEXUS_MODE_ECO;
        case 2:  return LEXUS_MODE_STREET;
        default: return LEXUS_MODE_SPORT; /* 1=SPORT and unknown -> SPORT */
    }
}

static const char *weekday_zh(uint8_t wd) {
    static const char *const kDays[7] = { "日", "一", "二", "三", "四", "五", "六" };
    return kDays[wd % 7u];
}

static const char *compass_dir_zh(int deg) {
    static const char *const kDirs[8] = {
        "北", "东北", "东", "东南", "南", "西南", "西", "西北"
    };
    int d = ((deg % 360) + 360) % 360;
    int idx = ((d + 22) / 45) & 7;
    return kDirs[idx];
}

static void format_duration_zh(char *buf, size_t cap, int32_t sec) {
    if (sec <= 0) {
        snprintf(buf, cap, "--");
        return;
    }
    int mins = (int)(sec / 60);
    if (mins <= 0) mins = 1;
    if (mins >= 60) {
        int h = mins / 60;
        int m = mins % 60;
        if (m > 0) snprintf(buf, cap, "%d时%d分", h, m);
        else       snprintf(buf, cap, "%d小时", h);
    } else {
        snprintf(buf, cap, "%d分", mins);
    }
}

/* ---------------- Layout Topology (1024x600 Responsive) ---------------- */

static void compute_layout(const MiniDashTelemetry *t, LexusLayout *L) {
    float W = (t && t->screen_w > 0) ? (float)t->screen_w : 1024.0f;
    float H = (t && t->screen_h > 0) ? (float)t->screen_h : 600.0f;
    float u = minf(W / 1024.0f, H / 600.0f);

    L->W = W;
    L->H = H;
    L->u = u;
    L->pad_x = roundf_l(clampf(W * 0.022f, 14.0f * u, 36.0f * u));
    L->top_h = roundf_l(clampf(H * 0.078f, 32.0f * u, 48.0f * u));
    L->bot_h = roundf_l(clampf(H * 0.070f, 28.0f * u, 44.0f * u));

    L->body_x = L->pad_x;
    L->body_w = maxf(240.0f, W - L->pad_x * 2.0f);
    L->body_r = L->body_x + L->body_w;
    L->body_y = L->top_h + roundf_l(4.0f * u);
    L->body_b = H - L->bot_h - roundf_l(4.0f * u);
    L->body_h = maxf(140.0f, L->body_b - L->body_y);

    L->cx = L->body_x + L->body_w * 0.5f;
    L->cy = L->body_y + L->body_h * 0.5f;
    L->R  = maxf(64.0f, minf(L->body_h * 0.474f, L->body_w * 0.252f));

    float rail_off = L->R * 0.785f;
    L->rail_y_top = clampf(L->cy - rail_off, L->body_y + 6.0f * u, L->cy - 20.0f * u);
    L->rail_y_bot = clampf(L->cy + rail_off, L->cy + 20.0f * u, L->body_b - 6.0f * u);

    int iw = (int)W;
    int ih = (int)H;

    /* Dynamic central dial interior fits strictly within r <= 0.905*R + 2 */
    int r_dyn = (int)ceilf(L->R * 0.905f) + 2;
    int x_dial_l = (int)floorf(L->cx) - r_dyn;
    int x_dial_r = (int)ceilf(L->cx) + r_dyn;
    int y_dial_t = (int)floorf(L->cy) - r_dyn;
    int y_dial_b = (int)ceilf(L->cy) + r_dyn;

    int x_arc_l  = (int)floorf(L->cx - L->R * 1.225f);
    int x_arc_r  = (int)ceilf(L->cx + L->R * 1.225f);
    if (x_arc_l > x_dial_l - 10) x_arc_l = x_dial_l - 10;
    if (x_arc_r < x_dial_r + 10) x_arc_r = x_dial_r + 10;

    int y_top_end = (int)ceilf(L->top_h) + 1;
    int y_bot_beg = (int)floorf(H - L->bot_h) - 2;
    if (y_dial_t < y_top_end) y_dial_t = y_top_end;
    if (y_dial_b > y_bot_beg) y_dial_b = y_bot_beg;

    /* Wing vertical bounds stay cleanly inside slide rails & between top/bot bars */
    int y_wing_t = (int)floorf(L->cy - L->R * 0.74f);
    int y_wing_b = (int)ceilf(L->cy + L->R * 0.74f);
    if (y_wing_t < y_top_end) y_wing_t = y_top_end;
    if (y_wing_b > y_bot_beg) y_wing_b = y_bot_beg;

    int y_mid_t = (int)floorf(L->cy) - 2;
    int y_mid_b = (int)floorf(L->cy) + 2;

    /* 9 strictly non-overlapping zones */
    L->z_top        = make_rect_i(0,        0,        iw,       y_top_end, iw, ih);
    L->z_left_soc   = make_rect_i(0,        y_wing_t, x_arc_l,  y_mid_t,   iw, ih);
    L->z_left_trip  = make_rect_i(0,        y_mid_b,  x_arc_l,  y_wing_b,  iw, ih);
    L->z_soc_arc    = make_rect_i(x_arc_l,  y_wing_t, x_dial_l, y_wing_b,  iw, ih);
    L->z_dial       = make_rect_i(x_dial_l, y_dial_t, x_dial_r, y_dial_b,  iw, ih);
    L->z_pwr_arc    = make_rect_i(x_dial_r, y_wing_t, x_arc_r,  y_wing_b,  iw, ih);
    L->z_right_pwr  = make_rect_i(x_arc_r,  y_wing_t, iw,       y_mid_t,   iw, ih);
    L->z_right_tpms = make_rect_i(x_arc_r,  y_mid_b,  iw,       y_wing_b,  iw, ih);
    L->z_bot        = make_rect_i(0,        y_bot_beg, iw,      ih,        iw, ih);
}

/* ---------------- Geometry Primitives ---------------- */

static void fill_quad(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                      float x0, float y0, float x1, float y1,
                      float x2, float y2, float x3, float y3, uint32_t col) {
    api->fill_triangle(ctx, x0, y0, x1, y1, x2, y2, col);
    api->fill_triangle(ctx, x0, y0, x2, y2, x3, y3, col);
}

static void fill_annular_wedge(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                               float cx, float cy, float r_in, float r_out,
                               float a0_deg, float a1_deg, int segs, uint32_t col) {
    if (segs < 1) segs = 1;
    float da = (a1_deg - a0_deg) / (float)segs;
    for (int i = 0; i < segs; ++i) {
        float t0 = DEG2RAD(a0_deg + da * (float)i);
        float t1 = DEG2RAD(a0_deg + da * (float)(i + 1));
        float c0 = cosf(t0), s0 = sinf(t0);
        float c1 = cosf(t1), s1 = sinf(t1);
        fill_quad(ctx, api,
                  cx + c0 * r_in,  cy + s0 * r_in,
                  cx + c0 * r_out, cy + s0 * r_out,
                  cx + c1 * r_out, cy + s1 * r_out,
                  cx + c1 * r_in,  cy + s1 * r_in,
                  col);
    }
}

static void fill_chamfer_rect(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float x, float y, float w, float h, float c, uint32_t col) {
    float ch = minf(c, minf(w * 0.3f, h * 0.3f));
    float pts[8][2] = {
        {x + ch,     y},
        {x + w - ch, y},
        {x + w,      y + ch},
        {x + w,      y + h - ch},
        {x + w - ch, y + h},
        {x + ch,     y + h},
        {x,          y + h - ch},
        {x,          y + ch}
    };
    float mx = x + w * 0.5f;
    float my = y + h * 0.5f;
    for (int i = 0; i < 8; ++i) {
        int j = (i + 1) & 7;
        api->fill_triangle(ctx, mx, my, pts[i][0], pts[i][1], pts[j][0], pts[j][1], col);
    }
}

static void stroke_chamfer_rect(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float x, float y, float w, float h, float c,
                                float thick, uint32_t col) {
    float ch = minf(c, minf(w * 0.3f, h * 0.3f));
    float pts[8][2] = {
        {x + ch,     y},
        {x + w - ch, y},
        {x + w,      y + ch},
        {x + w,      y + h - ch},
        {x + w - ch, y + h},
        {x + ch,     y + h},
        {x,          y + h - ch},
        {x,          y + ch}
    };
    for (int i = 0; i < 8; ++i) {
        int j = (i + 1) & 7;
        api->draw_line(ctx, pts[i][0], pts[i][1], pts[j][0], pts[j][1], thick, col);
    }
}

/* Horizontal fade-in / fade-out metallic strip (centered bright peak) */
static void fill_symmetric_h_strip(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                   float x, float y, float w, float h, float r,
                                   uint32_t c_edge, uint32_t c_mid) {
    float hw = w * 0.5f;
    api->fill_grad_h(ctx, x,      y, hw + 0.5f, h, r, c_edge, c_mid);
    api->fill_grad_h(ctx, x + hw, y, hw,        h, r, c_mid,  c_edge);
}

/* ---------------- Metallic Conical Lighting Model (Takumi Anisotropic Titanium) ---------------- */

static Rgb8 sample_anisotropic_bezel(const MetalFinish *m, float deg, float radial_t) {
    /* Diagonal base studio light (key at 225 deg / 10:30, bounce at 45 deg / 4:30) */
    float rad = DEG2RAD(deg);
    float key_ang = DEG2RAD(225.0f);
    float bnc_ang = DEG2RAD(45.0f);

    float dk = cosf(rad - key_ang);
    float db = cosf(rad - bnc_ang);

    /* Base metallic ramp from shadow -> mid -> bright */
    float base_t = 0.5f + 0.5f * dk;
    Rgb8 col = (base_t < 0.45f)
        ? mix_rgb8(m->shadow, m->mid, base_t / 0.45f)
        : mix_rgb8(m->mid, m->bright, (base_t - 0.45f) / 0.55f);

    /* Sharp anisotropic primary specular peak at 10:30 (225 deg) */
    float pk1 = maxf(0.0f, dk);
    pk1 = pk1 * pk1 * pk1;
    col = mix_rgb8(col, (Rgb8){248, 252, 255}, pk1 * 0.58f);

    /* Secondary metallic bounce sheen at 4:30 (45 deg) */
    float pk2 = maxf(0.0f, db);
    pk2 = pk2 * pk2 * pk2;
    col = mix_rgb8(col, m->hi, pk2 * 0.36f);

    /* Deep orthogonal anodized troughs at 135 deg (7:30) and 315 deg (1:30) */
    float tr1 = maxf(0.0f, cosf(rad - DEG2RAD(135.0f)));
    float tr2 = maxf(0.0f, cosf(rad - DEG2RAD(315.0f)));
    float tr = maxf(tr1 * tr1 * tr1, tr2 * tr2 * tr2);
    col = mix_rgb8(col, m->deep, tr * 0.72f);

    /* Subtle 3D conical slope shading across radial width (0=inner, 1=outer) */
    float crown = sinf(clampf(radial_t, 0.0f, 1.0f) * (float)M_PI);
    col = mix_rgb8(col, m->hi, crown * 0.14f);
    if (radial_t < 0.25f) {
        col = mix_rgb8(col, m->shadow, (0.25f - radial_t) * 1.1f);
    }
    return col;
}

/* ---------------- Custom Upright DIN Hero Speed Vector Renderer ---------------- */

static void draw_din_digit(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           char ch, float x, float y, float w, float h,
                           float sw, uint32_t col) {
    /*
     * Note: host stroke_round_rect strokes centered on the rect outline (extending +-sw/2),
     * so we inset by half = sw*0.5f so every digit fits strictly inside [x, x+w] x [y, y+h].
     */
    float half = sw * 0.5f;
    float xl = x + half;
    float xr = x + w - half;
    float xm = x + w * 0.5f;
    float yt = y + half;
    float yb = y + h - half;
    float ym = y + h * 0.5f;
    float iw = maxf(2.0f, w - sw);
    float ih = maxf(2.0f, h - sw);
    float rx = iw * 0.5f;

    switch (ch) {
        case '0':
            api->stroke_round_rect(ctx, xl, yt, iw, ih, rx, sw, col);
            break;

        case '1': {
            float sx = x + w * 0.58f;
            api->fill_round_rect(ctx, sx - half, y, sw, h, sw * 0.16f, col);
            api->draw_line(ctx, sx - half * 0.25f, yt + sw * 0.12f,
                           x + w * 0.18f, y + h * 0.22f, sw * 0.90f, col);
            break;
        }

        case '2': {
            float cy_top = yt + rx;
            api->draw_arc(ctx, xm, cy_top, rx, sw, 198.0f, 182.0f, col, 1);
            float tx = xm + cosf(DEG2RAD(20.0f)) * rx;
            float ty = cy_top + sinf(DEG2RAD(20.0f)) * rx;
            api->draw_line(ctx, tx, ty, xl + sw * 0.06f, yb - sw * 0.10f, sw, col);
            api->fill_round_rect(ctx, x, y + h - sw, w, sw, sw * 0.16f, col);
            break;
        }

        case '3': {
            float rt = minf(rx, ih * 0.24f);
            float rb = minf(rx, ih * 0.26f);
            float cy_t = yt + rt;
            float cy_b = yb - rb;
            api->draw_arc(ctx, xm, cy_t, rt, sw, 200.0f, 250.0f, col, 1);
            api->draw_arc(ctx, xm, cy_b, rb, sw, -90.0f, 255.0f, col, 1);
            api->draw_line(ctx, xm - w * 0.08f, cy_t + rt, xm + w * 0.04f, cy_t + rt, sw * 0.95f, col);
            break;
        }

        case '4': {
            float bar_y = y + h * 0.68f;
            float stem_x = x + w * 0.72f;
            api->draw_line(ctx, stem_x - sw * 0.18f, yt + sw * 0.06f,
                           xl + sw * 0.06f, bar_y - sw * 0.08f, sw, col);
            api->fill_round_rect(ctx, x, bar_y - half, w, sw, sw * 0.16f, col);
            api->fill_round_rect(ctx, stem_x - half, y + h * 0.34f, sw, h * 0.66f, sw * 0.16f, col);
            api->draw_line(ctx, stem_x, yt, stem_x, y + h * 0.42f, sw, col);
            break;
        }

        case '5': {
            float waist_y = y + h * 0.44f;
            float bh = yb - waist_y;
            float rb = minf(rx, bh * 0.50f);
            api->fill_round_rect(ctx, x + w * 0.05f, y, w * 0.88f, sw, sw * 0.16f, col);
            api->draw_line(ctx, xl + w * 0.05f, yt, xl + w * 0.05f, waist_y, sw, col);
            api->draw_line(ctx, xl + w * 0.05f, waist_y, xm, waist_y, sw, col);
            api->draw_arc(ctx, xm, yb - rb, rb, sw, -90.0f, 250.0f, col, 1);
            break;
        }

        case '6': {
            float bowl_yt = y + h * 0.43f;
            float bowl_ih = yb - bowl_yt;
            float r_b = minf(rx, bowl_ih * 0.50f);
            api->stroke_round_rect(ctx, xl, bowl_yt, iw, bowl_ih, r_b, sw, col);
            /* Smooth sweeping upper back rising from left tangent to upper-right */
            api->draw_line(ctx, xl, bowl_yt + bowl_ih * 0.42f, x + w * 0.32f, y + h * 0.22f, sw, col);
            api->draw_line(ctx, x + w * 0.32f, y + h * 0.22f, x + w * 0.64f, yt, sw, col);
            break;
        }

        case '7': {
            api->fill_round_rect(ctx, x, y, w, sw, sw * 0.16f, col);
            api->draw_line(ctx, xr - sw * 0.04f, yt + sw * 0.10f,
                           x + w * 0.35f, yb, sw, col);
            break;
        }

        case '8': {
            /* Upper & lower loops share one crisp waist centerline at y_mid */
            float y_mid = y + h * 0.475f;
            float top_ih = y_mid - yt;
            float bot_ih = yb - y_mid;
            float top_iw = iw * 0.90f;
            float top_xl = xm - top_iw * 0.5f;
            api->stroke_round_rect(ctx, top_xl, yt, top_iw, top_ih, minf(top_iw * 0.5f, top_ih * 0.5f), sw, col);
            api->stroke_round_rect(ctx, xl, y_mid, iw, bot_ih, minf(iw * 0.5f, bot_ih * 0.5f), sw, col);
            break;
        }

        case '9': {
            float bowl_yb = y + h * 0.57f;
            float bowl_ih = bowl_yb - yt;
            float r_b = minf(rx, bowl_ih * 0.50f);
            api->stroke_round_rect(ctx, xl, yt, iw, bowl_ih, r_b, sw, col);
            /* Exact 180-deg mirror of 6 */
            api->draw_line(ctx, xr, bowl_yb - bowl_ih * 0.42f, x + w * 0.68f, y + h * 0.78f, sw, col);
            api->draw_line(ctx, x + w * 0.68f, y + h * 0.78f, x + w * 0.36f, yb, sw, col);
            break;
        }

        case '-':
        default:
            api->fill_round_rect(ctx, x + w * 0.10f, ym - half, w * 0.80f, sw, sw * 0.30f, col);
            break;
    }
}

static void draw_lexus_speed_digits(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    float cx, float cy, float R,
                                    const char *str, uint32_t col,
                                    Rgb8 glow_rgb, int has_speed, int is_sport) {
    size_t len = strlen(str);
    if (len == 0 || len > 4) return;

    float h = roundf_l(R * ((len >= 3) ? 0.285f : 0.326f));
    float w = roundf_l(h * 0.60f);
    float sw = maxf(6.0f, roundf_l(h * 0.148f));
    float gap = roundf_l(w * 0.24f);

    float total_w = (float)len * w + (float)(len - 1) * gap;
    float max_w = R * 0.466f * 1.62f;
    if (total_w > max_w && total_w > 1.0f) {
        float sc = max_w / total_w;
        h *= sc; w *= sc; sw *= sc; gap *= sc;
        total_w = max_w;
    }

    if (has_speed && has_v21_elliptical_glow(api)) {
        api->draw_elliptical_glow(ctx, cx, cy, total_w * 0.66f, h * 0.66f, 0.0f,
                                  rgb8_argb(glow_rgb, is_sport ? 0.15f : 0.11f));
    }

    float sx = cx - total_w * 0.5f;
    float sy = cy - h * 0.5f;
    for (size_t i = 0; i < len; ++i) {
        draw_din_digit(ctx, api, str[i], sx + (float)i * (w + gap), sy, w, h, sw, col);
    }
}

/* ---------------- Static Layer Render Helpers ---------------- */

static void draw_static_cockpit_chassis(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                        const LexusLayout *L, const MetalFinish *m) {
    /* Deep studio obsidian vertical gradient */
    api->clear_grad_v3(ctx,
                       md_argb(255, 10, 13, 20),
                       md_argb(255, 5, 7, 11),
                       md_argb(255, 7, 9, 15));

    /* Subtle cool-steel ambient sheen behind center binnacle */
    api->draw_radial_glow(ctx, L->cx, L->cy, L->R * 1.90f, md_argb(20, 48, 60, 82));

    /* Ultra-fine brushed anodized horizontal micro-texture across body */
    int step_y = (int)maxf(5.0f, roundf_l(6.0f * L->u));
    int y0 = (int)L->body_y + 3;
    int y1 = (int)L->body_b - 2;
    for (int y = y0; y < y1; y += step_y) {
        float hash = 0.5f + 0.5f * sinf((float)y * 0.73f);
        uint8_t a = (uint8_t)roundf_l((0.014f + hash * 0.018f) * 255.0f);
        api->draw_line(ctx, L->body_x, (float)y, L->body_r, (float)y, 1.0f,
                       md_argb(a, 210, 224, 245));
    }

    /* Subtle top & bottom binnacle hood shadow framing */
    float brow_h = roundf_l(clampf(L->H * 0.06f, 18.0f * L->u, 42.0f * L->u));
    if (has_v21_grad_v(api)) {
        api->fill_grad_v(ctx, 0.0f, 0.0f, L->W, brow_h, 0.0f,
                         md_argb(156, 0, 0, 0), md_argb(0, 0, 0, 0));
        api->fill_grad_v(ctx, 0.0f, L->H - brow_h, L->W, brow_h, 0.0f,
                         md_argb(0, 0, 0, 0), md_argb(168, 0, 0, 0));
    }

    /* Top bar bottom brushed hairline & bottom bar top brushed hairline */
    fill_symmetric_h_strip(ctx, api, L->body_x, L->top_h - 1.0f, L->body_w, 1.2f, 0.0f,
                           rgb8_argb(m->mid, 0.0f), rgb8_argb(m->hi, 0.46f));
    fill_symmetric_h_strip(ctx, api, L->body_x, L->H - L->bot_h, L->body_w, 1.2f, 0.0f,
                           rgb8_argb(m->mid, 0.0f), rgb8_argb(m->hi, 0.46f));
}

static void draw_static_slide_rails(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    const LexusLayout *L, const MetalFinish *m) {
    float u = L->u;
    float R = L->R;
    float cx = L->cx;
    float span_half = minf(L->body_w * 0.48f, R * 2.02f);
    float rail_l = maxf(L->body_x + 6.0f * u, cx - span_half * 0.92f);
    float rail_r = minf(L->body_r - 6.0f * u, cx + span_half * 0.92f);
    float rail_w = maxf(80.0f, rail_r - rail_l);
    float groove_h = maxf(4.0f, roundf_l(5.4f * u));
    float rod_h = maxf(1.2f, 1.6f * u);

    float rail_off = R * 0.785f;
    float chord_x = sqrtf(maxf(0.0f, R * R - rail_off * rail_off));
    float shoe_w = maxf(18.0f * u, R * 0.135f);
    float shoe_h = groove_h + roundf_l(7.5f * u);
    float bevel = roundf_l(shoe_h * 0.34f);

    float ys[2] = { L->rail_y_top, L->rail_y_bot };
    for (int idx = 0; idx < 2; ++idx) {
        float ry = ys[idx];
        float gy = ry - groove_h * 0.5f;

        /* 1. Recessed machined slot groove */
        fill_symmetric_h_strip(ctx, api, rail_l, gy, rail_w, groove_h, groove_h * 0.5f,
                               md_argb(0, 2, 3, 5), md_argb(242, 4, 6, 9));

        /* 2. Top & bottom 1px brushed metallic slot lips */
        fill_symmetric_h_strip(ctx, api, rail_l, gy - 0.9f, rail_w, 1.1f, 0.0f,
                               rgb8_argb(m->mid, 0.0f), rgb8_argb(m->hi, 0.52f));
        fill_symmetric_h_strip(ctx, api, rail_l, gy + groove_h, rail_w, 1.0f, 0.0f,
                               rgb8_argb(m->shadow, 0.0f), rgb8_argb(m->bright, 0.36f));

        /* 3. Stainless steel linear guide rod inside groove */
        fill_symmetric_h_strip(ctx, api, rail_l + rail_w * 0.05f, ry - rod_h * 0.5f,
                               rail_w * 0.90f, rod_h, rod_h * 0.5f,
                               rgb8_argb(m->mid, 0.0f), rgb8_argb(m->hi, 0.65f));

        /* 4. Local bright reflection near dial carriage */
        float sheen_w = minf(R * 1.28f, rail_w);
        fill_symmetric_h_strip(ctx, api, cx - sheen_w * 0.5f, ry - rod_h * 0.7f,
                               sheen_w, rod_h * 1.4f, rod_h,
                               rgb8_argb(m->hi, 0.0f), rgb8_argb(m->hi, 0.34f));

        /* 5. Sculpted trapezoidal chamfered titanium slide carriages (left & right of bezel) */
        for (int s = 0; s < 2; ++s) {
            int is_right = (s == 1);
            float scx = cx + (is_right ? chord_x : -chord_x);
            float shx = scx - shoe_w * 0.5f;
            float shy = ry - shoe_h * 0.5f;

            /* Carriage body */
            if (has_v21_grad_v(api)) {
                api->fill_grad_v(ctx, shx, shy, shoe_w, shoe_h, bevel * 0.65f,
                                 rgb8_argb(m->bright, 1.0f), rgb8_argb(m->deep, 1.0f));
            } else {
                api->fill_round_rect(ctx, shx, shy, shoe_w, shoe_h, bevel * 0.65f,
                                     rgb8_argb(m->mid, 1.0f));
            }

            /* Dark linear bearing channel through carriage center */
            api->fill_round_rect(ctx, shx + 1.0f, ry - groove_h * 0.34f,
                                 shoe_w - 2.0f, groove_h * 0.68f, 1.5f,
                                 md_argb(185, 4, 6, 10));

            /* Brushed 1px chrome highlight along upper shoulder */
            api->draw_line(ctx, shx + 2.5f * u, shy + 1.2f, shx + shoe_w - 2.5f * u, shy + 1.2f,
                           1.1f, rgb8_argb(m->hi, 0.72f));

            /* Crisp metallic outline */
            stroke_chamfer_rect(ctx, api, shx, shy, shoe_w, shoe_h, bevel * 0.8f,
                                1.0f, rgb8_argb(m->hi, 0.44f));

            /* Recessed micro-rivet on exposed outer shoulder */
            float pin_x = is_right ? (shx + shoe_w * 0.68f) : (shx + shoe_w * 0.32f);
            api->fill_circle(ctx, pin_x, ry, maxf(1.2f, 1.5f * u), rgb8_argb(m->hi, 0.58f));
        }
    }
}

static void draw_static_wing_tracks(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    const LexusLayout *L, const MetalFinish *m) {
    float cx = L->cx;
    float cy = L->cy;
    float R  = L->R;
    float u  = L->u;
    float r_in  = R * 1.095f;
    float r_out = R * 1.192f;

    /* Left SOC wing metallic framing guide arcs */
    api->draw_arc(ctx, cx, cy, R * 1.074f, maxf(1.0f, 1.3f * u),
                  SOC_START_DEG - 1.5f, (SOC_END_DEG - SOC_START_DEG) + 3.0f,
                  rgb8_argb(m->line, 0.34f), 1);
    api->draw_arc(ctx, cx, cy, R * 1.210f, maxf(1.0f, 1.1f * u),
                  SOC_START_DEG - 1.5f, (SOC_END_DEG - SOC_START_DEG) + 3.0f,
                  rgb8_argb(m->mid, 0.24f), 1);

    /* Left SOC 20 inactive dark slots */
    {
        const int seg_cnt = 20;
        float step = (SOC_END_DEG - SOC_START_DEG) / (float)seg_cnt;
        float gap = 0.85f;
        for (int i = 0; i < seg_cnt; ++i) {
            float a0 = SOC_START_DEG + (float)i * step + gap * 0.5f;
            float a1 = SOC_START_DEG + (float)(i + 1) * step - gap * 0.5f;
            float t_pos = ((float)i + 0.5f) / (float)seg_cnt;
            float seg_r_out = r_out - (1.0f - sinf(t_pos * (float)M_PI)) * (R * 0.012f);
            uint32_t slot_col = (i < 4) ? md_argb(92, 95, 24, 30) : md_argb(112, 38, 46, 60);
            fill_annular_wedge(ctx, api, cx, cy, r_in, seg_r_out, a0, a1, 2, slot_col);
        }
    }

    /* Right PWR/REG wing metallic framing guide arcs */
    api->draw_arc(ctx, cx, cy, R * 1.074f, maxf(1.0f, 1.3f * u),
                  PWR_TOP_DEG - 1.5f, (PWR_BOT_DEG - PWR_TOP_DEG) + 3.0f,
                  rgb8_argb(m->line, 0.34f), 1);
    api->draw_arc(ctx, cx, cy, R * 1.210f, maxf(1.0f, 1.1f * u),
                  PWR_TOP_DEG - 1.5f, (PWR_BOT_DEG - PWR_TOP_DEG) + 3.0f,
                  rgb8_argb(m->mid, 0.24f), 1);

    /* Right PWR 14 positive inactive slots + 6 REGEN inactive slots */
    {
        const int pos_cnt = 14;
        float pos_span = (PWR_ZERO_DEG - 1.5f) - PWR_TOP_DEG;
        float pos_step = pos_span / (float)pos_cnt;
        float gap = 0.85f;
        for (int i = 0; i < pos_cnt; ++i) {
            float a1 = (PWR_ZERO_DEG - 1.5f) - (float)i * pos_step - gap * 0.5f;
            float a0 = (PWR_ZERO_DEG - 1.5f) - (float)(i + 1) * pos_step + gap * 0.5f;
            float t_all = clampf(((a0 + a1) * 0.5f - PWR_TOP_DEG) / (PWR_BOT_DEG - PWR_TOP_DEG), 0.0f, 1.0f);
            float seg_r_out = r_out - (1.0f - sinf(t_all * (float)M_PI)) * (R * 0.012f);
            uint32_t slot_col = (i >= pos_cnt - 3) ? md_argb(96, 105, 22, 30) : md_argb(112, 38, 46, 60);
            fill_annular_wedge(ctx, api, cx, cy, r_in, seg_r_out, a0, a1, 2, slot_col);
        }

        const int reg_cnt = 6;
        float reg_span = PWR_BOT_DEG - (PWR_ZERO_DEG + 1.5f);
        float reg_step = reg_span / (float)reg_cnt;
        for (int i = 0; i < reg_cnt; ++i) {
            float a0 = (PWR_ZERO_DEG + 1.5f) + (float)i * reg_step + gap * 0.5f;
            float a1 = (PWR_ZERO_DEG + 1.5f) + (float)(i + 1) * reg_step - gap * 0.5f;
            float t_all = clampf(((a0 + a1) * 0.5f - PWR_TOP_DEG) / (PWR_BOT_DEG - PWR_TOP_DEG), 0.0f, 1.0f);
            float seg_r_out = r_out - (1.0f - sinf(t_all * (float)M_PI)) * (R * 0.012f);
            fill_annular_wedge(ctx, api, cx, cy, r_in, seg_r_out, a0, a1, 2, md_argb(102, 22, 68, 56));
        }

        /* Crisp pure-white zero-point reference tick */
        float zrad = DEG2RAD(PWR_ZERO_DEG);
        api->draw_line(ctx,
                       cx + cosf(zrad) * (r_in - 3.0f * u),
                       cy + sinf(zrad) * (r_in - 3.0f * u),
                       cx + cosf(zrad) * (r_out + 4.0f * u),
                       cy + sinf(zrad) * (r_out + 4.0f * u),
                       maxf(1.5f, 2.0f * u), md_argb(255, 244, 248, 252));
    }

    /* Left & right wing midline brushed metallic dividers (in the 4px static gap at y = cy) */
    float arc_outer_dist = R * 1.255f;
    float wing_r_end = cx - arc_outer_dist;
    float wing_l_beg = cx + arc_outer_dist;
    float div_w = minf(168.0f * u, maxf(80.0f * u, wing_r_end - L->body_x - 8.0f * u));

    api->fill_grad_h(ctx, wing_r_end - div_w, cy - 0.6f, div_w, 1.2f, 0.0f,
                     rgb8_argb(m->mid, 0.0f), rgb8_argb(m->hi, 0.68f));
    api->fill_round_rect(ctx, wing_r_end - 3.0f * u, cy - 1.5f * u, 3.0f * u, 3.0f * u, 0.5f,
                         rgb8_argb(m->hi, 0.85f));

    api->fill_grad_h(ctx, wing_l_beg, cy - 0.6f, div_w, 1.2f, 0.0f,
                     rgb8_argb(m->hi, 0.68f), rgb8_argb(m->mid, 0.0f));
    api->fill_round_rect(ctx, wing_l_beg, cy - 1.5f * u, 3.0f * u, 3.0f * u, 0.5f,
                         rgb8_argb(m->hi, 0.85f));
}

/*
 * Pre-baked 3D CNC-Machined Brushed Titanium Mechanical Bezel Ring (0.903R .. 1.000R)
 * Runs ONCE in on_render_static and is cached in host static_fb for 0.00ms dynamic cost!
 */
static void draw_static_machined_bezel(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                       const LexusLayout *L, const MetalFinish *m) {
    float cx = L->cx;
    float cy = L->cy;
    float R  = L->R;
    float u  = L->u;

    float r_outer    = R;
    float r_knurl_in = R * 0.960f;
    float r_bez_out  = R * 0.963f;
    float r_bez_in   = R * 0.903f;

    /* 1. Cast drop shadow & ambient occlusion beneath bezel */
    api->draw_radial_glow(ctx, cx, cy + 4.0f * u, R * 1.095f, md_argb(218, 0, 0, 0));
    api->fill_circle(ctx, cx, cy + 3.0f * u, R * 1.005f, md_argb(190, 0, 0, 0));
    api->fill_circle(ctx, cx, cy, r_outer, md_argb(255, 6, 8, 12));

    /* 2. Outer machined flange annulus (0.960R..1.000R) with smooth conical lighting */
    {
        const int slices = 180;
        float step = 360.0f / (float)slices;
        float r_mid = (r_knurl_in + r_outer) * 0.5f;
        float thick = (r_outer - r_knurl_in) + 0.8f;
        for (int i = 0; i < slices; ++i) {
            float deg = (float)i * step;
            Rgb8 c = sample_anisotropic_bezel(m, deg + step * 0.5f, 0.72f);
            api->draw_arc(ctx, cx, cy, r_mid, thick, deg - 0.35f, step + 0.70f,
                          rgb8_argb(c, 1.0f), 0);
        }
    }

    /* 3. 156 Ultra-Fine CNC Micro-Milled Knurling Grooves (0.963R..0.997R) */
    {
        const int knurl_cnt = 156;
        float key_rad = DEG2RAD(-135.0f);
        float bnc_rad = DEG2RAD(45.0f);
        float kr0 = R * 0.963f;
        float kr1 = R * 0.997f;
        float lw = maxf(0.70f, (2.0f * (float)M_PI * R / (float)knurl_cnt) * 0.28f);

        for (int i = 0; i < knurl_cnt; ++i) {
            float a_deg = ((float)i / (float)knurl_cnt) * 360.0f;
            float rad = DEG2RAD(a_deg);
            float key_dot = 0.5f + 0.5f * cosf(rad - key_rad);
            float bnc_dot = 0.5f + 0.5f * cosf(rad - bnc_rad);
            float light = clampf(key_dot * 0.76f + bnc_dot * 0.30f, 0.14f, 1.0f);

            float r_hi = DEG2RAD(a_deg - 0.34f);
            api->draw_line(ctx,
                           cx + cosf(r_hi) * kr0, cy + sinf(r_hi) * kr0,
                           cx + cosf(r_hi) * kr1, cy + sinf(r_hi) * kr1,
                           lw, rgb8_argb(m->knurl_hi, 0.08f + light * 0.28f));

            float r_lo = DEG2RAD(a_deg + 0.34f);
            api->draw_line(ctx,
                           cx + cosf(r_lo) * kr0, cy + sinf(r_lo) * kr0,
                           cx + cosf(r_lo) * kr1, cy + sinf(r_lo) * kr1,
                           lw, rgb8_argb(m->knurl_lo, 0.18f + (1.0f - light) * 0.26f));
        }
    }

    /* Crisp outer diamond-cut edge + recessed CNC step seam */
    api->stroke_circle(ctx, cx, cy, r_outer - 0.6f, maxf(0.9f, 1.1f * u), rgb8_argb(m->hi, 0.38f));
    api->stroke_circle(ctx, cx, cy, r_bez_out, maxf(1.2f, 1.5f * u), rgb8_argb(m->deep, 0.88f));

    /* 4. Widened Primary Sloped Conical Brushed Titanium Bezel Face (0.903R..0.963R) */
    /* 3 concentric sloped sub-rings x 180 angular slices for liquid-smooth 3D conical sheen */
    {
        const int slices = 180;
        float step = 360.0f / (float)slices;
        const int bands = 3;
        float total_w = r_bez_out - r_bez_in;
        float band_w = total_w / (float)bands;
        for (int b = 0; b < bands; ++b) {
            float r_mid = r_bez_in + ((float)b + 0.5f) * band_w;
            float rt = ((float)b + 0.5f) / (float)bands;
            for (int i = 0; i < slices; ++i) {
                float deg = (float)i * step;
                Rgb8 c = sample_anisotropic_bezel(m, deg + step * 0.5f, rt);
                api->draw_arc(ctx, cx, cy, r_mid, band_w + 0.8f, deg - 0.35f, step + 0.70f,
                              rgb8_argb(c, 1.0f), 0);
            }
        }
    }

    /* 5. 7 Ultra-Fine CNC Concentric Lathe-Turned Brushed Micro-Grooves */
    {
        static const float kLathe[7] = { 0.910f, 0.918f, 0.926f, 0.934f, 0.942f, 0.950f, 0.957f };
        for (int i = 0; i < 7; ++i) {
            uint32_t col = (i % 2 == 0) ? md_argb(30, 255, 255, 255) : md_argb(52, 8, 12, 18);
            api->stroke_circle(ctx, cx, cy, R * kLathe[i], maxf(0.75f, 0.85f * u), col);
        }
    }

    /* 6. Razor-Sharp Inner & Outer Diamond-Cut Chamfer Catch-Lights */
    api->stroke_circle(ctx, cx, cy, r_bez_in, maxf(1.0f, 1.25f * u), rgb8_argb(m->mid, 0.58f));
    api->draw_arc(ctx, cx, cy, r_bez_in, maxf(1.1f, 1.45f * u), 192.0f, 74.0f,
                  md_argb(158, 246, 250, 255), 1);
    api->draw_arc(ctx, cx, cy, r_bez_in, maxf(0.95f, 1.20f * u), 16.0f, 62.0f,
                  rgb8_argb(m->hi, 0.30f), 1);
    api->draw_arc(ctx, cx, cy, r_bez_out - 0.6f, maxf(0.95f, 1.20f * u), 198.0f, 62.0f,
                  md_argb(112, 246, 250, 255), 1);

    /* 7. Obsidian base inside inner bezel edge */
    api->fill_circle(ctx, cx, cy, r_bez_in - 0.5f, md_argb(255, 4, 5, 8));
}

/* ---------------- Dynamic Zone Renderers ---------------- */

static void draw_turn_arrow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            float cx, float cy, float s, int dir_right, uint32_t col) {
    float d = dir_right ? 1.0f : -1.0f;
    api->fill_triangle(ctx,
                       cx + d * s * 0.95f, cy,
                       cx - d * s * 0.15f, cy - s * 0.72f,
                       cx - d * s * 0.15f, cy + s * 0.72f,
                       col);
    float rx = dir_right ? (cx - s * 0.95f) : (cx + s * 0.10f);
    api->fill_round_rect(ctx, rx, cy - s * 0.30f, s * 0.85f, s * 0.60f, 1.2f, col);
}

static void draw_lamp_beam_icon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float cx, float cy, float r, int is_high, uint32_t col) {
    /* Headlamp D-housing facing right, rays extending left */
    api->fill_circle(ctx, cx + r * 0.15f, cy, r * 0.62f, col);
    api->fill_round_rect(ctx, cx - r * 0.45f, cy - r * 0.65f, r * 0.58f, r * 1.30f, 1.0f,
                         md_argb(255, 9, 12, 18));
    api->draw_line(ctx, cx + r * 0.08f, cy - r * 0.58f, cx + r * 0.08f, cy + r * 0.58f, 1.6f, col);
    float dy_ray = is_high ? 0.0f : (r * 0.28f);
    for (int i = -1; i <= 1; ++i) {
        float y0 = cy + (float)i * r * 0.40f;
        api->draw_line(ctx, cx - r * 0.18f, y0, cx - r * 0.92f, y0 + dy_ray, 1.4f, col);
    }
}

static void draw_zone_top(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const LexusLayout *L, const LexusOptions *opt,
                          const MetalFinish *m, const MiniDashTelemetry *t,
                          int ble_on, int is_fault, int is_cruise, int is_low_soc,
                          int is_charging, int turn_l, int turn_r,
                          float fault_pulse, float low_pulse) {
    float u = L->u;
    float cy = L->top_h * 0.5f;
    float sub_fs = 14.0f * u; /* FontUiMed17 / 13 */
    float clk_fs = 20.0f * u; /* FontUiBold22 */

    /* --- Left: BLE/GPS Vector Icon + Label + Vehicle Name --- */
    float cur_x = L->body_x + roundf_l(2.0f * u);
    float icon_r = 7.0f * u;
    float icx = cur_x + icon_r;
    uint32_t conn_dot_col = ble_on ? md_argb(255, 52, 232, 158) : md_argb(255, 86, 178, 255);
    api->fill_circle(ctx, icx, cy, maxf(2.2f, icon_r * 0.36f), conn_dot_col);
    if (ble_on) {
        api->draw_arc(ctx, icx, cy, icon_r * 0.68f, 1.3f, -46.0f, 92.0f, md_argb(188, 52, 232, 158), 1);
        api->draw_arc(ctx, icx, cy, icon_r * 1.04f, 1.1f, -40.0f, 80.0f, md_argb(102, 52, 232, 158), 1);
    } else {
        api->stroke_circle(ctx, icx, cy, icon_r * 0.80f, 1.1f, md_argb(184, 86, 178, 255));
    }
    cur_x += roundf_l(18.0f * u);

    const char *conn_txt = ble_on ? "BLE" : "GPS";
    uint32_t conn_col = ble_on ? md_argb(255, 220, 230, 242) : md_argb(255, 86, 178, 255);
    api->draw_text(ctx, cur_x, cy, sub_fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, conn_col, conn_txt);
    cur_x += api->measure_text_w(ctx, sub_fs, MD_FONT_BOLD, conn_txt) + roundf_l(8.0f * u);

    char meta[56];
    snprintf(meta, sizeof(meta), "%s · %s", opt->veh_name, ble_on ? "VEH" : "GPS");
    api->draw_text(ctx, cur_x, cy, sub_fs, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   md_argb(255, 126, 139, 158), meta);

    /* Left Turn Arrow */
    if (turn_l) {
        draw_turn_arrow(ctx, api, L->cx - 178.0f * u, cy, 9.5f * u, 0, md_argb(255, 52, 232, 158));
    }

    /* --- Center: Clock HH:MM | MM/DD 周X --- */
    char hhmm[12];
    if (t->flags & MD_FLAG_RTC_VALID) {
        snprintf(hhmm, sizeof(hhmm), "%02u:%02u", (unsigned)(t->clock_hour % 24u), (unsigned)(t->clock_min % 60u));
    } else {
        snprintf(hhmm, sizeof(hhmm), "--:--");
    }

    char date_str[28];
    date_str[0] = '\0';
    if (t->date_month >= 1u && t->date_month <= 12u && t->date_day >= 1u && t->date_day <= 31u) {
        snprintf(date_str, sizeof(date_str), "%02u/%02u 周%s",
                 (unsigned)t->date_month, (unsigned)t->date_day, weekday_zh(t->weekday));
    }

    float clk_w = api->measure_text_w(ctx, clk_fs, MD_FONT_HEAVY, hhmm);
    float date_w = date_str[0] ? api->measure_text_w(ctx, sub_fs, MD_FONT_BOLD, date_str) : 0.0f;
    float sep_w = date_str[0] ? roundf_l(14.0f * u) : 0.0f;
    float tot_w = clk_w + sep_w + date_w;
    float c_start = L->cx - tot_w * 0.5f;

    api->draw_text(ctx, c_start, cy, clk_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                   md_argb(255, 246, 249, 253), hhmm);
    if (date_str[0]) {
        float div_x = c_start + clk_w + sep_w * 0.5f;
        api->draw_line(ctx, div_x, cy - 6.0f * u, div_x, cy + 6.0f * u, 1.0f, rgb8_argb(m->line, 0.42f));
        api->draw_text(ctx, c_start + clk_w + sep_w, cy + 0.5f, sub_fs, MD_FONT_BOLD,
                       MD_ALIGN_LEFT, 1, md_argb(255, 142, 155, 174), date_str);
    }

    /* Right Turn Arrow */
    if (turn_r) {
        draw_turn_arrow(ctx, api, L->cx + 178.0f * u, cy, 9.5f * u, 1, md_argb(255, 52, 232, 158));
    }

    /* --- Right: Battery Icon + % --- */
    int use_phone = (t->flags & MD_FLAG_PHONE_VALID) != 0u;
    int has_bat = use_phone ? 1 : ((t->flags & MD_FLAG_SOC_VALID) != 0u);
    int bat_pct = use_phone ? (int)t->phone_batt_pct : (int)t->soc_pct;
    if (bat_pct < 0) bat_pct = 0;
    if (bat_pct > 100) bat_pct = 100;
    int bat_chg = use_phone ? ((t->flags & MD_FLAG_PHONE_CHG) != 0u) : is_charging;
    int bat_low = has_bat && (bat_pct <= 20);

    char bat_txt[12];
    if (has_bat) snprintf(bat_txt, sizeof(bat_txt), "%d%%", bat_pct);
    else         snprintf(bat_txt, sizeof(bat_txt), "--%%");

    uint32_t bat_txt_col = bat_low ? md_argb(255, 255, 59, 48) : md_argb(255, 203, 213, 228);
    float rx_edge = L->body_r - 2.0f * u;
    api->draw_text(ctx, rx_edge, cy, sub_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, bat_txt_col, bat_txt);
    float bat_tw = api->measure_text_w(ctx, sub_fs, MD_FONT_BOLD, bat_txt);

    float bw = roundf_l(22.0f * u);
    float bh = roundf_l(11.5f * u);
    float bx = rx_edge - bat_tw - roundf_l(9.0f * u) - bw;
    float by = cy - bh * 0.5f;
    float body_w = bw - 3.0f * u;
    uint32_t stroke_col = bat_low ? md_argb(255, 255, 59, 48) : md_argb(184, 203, 213, 228);
    api->stroke_round_rect(ctx, bx, by, body_w, bh, 2.2f * u, 1.2f, stroke_col);
    api->fill_round_rect(ctx, bx + body_w + 0.8f, cy - bh * 0.24f, 2.4f * u, bh * 0.48f, 1.0f, stroke_col);
    if (has_bat && bat_pct > 0) {
        float pad = 2.0f;
        float fw = maxf(1.5f, (body_w - pad * 2.0f) * ((float)bat_pct / 100.0f));
        uint32_t fcol = bat_low ? md_argb(255, 255, 59, 48)
                                : (bat_chg ? md_argb(255, 40, 224, 160) : md_argb(255, 220, 230, 242));
        api->fill_round_rect(ctx, bx + pad, by + pad, fw, maxf(1.0f, bh - pad * 2.0f), 1.0f, fcol);
    }

    /* --- Right Telltale Icons & Alert Pills (flowing right-to-left, capped before center) --- */
    float cursor_r = bx - roundf_l(10.0f * u);
    float min_r_limit = L->cx + 196.0f * u;

    /* Beam vector icons (high / low) */
    if ((t->flags & MD_FLAG_HIGH_BEAM) && cursor_r - 20.0f * u >= min_r_limit) {
        draw_lamp_beam_icon(ctx, api, cursor_r - 9.0f * u, cy, 8.5f * u, 1, md_argb(255, 50, 164, 255));
        cursor_r -= 24.0f * u;
    } else if ((t->flags & MD_FLAG_LOW_BEAM) && cursor_r - 20.0f * u >= min_r_limit) {
        draw_lamp_beam_icon(ctx, api, cursor_r - 9.0f * u, cy, 8.5f * u, 0, md_argb(255, 52, 232, 158));
        cursor_r -= 24.0f * u;
    }

    /* Compact alert pills (up to 2 side-by-side) */
    struct { const char *lbl; Rgb8 col; float alpha; } pills[4];
    int n_pills = 0;
    if (is_fault) {
        pills[n_pills].lbl = "故障告警"; pills[n_pills].col = kLowSocRgb; pills[n_pills].alpha = fault_pulse; ++n_pills;
    }
    if ((t->flags & MD_FLAG_ABS_FAULT) && n_pills < 3) {
        pills[n_pills].lbl = "ABS"; pills[n_pills].col = kLowSocRgb; pills[n_pills].alpha = fault_pulse; ++n_pills;
    }
    if ((t->flags & MD_FLAG_SIDE_STAND) && n_pills < 3) {
        pills[n_pills].lbl = "边撑"; pills[n_pills].col = (Rgb8){255, 184, 0}; pills[n_pills].alpha = 1.0f; ++n_pills;
    }
    if (is_charging && n_pills < 3) {
        pills[n_pills].lbl = "充电中"; pills[n_pills].col = kRegenRgb; pills[n_pills].alpha = 1.0f; ++n_pills;
    }
    if (is_cruise && n_pills < 3) {
        pills[n_pills].lbl = "定速巡航"; pills[n_pills].col = (Rgb8){52, 232, 158}; pills[n_pills].alpha = 1.0f; ++n_pills;
    }
    if (is_low_soc && n_pills < 2) {
        pills[n_pills].lbl = "低电量"; pills[n_pills].col = kLowSocRgb; pills[n_pills].alpha = low_pulse; ++n_pills;
    }

    float p_fs = 12.0f * u; /* FontUiMed13 */
    float ph = roundf_l(22.0f * u);
    int drawn = 0;
    for (int i = 0; i < n_pills && drawn < 2; ++i) {
        float pw = roundf_l(api->measure_text_w(ctx, p_fs, MD_FONT_BOLD, pills[i].lbl) + 14.0f * u);
        float px = cursor_r - pw;
        if (px < min_r_limit) break;
        api->fill_round_rect(ctx, px, cy - ph * 0.5f, pw, ph, ph * 0.5f,
                             md_argb((uint8_t)roundf_l(228.0f * pills[i].alpha), 18, 22, 30));
        api->stroke_round_rect(ctx, px, cy - ph * 0.5f, pw, ph, ph * 0.5f, 1.15f,
                               rgb8_argb(pills[i].col, pills[i].alpha));
        api->draw_text(ctx, px + pw * 0.5f, cy, p_fs, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                       rgb8_argb(pills[i].col, pills[i].alpha), pills[i].lbl);
        cursor_r = px - 7.0f * u;
        ++drawn;
    }
}

static void draw_zone_left_soc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                               const LexusLayout *L, const MiniDashTelemetry *t,
                               float smooth_soc, int has_soc, int has_range,
                               int is_low_soc, int is_charging, float low_pulse,
                               Rgb8 wing_rgb) {
    float u = L->u;
    float right_x = L->cx - L->R * 1.255f;
    float top_y = L->cy - L->R * 0.65f + roundf_l(L->R * 0.13f); /* ~178 */

    api->draw_text(ctx, right_x, top_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_RIGHT, 0,
                   md_argb(255, 142, 155, 174), "预计续航");

    char rng_buf[16];
    if (has_range) snprintf(rng_buf, sizeof(rng_buf), "%d", (int)roundf_l(maxf(0.0f, t->range_km)));
    else           snprintf(rng_buf, sizeof(rng_buf), "--");

    float hero_y = top_y + roundf_l(46.0f * u);
    float unit_fs = 15.0f * u;
    float km_w = api->measure_text_w(ctx, unit_fs, MD_FONT_BOLD, " km");
    uint32_t rng_col = is_low_soc ? rgb8_argb(kLowSocRgb, low_pulse)
                                  : (has_range ? md_argb(255, 246, 249, 253) : md_argb(255, 100, 112, 130));

    api->draw_text(ctx, right_x, hero_y + 9.0f * u, unit_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 142, 155, 174), " km");
    api->draw_text(ctx, right_x - km_w - 4.0f * u, hero_y, 42.0f * u, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1,
                   rng_col, rng_buf);

    /* SOC % · Voltage row */
    float soc_y = hero_y + roundf_l(38.0f * u);
    int has_volt = (t->batt_voltage_v > 1.0f);
    char soc_buf[12], volt_buf[24];
    if (has_soc) snprintf(soc_buf, sizeof(soc_buf), "%d%%", (int)roundf_l(clampf(smooth_soc, 0.0f, 100.0f)));
    else         snprintf(soc_buf, sizeof(soc_buf), "--%%");
    if (has_volt) snprintf(volt_buf, sizeof(volt_buf), " · %.1fV", t->batt_voltage_v);
    else          snprintf(volt_buf, sizeof(volt_buf), " · --V");

    float sub_fs = 15.0f * u;
    float soc_fs = 19.0f * u;
    float vw = api->measure_text_w(ctx, sub_fs, MD_FONT_BOLD, volt_buf);
    uint32_t soc_col = is_low_soc ? rgb8_argb(kLowSocRgb, low_pulse)
                                  : (is_charging ? md_argb(255, 40, 224, 160)
                                                 : (has_soc ? rgb8_argb(wing_rgb, 1.0f) : md_argb(255, 100, 112, 130)));

    api->draw_text(ctx, right_x, soc_y, sub_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   has_volt ? md_argb(255, 166, 178, 196) : md_argb(255, 93, 104, 121), volt_buf);
    api->draw_text(ctx, right_x - vw, soc_y, soc_fs, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1,
                   soc_col, soc_buf);
}

static void draw_zone_left_trip(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                const LexusLayout *L, const MiniDashTelemetry *t) {
    float u = L->u;
    float right_x = L->cx - L->R * 1.255f;
    float bot_y = L->cy + roundf_l(18.0f * u);

    api->draw_text(ctx, right_x, bot_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_RIGHT, 0,
                   md_argb(255, 142, 155, 174), "本次里程");

    char dist_buf[20];
    snprintf(dist_buf, sizeof(dist_buf), "%.1f", maxf(0.0f, t->trip_km));
    float trip_y = bot_y + roundf_l(40.0f * u);
    float unit_fs = 14.0f * u;
    float km_w = api->measure_text_w(ctx, unit_fs, MD_FONT_BOLD, " km");

    api->draw_text(ctx, right_x, trip_y + 5.0f * u, unit_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 142, 155, 174), " km");
    api->draw_text(ctx, right_x - km_w - 3.0f * u, trip_y, 28.0f * u, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 237, 242, 248), dist_buf);

    char dur_v[24], dur_line[40];
    format_duration_zh(dur_v, sizeof(dur_v), t->trip_duration_sec);
    snprintf(dur_line, sizeof(dur_line), "时长 %s", dur_v);
    api->draw_text(ctx, right_x, trip_y + roundf_l(34.0f * u), 14.0f * u, MD_FONT_BOLD,
                   MD_ALIGN_RIGHT, 1, md_argb(255, 142, 155, 174), dur_line);
}

static void draw_zone_soc_arc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              const LexusLayout *L, const MetalFinish *m,
                              float smooth_soc, int has_soc, int is_low_soc, int is_charging,
                              float low_pulse, float chg_pulse, Rgb8 wing_rgb) {
    float cx = L->cx;
    float cy = L->cy;
    float R  = L->R;
    float u  = L->u;
    float r_in  = R * 1.095f;
    float r_out = R * 1.192f;
    const int seg_cnt = 20;
    float step = (SOC_END_DEG - SOC_START_DEG) / (float)seg_cnt;
    float gap = 0.85f;

    float active = has_soc ? (clampf(smooth_soc, 0.0f, 100.0f) / 100.0f) * (float)seg_cnt : 0.0f;
    Rgb8 seg_rgb = is_low_soc ? kLowSocRgb : (is_charging ? kRegenRgb : wing_rgb);
    float a_scale = is_low_soc ? low_pulse : (is_charging ? chg_pulse : 1.0f);

    for (int i = 0; i < seg_cnt; ++i) {
        float fill = has_soc ? clampf(active - (float)i, 0.0f, 1.0f) : 0.0f;
        if (fill <= 0.05f) continue;

        float a0 = SOC_START_DEG + (float)i * step + gap * 0.5f;
        float a1 = SOC_START_DEG + (float)(i + 1) * step - gap * 0.5f;
        float t_pos = ((float)i + 0.5f) / (float)seg_cnt;
        float seg_r_out = r_out - (1.0f - sinf(t_pos * (float)M_PI)) * (R * 0.012f);

        uint32_t col = rgb8_argb(seg_rgb, (0.72f + 0.28f * fill) * a_scale);
        fill_annular_wedge(ctx, api, cx, cy, r_in, seg_r_out, a0, a1, 2, col);

        /* Inner optical prism highlight along inner edge */
        fill_annular_wedge(ctx, api, cx, cy, r_in + 0.8f, r_in + (seg_r_out - r_in) * 0.26f,
                           a0 + 0.15f, a1 - 0.15f, 2,
                           md_argb((uint8_t)roundf_l(76.0f * fill * a_scale), 255, 255, 255));
    }

    /* Slim crimson low-reserve rail indicator alongside bottom 20% (E) segments */
    api->draw_arc(ctx, cx, cy, R * 1.074f, maxf(2.0f, 2.6f * u),
                  SOC_START_DEG, step * 4.0f - 0.8f,
                  rgb8_argb(kLowSocRgb, is_low_soc ? (0.95f * low_pulse) : 0.78f), 1);

    /* F (top) & E (bottom) micro-inscriptions */
    float lbl_r = R * 1.152f;
    float lbl_fs = 12.0f * u;
    float f_rad = DEG2RAD(SOC_END_DEG + 5.5f);
    float e_rad = DEG2RAD(SOC_START_DEG - 5.5f);
    api->draw_text(ctx, cx + cosf(f_rad) * lbl_r, cy + sinf(f_rad) * lbl_r,
                   lbl_fs, MD_FONT_BOLD, MD_ALIGN_CENTER, 1, rgb8_argb(m->hi, 0.88f), "F");
    api->draw_text(ctx, cx + cosf(e_rad) * lbl_r, cy + sinf(e_rad) * lbl_r,
                   lbl_fs, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   rgb8_argb(kLowSocRgb, is_low_soc ? low_pulse : 0.88f), "E");
}

static void draw_zone_pwr_arc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              const LexusLayout *L, const MetalFinish *m,
                              float smooth_power, int has_power, int is_regen,
                              int is_sport, Rgb8 wing_rgb) {
    float cx = L->cx;
    float cy = L->cy;
    float R  = L->R;
    float u  = L->u;
    float r_in  = R * 1.095f;
    float r_out = R * 1.192f;
    float gap = 0.85f;

    /* 14 Positive Power segments sweeping upward from zeroDeg -> topDeg */
    const int pos_cnt = 14;
    float pos_span = (PWR_ZERO_DEG - 1.5f) - PWR_TOP_DEG;
    float pos_step = pos_span / (float)pos_cnt;
    float pos_active = (has_power && smooth_power > 15.0f)
        ? clampf(smooth_power / 6000.0f, 0.0f, 1.0f) * (float)pos_cnt
        : 0.0f;

    for (int i = 0; i < pos_cnt; ++i) {
        float fill = clampf(pos_active - (float)i, 0.0f, 1.0f);
        if (fill <= 0.05f) continue;

        float a1 = (PWR_ZERO_DEG - 1.5f) - (float)i * pos_step - gap * 0.5f;
        float a0 = (PWR_ZERO_DEG - 1.5f) - (float)(i + 1) * pos_step + gap * 0.5f;
        float t_all = clampf(((a0 + a1) * 0.5f - PWR_TOP_DEG) / (PWR_BOT_DEG - PWR_TOP_DEG), 0.0f, 1.0f);
        float seg_r_out = r_out - (1.0f - sinf(t_all * (float)M_PI)) * (R * 0.012f);

        Rgb8 seg_rgb;
        if (i >= pos_cnt - 3) {
            seg_rgb = kRedlineRgb;
        } else if (i >= pos_cnt - 6) {
            float k = (float)(i - (pos_cnt - 7)) / 4.0f;
            seg_rgb = mix_rgb8(wing_rgb, is_sport ? kRedlineRgb : kOrangeWarnRgb, k);
        } else {
            seg_rgb = wing_rgb;
        }

        fill_annular_wedge(ctx, api, cx, cy, r_in, seg_r_out, a0, a1, 2,
                           rgb8_argb(seg_rgb, 0.72f + 0.28f * fill));
        fill_annular_wedge(ctx, api, cx, cy, r_in + 0.8f, r_in + (seg_r_out - r_in) * 0.26f,
                           a0 + 0.15f, a1 - 0.15f, 2,
                           md_argb((uint8_t)roundf_l(72.0f * fill), 255, 255, 255));
    }

    /* 6 Negative REGEN segments sweeping downward from zeroDeg -> botDeg */
    const int reg_cnt = 6;
    float reg_span = PWR_BOT_DEG - (PWR_ZERO_DEG + 1.5f);
    float reg_step = reg_span / (float)reg_cnt;
    float reg_active = is_regen
        ? clampf(fabsf(smooth_power) / 1800.0f, 0.0f, 1.0f) * (float)reg_cnt
        : 0.0f;

    for (int i = 0; i < reg_cnt; ++i) {
        float fill = clampf(reg_active - (float)i, 0.0f, 1.0f);
        if (fill <= 0.05f) continue;

        float a0 = (PWR_ZERO_DEG + 1.5f) + (float)i * reg_step + gap * 0.5f;
        float a1 = (PWR_ZERO_DEG + 1.5f) + (float)(i + 1) * reg_step - gap * 0.5f;
        float t_all = clampf(((a0 + a1) * 0.5f - PWR_TOP_DEG) / (PWR_BOT_DEG - PWR_TOP_DEG), 0.0f, 1.0f);
        float seg_r_out = r_out - (1.0f - sinf(t_all * (float)M_PI)) * (R * 0.012f);

        fill_annular_wedge(ctx, api, cx, cy, r_in, seg_r_out, a0, a1, 2,
                           rgb8_argb(kRegenRgb, 0.74f + 0.26f * fill));
    }

    /* PWR (top) & REG (bottom) micro-inscriptions positioned cleanly inside z_pwr_arc */
    float lbl_fs = 12.0f * u;
    float lbl_x = (float)L->z_pwr_arc.x + (float)L->z_pwr_arc.w * 0.44f;
    float p_rad = DEG2RAD(PWR_TOP_DEG - 5.5f);
    float r_rad = DEG2RAD(PWR_BOT_DEG + 5.5f);
    float lbl_r = R * 1.152f;
    api->draw_text(ctx, lbl_x, cy + sinf(p_rad) * lbl_r, lbl_fs, MD_FONT_BOLD,
                   MD_ALIGN_CENTER, 1, rgb8_argb(m->hi, 0.88f), "PWR");
    api->draw_text(ctx, lbl_x, cy + sinf(r_rad) * lbl_r, lbl_fs, MD_FONT_BOLD,
                   MD_ALIGN_CENTER, 1,
                   is_regen ? md_argb(255, 40, 224, 160) : md_argb(184, 40, 224, 160), "REG");
}

static void draw_zone_right_pwr(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                const LexusLayout *L, const MiniDashTelemetry *t,
                                float smooth_power, int has_power, int power_use_kw,
                                int is_regen, int is_charging, int ble_on) {
    float u = L->u;
    float left_x = L->cx + L->R * 1.255f;
    float top_y = L->cy - L->R * 0.65f + roundf_l(L->R * 0.13f);

    api->draw_text(ctx, left_x, top_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_LEFT, 0,
                   md_argb(255, 142, 155, 174), "实时功率");

    /* Optional REGEN / CHG micro pill next to label */
    if (is_regen || is_charging) {
        const char *tag = is_regen ? "REGEN" : "CHG";
        float lw = api->measure_text_w(ctx, 13.5f * u, MD_FONT_REGULAR, "实时功率");
        float tag_fs = 11.5f * u;
        float tw = api->measure_text_w(ctx, tag_fs, MD_FONT_BOLD, tag) + 10.0f * u;
        float th = 16.0f * u;
        float tx = left_x + lw + 7.0f * u;
        if (tx + tw <= L->body_r) {
            api->fill_round_rect(ctx, tx, top_y - 1.0f * u, tw, th, 3.0f * u, md_argb(42, 40, 224, 160));
            api->stroke_round_rect(ctx, tx, top_y - 1.0f * u, tw, th, 3.0f * u, 1.0f, md_argb(168, 40, 224, 160));
            api->draw_text(ctx, tx + tw * 0.5f, top_y - 1.0f * u + th * 0.5f, tag_fs, MD_FONT_BOLD,
                           MD_ALIGN_CENTER, 1, md_argb(255, 40, 224, 160), tag);
        }
    }

    char num_buf[20];
    const char *unit_str = power_use_kw ? " kW" : " W";
    if (!has_power) {
        snprintf(num_buf, sizeof(num_buf), "--");
        unit_str = " W";
    } else if (power_use_kw) {
        snprintf(num_buf, sizeof(num_buf), "%.1f", smooth_power / 1000.0f);
    } else {
        int pw_i = (int)roundf_l(smooth_power);
        snprintf(num_buf, sizeof(num_buf), "%d", pw_i);
    }

    uint32_t pwr_col = md_argb(255, 100, 112, 130);
    if (has_power) {
        if (is_regen)                 pwr_col = md_argb(255, 40, 224, 160);
        else if (smooth_power >= 3600.0f) pwr_col = md_argb(255, 255, 77, 88);
        else                          pwr_col = md_argb(255, 246, 249, 253);
    }

    float hero_y = top_y + roundf_l(46.0f * u);
    float num_w = api->measure_text_w(ctx, 42.0f * u, MD_FONT_HEAVY, num_buf);
    api->draw_text(ctx, left_x, hero_y, 42.0f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, pwr_col, num_buf);
    api->draw_text(ctx, left_x + num_w + 4.0f * u, hero_y + 9.0f * u, 15.0f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   is_regen ? md_argb(218, 40, 224, 160) : md_argb(255, 142, 155, 174), unit_str);

    /* Peak row (envelope guarantees peak never trails live power) */
    char peak_line[40];
    int has_peak = 0;
    if (ble_on) {
        if (is_regen) {
            int p_neg = (int)roundf_l(minf((float)t->power_w, smooth_power));
            if (p_neg < -15) {
                has_peak = 1;
                snprintf(peak_line, sizeof(peak_line), "峰值回充 %d W", p_neg);
            }
        } else {
            int p_pos = t->peak_power_w;
            int live_p = has_power ? (int)roundf_l(maxf((float)t->power_w, smooth_power)) : 0;
            if (live_p > p_pos) p_pos = live_p;
            if (p_pos > 0) {
                has_peak = 1;
                if (p_pos >= 10000) snprintf(peak_line, sizeof(peak_line), "峰值 %.1f kW", (float)p_pos / 1000.0f);
                else                snprintf(peak_line, sizeof(peak_line), "峰值 %d W", p_pos);
            }
        }
    }
    if (!has_peak) {
        snprintf(peak_line, sizeof(peak_line), "%s-- W", is_regen ? "峰值回充 " : "峰值 ");
    }

    api->draw_text(ctx, left_x, hero_y + roundf_l(38.0f * u), 14.5f * u, MD_FONT_BOLD,
                   MD_ALIGN_LEFT, 1,
                   has_peak ? md_argb(255, 154, 167, 186) : md_argb(255, 93, 104, 121),
                   peak_line);
}

static void draw_tire_row(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          float x, float y, const char *lbl,
                          int valid, float bar, int temp_c, int warn, float u) {
    uint32_t lbl_col = warn ? md_argb(255, 255, 69, 58) : md_argb(255, 142, 155, 174);
    api->draw_text(ctx, x, y, 14.0f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, lbl_col, lbl);

    char bar_buf[12];
    if (valid) snprintf(bar_buf, sizeof(bar_buf), "%.1f", bar);
    else       snprintf(bar_buf, sizeof(bar_buf), "--");

    float val_x = x + roundf_l(22.0f * u);
    uint32_t val_col = warn ? md_argb(255, 255, 59, 48)
                            : (valid ? md_argb(255, 242, 246, 251) : md_argb(255, 100, 112, 130));
    api->draw_text(ctx, val_x, y, 20.0f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, val_col, bar_buf);
    float val_w = api->measure_text_w(ctx, 20.0f * u, MD_FONT_HEAVY, bar_buf);

    char suf[24];
    if (valid && temp_c > -60) snprintf(suf, sizeof(suf), " Bar · %d°C", temp_c);
    else                       snprintf(suf, sizeof(suf), " Bar");

    api->draw_text(ctx, val_x + val_w, y + 1.5f * u, 12.0f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   warn ? md_argb(218, 255, 69, 58) : md_argb(255, 138, 150, 168), suf);
}

static void draw_zone_right_tpms(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 const LexusLayout *L, const MetalFinish *m,
                                 const MiniDashTelemetry *t, Rgb8 wing_rgb) {
    float u = L->u;
    float left_x = L->cx + L->R * 1.255f;
    float bot_y = L->cy + roundf_l(18.0f * u);

    if (t->flags & MD_FLAG_SHOW_TIRE) {
        int f_ok = (t->flags & MD_FLAG_TPMS_F_VALID) != 0u;
        int r_ok = (t->flags & MD_FLAG_TPMS_R_VALID) != 0u;
        int f_warn = f_ok && (t->front_bar < 1.8f || t->front_bar > 3.2f);
        int r_warn = r_ok && (t->rear_bar  < 1.8f || t->rear_bar  > 3.2f);
        int any_warn = f_warn || r_warn;

        api->draw_text(ctx, left_x, bot_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_LEFT, 0,
                       any_warn ? md_argb(255, 255, 59, 48) : md_argb(255, 142, 155, 174),
                       any_warn ? "胎压异常" : "双轮胎压");

        /* Vertical dual-tire motorcycle axle micro-diagram */
        float diag_top = bot_y + roundf_l(26.0f * u);
        float diag_h = roundf_l(80.0f * u);
        float dcx = left_x + roundf_l(10.0f * u);
        float ww = maxf(6.0f, roundf_l(8.5f * u));
        float wh = maxf(14.0f, roundf_l(diag_h * 0.34f));
        float ty0 = diag_top + 2.0f;
        float ty1 = diag_top + diag_h - wh - 2.0f;

        api->draw_line(ctx, dcx, ty0 + wh, dcx, ty1, maxf(1.2f, 1.6f * u), rgb8_argb(m->line, 0.45f));
        api->draw_line(ctx, dcx - ww * 0.95f, ty0 + wh * 0.55f,
                       dcx + ww * 0.95f, ty0 + wh * 0.55f, 1.2f, rgb8_argb(m->line, 0.38f));

        uint32_t f_col = f_warn ? md_argb(255, 255, 59, 48) : (f_ok ? rgb8_argb(wing_rgb, 1.0f) : md_argb(255, 76, 86, 103));
        uint32_t r_col = r_warn ? md_argb(255, 255, 59, 48) : (r_ok ? rgb8_argb(wing_rgb, 1.0f) : md_argb(255, 76, 86, 103));

        api->fill_round_rect(ctx, dcx - ww * 0.5f, ty0, ww, wh, ww * 0.45f,
                             f_warn ? md_argb(72, 255, 59, 48) : md_argb(32, 220, 232, 248));
        api->stroke_round_rect(ctx, dcx - ww * 0.5f, ty0, ww, wh, ww * 0.45f, 1.3f, f_col);

        api->fill_round_rect(ctx, dcx - ww * 0.5f, ty1, ww, wh, ww * 0.45f,
                             r_warn ? md_argb(72, 255, 59, 48) : md_argb(32, 220, 232, 248));
        api->stroke_round_rect(ctx, dcx - ww * 0.5f, ty1, ww, wh, ww * 0.45f, 1.3f, r_col);

        float text_x = left_x + roundf_l(26.0f * u);
        draw_tire_row(ctx, api, text_x, ty0 + wh * 0.5f, "前", f_ok, t->front_bar, t->front_temp_c, f_warn, u);
        draw_tire_row(ctx, api, text_x, ty1 + wh * 0.5f, "后", r_ok, t->rear_bar,  t->rear_temp_c,  r_warn, u);
    } else {
        api->draw_text(ctx, left_x, bot_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_LEFT, 0,
                       md_argb(255, 142, 155, 174), "骑行统计");
        char b1[32], b2[32];
        snprintf(b1, sizeof(b1), "极速 %d km/h", (int)roundf_l(maxf(0.0f, t->max_speed_kmh)));
        snprintf(b2, sizeof(b2), "均速 %.1f km/h", maxf(0.0f, t->avg_speed_kmh));
        api->draw_text(ctx, left_x, bot_y + roundf_l(38.0f * u), 17.5f * u, MD_FONT_BOLD,
                       MD_ALIGN_LEFT, 1, md_argb(255, 237, 242, 248), b1);
        api->draw_text(ctx, left_x, bot_y + roundf_l(68.0f * u), 15.5f * u, MD_FONT_BOLD,
                       MD_ALIGN_LEFT, 1, md_argb(255, 154, 167, 186), b2);
    }
}

/*
 * Central Horological Mechanical Dial Interior (strictly within r <= 0.905R inside z_dial)
 */
static void draw_zone_dial(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           const LexusLayout *L, const LexusOptions *opt,
                           const MetalFinish *m, const ModePalette *mp,
                           const MiniDashTelemetry *t,
                           float smooth_speed, float needle_frac, float peak_frac,
                           float red_blend, int is_fault, int is_cruise,
                           float fault_pulse, Rgb8 live_ring, Rgb8 live_halo,
                           Rgb8 live_needle, Rgb8 wing_rgb, Rgb8 cavity_rgb) {
    float cx = L->cx;
    float cy = L->cy;
    float R  = L->R;
    float u  = L->u;
    int is_sport = (mp->id == LEXUS_MODE_SPORT);

    /* 1. Deep Anti-Glare Obsidian Dial Cavity (r = 0.885R) */
    float cavity_r = R * 0.885f;
    api->fill_circle(ctx, cx, cy, cavity_r, md_argb(255, 4, 5, 8));
    api->draw_radial_glow(ctx, cx, cy, cavity_r * 0.80f, rgb8_argb(cavity_rgb, 0.82f));

    /* Outer perimeter wall mode halo strictly confined to 0.76R..0.885R beneath bezel */
    if (is_sport || red_blend > 0.04f || mp->id == LEXUS_MODE_ECO) {
        float max_a = (is_sport ? 0.16f : (mp->id == LEXUS_MODE_ECO ? 0.12f : 0.02f))
                    + 0.30f * red_blend;
        for (int i = 0; i < 4; ++i) {
            float ft = ((float)i + 0.5f) / 4.0f;
            float rr = R * (0.768f + ft * 0.112f);
            float aa = max_a * ft * ft * 1.45f;
            api->stroke_circle(ctx, cx, cy, rr, R * 0.042f, rgb8_argb(live_halo, aa));
        }
    }

    /* Recessed shadow cast by elevated bezel onto cavity wall */
    api->stroke_circle(ctx, cx, cy, R * 0.870f, maxf(4.0f, R * 0.030f), md_argb(188, 0, 0, 0));

    /* Horological concentric micro-track hairlines */
    api->stroke_circle(ctx, cx, cy, R * 0.858f, 1.0f, md_argb(20, 255, 255, 255));
    api->stroke_circle(ctx, cx, cy, R * 0.782f, 0.9f, md_argb(14, 255, 255, 255));
    api->stroke_circle(ctx, cx, cy, R * 0.535f, 0.9f, md_argb(15, 255, 255, 255));

    /* Compute scale spec (Speed km/h vs Power kW) */
    int major_cnt = 10;
    int step_val = 10;
    const float redline_frac = 0.80f;
    if (opt->metric_power) {
        int pk_kw = (t->peak_power_w > 6000) ? ((t->peak_power_w > 8000) ? 10 : 8) : 6;
        major_cnt = pk_kw;
        step_val = 1;
    } else {
        float sc_max = (t->scale_max_kmh >= 40.0f) ? t->scale_max_kmh : 100.0f;
        if (sc_max > 220.0f)      step_val = 30;
        else if (sc_max > 130.0f) step_val = 20;
        else                      step_val = 10;
        major_cnt = (int)roundf_l(maxf(4.0f, ceilf(sc_max / (float)step_val)));
        if (major_cnt > 12) major_cnt = 12;
    }

    float clamped_frac = clampf(needle_frac, 0.0f, 1.02f);
    float needle_deg = IS_START_DEG + IS_SWEEP_DEG * clamped_frac;
    float red_start_deg = IS_START_DEG + IS_SWEEP_DEG * redline_frac;
    Rgb8 active_needle = mix_rgb8(live_needle, kRedlineRgb, red_blend * 0.65f);

    /* 2. Silky Zero-Overdraw Optical Comet Wake + Inner Optical Guide Beam (drawn UNDER numerals!) */
    if (clamped_frac > 0.008f) {
        float trail_start = maxf(IS_START_DEG, needle_deg - 42.0f);
        float trail_span = needle_deg - trail_start;
        if (trail_span > 0.6f) {
            const int w_steps = 10;
            Rgb8 trail_rgb = mix_rgb8(live_needle, kRedlineRgb, red_blend * 0.72f);
            float peak_a = is_sport ? 0.28f : 0.21f;
            float step_deg = trail_span / (float)w_steps;
            for (int i = 0; i < w_steps; ++i) {
                float a0 = trail_start + (float)i * step_deg;
                float a1 = trail_start + (float)(i + 1) * step_deg;
                float ft = ((float)i + 0.5f) / (float)w_steps;
                float la = peak_a * ft * ft;
                fill_annular_wedge(ctx, api, cx, cy, R * 0.535f, R * 0.852f, a0, a1,
                                   1, rgb8_argb(trail_rgb, la));
            }
            /* Luminous outer arc trailing behind needle tip */
            const int arc_steps = 4;
            float arc_span = trail_span * 0.72f;
            float arc_step = arc_span / (float)arc_steps;
            for (int i = 0; i < arc_steps; ++i) {
                float a0 = (needle_deg - arc_span) + (float)i * arc_step;
                float ft = ((float)i + 0.5f) / (float)arc_steps;
                api->draw_arc(ctx, cx, cy, R * 0.854f, maxf(1.8f, 2.6f * u),
                              a0, arc_step + 0.3f,
                              rgb8_argb(trail_rgb, 0.55f * ft * ft), 0);
            }
        }
    }

    /* Subtle inner optical guide beam & carrier lug along needle angle */
    {
        float nrad = DEG2RAD(needle_deg);
        float cs = cosf(nrad), sn = sinf(nrad);
        float px = -sn, py = cs;
        /* Carrier lug at 0.489R */
        float lx0 = R * 0.489f, lx1 = R * 0.513f, lh = maxf(3.0f, R * 0.018f);
        fill_quad(ctx, api,
                  cx + cs * lx0 + px * lh, cy + sn * lx0 + py * lh,
                  cx + cs * lx1 + px * lh, cy + sn * lx1 + py * lh,
                  cx + cs * lx1 - px * lh, cy + sn * lx1 - py * lh,
                  cx + cs * lx0 - px * lh, cy + sn * lx0 - py * lh,
                  rgb8_argb(m->bright, 0.36f));
        /* Slender translucent optical laser beam */
        api->draw_line(ctx,
                       cx + cs * (R * 0.505f), cy + sn * (R * 0.505f),
                       cx + cs * (R * 0.722f), cy + sn * (R * 0.722f),
                       maxf(1.4f, 2.0f * u), rgb8_argb(active_needle, 0.22f));
    }

    /* 3. Scale Rail, Glowing Crimson Redline Band, Ticks & Numerals */
    api->draw_arc(ctx, cx, cy, R * 0.852f, maxf(1.2f, 1.8f * u),
                  IS_START_DEG, red_start_deg - IS_START_DEG, rgb8_argb(m->line, 0.36f), 0);

    /* Redline track wash + glowing crimson arc */
    fill_annular_wedge(ctx, api, cx, cy, R * 0.780f, R * 0.854f, red_start_deg, IS_END_DEG, 10,
                       rgb8_argb(kRedlineDeepRgb, 0.14f + 0.14f * red_blend));
    api->draw_arc(ctx, cx, cy, R * 0.848f, maxf(7.5f, 10.0f * u),
                  red_start_deg, IS_END_DEG - red_start_deg,
                  rgb8_argb(kRedlineRgb, 0.22f + 0.18f * red_blend), 0);
    api->draw_arc(ctx, cx, cy, R * 0.848f, maxf(3.0f, 4.4f * u),
                  red_start_deg, IS_END_DEG - red_start_deg,
                  rgb8_argb(kRedlineDeepRgb, 0.95f), 0);

    /* Ticks: major tapered trapezoids + 5-unit medium + 1-unit micro */
    int sub_per_major = 10;
    int total_subs = major_cnt * sub_per_major;
    for (int i = 0; i <= total_subs; ++i) {
        float frac = (float)i / (float)total_subs;
        float deg = IS_START_DEG + IS_SWEEP_DEG * frac;
        float rad = DEG2RAD(deg);
        float cs = cosf(rad), sn = sinf(rad);
        int is_major = (i % sub_per_major) == 0;
        int is_mid = !is_major && ((i % 5) == 0);
        int is_red = (frac >= redline_frac - 0.001f);
        int is_passed = (deg <= needle_deg + 0.6f);

        if (is_major) {
            float r_o = R * 0.856f;
            float r_i = R * 0.784f;
            float wo = maxf(2.2f, R * 0.0155f);
            float wi = maxf(1.3f, R * 0.0092f);
            float px = -sn, py = cs;
            uint32_t tcol = is_red ? (is_passed ? md_argb(255, 255, 92, 102) : md_argb(255, 238, 40, 53))
                                   : (is_passed ? md_argb(255, 255, 255, 255) : md_argb(214, 220, 230, 244));
            fill_quad(ctx, api,
                      cx + cs * r_o + px * wo, cy + sn * r_o + py * wo,
                      cx + cs * r_o - px * wo, cy + sn * r_o - py * wo,
                      cx + cs * r_i - px * wi, cy + sn * r_i - py * wi,
                      cx + cs * r_i + px * wi, cy + sn * r_i + py * wi,
                      tcol);
        } else if (is_mid) {
            uint32_t mcol = is_red ? (is_passed ? md_argb(255, 255, 99, 110) : md_argb(218, 235, 42, 56))
                                   : (is_passed ? rgb8_argb(wing_rgb, 0.90f) : md_argb(168, 196, 208, 226));
            api->draw_line(ctx,
                           cx + cs * (R * 0.804f), cy + sn * (R * 0.804f),
                           cx + cs * (R * 0.854f), cy + sn * (R * 0.854f),
                           maxf(1.35f, 1.85f * u), mcol);
        } else {
            uint32_t scol = is_red ? (is_passed ? md_argb(184, 255, 92, 102) : md_argb(112, 224, 34, 48))
                                   : (is_passed ? rgb8_argb(wing_rgb, 0.46f) : md_argb(76, 146, 160, 180));
            api->draw_line(ctx,
                           cx + cs * (R * 0.830f), cy + sn * (R * 0.830f),
                           cx + cs * (R * 0.852f), cy + sn * (R * 0.852f),
                           maxf(0.80f, 0.95f * u), scol);
        }
    }

    /* Concentric scale numerals at r = 0.640R (100% clear of outer needle blade!) */
    {
        float num_r = R * 0.640f;
        float num_fs = (major_cnt >= 10) ? (20.0f * u) : (21.0f * u); /* FontUiBold22 */
        for (int i = 0; i <= major_cnt; ++i) {
            float frac = (float)i / (float)major_cnt;
            float deg = IS_START_DEG + IS_SWEEP_DEG * frac;
            float rad = DEG2RAD(deg);
            float nx = cx + cosf(rad) * num_r;
            float ny = cy + sinf(rad) * num_r;
            int is_red = (frac >= redline_frac - 0.001f);
            float deg_dist = fabsf(deg - needle_deg);
            int near_n = deg_dist < (IS_SWEEP_DEG / (float)major_cnt) * 0.80f;
            int passed = (deg <= needle_deg + 1.0f);

            uint32_t ncol = md_argb(255, 184, 196, 214);
            if (is_red) {
                ncol = (near_n || passed) ? md_argb(255, 255, 98, 108) : md_argb(255, 235, 52, 64);
                if (near_n || passed) {
                    api->draw_radial_glow(ctx, nx, ny, 16.0f * u, md_argb(60, 255, 42, 54));
                }
            } else if (near_n) {
                ncol = md_argb(255, 255, 255, 255);
                api->draw_radial_glow(ctx, nx, ny, 15.0f * u, rgb8_argb(live_ring, 0.22f));
            } else if (passed) {
                ncol = md_argb(255, 240, 246, 253);
            }

            char lbl[12];
            snprintf(lbl, sizeof(lbl), "%d", i * step_val);
            api->draw_text(ctx, nx, ny, num_fs, (near_n || is_red) ? MD_FONT_HEAVY : MD_FONT_BOLD,
                           MD_ALIGN_CENTER, 1, ncol, lbl);
        }
    }

    /* 4. Peak Memory Cursor + Floating Outer-Track Backlit Optical Needle Blade (0.720R..0.860R) */
    {
        float pk_c = clampf(peak_frac, 0.0f, 1.02f);
        if (pk_c > clamped_frac + 0.025f) {
            float pdeg = IS_START_DEG + IS_SWEEP_DEG * pk_c;
            float prad = DEG2RAD(pdeg);
            float cs = cosf(prad), sn = sinf(prad);
            float px = -sn, py = cs;
            float p_fade = clampf((pk_c - clamped_frac) * 5.0f, 0.25f, 0.90f);
            float r0 = R * 0.860f, r1 = R * 0.824f, r2 = R * 0.810f, hw = 2.5f * u;
            uint32_t pcol = rgb8_argb(kRedlineRgb, p_fade);
            api->fill_triangle(ctx, cx + cs * r0, cy + sn * r0,
                               cx + cs * r1 + px * hw, cy + sn * r1 + py * hw,
                               cx + cs * r1 - px * hw, cy + sn * r1 - py * hw, pcol);
            api->fill_triangle(ctx, cx + cs * r2, cy + sn * r2,
                               cx + cs * r1 + px * hw, cy + sn * r1 + py * hw,
                               cx + cs * r1 - px * hw, cy + sn * r1 - py * hw, pcol);
        }

        float nrad = DEG2RAD(needle_deg);
        float cs = cosf(nrad), sn = sinf(nrad);
        float px = -sn, py = cs;
        float b_in = R * 0.720f;
        float b_out = R * 0.860f;
        float b_mid = (b_in + b_out) * 0.5f;
        float base_h = maxf(2.6f, R * 0.0170f);
        float tip_h  = maxf(0.65f, R * 0.0038f);

        /* Soft backlit glow beneath floating needle blade */
        if (has_v21_elliptical_glow(api)) {
            api->draw_elliptical_glow(ctx, cx + cs * b_mid, cy + sn * b_mid,
                                      (b_out - b_in) * 0.65f, 11.0f * u, needle_deg,
                                      rgb8_argb(active_needle, 0.68f));
        } else {
            api->draw_radial_glow(ctx, cx + cs * b_mid, cy + sn * b_mid, 18.0f * u,
                                  rgb8_argb(active_needle, 0.55f));
        }

        /* Colored optical blade polygon */
        uint32_t bcol = rgb8_argb(active_needle, 1.0f);
        float r_tail = b_in - 2.5f * u;
        float r_shld = b_in + 3.5f * u;
        float r_tip  = b_out + 2.4f * u;
        api->fill_triangle(ctx, cx + cs * r_tail, cy + sn * r_tail,
                           cx + cs * r_shld + px * base_h, cy + sn * r_shld + py * base_h,
                           cx + cs * r_shld - px * base_h, cy + sn * r_shld - py * base_h, bcol);
        fill_quad(ctx, api,
                  cx + cs * r_shld + px * base_h, cy + sn * r_shld + py * base_h,
                  cx + cs * b_out  + px * tip_h,  cy + sn * b_out  + py * tip_h,
                  cx + cs * b_out  - px * tip_h,  cy + sn * b_out  - py * tip_h,
                  cx + cs * r_shld - px * base_h, cy + sn * r_shld - py * base_h, bcol);
        api->fill_triangle(ctx, cx + cs * r_tip, cy + sn * r_tip,
                           cx + cs * b_out + px * tip_h, cy + sn * b_out + py * tip_h,
                           cx + cs * b_out - px * tip_h, cy + sn * b_out - py * tip_h, bcol);

        /* Pure luminous optical-white spine core */
        float c_base = maxf(1.0f, base_h * 0.42f);
        float c_tip  = maxf(0.35f, tip_h * 0.55f);
        float rc0 = b_in + 2.5f * u;
        float rc1 = b_in + 5.5f * u;
        float rc2 = b_out - 1.5f * u;
        float rc3 = b_out + 0.6f * u;
        uint32_t wcol = md_argb(255, 255, 255, 255);
        api->fill_triangle(ctx, cx + cs * rc0, cy + sn * rc0,
                           cx + cs * rc1 + px * c_base, cy + sn * rc1 + py * c_base,
                           cx + cs * rc1 - px * c_base, cy + sn * rc1 - py * c_base, wcol);
        fill_quad(ctx, api,
                  cx + cs * rc1 + px * c_base, cy + sn * rc1 + py * c_base,
                  cx + cs * rc2 + px * c_tip,  cy + sn * rc2 + py * c_tip,
                  cx + cs * rc2 - px * c_tip,  cy + sn * rc2 - py * c_tip,
                  cx + cs * rc1 - px * c_base, cy + sn * rc1 - py * c_base, wcol);
        api->fill_triangle(ctx, cx + cs * rc3, cy + sn * rc3,
                           cx + cs * rc2 + px * c_tip, cy + sn * rc2 + py * c_tip,
                           cx + cs * rc2 - px * c_tip, cy + sn * rc2 - py * c_tip, wcol);
    }

    /* 5. Embedded Mode Optical Light-Guide Ring (0.874R..0.903R) */
    {
        float r_in_g  = R * 0.874f;
        float r_mid_g = R * 0.889f;
        float r_out_g = R * 0.902f;
        float w_diff  = r_out_g - r_in_g;

        /* Recessed dark diffuser channel */
        api->stroke_circle(ctx, cx, cy, r_mid_g, w_diff + 2.4f, md_argb(240, 5, 7, 11));

        /* Multi-pass soft optical bloom (strictly <= 0.903R on outside, blooming inward!) */
        float halo_a = is_sport ? (0.48f + 0.34f * red_blend) : (0.42f + 0.25f * red_blend);
        api->stroke_circle(ctx, cx, cy, r_mid_g - 3.5f * u, 11.0f * u, rgb8_argb(live_halo, halo_a * 0.24f));
        api->stroke_circle(ctx, cx, cy, r_mid_g - 1.5f * u, 7.5f * u,  rgb8_argb(live_halo, halo_a * 0.44f));
        api->stroke_circle(ctx, cx, cy, r_mid_g,            w_diff * 0.88f, rgb8_argb(live_ring, 0.96f));

        /* Blazing optical-white core spine */
        Rgb8 core_rgb = (red_blend > 0.45f)
            ? mix_rgb8((Rgb8){255, 255, 255}, (Rgb8){255, 168, 176}, (red_blend - 0.45f) * 1.15f)
            : mp->ring_core;
        api->stroke_circle(ctx, cx, cy, r_mid_g, maxf(1.6f, w_diff * (is_sport ? 0.44f : 0.36f)),
                           rgb8_argb(core_rgb, 0.96f));

        /* Signature crimson edge ignition in SPORT / redline */
        if (is_sport || red_blend > 0.08f) {
            float out_a = maxf(is_sport ? 0.60f : 0.0f, red_blend * 0.94f);
            api->stroke_circle(ctx, cx, cy, r_out_g - 0.5f, maxf(1.2f, 1.8f * u),
                               rgb8_argb(kRedlineRgb, out_a));
            if (red_blend > 0.15f) {
                api->stroke_circle(ctx, cx, cy, r_in_g - 0.6f, maxf(1.4f, 2.2f * u),
                                   rgb8_argb(kRedlineRgb, red_blend * 0.88f));
            }
        }
    }

    /* 6. Central Suspended Metallic Information Core (r = 0.466R .. 0.489R) */
    {
        float r_out_c = R * 0.489f;
        float r_in_c  = R * 0.466f;

        /* Cast drop shadow beneath floating inner ring */
        api->draw_radial_glow(ctx, cx, cy + 3.0f * u, r_out_c * 1.14f, md_argb(215, 0, 0, 0));
        api->fill_circle(ctx, cx, cy, r_out_c, md_argb(255, 6, 8, 13));

        /* Inner brushed titanium ring (36 angular conical-shaded slices) */
        const int islices = 36;
        float istep = 360.0f / (float)islices;
        float r_mid_c = (r_in_c + r_out_c) * 0.5f;
        float thick_c = (r_out_c - r_in_c) + 0.6f;
        for (int i = 0; i < islices; ++i) {
            float deg = (float)i * istep;
            Rgb8 c = sample_anisotropic_bezel(m, deg + istep * 0.5f, 0.48f);
            c = mix_rgb8(c, m->mid, 0.22f);
            api->draw_arc(ctx, cx, cy, r_mid_c, thick_c, deg - 0.6f, istep + 1.2f,
                          rgb8_argb(c, 1.0f), 0);
        }

        /* Delicate concentric CNC lathe lines + outer chamfer catch-lights */
        api->stroke_circle(ctx, cx, cy, R * 0.474f, 0.75f, md_argb(28, 255, 255, 255));
        api->stroke_circle(ctx, cx, cy, R * 0.481f, 0.75f, md_argb(56, 8, 12, 18));
        api->stroke_circle(ctx, cx, cy, r_out_c - 0.4f, 0.9f, rgb8_argb(m->mid, 0.48f));
        api->draw_arc(ctx, cx, cy, r_out_c - 0.5f, maxf(0.95f, 1.15f * u), 196.0f, 66.0f,
                      md_argb(132, 242, 248, 255), 1);
        api->draw_arc(ctx, cx, cy, r_out_c - 0.5f, maxf(0.85f, 1.0f * u), 20.0f, 52.0f,
                      rgb8_argb(m->hi, 0.24f), 1);

        if (is_sport || red_blend > 0.2f) {
            api->stroke_circle(ctx, cx, cy, r_out_c + 0.9f, maxf(1.0f, 1.35f * u),
                               rgb8_argb(kRedlineRgb, maxf(is_sport ? 0.36f : 0.0f, red_blend * 0.74f)));
        }

        /* Deep matte obsidian inner digital cavity */
        api->fill_circle(ctx, cx, cy, r_in_c, md_argb(255, 4, 6, 10));
        api->draw_radial_glow(ctx, cx, cy, r_in_c * 0.92f, md_argb(180, 9, 13, 21));
        api->stroke_circle(ctx, cx, cy, r_in_c - 0.7f, maxf(1.4f, 1.8f * u), md_argb(224, 0, 0, 0));
        api->stroke_circle(ctx, cx, cy, r_in_c - 2.0f, 0.8f, md_argb(20, 255, 255, 255));

        /* --- Top Micro-Status Slot (cy - 0.295R) --- */
        float slot_y = cy - R * 0.295f;
        float badge_fs = 14.0f * u;
        if (is_fault) {
            float bw = R * 0.35f, bh = maxf(17.0f, R * 0.105f);
            api->fill_round_rect(ctx, cx - bw * 0.5f, slot_y - bh * 0.5f, bw, bh, bh * 0.5f,
                                 rgb8_argb(kLowSocRgb, 0.20f * fault_pulse));
            api->stroke_round_rect(ctx, cx - bw * 0.5f, slot_y - bh * 0.5f, bw, bh, bh * 0.5f, 1.2f,
                                   rgb8_argb(kLowSocRgb, 0.92f * fault_pulse));
            api->draw_text(ctx, cx, slot_y, badge_fs, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                           rgb8_argb(kLowSocRgb, fault_pulse), "FAULT");
        } else if (is_cruise) {
            float bw = R * 0.37f, bh = maxf(17.0f, R * 0.105f);
            api->fill_round_rect(ctx, cx - bw * 0.5f, slot_y - bh * 0.5f, bw, bh, bh * 0.5f,
                                 md_argb(42, 52, 232, 158));
            api->stroke_round_rect(ctx, cx - bw * 0.5f, slot_y - bh * 0.5f, bw, bh, bh * 0.5f, 1.2f,
                                   md_argb(214, 52, 232, 158));
            api->draw_text(ctx, cx, slot_y, badge_fs, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                           md_argb(255, 52, 232, 158), "CRUISE");
        } else if (opt->metric_power) {
            api->draw_text(ctx, cx, slot_y, 13.0f * u, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                           rgb8_argb(m->bright, 0.88f), "POWER · kW");
        } else if (is_sport) {
            const char *em = "F SPORT";
            float em_fs = 15.0f * u;
            float em_w = api->measure_text_w(ctx, em_fs, MD_FONT_HEAVY, em);
            float bx = cx - em_w * 0.5f - 7.5f * u;
            /* Iconic Lexus F SPORT slanted crimson slash */
            fill_quad(ctx, api,
                      bx + 2.6f * u, slot_y - 5.2f * u,
                      bx + 5.6f * u, slot_y - 5.2f * u,
                      bx + 2.9f * u, slot_y + 5.2f * u,
                      bx,            slot_y + 5.2f * u,
                      md_argb(255, 230, 30, 43));
            api->draw_text(ctx, cx + 3.5f * u, slot_y, em_fs, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                           md_argb(255, 230, 236, 245), em);
        } else {
            api->draw_text(ctx, cx, slot_y, 13.5f * u, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                           rgb8_argb(m->line, 0.82f), "LEXUS · IS");
        }

        /* --- Hero Digital Speed (Upright Geometric DIN Vector Digits) --- */
        char spd_buf[12];
        int spd_i = (int)roundf_l(maxf(0.0f, smooth_speed));
        snprintf(spd_buf, sizeof(spd_buf), "%d", spd_i);
        draw_lexus_speed_digits(ctx, api, cx, cy - R * 0.045f, R, spd_buf,
                                md_argb(255, 255, 255, 255), live_ring, 1, is_sport);

        /* --- Unit Caption ("km/h") --- */
        api->draw_text(ctx, cx, cy + R * 0.175f, 15.0f * u, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                       md_argb(255, 142, 155, 174), "km/h");

        /* --- Chamfered Precision Gear Box (P / D / R) --- */
        float gy_c = cy + R * 0.312f;
        float gw = maxf(28.0f, R * 0.245f);
        float gh = maxf(20.0f, R * 0.148f);
        float gch = maxf(3.0f, gh * 0.22f);
        float gx = cx - gw * 0.5f;
        float gy = gy_c - gh * 0.5f;

        const char *g_txt = (t->gear == 0u) ? "P" : ((t->gear == 2u) ? "R" : "D");
        uint32_t g_col = md_argb(255, 255, 255, 255);
        uint32_t g_brd = is_sport ? rgb8_argb(kRedlineDeepRgb, 0.88f) : rgb8_argb(m->hi, 0.74f);
        uint32_t g_bg  = md_argb(240, 12, 16, 24);
        if (t->gear == 0u) {
            g_col = md_argb(255, 232, 198, 144);
            g_brd = md_argb(172, 232, 198, 144);
        } else if (t->gear == 2u) {
            g_col = md_argb(255, 255, 59, 48);
            g_brd = md_argb(226, 255, 59, 48);
            g_bg  = md_argb(166, 62, 14, 18);
        }

        fill_chamfer_rect(ctx, api, gx, gy, gw, gh, gch, g_bg);
        stroke_chamfer_rect(ctx, api, gx, gy, gw, gh, gch, maxf(1.1f, 1.35f * u), g_brd);
        api->draw_line(ctx, gx + gch, gy + 1.0f, gx + gw - gch, gy + 1.0f, 1.0f, md_argb(72, 255, 255, 255));
        api->draw_text(ctx, cx, gy_c + 0.5f, 20.0f * u, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, g_col, g_txt);
    }

    /* 7. Bottom 6 O'Clock Open-Notch Mode Plaque */
    {
        float py = cy + R * 0.735f;
        float p_fs = 15.0f * u;
        float tw = api->measure_text_w(ctx, p_fs, MD_FONT_BOLD, mp->plaque);
        float pw = minf(R * 0.74f, maxf(R * 0.48f, tw + 24.0f * u));
        float ph = maxf(22.0f, roundf_l(R * 0.125f));
        float px = cx - pw * 0.5f;
        float top_y = py - ph * 0.5f;
        float ch = maxf(3.0f, ph * 0.24f);

        fill_chamfer_rect(ctx, api, px, top_y, pw, ph, ch, md_argb(232, 9, 12, 18));
        stroke_chamfer_rect(ctx, api, px, top_y, pw, ph, ch, 1.0f, rgb8_argb(m->line, 0.44f));
        api->draw_text(ctx, cx, py - 1.0f * u, p_fs, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                       md_argb(255, 240, 245, 252), mp->plaque);

        /* Glowing mode-colored signature bottom accent line */
        float line_w = pw * 0.64f;
        Rgb8 accent = is_sport ? kRedlineRgb : live_ring;
        fill_symmetric_h_strip(ctx, api, cx - line_w * 0.5f, top_y + ph - 2.4f * u,
                               line_w, maxf(1.8f, 2.2f * u), 1.0f,
                               rgb8_argb(accent, 0.0f), rgb8_argb(accent, 0.96f));
    }

    /* 8. Ultra-Restrained Sapphire Crystal Micro-Reflection (Upper-Left Quadrant) */
    fill_annular_wedge(ctx, api, cx, cy, R * 0.54f, R * 0.858f, 208.0f, 256.0f, 10,
                       md_argb(12, 220, 238, 255));
    api->draw_arc(ctx, cx, cy, R * 0.856f, 1.3f, 214.0f, 34.0f, md_argb(34, 235, 245, 255), 1);
}

static void draw_zone_bot(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const LexusLayout *L, const MetalFinish *m,
                          int odo_i, int mot_ok, int mot_i, int bat_ok, int bat_i,
                          int vdf_ok, int vdf_mv, int hdg_ok, int hdg_deg) {
    float u = L->u;
    float cy = (L->H - L->bot_h) + L->bot_h * 0.54f;
    float lbl_fs = 13.0f * u;
    float val_fs = 15.0f * u;

    char v0[24], v1[40], v2[24], v3[28];
    snprintf(v0, sizeof(v0), "%d km", odo_i);

    char ms[16], bs[16];
    if (mot_ok) snprintf(ms, sizeof(ms), "%d°C", mot_i);
    else        snprintf(ms, sizeof(ms), "--°C");
    if (bat_ok) snprintf(bs, sizeof(bs), "%d°C", bat_i);
    else        snprintf(bs, sizeof(bs), "--°C");
    snprintf(v1, sizeof(v1), "%s / %s", ms, bs);

    int temp_warn = (mot_ok && mot_i >= 75) || (bat_ok && bat_i >= 50);

    uint32_t vdf_col = md_argb(255, 100, 112, 130);
    if (vdf_ok && vdf_mv >= 0) {
        snprintf(v2, sizeof(v2), "Δ%dmV", vdf_mv);
        if (vdf_mv <= 20)      vdf_col = md_argb(255, 68, 217, 96);
        else if (vdf_mv <= 45) vdf_col = md_argb(255, 92, 152, 255);
        else if (vdf_mv <= 75) vdf_col = md_argb(255, 255, 184, 0);
        else                   vdf_col = md_argb(255, 255, 59, 48);
    } else {
        snprintf(v2, sizeof(v2), "-- mV");
    }

    if (hdg_ok) snprintf(v3, sizeof(v3), "%s %d°", compass_dir_zh(hdg_deg), hdg_deg);
    else        snprintf(v3, sizeof(v3), "--");

    const char *lbls[4] = { "总里程", "电机/电池", "电芯压差", "航向" };
    const char *vals[4] = { v0, v1, v2, v3 };
    uint32_t vcols[4] = {
        md_argb(255, 220, 229, 242),
        temp_warn ? md_argb(255, 255, 138, 61) : ((mot_ok || bat_ok) ? md_argb(255, 203, 213, 228) : md_argb(255, 100, 112, 130)),
        vdf_col,
        hdg_ok ? md_argb(255, 203, 213, 228) : md_argb(255, 100, 112, 130)
    };
    uint32_t lbl_col = md_argb(255, 120, 133, 154);

    float slot_w = L->body_w * 0.25f;
    float gap = roundf_l(7.0f * u);
    for (int i = 0; i < 4; ++i) {
        float slot_x = L->body_x + slot_w * (float)i;
        float lw = api->measure_text_w(ctx, lbl_fs, MD_FONT_REGULAR, lbls[i]);
        float vw = api->measure_text_w(ctx, val_fs, MD_FONT_BOLD, vals[i]);
        float tot_w = lw + gap + vw;

        float sx;
        if (i == 0)      sx = slot_x + 2.0f * u;
        else if (i == 3) sx = slot_x + slot_w - tot_w - 2.0f * u;
        else             sx = slot_x + (slot_w - tot_w) * 0.5f;

        api->draw_text(ctx, sx, cy, lbl_fs, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, lbl_col, lbls[i]);
        api->draw_text(ctx, sx + lw + gap, cy, val_fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, vcols[i], vals[i]);

        if (i > 0) {
            api->draw_line(ctx, slot_x, cy - 5.5f * u, slot_x, cy + 5.5f * u, 1.0f, rgb8_argb(m->mid, 0.28f));
        }
    }
}

/* ---------------- Plugin ABI Entrypoints ---------------- */

static int lexus_init(void *state_ptr, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    (void)ctx;
    if (!state_ptr || !validate_host_api(api)) {
        return -1;
    }
    LexusState *st = (LexusState *)state_ptr;
    memset(st, 0, sizeof(*st));
    st->need_full = 1;
    return 0;
}

static void lexus_render_static(void *state_ptr, MiniDashHostCtx *ctx,
                                const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    LexusState *st = (LexusState *)state_ptr;
    LexusOptions opt;
    LexusLayout L;
    parse_options(t, &opt);
    compute_layout(t, &L);
    const MetalFinish *m = &kMetals[opt.metal_finish];

    zone_clip_end(ctx, api);
    draw_static_cockpit_chassis(ctx, api, &L, m);
    draw_static_slide_rails(ctx, api, &L, m);
    draw_static_wing_tracks(ctx, api, &L, m);
    draw_static_machined_bezel(ctx, api, &L, m);

    st->need_full = 1;
}

static int lexus_render_dynamic(void *state_ptr, MiniDashHostCtx *ctx,
                                const MiniDashHostApi *api, const MiniDashTelemetry *t,
                                MiniDashRect *dirty_out, int max_dirty) {
    if (!state_ptr || !t || !validate_host_api(api)) return -1;
    LexusState *st = (LexusState *)state_ptr;
    LexusOptions opt;
    LexusLayout L;
    parse_options(t, &opt);
    compute_layout(t, &L);

    const MetalFinish *m = &kMetals[opt.metal_finish];
    int mode_id = resolve_mode_id(t, &opt);
    const ModePalette *mp = &kModes[mode_id];
    int is_sport = (mode_id == LEXUS_MODE_SPORT);

    float dt = clampf((float)t->dt_ms * 0.001f, 0.001f, 0.25f);
    float now_s = (float)t->now_ms * 0.001f;

    int ble_on      = (t->flags & MD_FLAG_BLE_CONNECTED) != 0u;
    int has_soc     = (t->flags & MD_FLAG_SOC_VALID) != 0u;
    int has_range   = (t->flags & MD_FLAG_RANGE_VALID) != 0u;
    int has_power   = (t->flags & MD_FLAG_POWER_VALID) != 0u;
    int is_charging = (t->flags & MD_FLAG_CHARGING) != 0u;
    int is_cruise   = (t->flags & MD_FLAG_CRUISE) != 0u;
    int is_fault    = (t->flags & MD_FLAG_FAULT) != 0u;

    float raw_speed = maxf(0.0f, t->speed_kmh);
    float raw_power = has_power ? (float)t->power_w : 0.0f;
    float raw_soc   = has_soc ? clampf((float)t->soc_pct, 0.0f, 100.0f) : 0.0f;

    /* Compute dial target fraction (Speed or Power) */
    float target_frac = 0.0f;
    if (opt.metric_power) {
        float max_kw = (t->peak_power_w > 6000) ? ((t->peak_power_w > 8000) ? 10.0f : 8.0f) : 6.0f;
        target_frac = has_power ? clampf(maxf(0.0f, raw_power * 0.001f) / max_kw, 0.0f, 1.03f) : 0.0f;
    } else {
        float sc_max = (t->scale_max_kmh >= 40.0f) ? t->scale_max_kmh : 100.0f;
        float step = (sc_max > 220.0f) ? 30.0f : ((sc_max > 130.0f) ? 20.0f : 10.0f);
        float max_spd = maxf(step * 4.0f, ceilf(sc_max / step) * step);
        target_frac = clampf(raw_speed / max_spd, 0.0f, 1.03f);
    }

    const float redline_frac = 0.80f;
    float needle_red_t = clampf((target_frac - (redline_frac - 0.05f)) / 0.08f, 0.0f, 1.0f);
    float power_red_t  = has_power
        ? (is_sport ? clampf((raw_power - 3800.0f) / 1800.0f, 0.0f, 1.0f) * 0.72f
                    : clampf((raw_power - 4400.0f) / 1800.0f, 0.0f, 1.0f) * 0.45f)
        : 0.0f;
    float redline_target = maxf(needle_red_t, power_red_t);

    /* Smooth damping (snap cleanly on frame 0) */
    if (!st->inited) {
        st->smooth_speed       = raw_speed;
        st->smooth_power       = raw_power;
        st->smooth_soc         = raw_soc;
        st->smooth_needle_frac = target_frac;
        st->peak_frac          = target_frac;
        st->peak_hold_sec      = 0.0f;
        st->redline_mix        = redline_target;
        st->power_use_kw       = (fabsf(raw_power) >= 10000.0f) ? 1 : 0;
        st->ring_rgb[0]   = (float)mp->ring.r;   st->ring_rgb[1]   = (float)mp->ring.g;   st->ring_rgb[2]   = (float)mp->ring.b;
        st->halo_rgb[0]   = (float)mp->halo.r;   st->halo_rgb[1]   = (float)mp->halo.g;   st->halo_rgb[2]   = (float)mp->halo.b;
        st->needle_rgb[0] = (float)mp->needle.r; st->needle_rgb[1] = (float)mp->needle.g; st->needle_rgb[2] = (float)mp->needle.b;
        st->wing_rgb[0]   = (float)mp->wing.r;   st->wing_rgb[1]   = (float)mp->wing.g;   st->wing_rgb[2]   = (float)mp->wing.b;
        st->cavity_rgb[0] = (float)mp->cavity.r; st->cavity_rgb[1] = (float)mp->cavity.g; st->cavity_rgb[2] = (float)mp->cavity.b;
        st->inited = 1;
    } else {
        st->smooth_speed       = dampf(st->smooth_speed, raw_speed, 12.0f, dt);
        st->smooth_power       = dampf(st->smooth_power, raw_power, 10.0f, dt);
        st->smooth_soc         = dampf(st->smooth_soc, raw_soc, 8.0f, dt);
        st->smooth_needle_frac = dampf(st->smooth_needle_frac, target_frac, 13.0f, dt);

        if (st->smooth_needle_frac >= st->peak_frac) {
            st->peak_frac = st->smooth_needle_frac;
            st->peak_hold_sec = (st->smooth_needle_frac > 0.02f) ? 1.1f : 0.0f;
        } else if (st->peak_hold_sec > 0.0f) {
            st->peak_hold_sec = maxf(0.0f, st->peak_hold_sec - dt);
        } else {
            st->peak_frac = dampf(st->peak_frac, st->smooth_needle_frac, 3.2f, dt);
        }

        st->redline_mix = dampf(st->redline_mix, redline_target, 7.5f, dt);
        if (st->power_use_kw) {
            if (fabsf(st->smooth_power) < 9200.0f) st->power_use_kw = 0;
        } else {
            if (fabsf(st->smooth_power) >= 10000.0f) st->power_use_kw = 1;
        }

        damp_rgb3(st->ring_rgb,   mp->ring,   7.2f, dt);
        damp_rgb3(st->halo_rgb,   mp->halo,   7.2f, dt);
        damp_rgb3(st->needle_rgb, mp->needle, 8.5f, dt);
        damp_rgb3(st->wing_rgb,   mp->wing,   7.2f, dt);
        damp_rgb3(st->cavity_rgb, mp->cavity, 6.5f, dt);
    }

    int is_low_soc = has_soc && (t->soc_pct <= 20);
    int is_regen   = has_power && (st->smooth_power < -15.0f);

    /* Pulse curves stay 1.0 constant when inactive so stationary P-gear converges to dirty=0 */
    float low_pulse   = is_low_soc  ? (0.68f + 0.32f * (0.5f + 0.5f * sinf(now_s * 6.8f))) : 1.0f;
    float fault_pulse = is_fault    ? (0.74f + 0.26f * (0.5f + 0.5f * sinf(now_s * 8.2f))) : 1.0f;
    float chg_pulse   = is_charging ? (0.72f + 0.28f * (0.5f + 0.5f * sinf(now_s * 3.4f))) : 1.0f;

    int blink_on = ((t->now_ms / 420u) & 1u) == 0u;
    int turn_l = ((t->flags & MD_FLAG_TURN_LEFT) != 0u) && blink_on;
    int turn_r = ((t->flags & MD_FLAG_TURN_RIGHT) != 0u) && blink_on;

    float red_blend = clampf(st->redline_mix * (is_sport ? 0.95f : 0.70f), 0.0f, 1.0f);
    Rgb8 base_ring   = rgb3_to_rgb8(st->ring_rgb);
    Rgb8 base_halo   = rgb3_to_rgb8(st->halo_rgb);
    Rgb8 live_needle = rgb3_to_rgb8(st->needle_rgb);
    Rgb8 wing_rgb    = rgb3_to_rgb8(st->wing_rgb);
    Rgb8 cavity_rgb  = rgb3_to_rgb8(st->cavity_rgb);
    Rgb8 live_ring   = mix_rgb8(base_ring, kRedlineRgb, red_blend * (is_sport ? 0.52f : 0.72f));
    Rgb8 live_halo   = mix_rgb8(base_halo, kRedlineRgb, red_blend);

    int force = st->need_full || ((t->flags & MD_FLAG_FORCE_REDRAW) != 0u);
    int dirty_count = 0;

    uint32_t low_p_b   = float_bits(low_pulse);
    uint32_t fault_p_b = float_bits(fault_pulse);
    uint32_t chg_p_b   = float_bits(chg_pulse);
    uint32_t wing_pk   = ((uint32_t)wing_rgb.r << 16) | ((uint32_t)wing_rgb.g << 8) | wing_rgb.b;

    /* ---------------- Zone 0: Top Status Bar ---------------- */
    {
        int use_phone = (t->flags & MD_FLAG_PHONE_VALID) != 0u;
        int bat_pct = use_phone ? (int)t->phone_batt_pct : (int)t->soc_pct;
        uint32_t k_top = 2166136261u;
        k_top = fnv1a_str(k_top, opt.veh_name);
        k_top = fnv1a_step(k_top, (uint32_t)((ble_on << 0) | (turn_l << 1) | (turn_r << 2)
                                           | (is_fault << 3) | (is_cruise << 4) | (is_low_soc << 5)
                                           | (is_charging << 6) | (use_phone << 7)));
        k_top = fnv1a_step(k_top, t->flags & (MD_FLAG_RTC_VALID | MD_FLAG_SOC_VALID | MD_FLAG_PHONE_CHG
                                              | MD_FLAG_HIGH_BEAM | MD_FLAG_LOW_BEAM
                                              | MD_FLAG_SIDE_STAND | MD_FLAG_ABS_FAULT));
        k_top = fnv1a_step(k_top, ((uint32_t)t->clock_hour << 24) | ((uint32_t)t->clock_min << 16)
                                | ((uint32_t)t->date_month << 8) | (uint32_t)t->date_day);
        k_top = fnv1a_step(k_top, ((uint32_t)t->weekday << 24) | ((uint32_t)(bat_pct & 0xFF) << 16));
        k_top = fnv1a_step(k_top, fault_p_b);
        k_top = fnv1a_step(k_top, low_p_b);

        if (force || k_top != st->key_top) {
            maybe_restore(st, ctx, api, L.z_top);
            zone_clip_begin(ctx, api, L.z_top);
            draw_zone_top(ctx, api, &L, &opt, m, t, ble_on, is_fault, is_cruise,
                          is_low_soc, is_charging, turn_l, turn_r, fault_pulse, low_pulse);
            zone_clip_end(ctx, api);
            st->key_top = k_top;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_top);
        }
    }

    /* ---------------- Zone 1: Left Upper (Range + SOC + Voltage) ---------------- */
    {
        int rng_i = has_range ? (int)roundf_l(maxf(0.0f, t->range_km)) : -1;
        int soc_i = has_soc ? (int)roundf_l(clampf(st->smooth_soc, 0.0f, 100.0f)) : -1;
        int volt10 = (t->batt_voltage_v > 1.0f) ? (int)roundf_l(t->batt_voltage_v * 10.0f) : -1;
        uint32_t k_ls = 2166136261u;
        k_ls = fnv1a_step(k_ls, (uint32_t)rng_i);
        k_ls = fnv1a_step(k_ls, (uint32_t)((soc_i + 2) << 16) ^ (uint32_t)(volt10 + 2));
        k_ls = fnv1a_step(k_ls, wing_pk ^ (uint32_t)((is_low_soc << 1) | is_charging));
        k_ls = fnv1a_step(k_ls, low_p_b);

        if (force || k_ls != st->key_left_soc) {
            maybe_restore(st, ctx, api, L.z_left_soc);
            zone_clip_begin(ctx, api, L.z_left_soc);
            draw_zone_left_soc(ctx, api, &L, t, st->smooth_soc, has_soc, has_range,
                               is_low_soc, is_charging, low_pulse, wing_rgb);
            zone_clip_end(ctx, api);
            st->key_left_soc = k_ls;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_left_soc);
        }
    }

    /* ---------------- Zone 2: Left Lower (Trip + Duration) ---------------- */
    {
        int trp10 = (int)roundf_l(maxf(0.0f, t->trip_km) * 10.0f);
        int dur_m = (t->trip_duration_sec > 0) ? (int)maxf(1.0f, (float)(t->trip_duration_sec / 60)) : 0;
        uint32_t k_lt = 2166136261u;
        k_lt = fnv1a_step(k_lt, (uint32_t)trp10);
        k_lt = fnv1a_step(k_lt, (uint32_t)dur_m);

        if (force || k_lt != st->key_left_trip) {
            maybe_restore(st, ctx, api, L.z_left_trip);
            zone_clip_begin(ctx, api, L.z_left_trip);
            draw_zone_left_trip(ctx, api, &L, t);
            zone_clip_end(ctx, api);
            st->key_left_trip = k_lt;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_left_trip);
        }
    }

    /* ---------------- Zone 3: Left Curved SOC Arc ---------------- */
    {
        uint32_t k_sa = 2166136261u;
        k_sa = fnv1a_step(k_sa, has_soc ? float_bits(st->smooth_soc) : 0xFFFFFFFFu);
        k_sa = fnv1a_step(k_sa, wing_pk);
        k_sa = fnv1a_step(k_sa, low_p_b);
        k_sa = fnv1a_step(k_sa, chg_p_b ^ (uint32_t)((is_low_soc << 2) | (is_charging << 1) | has_soc));

        if (force || k_sa != st->key_soc_arc) {
            maybe_restore(st, ctx, api, L.z_soc_arc);
            zone_clip_begin(ctx, api, L.z_soc_arc);
            draw_zone_soc_arc(ctx, api, &L, m, st->smooth_soc, has_soc, is_low_soc,
                              is_charging, low_pulse, chg_pulse, wing_rgb);
            zone_clip_end(ctx, api);
            st->key_soc_arc = k_sa;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_soc_arc);
        }
    }

    /* ---------------- Zone 4: Central Horological Dial Interior ---------------- */
    {
        int spd_i = (int)roundf_l(maxf(0.0f, st->smooth_speed));
        uint32_t ring_pk = ((uint32_t)live_ring.r << 16) | ((uint32_t)live_ring.g << 8) | live_ring.b;
        uint32_t halo_pk = ((uint32_t)live_halo.r << 16) | ((uint32_t)live_halo.g << 8) | live_halo.b;
        uint32_t ndl_pk  = ((uint32_t)live_needle.r << 16) | ((uint32_t)live_needle.g << 8) | live_needle.b;
        uint32_t cav_pk  = ((uint32_t)cavity_rgb.r << 16) | ((uint32_t)cavity_rgb.g << 8) | cavity_rgb.b;

        uint32_t k_dial = 2166136261u;
        k_dial = fnv1a_step(k_dial, (uint32_t)((spd_i << 16) | ((int)t->gear << 8) | (mode_id << 4) | opt.metric_power));
        k_dial = fnv1a_step(k_dial, float_bits(st->smooth_needle_frac));
        k_dial = fnv1a_step(k_dial, float_bits(st->peak_frac));
        k_dial = fnv1a_step(k_dial, float_bits(red_blend));
        k_dial = fnv1a_step(k_dial, fault_p_b ^ (uint32_t)((is_fault << 1) | is_cruise));
        k_dial = fnv1a_step(k_dial, ring_pk);
        k_dial = fnv1a_step(k_dial, halo_pk);
        k_dial = fnv1a_step(k_dial, ndl_pk ^ wing_pk ^ cav_pk);

        if (force || k_dial != st->key_dial) {
            maybe_restore(st, ctx, api, L.z_dial);
            zone_clip_begin(ctx, api, L.z_dial);
            draw_zone_dial(ctx, api, &L, &opt, m, mp, t,
                           st->smooth_speed, st->smooth_needle_frac, st->peak_frac,
                           red_blend, is_fault, is_cruise, fault_pulse,
                           live_ring, live_halo, live_needle, wing_rgb, cavity_rgb);
            zone_clip_end(ctx, api);
            st->key_dial = k_dial;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_dial);
        }
    }

    /* ---------------- Zone 5: Right Curved Power / Regen Arc ---------------- */
    {
        uint32_t k_pa = 2166136261u;
        k_pa = fnv1a_step(k_pa, has_power ? float_bits(st->smooth_power) : 0xFFFFFFFFu);
        k_pa = fnv1a_step(k_pa, wing_pk ^ (uint32_t)((is_regen << 2) | (is_sport << 1) | has_power));

        if (force || k_pa != st->key_pwr_arc) {
            maybe_restore(st, ctx, api, L.z_pwr_arc);
            zone_clip_begin(ctx, api, L.z_pwr_arc);
            draw_zone_pwr_arc(ctx, api, &L, m, st->smooth_power, has_power, is_regen, is_sport, wing_rgb);
            zone_clip_end(ctx, api);
            st->key_pwr_arc = k_pa;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_pwr_arc);
        }
    }

    /* ---------------- Zone 6: Right Upper (Live Power + Peak) ---------------- */
    {
        int pwr_i = has_power ? (int)roundf_l(st->smooth_power) : -999999;
        int pk_i  = ble_on ? t->peak_power_w : -1;
        uint32_t k_rp = 2166136261u;
        k_rp = fnv1a_step(k_rp, (uint32_t)pwr_i);
        k_rp = fnv1a_step(k_rp, (uint32_t)pk_i);
        k_rp = fnv1a_step(k_rp, has_power ? float_bits(st->smooth_power) : 0xFFFFFFFFu);
        k_rp = fnv1a_step(k_rp, (uint32_t)((st->power_use_kw << 4) | (is_regen << 3)
                                         | (is_charging << 2) | (ble_on << 1) | has_power));

        if (force || k_rp != st->key_right_pwr) {
            maybe_restore(st, ctx, api, L.z_right_pwr);
            zone_clip_begin(ctx, api, L.z_right_pwr);
            draw_zone_right_pwr(ctx, api, &L, t, st->smooth_power, has_power,
                                st->power_use_kw, is_regen, is_charging, ble_on);
            zone_clip_end(ctx, api);
            st->key_right_pwr = k_rp;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_right_pwr);
        }
    }

    /* ---------------- Zone 7: Right Lower (Dual TPMS or Ride Stats) ---------------- */
    {
        int show_t = (t->flags & MD_FLAG_SHOW_TIRE) != 0u;
        int f_ok = (t->flags & MD_FLAG_TPMS_F_VALID) != 0u;
        int r_ok = (t->flags & MD_FLAG_TPMS_R_VALID) != 0u;
        uint32_t k_rt = 2166136261u;
        k_rt = fnv1a_step(k_rt, (uint32_t)((show_t << 2) | (f_ok << 1) | r_ok));
        if (show_t) {
            int fb10 = f_ok ? (int)roundf_l(t->front_bar * 10.0f) : -1;
            int rb10 = r_ok ? (int)roundf_l(t->rear_bar * 10.0f) : -1;
            k_rt = fnv1a_step(k_rt, (uint32_t)((fb10 << 16) ^ (rb10 & 0xFFFF)));
            k_rt = fnv1a_step(k_rt, (uint32_t)(((f_ok ? t->front_temp_c : -999) << 16)
                                             ^ ((r_ok ? t->rear_temp_c : -999) & 0xFFFF)));
            k_rt = fnv1a_step(k_rt, wing_pk);
        } else {
            k_rt = fnv1a_step(k_rt, (uint32_t)roundf_l(maxf(0.0f, t->max_speed_kmh)));
            k_rt = fnv1a_step(k_rt, (uint32_t)roundf_l(maxf(0.0f, t->avg_speed_kmh) * 10.0f));
        }

        if (force || k_rt != st->key_right_tpms) {
            maybe_restore(st, ctx, api, L.z_right_tpms);
            zone_clip_begin(ctx, api, L.z_right_tpms);
            draw_zone_right_tpms(ctx, api, &L, m, t, wing_rgb);
            zone_clip_end(ctx, api);
            st->key_right_tpms = k_rt;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_right_tpms);
        }
    }

    /* ---------------- Zone 8: Bottom Vehicle Health Bar ---------------- */
    {
        int odo_i   = (int)roundf_l(maxf(0.0f, t->odo_km));
        int mot_ok  = (t->motor_temp_c > -80);
        int mot_i   = mot_ok ? (int)t->motor_temp_c : -999;
        int bat_ok  = (t->batt_temp_c > -39.5f);
        int bat_i   = bat_ok ? (int)roundf_l(t->batt_temp_c) : -999;
        int vdf_ok  = ((t->flags & MD_FLAG_VDIFF_VALID) != 0u) || (t->batt_vdiff_v > 0.0005f);
        int vdf_mv  = vdf_ok ? (int)roundf_l((t->batt_vdiff_v > 5.0f) ? t->batt_vdiff_v : (t->batt_vdiff_v * 1000.0f)) : -1;
        int hdg_ok  = (t->flags & MD_FLAG_HDG_VALID) != 0u;
        int hdg_deg = hdg_ok ? (((t->heading_deg % 360) + 360) % 360) : -1;

        uint32_t k_bot = 2166136261u;
        k_bot = fnv1a_step(k_bot, (uint32_t)odo_i);
        k_bot = fnv1a_step(k_bot, (uint32_t)(((mot_i + 300) << 16) ^ ((bat_i + 300) & 0xFFFF)));
        k_bot = fnv1a_step(k_bot, (uint32_t)((vdf_mv << 12) ^ (hdg_deg + 2)));

        if (force || k_bot != st->key_bot) {
            maybe_restore(st, ctx, api, L.z_bot);
            zone_clip_begin(ctx, api, L.z_bot);
            draw_zone_bot(ctx, api, &L, m, odo_i, mot_ok, mot_i, bat_ok, bat_i,
                          vdf_ok, vdf_mv, hdg_ok, hdg_deg);
            zone_clip_end(ctx, api);
            st->key_bot = k_bot;
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_bot);
        }
    }

    st->need_full = 0;
    return dirty_count;
}

static void lexus_render_full(void *state_ptr, MiniDashHostCtx *ctx,
                              const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    LexusState *st = (LexusState *)state_ptr;
    lexus_render_static(st, ctx, api, t);
    st->skip_restore = 1;
    lexus_render_dynamic(st, ctx, api, t, NULL, 0);
    st->skip_restore = 0;
}

static const MiniDashThemePlugin kLexusIsPlugin = {
    MINIDASH_PLUGIN_ABI_VERSION,
    "lexus_is",
    "雷克萨斯 IS · 机械滑移表盘",
    (uint32_t)sizeof(LexusState),
    lexus_init,
    lexus_render_static,
    lexus_render_dynamic,
    lexus_render_full
};

MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver) {
    if (host_abi_ver != MINIDASH_PLUGIN_ABI_VERSION) {
        return NULL;
    }
    return &kLexusIsPlugin;
}
