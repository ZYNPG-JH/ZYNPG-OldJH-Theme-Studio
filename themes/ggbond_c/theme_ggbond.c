/*
 * 猪猪侠 · 五灵超星 (com.zeewho.style.ggbond) — 纯 C99 零堆分配布局插件 (ABI v2)
 *
 * 翻译自 zeewho-labs/themes/themes/com.zeewho.style.ggbond/theme.js
 * - 零 malloc / free，全部运行状态与脏区缓存存放在固定结构体 GGBondState 中
 * - 支持静态层缓存 (on_render_static) + 7 分区脏矩形增量刷新 (on_render_dynamic)
 * - 零第三方图形库依赖，全部由 MiniDashHostApi 的基础矢量原语 + 整图绘制实现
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

typedef struct {
    float x;
    float y;
} Pt2f;

typedef struct {
    float W, H, sx, sy, u;
    float pad_x, top_h, bot_h, gap;
    float edge_l, edge_r, body_w, mid_x;
    float top_line_y, bot_y, body_top, body_bot, body_h;
    float card_gap, top_card_h, bot_card_h;
    float left_x, left_w, right_x, right_w;
    float center_x, center_w;
    float dial_r, d_scale, cx, cy;
    float b_card_y, p_card_y;
    float l_scale, l_pad, bar_x, bar_w, cell_h;
    float r_scale, r_pad;
} GGBondLayout;

typedef struct {
    int     inited;
    int     need_full;
    int     skip_restore;
    float   smooth_speed;
    float   smooth_power;
    float   smooth_soc;
    float   candy_deg;
    int32_t hero_sprite_id;

    /* Per-zone quantized cache keys for dirty-rect incremental updates */
    uint32_t key_top;
    uint32_t key_dial;
    uint32_t key_soc;
    uint32_t key_power;
    uint32_t key_trip;
    uint32_t key_tpms;
    uint32_t key_bot;
} GGBondState;

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }

static float dampf(float cur, float target, float lambda, float dt) {
    if (fabsf(target - cur) < 1e-3f) return target;
    float k = 1.0f - expf(-lambda * clampf(dt, 0.0f, 0.25f));
    float next = cur + (target - cur) * k;
    return fabsf(target - next) < 1e-3f ? target : next;
}

static uint32_t float_bits(float v) {
    uint32_t u = 0;
    if (v == 0.0f) v = 0.0f; /* normalize -0.0f */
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

static void compute_layout(const MiniDashTelemetry *t, GGBondLayout *L) {
    L->W  = (float)(t->screen_w ? t->screen_w : 1024);
    L->H  = (float)(t->screen_h ? t->screen_h : 600);
    L->sx = L->W / 1024.0f;
    L->sy = L->H / 480.0f;
    L->u  = minf(L->sx, L->sy);

    L->pad_x = maxf(16.0f * L->u, L->W * 0.0235f);
    L->top_h = floorf(46.0f * L->sy + 0.5f);
    L->bot_h = floorf(44.0f * L->sy + 0.5f);
    L->gap   = floorf(14.0f * L->u  + 0.5f);

    L->edge_l = L->pad_x;
    L->edge_r = L->W - L->pad_x;
    L->body_w = L->edge_r - L->edge_l;
    L->mid_x  = L->W * 0.5f;

    L->top_line_y = L->top_h;
    L->bot_y      = L->H - L->bot_h;
    L->body_top   = L->top_line_y + floorf(18.0f * L->sy + 0.5f);
    L->body_bot   = L->bot_y - floorf(16.0f * L->sy + 0.5f);
    L->body_h     = maxf(160.0f, L->body_bot - L->body_top);
    L->card_gap   = floorf(14.0f * L->sy + 0.5f);
    L->top_card_h = floorf((L->body_h - L->card_gap) * 0.503f + 0.5f);
    L->bot_card_h = L->body_h - L->card_gap - L->top_card_h;

    L->left_w   = floorf(clampf(L->body_w * 0.25f, 150.0f * L->u, 340.0f * L->u) + 0.5f);
    L->right_w  = L->left_w;
    L->left_x   = L->edge_l;
    L->right_x  = L->edge_r - L->right_w;
    L->center_x = L->left_x + L->left_w + L->gap;
    L->center_w = maxf(80.0f, L->right_x - L->gap - L->center_x);

    L->dial_r = minf(minf(L->center_w * 0.39f, L->body_h * 0.422f),
                     minf(L->center_w * 0.47f, (L->bot_y - L->top_h) * 0.47f));
    L->d_scale = L->dial_r / 150.0f;
    L->cx = L->center_x + L->center_w * 0.5f;
    L->cy = L->body_top + L->body_h * 0.472f;

    L->b_card_y = L->body_top;
    L->p_card_y = L->body_top + L->top_card_h + L->card_gap;

    L->l_scale = minf(L->left_w / 256.0f, L->top_card_h / 172.0f);
    L->l_pad   = maxf(11.0f * L->u, 16.0f * L->l_scale);
    L->bar_x   = L->left_x + L->l_pad;
    L->bar_w   = L->left_w - L->l_pad * 1.85f;
    L->cell_h  = maxf(6.0f, 9.0f * L->sy);

    L->r_scale = minf(L->right_w / 256.0f, L->top_card_h / 172.0f);
    L->r_pad   = maxf(12.0f * L->u, 16.0f * L->r_scale);
}

static void fill_convex_poly(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             const Pt2f *pts, int count, uint32_t argb) {
    for (int i = 1; i + 1 < count; ++i) {
        api->fill_triangle(ctx,
                           pts[0].x, pts[0].y,
                           pts[i].x, pts[i].y,
                           pts[i + 1].x, pts[i + 1].y,
                           argb);
    }
}

static void stroke_poly(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                        const Pt2f *pts, int count, int closed,
                        float thickness, uint32_t argb) {
    for (int i = 0; i + 1 < count; ++i) {
        api->draw_line(ctx, pts[i].x, pts[i].y, pts[i + 1].x, pts[i + 1].y, thickness, argb);
    }
    if (closed && count >= 3) {
        api->draw_line(ctx, pts[count - 1].x, pts[count - 1].y, pts[0].x, pts[0].y, thickness, argb);
    }
}

/* 静态部分：切角机甲卡片主体与微弱描边 */
static void draw_mecha_shell(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             float x, float y, float w, float h,
                             uint32_t bg, uint32_t border, int is_left, float u) {
    float c = maxf(7.0f, 11.0f * u);
    float s = maxf(3.0f, 4.0f * u);
    Pt2f poly[7];

    if (is_left) {
        poly[0] = (Pt2f){ x + c,     y };
        poly[1] = (Pt2f){ x + w - s, y };
        poly[2] = (Pt2f){ x + w,     y + s };
        poly[3] = (Pt2f){ x + w,     y + h - c };
        poly[4] = (Pt2f){ x + w - c, y + h };
        poly[5] = (Pt2f){ x,         y + h };
        poly[6] = (Pt2f){ x,         y + c };
    } else {
        poly[0] = (Pt2f){ x + s,     y };
        poly[1] = (Pt2f){ x + w - c, y };
        poly[2] = (Pt2f){ x + w,     y + c };
        poly[3] = (Pt2f){ x + w,     y + h };
        poly[4] = (Pt2f){ x + c,     y + h };
        poly[5] = (Pt2f){ x,         y + h - c };
        poly[6] = (Pt2f){ x,         y + s };
    }

    fill_convex_poly(ctx, api, poly, 7, bg);
    stroke_poly(ctx, api, poly, 7, 1, 1.0f, border);
}

/* 动态/强调部分：切角机甲卡片 L 型亮边 + 底部竖条 */
static void draw_mecha_accent(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float x, float y, float w, float h,
                              uint32_t accent, int is_left, float u) {
    float c = maxf(7.0f, 11.0f * u);
    float top_leg = minf(h * 0.30f, 44.0f * u);
    float bot_leg = minf(h * 0.20f, 28.0f * u);
    float lw = 2.5f * u;

    if (is_left) {
        api->draw_line(ctx, x + c, y, x, y + c, lw, accent);
        api->draw_line(ctx, x, y + c, x, y + top_leg, lw, accent);
        api->fill_round_rect(ctx, x, y + h - bot_leg - 12.0f * u, 3.0f * u, bot_leg, 1.0f, accent);
    } else {
        api->draw_line(ctx, x + w - c, y, x + w, y + c, lw, accent);
        api->draw_line(ctx, x + w, y + c, x + w, y + top_leg, lw, accent);
        api->fill_round_rect(ctx, x + w - 3.0f * u, y + h - bot_leg - 12.0f * u, 3.0f * u, bot_leg, 1.0f, accent);
    }
}

/* 12 点钟方向红色护目镜头盔冠冕 */
static void draw_ggbond_crown(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float cx, float cy, float sc,
                              uint32_t red_col, uint32_t gold_col) {
    const Pt2f local[10] = {
        { -22.0f,  5.0f },
        { -30.0f, -6.0f },
        { -15.0f, -5.0f },
        {  -7.5f, -7.25f },
        {   0.0f, -8.0f },
        {   7.5f, -7.25f },
        {  15.0f, -5.0f },
        {  30.0f, -6.0f },
        {  22.0f,  5.0f },
        {   0.0f,  5.0f }
    };
    Pt2f world[10];
    for (int i = 0; i < 10; ++i) {
        world[i].x = cx + local[i].x * sc;
        world[i].y = cy + local[i].y * sc;
    }

    for (int i = 0; i < 8; ++i) {
        api->fill_triangle(ctx,
                           world[9].x, world[9].y,
                           world[i].x, world[i].y,
                           world[i + 1].x, world[i + 1].y,
                           red_col);
    }
    stroke_poly(ctx, api, world, 9, 1, 1.5f * sc, md_argb(255, 9, 12, 19));

    uint32_t lens_bg = md_argb(255, 30, 41, 59);
    uint32_t lens_bd = md_argb(255, 226, 232, 240);
    api->fill_round_rect(ctx, cx - 15.0f * sc, cy - 4.0f * sc, 13.0f * sc, 7.0f * sc, 3.5f * sc, lens_bg);
    api->stroke_round_rect(ctx, cx - 15.0f * sc, cy - 4.0f * sc, 13.0f * sc, 7.0f * sc, 3.5f * sc, 1.3f * sc, lens_bd);
    api->fill_round_rect(ctx, cx + 2.0f * sc, cy - 4.0f * sc, 13.0f * sc, 7.0f * sc, 3.5f * sc, lens_bg);
    api->stroke_round_rect(ctx, cx + 2.0f * sc, cy - 4.0f * sc, 13.0f * sc, 7.0f * sc, 3.5f * sc, 1.3f * sc, lens_bd);
    api->fill_circle(ctx, cx, cy - 0.5f * sc, 2.2f * sc, gold_col);
}

/* 速度环末端五角星 */
static void draw_solid_star(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            float cx, float cy, float outer_r, float inner_r,
                            uint32_t fill, uint32_t stroke, float lw) {
    Pt2f pts[10];
    for (int i = 0; i < 10; ++i) {
        float r = (i % 2 == 0) ? outer_r : inner_r;
        float rad = DEG2RAD(-90.0f + (float)i * 36.0f);
        pts[i].x = cx + cosf(rad) * r;
        pts[i].y = cy + sinf(rad) * r;
    }
    for (int i = 0; i < 10; ++i) {
        int next = (i + 1) % 10;
        api->fill_triangle(ctx, cx, cy, pts[i].x, pts[i].y, pts[next].x, pts[next].y, fill);
    }
    if (lw > 0.0f) {
        stroke_poly(ctx, api, pts, 10, 1, lw, stroke);
    }
}

/* 功率卡片右上角随速旋转超级棒棒糖 */
static void draw_mini_lollipop(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                               float cx, float cy, float r, float deg,
                               uint32_t swirl_col, uint32_t gold_col) {
    float stick_ang = DEG2RAD(135.0f);
    float cs = cosf(stick_ang);
    float sn = sinf(stick_ang);
    float sx0 = cx - sn * (r - 1.0f);
    float sy0 = cy + cs * (r - 1.0f);
    float sx1 = cx - sn * (r - 1.0f + r * 0.65f);
    float sy1 = cy + cs * (r - 1.0f + r * 0.65f);
    api->draw_line(ctx, sx0, sy0, sx1, sy1, maxf(1.5f, r * 0.28f), md_argb(255, 203, 213, 225));

    api->fill_circle(ctx, cx, cy, r, md_argb(255, 248, 250, 252));

    float sr = maxf(2.0f, r - 0.6f);
    const int segs = 6;
    for (int i = 0; i < 6; i += 2) {
        float base_deg = deg + (float)(i * 60);
        for (int k = 0; k < segs; ++k) {
            float a0 = DEG2RAD(base_deg + (60.0f * (float)k) / (float)segs);
            float a1 = DEG2RAD(base_deg + (60.0f * (float)(k + 1)) / (float)segs);
            api->fill_triangle(ctx,
                               cx, cy,
                               cx + cosf(a0) * sr, cy + sinf(a0) * sr,
                               cx + cosf(a1) * sr, cy + sinf(a1) * sr,
                               swirl_col);
        }
    }

    api->fill_circle(ctx, cx, cy, r * 0.23f, gold_col);
    api->stroke_circle(ctx, cx, cy, r, 1.0f, md_argb(90, 255, 255, 255));
}

/* 顶部左右转向灯箭头胶囊（严格收敛于 Zone 0 顶栏 y 范围内） */
static void draw_turn_arrow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            float cx, float cy, int dir, int blink_on,
                            float u, uint32_t ok_green) {
    float pw = 34.0f * u;
    float ph = 22.0f * u;
    float pr = ph * 0.5f;
    uint32_t fg = blink_on ? ok_green : md_with_alpha(ok_green, 64);

    if (blink_on) {
        api->fill_round_rect(ctx, cx - pw * 0.5f, cy - ph * 0.5f, pw, ph, pr, md_with_alpha(ok_green, 48));
    }
    api->stroke_round_rect(ctx, cx - pw * 0.5f, cy - ph * 0.5f, pw, ph, pr, 1.4f * u, fg);

    float d = (float)(dir < 0 ? -1 : 1);
    float tip_x = cx + d * 8.5f * u;
    float base_x = cx - d * 1.5f * u;
    float wing_y = 5.5f * u;
    api->fill_triangle(ctx, tip_x, cy, base_x, cy - wing_y, base_x, cy + wing_y, fg);

    float stem_x = (dir < 0) ? (cx - 1.5f * u) : (cx - 8.0f * u);
    api->fill_round_rect(ctx, stem_x, cy - 2.2f * u, 9.5f * u, 4.4f * u, 1.2f * u, fg);
}

/* 顶部右侧状态/告警徽章，返回绘制后向左移动后的新右边界 cursor_x */
static float draw_top_badge(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            float right_x, float cy, float min_left_x, float u,
                            uint32_t col, const char *label) {
    float px = 11.5f * u;
    float tw = api->measure_text_w(ctx, px, MD_FONT_BOLD, label);
    float bw = tw + 14.0f * u;
    float bh = 21.0f * u;
    float x0 = right_x - bw;
    if (x0 <= min_left_x) {
        return right_x;
    }
    api->fill_round_rect(ctx, x0, cy - bh * 0.5f, bw, bh, bh * 0.5f, md_with_alpha(col, 42));
    api->stroke_round_rect(ctx, x0, cy - bh * 0.5f, bw, bh, bh * 0.5f, 1.2f * u, md_with_alpha(col, 210));
    api->draw_text(ctx, x0 + bw * 0.5f, cy, px, MD_FONT_BOLD, MD_ALIGN_CENTER, 1, col, label);
    return x0 - 6.0f * u;
}

static const char *compass_dir(int deg) {
    static const char *const DIRS[8] = {
        "北", "东北", "东", "东南", "南", "西南", "西", "西北"
    };
    int norm = ((deg % 360) + 360) % 360;
    int idx = ((norm + 22) / 45) % 8;
    return DIRS[idx];
}

static const char *weekday_cn(uint8_t wd) {
    static const char *const WD[7] = {
        "周日", "周一", "周二", "周三", "周四", "周五", "周六"
    };
    return WD[wd % 7];
}

static void format_power_text(char *buf, size_t cap, int32_t power_w, int valid) {
    if (!valid) {
        snprintf(buf, cap, "-- kW");
        return;
    }
    int32_t abs_w = power_w < 0 ? -power_w : power_w;
    if (abs_w >= 1000) {
        snprintf(buf, cap, "%.1f kW", (float)power_w / 1000.0f);
    } else {
        snprintf(buf, cap, "%d W", (int)power_w);
    }
}

static void format_duration_text(char *buf, size_t cap, int32_t sec) {
    if (sec <= 0) {
        snprintf(buf, cap, "用时 --");
        return;
    }
    int mins = sec / 60;
    int hrs = mins / 60;
    if (hrs > 0) {
        snprintf(buf, cap, "用时 %d时%02d分", hrs, mins % 60);
    } else {
        snprintf(buf, cap, "用时 %d分", mins);
    }
}

static void draw_hero_medal(const GGBondState *st, MiniDashHostCtx *ctx,
                            const MiniDashHostApi *api, const GGBondLayout *L,
                            uint32_t hero_red, uint32_t gold) {
    float medal_r = 35.0f * L->d_scale;
    float medal_y = minf(L->body_bot - medal_r - 4.0f * L->sy, L->cy + 132.0f * L->d_scale);
    uint32_t whisker_col = md_with_alpha(gold, 115);
    api->draw_line(ctx, L->cx - medal_r - 24.0f * L->d_scale, medal_y,
                   L->cx - medal_r - 7.0f * L->d_scale, medal_y, 1.5f * L->d_scale, whisker_col);
    api->draw_line(ctx, L->cx + medal_r + 7.0f * L->d_scale, medal_y,
                   L->cx + medal_r + 24.0f * L->d_scale, medal_y, 1.5f * L->d_scale, whisker_col);
    api->fill_circle(ctx, L->cx, medal_y, medal_r + 4.0f * L->d_scale, md_argb(255, 21, 25, 36));
    api->stroke_circle(ctx, L->cx, medal_y, medal_r + 4.0f * L->d_scale, 2.2f * L->d_scale, hero_red);
    api->stroke_circle(ctx, L->cx, medal_y, medal_r + 1.5f * L->d_scale, 1.4f * L->d_scale, gold);
    if (st->hero_sprite_id >= 0 && api->draw_sprite_circle) {
        api->draw_sprite_circle(ctx, st->hero_sprite_id, L->cx, medal_y, medal_r);
    } else {
        draw_solid_star(ctx, api, L->cx, medal_y, medal_r * 0.62f, medal_r * 0.28f, gold, hero_red, 1.8f * L->d_scale);
    }
}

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

static int ggbond_init(void *state_ptr, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (!state_ptr || !validate_host_api(api)) {
        return -1;
    }
    GGBondState *st = (GGBondState *)state_ptr;
    memset(st, 0, sizeof(*st));
    st->need_full = 1;
    st->hero_sprite_id = api->find_sprite ? api->find_sprite(ctx, "hero.png") : -1;
    return 0;
}

/*
 * 静态层（主题加载或分辨率变化时渲染一次，宿主缓存至 static_fb）：
 * 包含全屏三段渐变、大范围氛围背光、顶/底分割线、4 张切角机甲卡壳、
 * 表盘底圈/装甲槽/红线基轨、底部五灵锁胸章与全部固定标题。
 */
static void ggbond_render_static(void *state_ptr, MiniDashHostCtx *ctx,
                                 const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    GGBondState *st = (GGBondState *)state_ptr;
    GGBondLayout L;
    compute_layout(t, &L);

    const uint32_t hero_red = t->accent_primary ? t->accent_primary : md_argb(255, 230, 30, 42);
    const uint32_t gold     = t->accent_gold    ? t->accent_gold    : md_argb(255, 255, 208, 0);
    const uint32_t bg_top   = md_argb(255, 8, 10, 15);
    const uint32_t bg_mid   = md_argb(255, 15, 19, 29);
    const uint32_t bg_bot   = md_argb(255, 7, 9, 14);
    const uint32_t panel_bg = md_argb(230, 17, 22, 33);
    const uint32_t panel_bd = md_argb(23, 255, 255, 255);

    /* 1. 全画幅三段渐变 + 宽域恒定金色座舱氛围光 */
    api->clear_grad_v3(ctx, bg_top, bg_mid, bg_bot);
    api->draw_radial_glow(ctx, L.cx, L.cy, L.dial_r + 96.0f * L.d_scale, md_argb(26, 255, 208, 0));

    /* 2. 顶/底眉栏分割线与红金角标 */
    api->draw_line(ctx, L.edge_l, L.top_line_y, L.edge_r, L.top_line_y, maxf(1.0f, L.u), md_argb(20, 255, 255, 255));
    api->draw_line(ctx, L.edge_l, L.bot_y,      L.edge_r, L.bot_y,      maxf(1.0f, L.u), md_argb(20, 255, 255, 255));
    api->draw_line(ctx, L.edge_l, L.top_line_y, L.edge_l + 48.0f * L.u, L.top_line_y, maxf(2.0f, 2.0f * L.u), hero_red);
    api->draw_line(ctx, L.edge_r - 48.0f * L.u, L.top_line_y, L.edge_r, L.top_line_y, maxf(2.0f, 2.0f * L.u), gold);

    /* 3. 中央五灵锁静态表盘基座、外装甲槽与红线基轨（动态弧、背光、冠冕与胸章归入 Zone 1 闭合重绘） */
    const float start_deg = 135.0f;
    const float sweep_deg = 270.0f;
    float arc_w = 15.0f * L.d_scale;

    api->fill_circle(ctx, L.cx, L.cy, L.dial_r - 8.0f * L.d_scale, md_argb(199, 9, 12, 19));
    api->stroke_circle(ctx, L.cx, L.cy, L.dial_r - 50.0f * L.d_scale, maxf(1.0f, L.d_scale), md_argb(13, 255, 255, 255));

    if (L.center_w + L.gap >= L.dial_r * 2.38f) {
        float outer_arc_r = L.dial_r + 22.0f * L.d_scale;
        api->draw_arc(ctx, L.cx, L.cy, outer_arc_r, 5.0f * L.d_scale, 148.0f, 64.0f, md_argb(20, 255, 255, 255), 1);
        api->draw_arc(ctx, L.cx, L.cy, outer_arc_r, 5.0f * L.d_scale, 328.0f, 64.0f, md_argb(20, 255, 255, 255), 1);
    }

    api->stroke_circle(ctx, L.cx, L.cy, L.dial_r + 12.0f * L.d_scale, 1.5f * L.d_scale, md_argb(20, 255, 255, 255));
    for (int k = 0; k < 5; ++k) {
        if (k == 2) continue;
        float notch_center = 162.0f + (float)k * 54.0f;
        api->draw_arc(ctx, L.cx, L.cy, L.dial_r + 12.0f * L.d_scale, 3.0f * L.d_scale,
                      notch_center - 7.0f, 14.0f, md_with_alpha(hero_red, 158), 1);
    }

    api->draw_arc(ctx, L.cx, L.cy, L.dial_r, arc_w, start_deg, sweep_deg, md_argb(26, 255, 255, 255), 1);
    api->draw_arc(ctx, L.cx, L.cy, L.dial_r, arc_w, start_deg + sweep_deg * 0.78f, sweep_deg * 0.22f,
                  md_with_alpha(hero_red, 61), 0);

    /* 4. 四张切角机甲卡片静态壳体、分割线与静态标签 */
    draw_mecha_shell(ctx, api, L.left_x, L.b_card_y, L.left_w, L.top_card_h, panel_bg, panel_bd, 1, L.u);
    api->draw_line(ctx, L.bar_x, L.b_card_y + L.top_card_h * 0.70f,
                   L.left_x + L.left_w - L.l_pad * 0.85f, L.b_card_y + L.top_card_h * 0.70f,
                   1.0f, md_argb(18, 255, 255, 255));
    api->draw_text(ctx, L.bar_x, L.b_card_y + L.top_card_h * 0.84f, maxf(10.5f, 12.5f * L.u),
                   MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, md_argb(140, 255, 255, 255), "预计续航");

    draw_mecha_shell(ctx, api, L.left_x, L.p_card_y, L.left_w, L.bot_card_h, panel_bg, panel_bd, 1, L.u);
    api->draw_line(ctx, L.bar_x, L.p_card_y + L.bot_card_h * 0.71f,
                   L.left_x + L.left_w - L.l_pad * 0.85f, L.p_card_y + L.bot_card_h * 0.71f,
                   1.0f, md_argb(18, 255, 255, 255));

    draw_mecha_shell(ctx, api, L.right_x, L.body_top, L.right_w, L.top_card_h, panel_bg, panel_bd, 0, L.u);
    draw_mecha_accent(ctx, api, L.right_x, L.body_top, L.right_w, L.top_card_h, gold, 0, L.u);
    api->draw_text(ctx, L.right_x + L.r_pad, L.body_top + L.top_card_h * 0.09f, maxf(10.5f, 12.5f * L.u),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 0, md_argb(148, 255, 255, 255), "本次里程");
    float r_div_y = L.body_top + L.top_card_h * 0.62f;
    api->draw_line(ctx, L.right_x + L.r_pad, r_div_y, L.right_x + L.right_w - L.r_pad, r_div_y, 1.0f, md_argb(20, 255, 255, 255));
    api->draw_line(ctx, L.right_x + L.right_w * 0.5f, r_div_y + 8.0f * L.sy,
                   L.right_x + L.right_w * 0.5f, L.body_top + L.top_card_h - 12.0f * L.sy, 1.0f, md_argb(20, 255, 255, 255));
    api->draw_text(ctx, L.right_x + L.r_pad, r_div_y + 9.0f * L.sy, maxf(10.0f, 11.5f * L.u),
                   MD_FONT_REGULAR, MD_ALIGN_LEFT, 0, md_argb(128, 255, 255, 255), "极速");
    api->draw_text(ctx, L.right_x + L.right_w * 0.5f + 12.0f * L.r_scale, r_div_y + 9.0f * L.sy, maxf(10.0f, 11.5f * L.u),
                   MD_FONT_REGULAR, MD_ALIGN_LEFT, 0, md_argb(128, 255, 255, 255), "均速");

    draw_mecha_shell(ctx, api, L.right_x, L.p_card_y, L.right_w, L.bot_card_h, panel_bg, panel_bd, 0, L.u);
    draw_mecha_accent(ctx, api, L.right_x, L.p_card_y, L.right_w, L.bot_card_h, hero_red, 0, L.u);

    st->need_full = 1;
}

static void maybe_restore(const GGBondState *st, MiniDashHostCtx *ctx,
                          const MiniDashHostApi *api, MiniDashRect r) {
    if (!st->skip_restore && api->restore_static_rect && r.w > 0 && r.h > 0) {
        api->restore_static_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

/*
 * 动态增量层（每帧调用）：
 * 仅对数据发生变化的分区调用 restore_static_rect + 重绘动态元素，
 * 并将对应的脏矩形写入 dirty_out 供车机 Gal2D::present_rects 局部刷新。
 */
static int ggbond_render_dynamic(void *state_ptr, MiniDashHostCtx *ctx,
                                 const MiniDashHostApi *api, const MiniDashTelemetry *t,
                                 MiniDashRect *dirty_out, int max_dirty) {
    if (!state_ptr || !t || !validate_host_api(api)) return -1;
    GGBondState *st = (GGBondState *)state_ptr;
    GGBondLayout L;
    compute_layout(t, &L);
    char buf[96];
    int dirty_count = 0;

    const uint32_t hero_red   = t->accent_primary ? t->accent_primary : md_argb(255, 230, 30, 42);
    const uint32_t gold       = t->accent_gold    ? t->accent_gold    : md_argb(255, 255, 208, 0);
    const char    *callsign   = t->callsign[0]    ? t->callsign       : "GG BOND · FIVE ELEMENTS";
    const uint32_t regen_cyan = md_argb(255, 41, 182, 246);
    const uint32_t alert_red  = md_argb(255, 255, 59, 48);
    const uint32_t warn_amber = md_argb(255, 255, 159, 10);
    const uint32_t ok_green   = md_argb(255, 50, 215, 75);
    const uint32_t white      = md_argb(255, 255, 255, 255);
    const uint32_t slate100   = md_argb(255, 241, 245, 249);
    const uint32_t slate50    = md_argb(255, 248, 250, 252);

    /* 状态阻尼与棒棒糖自转角 */
    float dt = t->dt_ms > 0 ? (float)t->dt_ms * 0.001f : 0.016f;
    float now_sec = (float)t->now_ms * 0.001f;
    float raw_speed = maxf(0.0f, t->speed_kmh);
    float raw_power = (float)t->power_w;
    float raw_soc   = clampf((float)t->soc_pct, 0.0f, 100.0f);

    if (!st->inited) {
        st->smooth_speed = raw_speed;
        st->smooth_power = raw_power;
        st->smooth_soc   = raw_soc;
        st->inited = 1;
    } else {
        st->smooth_speed = dampf(st->smooth_speed, raw_speed, 12.0f, dt);
        st->smooth_power = dampf(st->smooth_power, raw_power, 10.0f, dt);
        st->smooth_soc   = dampf(st->smooth_soc,   raw_soc,    8.0f, dt);
    }

    int is_charging    = (t->flags & MD_FLAG_CHARGING) != 0;
    int is_idle_parked = (t->gear == 0) && (st->smooth_speed < 0.05f) && (fabsf(st->smooth_power) < 5.0f) && !is_charging;
    float spin_rate = is_idle_parked
        ? 0.0f
        : (18.0f + minf(240.0f, st->smooth_speed * 2.2f + fabsf(st->smooth_power) * 0.02f));
    st->candy_deg = fmodf(st->candy_deg + spin_rate * dt, 360.0f);

    float scale_max   = maxf(40.0f, t->scale_max_kmh > 0.0f ? t->scale_max_kmh : 100.0f);
    float speed_ratio = clampf(st->smooth_speed / scale_max, 0.0f, 1.0f);
    float soc_ratio   = clampf(st->smooth_soc / 100.0f, 0.0f, 1.0f);

    int has_soc   = (t->flags & MD_FLAG_SOC_VALID) != 0;
    int has_power = (t->flags & MD_FLAG_POWER_VALID) != 0;
    int is_low    = has_soc && t->soc_pct <= 20;
    int is_warn   = has_soc && t->soc_pct > 20 && t->soc_pct <= 35;
    int is_regen  = has_power && t->power_w < -10;
    int is_fault  = (t->flags & MD_FLAG_FAULT) != 0;
    int is_cruise = (t->flags & MD_FLAG_CRUISE) != 0;
    int is_boost  = st->smooth_speed >= scale_max * 0.72f;
    int ble_on    = (t->flags & MD_FLAG_BLE_CONNECTED) != 0;
    int show_tire = (t->flags & MD_FLAG_SHOW_TIRE) != 0;
    int turn_l    = (t->flags & MD_FLAG_TURN_LEFT) != 0;
    int turn_r    = (t->flags & MD_FLAG_TURN_RIGHT) != 0;
    int blink_on  = ((t->now_ms / 400u) & 1u) == 0u;
    int hi_beam   = (t->flags & MD_FLAG_HIGH_BEAM) != 0;
    int lo_beam   = (t->flags & MD_FLAG_LOW_BEAM) != 0;
    int stand_on  = (t->flags & MD_FLAG_SIDE_STAND) != 0;
    int abs_err   = (t->flags & MD_FLAG_ABS_FAULT) != 0;
    int ready_on  = (t->flags & MD_FLAG_READY) != 0;
    float low_pulse = is_low ? (0.45f + 0.55f * (0.5f + 0.5f * sinf(now_sec * 8.0f))) : 1.0f;

    int force = st->need_full || ((t->flags & MD_FLAG_FORCE_REDRAW) != 0);

    /* ---------------- Zone 0: 顶部状态眉栏 ---------------- */
    int has_phone = (t->flags & MD_FLAG_PHONE_VALID) != 0;
    int has_date  = (t->date_month > 0 && t->date_day > 0);
    uint32_t turn_vis = (uint32_t)((turn_l ? (blink_on ? 2u : 1u) : 0u)
                                 | ((turn_r ? (blink_on ? 2u : 1u) : 0u) << 2));
    uint32_t top_telltales = (uint32_t)(hi_beam | (lo_beam << 1) | (stand_on << 2)
                                      | (abs_err << 3) | (is_charging << 4) | (ready_on << 5)
                                      | (has_phone << 6) | (has_date << 7));
    uint32_t k_top = 2166136261u;
    k_top = fnv1a_step(k_top, (uint32_t)(ble_on | ((t->flags & (MD_FLAG_RTC_VALID | MD_FLAG_PHONE_CHG)) << 1)));
    k_top = fnv1a_step(k_top, (turn_vis << 16) | top_telltales);
    k_top = fnv1a_step(k_top, ((uint32_t)t->clock_hour << 24) | ((uint32_t)t->clock_min << 16) | ((uint32_t)t->date_month << 8) | t->date_day);
    k_top = fnv1a_step(k_top, ((uint32_t)t->weekday << 8) | t->phone_batt_pct);
    k_top = fnv1a_str(k_top, callsign);

    if (force || k_top != st->key_top) {
        MiniDashRect rc = make_clamped_rect(0.0f, 0.0f, L.W, L.top_line_y - 2.0f, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        float top_mid_y = L.top_h * 0.52f;
        api->fill_circle(ctx, L.edge_l + 8.0f * L.u, top_mid_y, 4.5f * L.u, ble_on ? ok_green : gold);
        api->draw_text(ctx, L.edge_l + 19.0f * L.u, top_mid_y, 13.0f * L.u,
                       MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, slate100, ble_on ? "BLE" : "GPS");
        api->draw_text(ctx, L.edge_l + 54.0f * L.u, top_mid_y, 12.5f * L.u,
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1, md_with_alpha(gold, 210), callsign);

        if (turn_l) {
            draw_turn_arrow(ctx, api, L.mid_x - 84.0f * L.u, top_mid_y, -1, blink_on, L.u, ok_green);
        }

        if (t->flags & MD_FLAG_RTC_VALID) {
            snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned)t->clock_hour, (unsigned)t->clock_min);
        } else {
            snprintf(buf, sizeof(buf), "--:--");
        }
        api->draw_text(ctx, L.mid_x, top_mid_y, 26.0f * L.u, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, white, buf);

        if (turn_r) {
            draw_turn_arrow(ctx, api, L.mid_x + 84.0f * L.u, top_mid_y, 1, blink_on, L.u, ok_green);
        }

        float cursor_x = L.edge_r;
        float min_right_badge_x = L.mid_x + 108.0f * L.u;
        if (has_phone) {
            snprintf(buf, sizeof(buf), "手机 %u%%%s",
                     (unsigned)t->phone_batt_pct, (t->flags & MD_FLAG_PHONE_CHG) ? "+" : "");
            api->draw_text(ctx, cursor_x, top_mid_y, 13.5f * L.u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, slate100, buf);
            cursor_x -= api->measure_text_w(ctx, 13.5f * L.u, MD_FONT_BOLD, buf) + 12.0f * L.u;
        }
        if (has_date) {
            snprintf(buf, sizeof(buf), "%02u/%02u %s",
                     (unsigned)t->date_month, (unsigned)t->date_day, weekday_cn(t->weekday));
            api->draw_text(ctx, cursor_x, top_mid_y, 12.5f * L.u,
                           MD_FONT_REGULAR, MD_ALIGN_RIGHT, 1, md_argb(133, 255, 255, 255), buf);
            cursor_x -= api->measure_text_w(ctx, 12.5f * L.u, MD_FONT_REGULAR, buf) + 12.0f * L.u;
        }
        if (!has_phone && !has_date && ready_on) {
            cursor_x = draw_top_badge(ctx, api, cursor_x, top_mid_y, min_right_badge_x, L.u, ok_green, "READY");
        }
        if (abs_err) {
            cursor_x = draw_top_badge(ctx, api, cursor_x, top_mid_y, min_right_badge_x, L.u, alert_red, "ABS");
        }
        if (stand_on) {
            cursor_x = draw_top_badge(ctx, api, cursor_x, top_mid_y, min_right_badge_x, L.u, warn_amber, "边撑");
        }
        if (is_charging) {
            cursor_x = draw_top_badge(ctx, api, cursor_x, top_mid_y, min_right_badge_x, L.u, ok_green, "充电");
        }
        if (hi_beam) {
            cursor_x = draw_top_badge(ctx, api, cursor_x, top_mid_y, min_right_badge_x, L.u, md_argb(255, 56, 152, 255), "远光");
        } else if (lo_beam) {
            cursor_x = draw_top_badge(ctx, api, cursor_x, top_mid_y, min_right_badge_x, L.u, ok_green, "近光");
        }

        st->key_top = k_top;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    /* ---------------- Zone 1: 中央 270° 主表盘动态区 ---------------- */
    uint32_t k_dial = 2166136261u;
    k_dial = fnv1a_step(k_dial, float_bits(st->smooth_speed));
    k_dial = fnv1a_step(k_dial, float_bits(st->smooth_power));
    k_dial = fnv1a_step(k_dial, float_bits(st->smooth_soc));
    k_dial = fnv1a_step(k_dial, float_bits(scale_max));
    k_dial = fnv1a_step(k_dial, hero_red);
    k_dial = fnv1a_step(k_dial, gold);
    k_dial = fnv1a_step(k_dial, ((uint32_t)t->gear << 16) | ((uint32_t)t->driving_mode << 8)
                                | (uint32_t)((stand_on << 10) | (abs_err << 9) | (is_charging << 8)
                                             | (has_soc << 7) | (is_warn << 6) | (has_power << 5)
                                             | (is_fault << 4) | (is_cruise << 3)
                                             | (is_boost << 2) | (is_regen << 1) | is_low));

    if (force || k_dial != st->key_dial) {
        /*
         * 闭合包围盒：
         * - 横向覆盖左右外护弧 + AA 边沿
         * - 顶部覆盖 12 点钟头盔冠冕
         * - 底部完整覆盖内圈背光、主弧辉光、0/100 刻度与底部五灵锁胸章，确保零越界与零残影
         */
        float dial_half_w = L.dial_r + 29.0f * L.d_scale + 2.0f;
        float dial_top    = maxf(L.top_line_y + 2.0f, L.cy - L.dial_r - 29.0f * L.d_scale - 2.0f);
        float medal_r     = 35.0f * L.d_scale;
        float medal_y     = minf(L.body_bot - medal_r - 4.0f * L.sy, L.cy + 132.0f * L.d_scale);
        float dial_bot    = minf(L.bot_y - 2.0f,
                                 maxf(L.cy + L.dial_r + 24.0f * L.d_scale,
                                      medal_y + medal_r + 8.0f * L.d_scale));
        MiniDashRect rc   = make_clamped_rect(L.cx - dial_half_w, dial_top,
                                              dial_half_w * 2.0f, dial_bot - dial_top, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        /* 表盘内圈状态背光（完全收敛于 Zone 1 包围盒内，且绘制在底部胸章之下） */
        uint32_t inner_glow = is_low
            ? md_argb(46, 255, 59, 48)
            : (is_regen ? md_argb(38, 41, 182, 246)
                        : (is_boost ? md_argb(46, 230, 30, 42) : md_argb(18, 255, 208, 0)));
        api->draw_radial_glow(ctx, L.cx, L.cy, L.dial_r - 12.0f * L.d_scale, inner_glow);

        /* 双翼外护弧动态段（左 SOC / 右功率） */
        if (L.center_w + L.gap >= L.dial_r * 2.38f) {
            float outer_arc_r = L.dial_r + 22.0f * L.d_scale;
            if (has_soc && soc_ratio > 0.01f) {
                uint32_t soc_col = is_low ? alert_red : (is_warn ? warn_amber : gold);
                api->draw_arc(ctx, L.cx, L.cy, outer_arc_r, 5.0f * L.d_scale, 148.0f, 64.0f * soc_ratio, soc_col, 1);
            }
            float p_wing = clampf(fabsf(st->smooth_power) / 4500.0f, 0.0f, 1.0f);
            if (p_wing > 0.01f) {
                float span = 64.0f * p_wing;
                api->draw_arc(ctx, L.cx, L.cy, outer_arc_r, 5.0f * L.d_scale,
                              392.0f - span, span, is_regen ? regen_cyan : hero_red, 1);
            }
        }

        /* 激活速度环 + 外层辉光 + 末端五角星 + 顶冠重绘防遮挡 */
        const float start_deg = 135.0f;
        const float sweep_deg = 270.0f;
        float arc_w = 15.0f * L.d_scale;
        uint32_t active_arc_col = (is_fault || abs_err) ? alert_red : (is_boost ? hero_red : gold);
        if (speed_ratio > 0.005f) {
            float cur_sweep = sweep_deg * speed_ratio;
            api->draw_arc(ctx, L.cx, L.cy, L.dial_r, arc_w + 10.0f * L.d_scale, start_deg, cur_sweep,
                          md_with_alpha(active_arc_col, 48), 1);
            api->draw_arc(ctx, L.cx, L.cy, L.dial_r, arc_w, start_deg, cur_sweep, active_arc_col, 1);

            float tip_rad = DEG2RAD(start_deg + cur_sweep);
            draw_solid_star(ctx, api,
                            L.cx + cosf(tip_rad) * L.dial_r, L.cy + sinf(tip_rad) * L.dial_r,
                            8.5f * L.d_scale, 4.0f * L.d_scale,
                            white, md_argb(255, 16, 20, 31), 1.5f * L.d_scale);
        }
        draw_ggbond_crown(ctx, api, L.cx, L.cy - L.dial_r - 15.0f * L.d_scale, L.d_scale, hero_red, gold);

        /* 25 刻度线与动态点亮数字标尺 */
        const int total_ticks = 25;
        for (int i = 0; i <= total_ticks; ++i) {
            float frac = (float)i / (float)total_ticks;
            float rad = DEG2RAD(start_deg + sweep_deg * frac);
            int is_major = (i % 5) == 0;
            float r_outer = L.dial_r - 12.0f * L.d_scale;
            float r_inner = L.dial_r - (is_major ? 22.0f : 17.0f) * L.d_scale;
            int lit = frac <= speed_ratio + 0.002f;
            uint32_t tick_col = lit
                ? (frac >= 0.78f ? hero_red : gold)
                : (frac >= 0.78f ? md_with_alpha(hero_red, 115) : md_argb(61, 255, 255, 255));

            api->draw_line(ctx,
                           L.cx + cosf(rad) * r_inner, L.cy + sinf(rad) * r_inner,
                           L.cx + cosf(rad) * r_outer, L.cy + sinf(rad) * r_outer,
                           (is_major ? 2.4f : 1.2f) * L.d_scale, tick_col);

            if (is_major) {
                int val = (int)floorf((scale_max * (float)i) / (float)total_ticks + 0.5f);
                float num_r = L.dial_r - 36.0f * L.d_scale;
                snprintf(buf, sizeof(buf), "%d", val);
                api->draw_text(ctx, L.cx + cosf(rad) * num_r, L.cy + sinf(rad) * num_r,
                               maxf(9.0f, 11.5f * L.d_scale), MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                               lit ? slate50 : md_argb(97, 255, 255, 255), buf);
            }
        }

        /* 中央巨幅车速 + km/h */
        int speed_int = (int)floorf(st->smooth_speed + 0.5f);
        float speed_px = floorf(122.0f * L.d_scale + 0.5f);
        snprintf(buf, sizeof(buf), "%d", speed_int);
        if (is_boost) {
            api->draw_text(ctx, L.cx + 3.0f * L.d_scale, L.cy - 17.0f * L.d_scale, speed_px,
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, hero_red, buf);
        }
        api->draw_text(ctx, L.cx, L.cy - 20.0f * L.d_scale, speed_px,
                       MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, white, buf);
        api->draw_text(ctx, L.cx, L.cy + 38.0f * L.d_scale, 14.0f * L.d_scale,
                       MD_FONT_BOLD, MD_ALIGN_CENTER, 1, md_argb(133, 255, 255, 255), "km/h");

        /* 档位 / 边撑 / 充电 / 巡航 / 故障胶囊 */
        const char *gear_ch = (t->gear == 1) ? "D" : ((t->gear == 2) ? "R" : "P");
        const char *mode_cn = (t->driving_mode == 1) ? "运动"
                            : ((t->driving_mode == 2) ? "街道"
                            : ((t->driving_mode == 3) ? "助力" : "经济"));
        if (is_fault || abs_err) snprintf(buf, sizeof(buf), "车辆故障告警");
        else if (stand_on)       snprintf(buf, sizeof(buf), "边撑未收 · P");
        else if (is_charging)    snprintf(buf, sizeof(buf), "充电中");
        else if (is_cruise)      snprintf(buf, sizeof(buf), "定速巡航 · %s", gear_ch);
        else if (t->gear == 0)   snprintf(buf, sizeof(buf), "P · 驻车");
        else                     snprintf(buf, sizeof(buf), "%s · %s", gear_ch, mode_cn);

        float pill_w = 128.0f * L.d_scale;
        float pill_h = 28.0f * L.d_scale;
        float pill_y = L.cy + 55.0f * L.d_scale;
        float pill_r = pill_h * 0.5f;

        if (is_fault || abs_err) {
            api->fill_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, alert_red);
            api->draw_text(ctx, L.cx, pill_y + pill_h * 0.5f, 13.5f * L.d_scale,
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, white, buf);
        } else if (stand_on) {
            api->fill_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, md_with_alpha(warn_amber, 56));
            api->stroke_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, 1.5f * L.d_scale, warn_amber);
            api->draw_text(ctx, L.cx, pill_y + pill_h * 0.5f, 13.5f * L.d_scale,
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, warn_amber, buf);
        } else if (is_charging) {
            api->fill_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, md_with_alpha(ok_green, 56));
            api->stroke_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, 1.5f * L.d_scale, ok_green);
            api->draw_text(ctx, L.cx, pill_y + pill_h * 0.5f, 13.5f * L.d_scale,
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, ok_green, buf);
        } else if (is_cruise) {
            api->fill_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, md_with_alpha(regen_cyan, 56));
            api->stroke_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, 1.5f * L.d_scale, regen_cyan);
            api->draw_text(ctx, L.cx, pill_y + pill_h * 0.5f, 13.5f * L.d_scale,
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, regen_cyan, buf);
        } else {
            api->fill_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, md_with_alpha(hero_red, 46));
            api->stroke_round_rect(ctx, L.cx - pill_w * 0.5f, pill_y, pill_w, pill_h, pill_r, 1.4f * L.d_scale, gold);
            api->draw_text(ctx, L.cx, pill_y + pill_h * 0.5f, 14.0f * L.d_scale,
                           MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, gold, buf);
        }

        /* 底部 90° 缺口五灵锁胸章（置于内圈背光之上，避免 Alpha 累加泛白） */
        draw_hero_medal(st, ctx, api, &L, hero_red, gold);

        st->key_dial = k_dial;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    /* ---------------- Zone 2: 左上电量卡片 ---------------- */
    uint8_t soc_alpha = (uint8_t)(clampf(low_pulse, 0.0f, 1.0f) * 255.0f);
    uint32_t k_soc = 2166136261u;
    k_soc = fnv1a_step(k_soc, (uint32_t)(has_soc ? t->soc_pct : -1));
    k_soc = fnv1a_step(k_soc, (uint32_t)(int)floorf(t->batt_voltage_v * 10.0f + 0.5f));
    k_soc = fnv1a_step(k_soc, (uint32_t)((t->flags & MD_FLAG_RANGE_VALID) ? (int)floorf(t->range_km + 0.5f) : -1));
    k_soc = fnv1a_step(k_soc, (uint32_t)soc_alpha | ((uint32_t)is_low << 8) | ((uint32_t)is_warn << 9));
    k_soc = fnv1a_step(k_soc, float_bits(st->smooth_soc));
    k_soc = fnv1a_step(k_soc, hero_red);
    k_soc = fnv1a_step(k_soc, gold);

    if (force || k_soc != st->key_soc) {
        MiniDashRect rc = make_clamped_rect(L.left_x - 3.0f, L.b_card_y - 3.0f,
                                            L.left_w + 6.0f, L.top_card_h + 6.0f, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        uint32_t soc_accent = is_low ? alert_red : (is_warn ? warn_amber : gold);
        draw_mecha_accent(ctx, api, L.left_x, L.b_card_y, L.left_w, L.top_card_h, soc_accent, 1, L.u);

        api->draw_text(ctx, L.bar_x, L.b_card_y + L.top_card_h * 0.09f, maxf(10.5f, 12.5f * L.u),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                       is_low ? alert_red : md_argb(148, 255, 255, 255),
                       is_low ? "低电量告警" : "剩余电量");
        snprintf(buf, sizeof(buf), "%.1f V", t->batt_voltage_v);
        api->draw_text(ctx, L.left_x + L.left_w - L.l_pad * 0.85f, L.b_card_y + L.top_card_h * 0.09f,
                       maxf(11.0f, 13.5f * L.u), MD_FONT_BOLD, MD_ALIGN_RIGHT, 0,
                       md_argb(199, 255, 255, 255), buf);

        if (has_soc) snprintf(buf, sizeof(buf), "%d%%", (int)t->soc_pct);
        else         snprintf(buf, sizeof(buf), "--%%");
        api->draw_text(ctx, L.bar_x, L.b_card_y + L.top_card_h * 0.21f,
                       floorf(minf(50.0f * L.sy, 52.0f * L.l_scale) + 0.5f),
                       MD_FONT_HEAVY, MD_ALIGN_LEFT, 0,
                       md_with_alpha(is_low ? alert_red : white, soc_alpha), buf);

        const int cells = 10;
        float cell_gap = maxf(2.5f, 4.0f * L.l_scale);
        float cell_w = (L.bar_w - cell_gap * (float)(cells - 1)) / (float)cells;
        float cell_y = L.b_card_y + L.top_card_h * 0.57f;
        for (int i = 0; i < cells; ++i) {
            int lit = has_soc && (((float)i + 0.4f) / (float)cells <= soc_ratio);
            uint32_t c_col = !lit ? md_argb(26, 255, 255, 255)
                                  : (is_low ? alert_red : (i < 2 ? hero_red : gold));
            api->fill_round_rect(ctx, L.bar_x + (float)i * (cell_w + cell_gap), cell_y, cell_w, L.cell_h, 2.0f * L.u, c_col);
        }

        if (t->flags & MD_FLAG_RANGE_VALID) snprintf(buf, sizeof(buf), "%d km", (int)floorf(t->range_km + 0.5f));
        else                                snprintf(buf, sizeof(buf), "-- km");
        api->draw_text(ctx, L.left_x + L.left_w - L.l_pad * 0.85f, L.b_card_y + L.top_card_h * 0.84f,
                       floorf(minf(26.0f * L.sy, 28.0f * L.l_scale) + 0.5f),
                       MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1, gold, buf);

        st->key_soc = k_soc;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    /* ---------------- Zone 3: 左下功率卡片 ---------------- */
    uint32_t k_pwr = 2166136261u;
    k_pwr = fnv1a_step(k_pwr, (uint32_t)(has_power ? t->power_w : -999999));
    k_pwr = fnv1a_step(k_pwr, float_bits(st->smooth_power));
    k_pwr = fnv1a_step(k_pwr, (uint32_t)t->peak_power_w);
    k_pwr = fnv1a_step(k_pwr, float_bits(t->batt_current_a));
    k_pwr = fnv1a_step(k_pwr, float_bits(st->candy_deg));
    k_pwr = fnv1a_step(k_pwr, (uint32_t)is_regen);
    k_pwr = fnv1a_step(k_pwr, hero_red);
    k_pwr = fnv1a_step(k_pwr, gold);

    if (force || k_pwr != st->key_power) {
        MiniDashRect rc = make_clamped_rect(L.left_x - 3.0f, L.p_card_y - 3.0f,
                                            L.left_w + 6.0f, L.bot_card_h + 6.0f, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        draw_mecha_accent(ctx, api, L.left_x, L.p_card_y, L.left_w, L.bot_card_h,
                          is_regen ? regen_cyan : hero_red, 1, L.u);

        api->draw_text(ctx, L.bar_x, L.p_card_y + L.bot_card_h * 0.09f, maxf(10.5f, 12.5f * L.u),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                       is_regen ? regen_cyan : md_argb(148, 255, 255, 255),
                       is_regen ? "能量回充" : "实时功率");
        draw_mini_lollipop(ctx, api, L.left_x + L.left_w - L.l_pad - 6.0f * L.u,
                           L.p_card_y + L.bot_card_h * 0.14f, 10.5f * L.u,
                           st->candy_deg, is_regen ? regen_cyan : hero_red, gold);

        format_power_text(buf, sizeof(buf), t->power_w, has_power);
        api->draw_text(ctx, L.bar_x, L.p_card_y + L.bot_card_h * 0.22f,
                       floorf(minf(44.0f * L.sy, 46.0f * L.l_scale) + 0.5f),
                       MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, is_regen ? regen_cyan : white, buf);

        float p_bar_y = L.p_card_y + L.bot_card_h * 0.58f;
        float zero_x  = L.bar_x + L.bar_w * 0.28f;
        api->fill_round_rect(ctx, L.bar_x, p_bar_y, L.bar_w, L.cell_h, 2.0f * L.u, md_argb(26, 255, 255, 255));
        if (st->smooth_power < -10.0f) {
            float rw = (zero_x - L.bar_x) * clampf(fabsf(st->smooth_power) / 1500.0f, 0.0f, 1.0f);
            api->fill_round_rect(ctx, zero_x - rw, p_bar_y, rw, L.cell_h, 2.0f * L.u, regen_cyan);
        } else if (st->smooth_power > 10.0f) {
            float ow = (L.bar_x + L.bar_w - zero_x) * clampf(st->smooth_power / 4500.0f, 0.0f, 1.0f);
            api->fill_grad_h(ctx, zero_x, p_bar_y, ow, L.cell_h, 2.0f * L.u, gold, hero_red);
        }
        api->draw_line(ctx, zero_x, p_bar_y - 3.0f * L.sy, zero_x, p_bar_y + L.cell_h + 3.0f * L.sy,
                       1.5f * L.u, md_argb(166, 255, 255, 255));

        float p_foot_y = L.p_card_y + L.bot_card_h * 0.85f;
        snprintf(buf, sizeof(buf), "峰值 %.1f kW", (float)t->peak_power_w / 1000.0f);
        api->draw_text(ctx, L.bar_x, p_foot_y, maxf(11.0f, 13.5f * L.u),
                       MD_FONT_REGULAR, MD_ALIGN_LEFT, 1, md_argb(173, 255, 255, 255), buf);
        snprintf(buf, sizeof(buf), "%.1f A", t->batt_current_a);
        api->draw_text(ctx, L.left_x + L.left_w - L.l_pad * 0.85f, p_foot_y, maxf(11.0f, 14.0f * L.u),
                       MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, md_argb(199, 255, 255, 255), buf);

        st->key_power = k_pwr;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    /* ---------------- Zone 4: 右上里程卡片 ---------------- */
    uint32_t k_trip = 2166136261u;
    k_trip = fnv1a_step(k_trip, (uint32_t)(int)floorf(t->trip_km * 10.0f + 0.5f));
    k_trip = fnv1a_step(k_trip, (uint32_t)(t->trip_duration_sec / 60));
    k_trip = fnv1a_step(k_trip, (uint32_t)(int)floorf(t->max_speed_kmh + 0.5f));
    k_trip = fnv1a_step(k_trip, (uint32_t)(int)floorf(t->avg_speed_kmh + 0.5f));

    if (force || k_trip != st->key_trip) {
        MiniDashRect rc = make_clamped_rect(L.right_x + 4.0f, L.body_top + 4.0f,
                                            L.right_w - 8.0f, L.top_card_h - 8.0f, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        format_duration_text(buf, sizeof(buf), t->trip_duration_sec);
        api->draw_text(ctx, L.right_x + L.right_w - L.r_pad, L.body_top + L.top_card_h * 0.09f,
                       maxf(10.5f, 13.0f * L.u), MD_FONT_BOLD, MD_ALIGN_RIGHT, 0, md_argb(191, 255, 255, 255), buf);

        snprintf(buf, sizeof(buf), "%.1f", t->trip_km);
        float trip_px = floorf(minf(48.0f * L.sy, 50.0f * L.r_scale) + 0.5f);
        api->draw_text(ctx, L.right_x + L.r_pad, L.body_top + L.top_card_h * 0.22f, trip_px,
                       MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, white, buf);
        float trip_w = api->measure_text_w(ctx, trip_px, MD_FONT_HEAVY, buf);
        api->draw_text(ctx, L.right_x + L.r_pad + 6.0f * L.u + trip_w, L.body_top + L.top_card_h * 0.37f,
                       maxf(12.0f, 16.0f * L.r_scale), MD_FONT_BOLD, MD_ALIGN_LEFT, 0, md_argb(148, 255, 255, 255), "km");

        float r_div_y = L.body_top + L.top_card_h * 0.62f;
        float stat_px = floorf(minf(20.0f * L.sy, 21.0f * L.r_scale) + 0.5f);
        snprintf(buf, sizeof(buf), "%d km/h", (int)floorf(t->max_speed_kmh + 0.5f));
        api->draw_text(ctx, L.right_x + L.r_pad, r_div_y + 26.0f * L.sy, stat_px,
                       MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, slate50, buf);
        snprintf(buf, sizeof(buf), "%d km/h", (int)floorf(t->avg_speed_kmh + 0.5f));
        api->draw_text(ctx, L.right_x + L.right_w * 0.5f + 12.0f * L.r_scale, r_div_y + 26.0f * L.sy, stat_px,
                       MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, slate50, buf);

        st->key_trip = k_trip;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    /* ---------------- Zone 5: 右下双轮胎压 / 姿态卡片 ---------------- */
    int lean_ok = ((t->flags & MD_FLAG_LEAN_VALID) != 0) || (fabsf(t->lean_deg) > 0.05f);
    int ctrl_ok = (((t->flags & MD_FLAG_CTRL_TEMP_VALID) != 0) || (t->controller_temp_c != 0))
               && (t->controller_temp_c > -80);
    uint32_t k_tpms = 2166136261u;
    k_tpms = fnv1a_step(k_tpms, (uint32_t)(show_tire | ((t->flags & (MD_FLAG_TPMS_F_VALID | MD_FLAG_TPMS_R_VALID)) << 1)
                                           | (lean_ok << 6) | (ctrl_ok << 7)));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)(int)floorf(t->front_bar * 10.0f + 0.5f));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)(int)floorf(t->rear_bar * 10.0f + 0.5f));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)((t->front_temp_c << 16) ^ t->rear_temp_c));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)(((lean_ok ? (int)floorf(fabsf(t->lean_deg) + 0.5f) : -1) << 16)
                                           ^ (ctrl_ok ? t->controller_temp_c : -999)));

    if (force || k_tpms != st->key_tpms) {
        MiniDashRect rc = make_clamped_rect(L.right_x + 4.0f, L.p_card_y + 4.0f,
                                            L.right_w - 8.0f, L.bot_card_h - 8.0f, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        if (show_tire) {
            int f_ok   = (t->flags & MD_FLAG_TPMS_F_VALID) != 0;
            int r_ok   = (t->flags & MD_FLAG_TPMS_R_VALID) != 0;
            int f_warn = f_ok && (t->front_bar < 1.8f || t->front_bar > 3.2f);
            int r_warn = r_ok && (t->rear_bar  < 1.8f || t->rear_bar  > 3.2f);

            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.09f, maxf(10.5f, 12.5f * L.u),
                           MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                           (f_warn || r_warn) ? alert_red : md_argb(148, 255, 255, 255), "双轮胎压监测");
            api->draw_text(ctx, L.right_x + L.right_w - L.r_pad, L.p_card_y + L.bot_card_h * 0.09f, maxf(10.0f, 12.0f * L.u),
                           MD_FONT_HEAVY, MD_ALIGN_RIGHT, 0, gold, "BAR");

            float mid_tire_x = L.right_x + L.right_w * 0.5f;
            api->fill_round_rect(ctx, mid_tire_x - 3.0f * L.u, L.p_card_y + L.bot_card_h * 0.29f,
                                 6.0f * L.u, 22.0f * L.sy, 3.0f * L.u, f_warn ? alert_red : gold);
            api->draw_line(ctx, mid_tire_x, L.p_card_y + L.bot_card_h * 0.45f,
                           mid_tire_x, L.p_card_y + L.bot_card_h * 0.67f, 2.0f * L.u, md_argb(46, 255, 255, 255));
            api->fill_round_rect(ctx, mid_tire_x - 3.0f * L.u, L.p_card_y + L.bot_card_h * 0.70f,
                                 6.0f * L.u, 22.0f * L.sy, 3.0f * L.u, r_warn ? alert_red : gold);

            float tire_px = floorf(minf(38.0f * L.sy, 40.0f * L.r_scale) + 0.5f);
            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.28f, maxf(10.0f, 12.0f * L.u),
                           MD_FONT_REGULAR, MD_ALIGN_LEFT, 0, md_argb(133, 255, 255, 255), "前轮");
            if (f_ok) snprintf(buf, sizeof(buf), "%.1f", t->front_bar);
            else      snprintf(buf, sizeof(buf), "--");
            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.40f, tire_px,
                           MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, f_warn ? alert_red : white, buf);
            if (f_ok) snprintf(buf, sizeof(buf), "%d°C", (int)t->front_temp_c);
            else      snprintf(buf, sizeof(buf), "--°C");
            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.70f, maxf(11.0f, 13.5f * L.u),
                           MD_FONT_BOLD, MD_ALIGN_LEFT, 0, md_argb(158, 255, 255, 255), buf);

            float rx_col = mid_tire_x + 18.0f * L.r_scale;
            api->draw_text(ctx, rx_col, L.p_card_y + L.bot_card_h * 0.28f, maxf(10.0f, 12.0f * L.u),
                           MD_FONT_REGULAR, MD_ALIGN_LEFT, 0, md_argb(133, 255, 255, 255), "后轮");
            if (r_ok) snprintf(buf, sizeof(buf), "%.1f", t->rear_bar);
            else      snprintf(buf, sizeof(buf), "--");
            api->draw_text(ctx, rx_col, L.p_card_y + L.bot_card_h * 0.40f, tire_px,
                           MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, r_warn ? alert_red : white, buf);
            if (r_ok) snprintf(buf, sizeof(buf), "%d°C", (int)t->rear_temp_c);
            else      snprintf(buf, sizeof(buf), "--°C");
            api->draw_text(ctx, rx_col, L.p_card_y + L.bot_card_h * 0.70f, maxf(11.0f, 13.5f * L.u),
                           MD_FONT_BOLD, MD_ALIGN_LEFT, 0, md_argb(158, 255, 255, 255), buf);
        } else {
            float sub_px = floorf(minf(36.0f * L.sy, 38.0f * L.r_scale) + 0.5f);
            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.09f, maxf(10.5f, 12.5f * L.u),
                           MD_FONT_BOLD, MD_ALIGN_LEFT, 0, md_argb(148, 255, 255, 255), "骑行姿态与控制器");
            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.30f, maxf(10.0f, 12.0f * L.u),
                           MD_FONT_REGULAR, MD_ALIGN_LEFT, 0, md_argb(133, 255, 255, 255), "倾角");
            if (lean_ok) snprintf(buf, sizeof(buf), "%d°", (int)floorf(fabsf(t->lean_deg) + 0.5f));
            else         snprintf(buf, sizeof(buf), "--°");
            api->draw_text(ctx, L.right_x + L.r_pad, L.p_card_y + L.bot_card_h * 0.44f, sub_px,
                           MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, white, buf);
            api->draw_text(ctx, L.right_x + L.right_w * 0.5f + 10.0f * L.r_scale, L.p_card_y + L.bot_card_h * 0.30f,
                           maxf(10.0f, 12.0f * L.u), MD_FONT_REGULAR, MD_ALIGN_LEFT, 0, md_argb(133, 255, 255, 255), "电控温度");
            if (ctrl_ok) snprintf(buf, sizeof(buf), "%d°C", (int)t->controller_temp_c);
            else         snprintf(buf, sizeof(buf), "--°C");
            api->draw_text(ctx, L.right_x + L.right_w * 0.5f + 10.0f * L.r_scale, L.p_card_y + L.bot_card_h * 0.44f,
                           sub_px, MD_FONT_HEAVY, MD_ALIGN_LEFT, 0, white, buf);
        }

        st->key_tpms = k_tpms;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    /* ---------------- Zone 6: 底部车况通栏 ---------------- */
    int m_temp_ok = (t->motor_temp_c > -80);
    int b_temp_ok = (t->batt_temp_c > -39.5f);
    int vdiff_ok  = ((t->flags & MD_FLAG_VDIFF_VALID) != 0) || (t->batt_vdiff_v > 0.0005f);
    int m_temp_q  = m_temp_ok ? t->motor_temp_c : -999;
    int b_temp_q  = b_temp_ok ? (int)floorf(t->batt_temp_c + 0.5f) : -999;
    int vdiff_q   = vdiff_ok  ? (int)floorf(t->batt_vdiff_v * 1000.0f + 0.5f) : -1;

    uint32_t k_bot = 2166136261u;
    k_bot = fnv1a_step(k_bot, (uint32_t)(int)floorf(t->odo_km + 0.5f));
    k_bot = fnv1a_step(k_bot, (uint32_t)(((m_temp_q + 200) << 16) ^ (b_temp_q + 200)));
    k_bot = fnv1a_step(k_bot, (uint32_t)vdiff_q ^ (uint32_t)((m_temp_ok << 24) | (b_temp_ok << 25) | (vdiff_ok << 26)));
    k_bot = fnv1a_step(k_bot, (uint32_t)((t->flags & MD_FLAG_HDG_VALID) ? t->heading_deg : -1));

    if (force || k_bot != st->key_bot) {
        MiniDashRect rc = make_clamped_rect(0.0f, L.bot_y + 2.0f, L.W, L.bot_h - 2.0f, L.W, L.H);
        maybe_restore(st, ctx, api, rc);

        float foot_y = L.bot_y + L.bot_h * 0.5f;
        snprintf(buf, sizeof(buf), "总里程 %d km", (int)floorf(t->odo_km + 0.5f));
        api->draw_text(ctx, L.edge_l, foot_y, 13.5f * L.u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       md_argb(191, 255, 255, 255), buf);

        char m_str[20], b_str[20], v_str[20];
        if (m_temp_ok) snprintf(m_str, sizeof(m_str), "%d°C", (int)t->motor_temp_c);
        else           snprintf(m_str, sizeof(m_str), "--°C");
        if (b_temp_ok) snprintf(b_str, sizeof(b_str), "%d°C", (int)floorf(t->batt_temp_c + 0.5f));
        else           snprintf(b_str, sizeof(b_str), "--°C");
        if (vdiff_ok)  snprintf(v_str, sizeof(v_str), "%d mV", vdiff_q);
        else           snprintf(v_str, sizeof(v_str), "--");

        snprintf(buf, sizeof(buf), "电机 %s     电池 %s     压差 %s", m_str, b_str, v_str);
        api->draw_text(ctx, L.mid_x, foot_y, 13.5f * L.u, MD_FONT_REGULAR, MD_ALIGN_CENTER, 1,
                       md_argb(158, 255, 255, 255), buf);

        if (t->flags & MD_FLAG_HDG_VALID) {
            snprintf(buf, sizeof(buf), "航向 %s %d°", compass_dir(t->heading_deg), (int)t->heading_deg);
        } else {
            snprintf(buf, sizeof(buf), "航向 --");
        }
        api->draw_text(ctx, L.edge_r, foot_y, 13.5f * L.u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       md_argb(191, 255, 255, 255), buf);

        st->key_bot = k_bot;
        push_dirty(dirty_out, &dirty_count, max_dirty, rc);
    }

    st->need_full = 0;
    return dirty_count;
}

static void ggbond_render_full(void *state_ptr, MiniDashHostCtx *ctx,
                               const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    GGBondState *st = (GGBondState *)state_ptr;
    ggbond_render_static(st, ctx, api, t);
    st->skip_restore = 1;
    ggbond_render_dynamic(st, ctx, api, t, NULL, 0);
    st->skip_restore = 0;
}

static const MiniDashThemePlugin kGGBondPlugin = {
    MINIDASH_PLUGIN_ABI_VERSION,
    "ggbond",
    "猪猪侠 · 五灵超星",
    (uint32_t)sizeof(GGBondState),
    ggbond_init,
    ggbond_render_static,
    ggbond_render_dynamic,
    ggbond_render_full
};

MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver) {
    if (host_abi_ver != MINIDASH_PLUGIN_ABI_VERSION) {
        return NULL;
    }
    return &kGGBondPlugin;
}
