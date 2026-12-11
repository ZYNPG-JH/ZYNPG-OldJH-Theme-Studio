#ifndef MINIDASH_PLUGIN_ABI_H
#define MINIDASH_PLUGIN_ABI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * ABI v2: adds static/dynamic layer split + dirty-rect reporting (Gal2D::present_rects)
 * and discrete pre-baked font tier helpers for zero-TTF firmware font_atlas.h bridging.
 */
#define MINIDASH_PLUGIN_ABI_VERSION 0x00020001u

/* Maximum dirty rects returned per frame by on_render_dynamic() */
#define MINIDASH_MAX_DIRTY_RECTS 16

/* Text alignment flags */
#define MD_ALIGN_LEFT   0u
#define MD_ALIGN_CENTER 1u
#define MD_ALIGN_RIGHT  2u

/* Font weight / style slots mapped to pre-baked firmware bitmap fonts */
#define MD_FONT_REGULAR 0u
#define MD_FONT_BOLD    1u
#define MD_FONT_HEAVY   2u

/*
 * Discrete pre-baked bitmap font size tiers (px @ 1024x600 baseline)
 * so firmware hosts backed by font_atlas.h can snap requested sizes cleanly.
 */
#define MD_FONT_TIER_XS     0u  /* ~11-12 px: tick labels, small captions */
#define MD_FONT_TIER_SM     1u  /* ~13-15 px: top/bottom bars, card subtitles, pills */
#define MD_FONT_TIER_MD     2u  /* ~20-22 px: max/avg speed, secondary stats */
#define MD_FONT_TIER_LG     3u  /* ~26-28 px: clock, estimated range */
#define MD_FONT_TIER_XL     4u  /* ~38-52 px: SOC %, power kW, trip km, TPMS bar */
#define MD_FONT_TIER_SPEED  5u  /* ~110-130 px: central big speed digits */

static inline uint8_t md_quantize_font_tier(float px) {
    if (px < 12.8f) return MD_FONT_TIER_XS;
    if (px < 17.5f) return MD_FONT_TIER_SM;
    if (px < 23.5f) return MD_FONT_TIER_MD;
    if (px < 33.0f) return MD_FONT_TIER_LG;
    if (px < 76.0f) return MD_FONT_TIER_XL;
    return MD_FONT_TIER_SPEED;
}

/* Telemetry boolean flags bitmask */
#define MD_FLAG_BLE_CONNECTED (1u << 0)
#define MD_FLAG_SOC_VALID     (1u << 1)
#define MD_FLAG_RANGE_VALID   (1u << 2)
#define MD_FLAG_TPMS_F_VALID  (1u << 3)
#define MD_FLAG_TPMS_R_VALID  (1u << 4)
#define MD_FLAG_TURN_LEFT     (1u << 5)
#define MD_FLAG_TURN_RIGHT    (1u << 6)
#define MD_FLAG_CRUISE        (1u << 7)
#define MD_FLAG_FAULT         (1u << 8)
#define MD_FLAG_CHARGING      (1u << 9)
#define MD_FLAG_PHONE_CHG     (1u << 10)
#define MD_FLAG_PHONE_VALID   (1u << 11)
#define MD_FLAG_HDG_VALID     (1u << 12)
#define MD_FLAG_RTC_VALID     (1u << 13)
#define MD_FLAG_POWER_VALID     (1u << 14)
#define MD_FLAG_SHOW_TIRE       (1u << 15)
#define MD_FLAG_FORCE_REDRAW    (1u << 16) /* Host requests full dynamic restore+repaint (e.g. menu return / toast clear) */
#define MD_FLAG_HIGH_BEAM       (1u << 17)
#define MD_FLAG_LOW_BEAM        (1u << 18)
#define MD_FLAG_SIDE_STAND      (1u << 19)
#define MD_FLAG_ABS_FAULT       (1u << 20)
#define MD_FLAG_READY           (1u << 21)
#define MD_FLAG_VDIFF_VALID     (1u << 22)
#define MD_FLAG_CTRL_TEMP_VALID (1u << 23)
#define MD_FLAG_LEAN_VALID      (1u << 24)

/* ARGB8888 color helper */
static inline uint32_t md_argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline uint32_t md_with_alpha(uint32_t argb, uint8_t a) {
    return (argb & 0x00FFFFFFu) | ((uint32_t)a << 24);
}

/* Screen-space dirty rectangle for Gal2D::present_rects() incremental refresh */
typedef struct {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} MiniDashRect;

/* Fixed-size telemetry snapshot copied by firmware each frame (zero heap pointers) */
typedef struct {
    uint32_t now_ms;
    uint32_t dt_ms;
    uint16_t screen_w;        /* 1024 */
    uint16_t screen_h;        /* 600 */

    float    speed_kmh;
    float    max_speed_kmh;
    float    avg_speed_kmh;
    float    scale_max_kmh;   /* default 100.0 */

    int32_t  soc_pct;
    int32_t  power_w;
    int32_t  peak_power_w;
    float    batt_voltage_v;
    float    batt_current_a;
    float    batt_temp_c;
    float    batt_vdiff_v;
    int32_t  motor_temp_c;
    int32_t  controller_temp_c;
    float    lean_deg;

    float    odo_km;
    float    trip_km;
    int32_t  trip_duration_sec;
    float    range_km;

    float    front_bar;
    int32_t  front_temp_c;
    float    rear_bar;
    int32_t  rear_temp_c;

    int32_t  heading_deg;
    uint8_t  phone_batt_pct;
    uint8_t  gear;            /* 0=P, 1=D, 2=R */
    uint8_t  driving_mode;    /* 0=eco, 1=sport, 2=street（标准三档）; 3=ASSIST 不属于标准档位 */
    uint8_t  clock_hour;
    uint8_t  clock_min;
    uint8_t  date_month;
    uint8_t  date_day;
    uint8_t  weekday;         /* 0=日..6=六 */

    uint32_t flags;

    /* Optional user theme settings passed from theme.json */
    uint32_t accent_primary;  /* default heroRed #FFE61E2A */
    uint32_t accent_gold;     /* default gold    #FFFFD000 */
    char     callsign[48];    /* default "GG BOND · FIVE ELEMENTS" */
} MiniDashTelemetry;

/* Opaque host render context provided by firmware */
typedef struct MiniDashHostCtx MiniDashHostCtx;

/*
 * Stable C function-pointer table passed from firmware into layout.so.
 * Matches MiniDash's existing software + Gal2D primitives (no external vector engine required).
 */
typedef struct {
    uint32_t struct_size;

    void (*clear_grad_v3)(MiniDashHostCtx *ctx,
                          uint32_t c_top, uint32_t c_mid, uint32_t c_bot);
    void (*fill_grad_h)(MiniDashHostCtx *ctx,
                        float x, float y, float w, float h, float r,
                        uint32_t c_left, uint32_t c_right);
    void (*fill_round_rect)(MiniDashHostCtx *ctx,
                            float x, float y, float w, float h, float r,
                            uint32_t argb);
    void (*stroke_round_rect)(MiniDashHostCtx *ctx,
                              float x, float y, float w, float h, float r,
                              float thickness, uint32_t argb);
    void (*fill_circle)(MiniDashHostCtx *ctx,
                        float cx, float cy, float r, uint32_t argb);
    void (*stroke_circle)(MiniDashHostCtx *ctx,
                          float cx, float cy, float r,
                          float thickness, uint32_t argb);
    void (*draw_line)(MiniDashHostCtx *ctx,
                      float x0, float y0, float x1, float y1,
                      float thickness, uint32_t argb);
    /* Degrees clockwise from 3 o'clock (+y down), sweep_deg > 0 clockwise */
    void (*draw_arc)(MiniDashHostCtx *ctx,
                     float cx, float cy, float r,
                     float thickness, float start_deg, float sweep_deg,
                     uint32_t argb, uint8_t round_cap);
    void (*fill_triangle)(MiniDashHostCtx *ctx,
                          float x0, float y0, float x1, float y1,
                          float x2, float y2, uint32_t argb);
    void (*draw_radial_glow)(MiniDashHostCtx *ctx,
                             float cx, float cy, float r,
                             uint32_t inner_argb);

    /* Pre-baked bitmap font rendering (y is vertical middle when baseline_mid != 0, else top) */
    void (*draw_text)(MiniDashHostCtx *ctx,
                      float x, float y, float px,
                      uint8_t font_weight, uint8_t align, uint8_t baseline_mid,
                      uint32_t argb, const char *utf8_text);
    float (*measure_text_w)(MiniDashHostCtx *ctx,
                            float px, uint8_t font_weight,
                            const char *utf8_text);

    /* Pre-decoded theme asset lookup & blitting (host owns PNG decoding & memory) */
    int32_t (*find_sprite)(MiniDashHostCtx *ctx, const char *asset_name);
    void (*draw_sprite_circle)(MiniDashHostCtx *ctx, int32_t sprite_id,
                               float cx, float cy, float radius);

    /*
     * Incremental refresh helper (optional, may be NULL for full-frame hosts):
     * Copies (x, y, w, h) from the host's cached static layer buffer into the active
     * backbuffer via Gal2D blit / memcpy before the plugin repaints that dirty zone.
     */
    void (*restore_static_rect)(MiniDashHostCtx *ctx,
                                int16_t x, int16_t y, int16_t w, int16_t h);

    /*
     * Extended ABI v2.1 primitives (appended backwards-compatibly; check
     * struct_size >= sizeof(MiniDashHostApi) and non-NULL pointer before calling):
     * - set_clip_rect: restricts subsequent drawing to [x, x+w) x [y, y+h);
     *                  pass w <= 0 or h <= 0 to reset clip to full screen.
     * - draw_sprite_rect: draws pre-decoded assets/<name>.png into (x, y, w, h)
     *                     with global alpha (0..255) and optional center rotation (deg).
     * - fill_grad_v: vertical linear gradient rounded rectangle.
     * - draw_elliptical_glow: soft elliptical radial glow, optionally rotated by rot_deg.
     */
    void (*set_clip_rect)(MiniDashHostCtx *ctx,
                          int16_t x, int16_t y, int16_t w, int16_t h);
    void (*draw_sprite_rect)(MiniDashHostCtx *ctx, int32_t sprite_id,
                             float x, float y, float w, float h,
                             uint8_t alpha, float rot_deg);
    void (*fill_grad_v)(MiniDashHostCtx *ctx,
                        float x, float y, float w, float h, float r,
                        uint32_t c_top, uint32_t c_bot);
    void (*draw_elliptical_glow)(MiniDashHostCtx *ctx,
                                 float cx, float cy, float rx, float ry,
                                 float rot_deg, uint32_t inner_argb);
} MiniDashHostApi;

/* Plugin descriptor returned by minidash_theme_entry() */
typedef struct {
    uint32_t    abi_version;
    const char *id;
    const char *name;
    uint32_t    state_size;   /* Host allocates zeroed state buffer of this size */

    int  (*on_init)(void *state, MiniDashHostCtx *ctx, const MiniDashHostApi *api);

    /*
     * Static layer pass (called once after theme load / screen resize / theme palette change):
     * Renders invariant background, frames, tracks, dividers, and static chrome into host static_fb.
     */
    void (*on_render_static)(void *state, MiniDashHostCtx *ctx,
                             const MiniDashHostApi *api, const MiniDashTelemetry *t);

    /*
     * Dynamic incremental pass (called every frame at >= 45 FPS):
     * Calls api->restore_static_rect() for each modified zone, redraws only changed telemetry,
     * writes dirty rectangles to dirty_out[0..max_dirty-1], and returns the count written.
     */
    int  (*on_render_dynamic)(void *state, MiniDashHostCtx *ctx,
                              const MiniDashHostApi *api, const MiniDashTelemetry *t,
                              MiniDashRect *dirty_out, int max_dirty);

    /* Convenience full-frame entry (equivalent to on_render_static + full on_render_dynamic) */
    void (*on_render)(void *state, MiniDashHostCtx *ctx,
                      const MiniDashHostApi *api, const MiniDashTelemetry *t);
} MiniDashThemePlugin;

#if defined(_WIN32)
#define MINIDASH_PLUGIN_EXPORT __declspec(dllexport)
#else
#define MINIDASH_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

/* Single exported symbol required in layout.so */
MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver);

#ifdef __cplusplus
}
#endif

#endif /* MINIDASH_PLUGIN_ABI_H */
