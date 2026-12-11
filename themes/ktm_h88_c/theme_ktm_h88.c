/*
 * KTM H88 · KISKA 竞速座舱 (com.zeewho.style.ktm-h88 v1.0.5) — 纯 C99 零堆分配布局插件 (ABI v2)
 *
 * 移植自 zeewho-labs/themes/themes/com.zeewho.style.ktm-h88/theme.js (v1.0.5)
 * - 零 malloc / free，全部运行状态、模式切换 VFX 状态机与 8 分区脏矩形缓存存放在固定结构体 KtmH88State 中
 * - 支持静态层缓存 (on_render_static) + 8 无重叠分区脏矩形增量刷新 (on_render_dynamic)
 * - 完整复刻 KISKA 斜杠零切角竞速字形引擎 (0..9, N, D, P, R, S, A, -)、
 *   H88 公路线性主表、990 RC R 赛道对称双翼 ([RCR])、电驱功率带 ([PWR])、
 *   标准三档配色 (SPORT 竞速橙 / STREET 钛白 / ECO 经济绿) 与
 *   KISKA 原生骑行模式切换全屏动画（实景底图、极核 AE5 / KTM 街车、骑手掠过）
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

/* ---------------- Pre-Triangulated KISKA Chamfered & Slashed-Zero Vector Glyphs ---------------- */

typedef struct { uint8_t x0, y0, x1, y1, x2, y2; } KiskaTriU8;
typedef struct { uint8_t x0, y0, x1, y1; } KiskaSegU8;
typedef struct { uint8_t x, y; } KiskaPtU8;
typedef struct { uint16_t pt_off; uint8_t pt_cnt; } KiskaRingSpan;
typedef struct {
    char     ch;
    uint16_t tri_off;
    uint8_t  tri_cnt;
    uint16_t seam_off;
    uint8_t  seam_cnt;
    uint8_t  ring_off;
    uint8_t  ring_cnt;
} KiskaGlyphMeta;

static const KiskaTriU8 kKiskaTris[268] = {
    { 76,  0,  96, 16,  76, 22},
    { 76, 22,  96, 16,  96, 84},
    { 76, 78,  76, 22,  96, 84},
    { 76, 78,  96, 84,  76,100},
    { 24,100,   4, 84,   4, 16},
    {  4, 16,  24,  0,  76,  0},
    { 73, 81,  76, 78,  76,100},
    { 73, 81,  76,100,  24,100},
    { 27, 81,  73, 81,  24,100},
    { 24, 78,  27, 81,  24,100},
    { 76,  0,  76, 22,  73, 19},
    { 76,  0,  73, 19,  27, 19},
    {  4, 16,  76,  0,  27, 19},
    {  4, 16,  27, 19,  24, 22},
    {  4, 16,  24, 22,  24, 78},
    { 24, 78,  24,100,   4, 16},
    { 36, 82,  23, 82,  23, 68},
    { 64, 18,  77, 18,  77, 32},
    { 23, 68,  64, 18,  77, 32},
    { 23, 68,  77, 32,  36, 82},
    { 64, 83,  85, 83,  85,100},
    { 18,100,  18, 83,  43, 83},
    { 43, 21,  24, 31,  15, 18},
    { 43, 21,  15, 18,  44,  0},
    { 43, 21,  44,  0,  64,  0},
    { 85,100,  18,100,  43, 83},
    { 43, 21,  64,  0,  64, 83},
    { 43, 83,  43, 21,  64, 83},
    { 64, 83,  85,100,  43, 83},
    { 29, 17,  20, 31,   6, 22},
    {  6, 22,  22,  0,  29, 17},
    { 33, 83,  94, 83,  94,100},
    {  8,100,   8, 76,  22, 65},
    {  8,100,  22, 65,  33, 83},
    { 94,100,   8,100,  33, 83},
    { 77,  0,  94, 14,  68, 17},
    { 22,  0,  77,  0,  29, 17},
    { 77,  0,  68, 17,  29, 17},
    { 68, 17,  94, 14,  74, 21},
    { 74, 21,  94, 14,  74, 33},
    { 74, 33,  94, 14,  79, 54},
    { 94, 14,  94, 42,  79, 54},
    { 68, 38,  74, 33,  79, 54},
    { 33, 83,  22, 65,  68, 38},
    { 79, 54,  33, 83,  68, 38},
    { 20, 27,   6, 14,  22,  0},
    { 22,100,   6, 86,  20, 73},
    { 22,  0,  29, 17,  20, 27},
    { 22,100,  20, 73,  29, 83},
    { 22,  0,  78,  0,  29, 17},
    { 78,  0,  69, 17,  29, 17},
    { 78,  0,  94, 14,  69, 17},
    { 78,100,  22,100,  29, 83},
    { 78,100,  29, 83,  69, 83},
    { 94, 86,  78,100,  69, 83},
    { 69, 17,  94, 14,  94, 37},
    { 94, 60,  94, 86,  69, 83},
    { 69, 17,  94, 37,  74, 22},
    { 74, 22,  94, 37,  81, 49},
    { 68, 57,  34, 57,  34, 41},
    { 34, 41,  68, 41,  68, 57},
    { 68, 41,  74, 36,  68, 57},
    { 74, 36,  74, 22,  81, 49},
    { 74, 62,  68, 57,  74, 36},
    { 74, 62,  74, 36,  81, 49},
    { 74, 62,  81, 49,  94, 60},
    { 74, 78,  74, 62,  94, 60},
    { 94, 60,  69, 83,  74, 78},
    { 54,  0,  77,  0,  57, 22},
    { 77, 79,  77,100,  57,100},
    { 77, 79,  57,100,  57, 79},
    { 77, 62,  95, 62,  95, 79},
    { 77, 62,  95, 79,  77, 79},
    { 77, 62,  77, 79,  57, 79},
    { 57, 22,  77,  0,  77, 62},
    { 57, 62,  57, 22,  77, 62},
    { 57, 62,  77, 62,  57, 79},
    { 28, 62,  57, 62,  57, 79},
    { 28, 62,  57, 79,   6, 79},
    { 28, 62,   6, 79,   6, 62},
    { 57, 22,  28, 62,   6, 62},
    { 54,  0,  57, 22,   6, 62},
    { 22,100,   6, 86,  20, 73},
    { 22,100,  20, 73,  29, 83},
    { 22,100,  29, 83,  68, 83},
    { 78,100,  22,100,  68, 83},
    { 94, 86,  78,100,  68, 83},
    { 90,  0,  90, 17,  32, 17},
    { 78, 39,  94, 53,  94, 86},
    { 12,  0,  90,  0,  32, 17},
    { 12, 54,  12,  0,  32, 17},
    { 12, 54,  32, 17,  32, 39},
    { 68, 54,  12, 54,  32, 39},
    { 68, 54,  32, 39,  78, 39},
    { 74, 59,  68, 54,  78, 39},
    { 74, 59,  78, 39,  94, 86},
    { 74, 78,  74, 59,  94, 86},
    { 94, 86,  68, 83,  74, 78},
    { 78, 42,  94, 55,  74, 61},
    { 80,  0,  92, 12,  78, 24},
    { 74, 61,  94, 55,  94, 86},
    { 74, 61,  94, 86,  78,100},
    { 80,  0,  78, 24,  71, 17},
    { 26,  0,  80,  0,  71, 17},
    { 26,  0,  71, 17,  31, 17},
    {  6, 15,  26,  0,  31, 17},
    {  6, 15,  31, 17,  25, 22},
    {  6, 15,  25, 22,  25, 42},
    {  6, 86,   6, 15,  25, 42},
    { 22,100,   6, 86,  25, 42},
    { 78, 42,  74, 61,  71, 58},
    { 25, 42,  78, 42,  71, 58},
    { 25, 42,  71, 58,  27, 58},
    { 25, 42,  27, 58,  25, 61},
    { 74, 80,  74, 61,  78,100},
    { 71, 83,  74, 80,  78,100},
    { 71, 83,  78,100,  22,100},
    { 27, 83,  71, 83,  22,100},
    { 25, 80,  27, 83,  22,100},
    { 25, 61,  25, 80,  22,100},
    { 25, 42,  25, 61,  22,100},
    { 69, 17,  10, 17,  10,  0},
    { 69, 17,  10,  0,  92,  0},
    { 69, 17,  92,  0,  92, 17},
    { 69, 17,  92, 17,  51,100},
    { 51,100,  29,100,  69, 17},
    { 77,  0,  93, 13,  74, 19},
    { 74, 19,  93, 13,  93, 39},
    { 82, 49,  94, 59,  75, 59},
    { 74, 39,  74, 19,  93, 39},
    { 74, 39,  93, 39,  82, 49},
    { 75, 81,  75, 59,  94, 59},
    { 75, 81,  94, 59,  94, 86},
    { 75, 81,  94, 86,  77,100},
    { 74, 39,  82, 49,  75, 59},
    {  7, 39,   7, 13,  23,  0},
    { 23,100,   6, 86,   6, 59},
    { 23,100,   6, 59,  18, 49},
    { 18, 49,   7, 39,  23,  0},
    { 77,  0,  74, 19,  72, 17},
    { 23,  0,  77,  0,  72, 17},
    { 23,  0,  72, 17,  28, 17},
    { 23,  0,  28, 17,  26, 19},
    { 18, 49,  23,  0,  26, 19},
    { 18, 49,  26, 19,  26, 39},
    { 18, 49,  26, 39,  28, 41},
    { 18, 49,  28, 41,  72, 41},
    { 73, 83,  75, 81,  77,100},
    { 73, 83,  77,100,  23,100},
    { 27, 83,  73, 83,  23,100},
    { 25, 81,  27, 83,  23,100},
    { 72, 41,  74, 39,  75, 59},
    { 72, 41,  75, 59,  73, 57},
    { 72, 41,  73, 57,  27, 57},
    { 18, 49,  72, 41,  27, 57},
    { 18, 49,  27, 57,  25, 59},
    { 18, 49,  25, 59,  25, 81},
    { 25, 81,  23,100,  18, 49},
    { 78,  0,  94, 14,  75, 20},
    { 20,100,   8, 88,  22, 76},
    { 75, 39,  75, 20,  94, 14},
    { 20,100,  22, 76,  29, 83},
    { 74,100,  20,100,  29, 83},
    { 74,100,  29, 83,  69, 83},
    { 94, 85,  74,100,  69, 83},
    { 75, 39,  94, 14,  94, 85},
    { 22, 58,   6, 45,   6, 14},
    { 22, 58,   6, 14,  22,  0},
    { 94, 85,  69, 83,  75, 78},
    { 94, 85,  75, 78,  75, 58},
    { 75, 39,  94, 85,  75, 58},
    { 78,  0,  75, 20,  73, 17},
    { 22,  0,  78,  0,  73, 17},
    { 22,  0,  73, 17,  27, 17},
    { 22,  0,  27, 17,  25, 20},
    { 73, 42,  75, 39,  75, 58},
    { 27, 42,  73, 42,  75, 58},
    { 27, 42,  75, 58,  22, 58},
    { 25, 39,  27, 42,  22, 58},
    { 22, 58,  22,  0,  25, 20},
    { 25, 20,  25, 39,  22, 58},
    { 69, 65,  69,  0,  90,  0},
    { 31, 35,  31,100,  10,100},
    { 69, 65,  90,  0,  90,100},
    { 69, 65,  90,100,  67,100},
    { 69, 65,  67,100,  31, 35},
    { 33,  0,  69, 65,  31, 35},
    { 10,  0,  33,  0,  31, 35},
    { 10,  0,  31, 35,  10,100},
    { 72,  0,  94, 18,  74, 26},
    { 72,  0,  74, 26,  64, 18},
    { 72,  0,  64, 18,  31, 18},
    { 10,  0,  72,  0,  31, 18},
    { 74, 26,  94, 18,  94, 82},
    { 74, 74,  74, 26,  94, 82},
    { 74, 74,  94, 82,  72,100},
    { 64, 82,  74, 74,  72,100},
    { 31, 82,  64, 82,  72,100},
    { 31, 82,  72,100,  10,100},
    { 31, 82,  10,100,  10,  0},
    { 10,  0,  31, 18,  31, 82},
    { 78,  0,  94, 14,  74, 22},
    { 74, 22,  94, 14,  94, 49},
    { 74, 22,  94, 49,  78, 63},
    { 33, 63,  33,100,  12,100},
    { 78,  0,  74, 22,  69, 18},
    { 78,  0,  69, 18,  33, 18},
    { 12,  0,  78,  0,  33, 18},
    { 12,  0,  33, 18,  33, 45},
    { 12,100,  12,  0,  33, 45},
    { 33, 63,  12,100,  33, 45},
    { 33, 63,  33, 45,  69, 45},
    { 78, 63,  33, 63,  69, 45},
    { 78, 63,  69, 45,  74, 41},
    { 74, 41,  74, 22,  78, 63},
    { 76,  0,  92, 14,  72, 22},
    { 72, 22,  92, 14,  92, 46},
    { 72, 22,  92, 46,  76, 60},
    { 76, 60,  94,100,  71,100},
    { 76, 60,  71,100,  55, 60},
    { 31, 60,  31,100,  10,100},
    { 76,  0,  72, 22,  67, 18},
    { 76,  0,  67, 18,  31, 18},
    { 10,  0,  76,  0,  31, 18},
    { 10,  0,  31, 18,  31, 43},
    { 10,100,  10,  0,  31, 43},
    { 31, 60,  10,100,  31, 43},
    { 55, 60,  31, 60,  31, 43},
    { 55, 60,  31, 43,  67, 43},
    { 76, 60,  55, 60,  67, 43},
    { 76, 60,  67, 43,  72, 39},
    { 72, 39,  72, 22,  76, 60},
    { 78,  0,  94, 13,  80, 26},
    { 22,100,   6, 86,  20, 73},
    { 78,  0,  80, 26,  71, 17},
    { 22,100,  20, 73,  29, 83},
    { 78,100,  22,100,  29, 83},
    { 22,  0,  78,  0,  71, 17},
    { 22,  0,  71, 17,  29, 17},
    {  6, 13,  22,  0,  29, 17},
    { 78,100,  29, 83,  71, 83},
    { 94, 86,  78,100,  71, 83},
    { 22, 58,   6, 45,   6, 13},
    { 78, 41,  94, 54,  94, 86},
    {  6, 13,  29, 17,  24, 21},
    {  6, 13,  24, 21,  24, 37},
    { 22, 58,   6, 13,  24, 37},
    { 22, 58,  24, 37,  30, 41},
    { 70, 58,  22, 58,  30, 41},
    { 70, 58,  30, 41,  78, 41},
    { 75, 62,  70, 58,  78, 41},
    { 75, 62,  78, 41,  94, 86},
    { 75, 79,  75, 62,  94, 86},
    { 94, 86,  71, 83,  75, 79},
    { 94,100,  73,100,  68, 74},
    { 32, 74,  27,100,   6,100},
    { 74,  0,  94,100,  65, 56},
    { 74,  0,  65, 56,  59, 19},
    { 26,  0,  74,  0,  59, 19},
    { 26,  0,  59, 19,  41, 19},
    { 26,  0,  41, 19,  35, 56},
    {  6,100,  26,  0,  35, 56},
    { 32, 74,   6,100,  35, 56},
    { 68, 74,  32, 74,  35, 56},
    { 68, 74,  35, 56,  65, 56},
    { 65, 56,  94,100,  68, 74},
    { 16, 58,  16, 42,  84, 42},
    { 84, 42,  84, 58,  16, 58},
};

static const KiskaSegU8 kKiskaSeams[260] = {
    {  4, 16,  24, 22},
    {  4, 16,  24, 78},
    {  4, 16,  24,100},
    {  4, 16,  27, 19},
    {  4, 16,  76,  0},
    { 23, 68,  36, 82},
    { 23, 68,  77, 32},
    { 24, 78,  24,100},
    { 24,100,  27, 81},
    { 24,100,  73, 81},
    { 27, 19,  76,  0},
    { 64, 18,  77, 32},
    { 73, 19,  76,  0},
    { 73, 81,  76,100},
    { 76,  0,  76, 22},
    { 76, 22,  96, 16},
    { 76, 22,  96, 84},
    { 76, 78,  76,100},
    { 76, 78,  96, 84},
    { 15, 18,  43, 21},
    { 18,100,  43, 83},
    { 43, 21,  44,  0},
    { 43, 21,  64,  0},
    { 43, 21,  64, 83},
    { 43, 83,  64, 83},
    { 43, 83,  85,100},
    { 64, 83,  85,100},
    {  6, 22,  29, 17},
    {  8,100,  22, 65},
    {  8,100,  33, 83},
    { 22,  0,  29, 17},
    { 22, 65,  33, 83},
    { 29, 17,  77,  0},
    { 33, 83,  68, 38},
    { 33, 83,  94,100},
    { 68, 17,  77,  0},
    { 68, 17,  94, 14},
    { 68, 38,  79, 54},
    { 74, 21,  94, 14},
    { 74, 33,  79, 54},
    { 74, 33,  94, 14},
    { 79, 54,  94, 14},
    { 20, 27,  22,  0},
    { 20, 73,  22,100},
    { 22,  0,  29, 17},
    { 22,100,  29, 83},
    { 29, 17,  78,  0},
    { 29, 83,  78,100},
    { 34, 41,  68, 57},
    { 68, 41,  68, 57},
    { 68, 57,  74, 36},
    { 69, 17,  78,  0},
    { 69, 17,  94, 14},
    { 69, 17,  94, 37},
    { 69, 83,  78,100},
    { 69, 83,  94, 60},
    { 69, 83,  94, 86},
    { 74, 22,  81, 49},
    { 74, 22,  94, 37},
    { 74, 36,  74, 62},
    { 74, 36,  81, 49},
    { 74, 62,  81, 49},
    { 74, 62,  94, 60},
    { 74, 78,  94, 60},
    {  6, 62,  28, 62},
    {  6, 62,  57, 22},
    {  6, 79,  28, 62},
    { 28, 62,  57, 79},
    { 54,  0,  57, 22},
    { 57, 22,  77,  0},
    { 57, 22,  77, 62},
    { 57, 62,  57, 79},
    { 57, 62,  77, 62},
    { 57, 79,  77, 62},
    { 57, 79,  77, 79},
    { 57,100,  77, 79},
    { 77, 62,  77, 79},
    { 77, 62,  95, 79},
    { 12,  0,  32, 17},
    { 12, 54,  32, 17},
    { 12, 54,  32, 39},
    { 20, 73,  22,100},
    { 22,100,  29, 83},
    { 22,100,  68, 83},
    { 32, 17,  90,  0},
    { 32, 39,  68, 54},
    { 68, 54,  78, 39},
    { 68, 83,  78,100},
    { 68, 83,  94, 86},
    { 74, 59,  78, 39},
    { 74, 59,  94, 86},
    { 74, 78,  94, 86},
    { 78, 39,  94, 86},
    {  6, 15,  25, 22},
    {  6, 15,  25, 42},
    {  6, 15,  31, 17},
    {  6, 86,  25, 42},
    { 22,100,  25, 42},
    { 22,100,  25, 61},
    { 22,100,  25, 80},
    { 22,100,  27, 83},
    { 22,100,  71, 83},
    { 25, 42,  25, 61},
    { 25, 42,  27, 58},
    { 25, 42,  71, 58},
    { 26,  0,  31, 17},
    { 26,  0,  71, 17},
    { 71, 17,  80,  0},
    { 71, 58,  78, 42},
    { 71, 83,  78,100},
    { 74, 61,  78, 42},
    { 74, 61,  78,100},
    { 74, 61,  94, 55},
    { 74, 61,  94, 86},
    { 74, 80,  78,100},
    { 78, 24,  80,  0},
    { 10,  0,  69, 17},
    { 51,100,  69, 17},
    { 69, 17,  92,  0},
    { 69, 17,  92, 17},
    {  6, 59,  23,100},
    {  7, 39,  23,  0},
    { 18, 49,  23,  0},
    { 18, 49,  23,100},
    { 18, 49,  25, 59},
    { 18, 49,  25, 81},
    { 18, 49,  26, 19},
    { 18, 49,  26, 39},
    { 18, 49,  27, 57},
    { 18, 49,  28, 41},
    { 18, 49,  72, 41},
    { 23,  0,  26, 19},
    { 23,  0,  28, 17},
    { 23,  0,  72, 17},
    { 23,100,  25, 81},
    { 23,100,  27, 83},
    { 23,100,  73, 83},
    { 27, 57,  72, 41},
    { 72, 17,  77,  0},
    { 72, 41,  73, 57},
    { 72, 41,  75, 59},
    { 73, 83,  77,100},
    { 74, 19,  77,  0},
    { 74, 19,  93, 13},
    { 74, 19,  93, 39},
    { 74, 39,  75, 59},
    { 74, 39,  82, 49},
    { 74, 39,  93, 39},
    { 75, 59,  82, 49},
    { 75, 59,  94, 59},
    { 75, 81,  77,100},
    { 75, 81,  94, 59},
    { 75, 81,  94, 86},
    {  6, 14,  22, 58},
    { 20,100,  22, 76},
    { 20,100,  29, 83},
    { 22,  0,  22, 58},
    { 22,  0,  25, 20},
    { 22,  0,  27, 17},
    { 22,  0,  73, 17},
    { 22, 58,  25, 20},
    { 22, 58,  25, 39},
    { 22, 58,  27, 42},
    { 27, 42,  75, 58},
    { 29, 83,  74,100},
    { 69, 83,  74,100},
    { 69, 83,  94, 85},
    { 73, 17,  78,  0},
    { 73, 42,  75, 58},
    { 75, 20,  78,  0},
    { 75, 20,  94, 14},
    { 75, 39,  75, 58},
    { 75, 39,  94, 14},
    { 75, 39,  94, 85},
    { 75, 58,  94, 85},
    { 75, 78,  94, 85},
    { 10,  0,  31, 35},
    { 10,100,  31, 35},
    { 31, 35,  33,  0},
    { 31, 35,  69, 65},
    { 67,100,  69, 65},
    { 69, 65,  90,  0},
    { 69, 65,  90,100},
    { 10,  0,  31, 18},
    { 10,  0,  31, 82},
    { 10,100,  31, 82},
    { 31, 18,  72,  0},
    { 31, 82,  72,100},
    { 64, 18,  72,  0},
    { 64, 82,  72,100},
    { 72,  0,  74, 26},
    { 72,100,  74, 74},
    { 74, 26,  94, 18},
    { 74, 26,  94, 82},
    { 74, 74,  94, 82},
    { 12,  0,  33, 18},
    { 12,  0,  33, 45},
    { 12,100,  33, 45},
    { 12,100,  33, 63},
    { 33, 18,  78,  0},
    { 33, 45,  33, 63},
    { 33, 63,  69, 45},
    { 69, 18,  78,  0},
    { 69, 45,  78, 63},
    { 74, 22,  78,  0},
    { 74, 22,  78, 63},
    { 74, 22,  94, 14},
    { 74, 22,  94, 49},
    { 74, 41,  78, 63},
    { 10,  0,  31, 18},
    { 10,  0,  31, 43},
    { 10,100,  31, 43},
    { 10,100,  31, 60},
    { 31, 18,  76,  0},
    { 31, 43,  31, 60},
    { 31, 43,  55, 60},
    { 55, 60,  67, 43},
    { 55, 60,  76, 60},
    { 67, 18,  76,  0},
    { 67, 43,  76, 60},
    { 71,100,  76, 60},
    { 72, 22,  76,  0},
    { 72, 22,  76, 60},
    { 72, 22,  92, 14},
    { 72, 22,  92, 46},
    { 72, 39,  76, 60},
    {  6, 13,  22, 58},
    {  6, 13,  24, 21},
    {  6, 13,  24, 37},
    {  6, 13,  29, 17},
    { 20, 73,  22,100},
    { 22,  0,  29, 17},
    { 22,  0,  71, 17},
    { 22, 58,  24, 37},
    { 22, 58,  30, 41},
    { 22,100,  29, 83},
    { 29, 83,  78,100},
    { 30, 41,  70, 58},
    { 70, 58,  78, 41},
    { 71, 17,  78,  0},
    { 71, 83,  78,100},
    { 71, 83,  94, 86},
    { 75, 62,  78, 41},
    { 75, 62,  94, 86},
    { 75, 79,  94, 86},
    { 78,  0,  80, 26},
    { 78, 41,  94, 86},
    {  6,100,  32, 74},
    {  6,100,  35, 56},
    { 26,  0,  35, 56},
    { 26,  0,  41, 19},
    { 26,  0,  59, 19},
    { 32, 74,  35, 56},
    { 35, 56,  68, 74},
    { 59, 19,  74,  0},
    { 65, 56,  68, 74},
    { 65, 56,  74,  0},
    { 65, 56,  94,100},
    { 68, 74,  94,100},
    { 16, 58,  84, 42},
};

static const KiskaPtU8 kKiskaRingPts[278] = {
    { 24,  0}, { 76,  0}, { 96, 16}, { 96, 84}, { 76,100}, { 24,100}, {  4, 84}, {  4, 16},
    { 24, 22}, { 24, 78}, { 27, 81}, { 73, 81}, { 76, 78}, { 76, 22}, { 73, 19}, { 27, 19},
    { 44,  0}, { 64,  0}, { 64, 83}, { 85, 83}, { 85,100}, { 18,100}, { 18, 83}, { 43, 83},
    { 43, 21}, { 24, 31}, { 15, 18}, { 22,  0}, { 77,  0}, { 94, 14}, { 94, 42}, { 79, 54},
    { 33, 83}, { 94, 83}, { 94,100}, {  8,100}, {  8, 76}, { 22, 65}, { 68, 38}, { 74, 33},
    { 74, 21}, { 68, 17}, { 29, 17}, { 20, 31}, {  6, 22}, { 22,  0}, { 78,  0}, { 94, 14},
    { 94, 37}, { 81, 49}, { 94, 60}, { 94, 86}, { 78,100}, { 22,100}, {  6, 86}, { 20, 73},
    { 29, 83}, { 69, 83}, { 74, 78}, { 74, 62}, { 68, 57}, { 34, 57}, { 34, 41}, { 68, 41},
    { 74, 36}, { 74, 22}, { 69, 17}, { 29, 17}, { 20, 27}, {  6, 14}, { 54,  0}, { 77,  0},
    { 77, 62}, { 95, 62}, { 95, 79}, { 77, 79}, { 77,100}, { 57,100}, { 57, 79}, {  6, 79},
    {  6, 62}, { 57, 22}, { 28, 62}, { 57, 62}, { 12,  0}, { 90,  0}, { 90, 17}, { 32, 17},
    { 32, 39}, { 78, 39}, { 94, 53}, { 94, 86}, { 78,100}, { 22,100}, {  6, 86}, { 20, 73},
    { 29, 83}, { 68, 83}, { 74, 78}, { 74, 59}, { 68, 54}, { 12, 54}, { 26,  0}, { 80,  0},
    { 92, 12}, { 78, 24}, { 71, 17}, { 31, 17}, { 25, 22}, { 25, 42}, { 78, 42}, { 94, 55},
    { 94, 86}, { 78,100}, { 22,100}, {  6, 86}, {  6, 15}, { 25, 61}, { 25, 80}, { 27, 83},
    { 71, 83}, { 74, 80}, { 74, 61}, { 71, 58}, { 27, 58}, { 10,  0}, { 92,  0}, { 92, 17},
    { 51,100}, { 29,100}, { 69, 17}, { 10, 17}, { 23,  0}, { 77,  0}, { 93, 13}, { 93, 39},
    { 82, 49}, { 94, 59}, { 94, 86}, { 77,100}, { 23,100}, {  6, 86}, {  6, 59}, { 18, 49},
    {  7, 39}, {  7, 13}, { 25, 59}, { 25, 81}, { 27, 83}, { 73, 83}, { 75, 81}, { 75, 59},
    { 73, 57}, { 27, 57}, { 26, 19}, { 26, 39}, { 28, 41}, { 72, 41}, { 74, 39}, { 74, 19},
    { 72, 17}, { 28, 17}, { 22,  0}, { 78,  0}, { 94, 14}, { 94, 85}, { 74,100}, { 20,100},
    {  8, 88}, { 22, 76}, { 29, 83}, { 69, 83}, { 75, 78}, { 75, 58}, { 22, 58}, {  6, 45},
    {  6, 14}, { 25, 20}, { 25, 39}, { 27, 42}, { 73, 42}, { 75, 39}, { 75, 20}, { 73, 17},
    { 27, 17}, { 10,  0}, { 33,  0}, { 69, 65}, { 69,  0}, { 90,  0}, { 90,100}, { 67,100},
    { 31, 35}, { 31,100}, { 10,100}, { 10,  0}, { 72,  0}, { 94, 18}, { 94, 82}, { 72,100},
    { 10,100}, { 31, 82}, { 64, 82}, { 74, 74}, { 74, 26}, { 64, 18}, { 31, 18}, { 12,  0},
    { 78,  0}, { 94, 14}, { 94, 49}, { 78, 63}, { 33, 63}, { 33,100}, { 12,100}, { 33, 45},
    { 69, 45}, { 74, 41}, { 74, 22}, { 69, 18}, { 33, 18}, { 10,  0}, { 76,  0}, { 92, 14},
    { 92, 46}, { 76, 60}, { 94,100}, { 71,100}, { 55, 60}, { 31, 60}, { 31,100}, { 10,100},
    { 31, 43}, { 67, 43}, { 72, 39}, { 72, 22}, { 67, 18}, { 31, 18}, { 22,  0}, { 78,  0},
    { 94, 13}, { 80, 26}, { 71, 17}, { 29, 17}, { 24, 21}, { 24, 37}, { 30, 41}, { 78, 41},
    { 94, 54}, { 94, 86}, { 78,100}, { 22,100}, {  6, 86}, { 20, 73}, { 29, 83}, { 71, 83},
    { 75, 79}, { 75, 62}, { 70, 58}, { 22, 58}, {  6, 45}, {  6, 13}, { 26,  0}, { 74,  0},
    { 94,100}, { 73,100}, { 68, 74}, { 32, 74}, { 27,100}, {  6,100}, { 35, 56}, { 65, 56},
    { 59, 19}, { 41, 19}, { 16, 42}, { 84, 42}, { 84, 58}, { 16, 58},
};

static const KiskaRingSpan kKiskaRings[27] = {
    {  0u,  8u}, {  8u,  8u}, { 16u, 11u}, { 27u, 18u}, { 45u, 25u}, { 70u, 11u}, { 81u,  3u},
    { 84u, 18u}, {102u, 15u}, {117u,  8u}, {125u,  7u}, {132u, 14u}, {146u,  8u}, {154u,  8u},
    {162u, 15u}, {177u,  8u}, {185u, 10u}, {195u,  6u}, {201u,  6u}, {207u,  8u}, {215u,  6u},
    {221u, 11u}, {232u,  6u}, {238u, 24u}, {262u,  8u}, {270u,  4u}, {274u,  4u},
};

static const KiskaGlyphMeta kKiskaGlyphs[17] = {
    {'0',   0u, 20u,   0u, 19u,  0u,  2u},
    {'1',  20u,  9u,  19u,  8u,  2u,  1u},
    {'2',  29u, 16u,  27u, 15u,  3u,  1u},
    {'3',  45u, 23u,  42u, 22u,  4u,  1u},
    {'4',  68u, 14u,  64u, 14u,  5u,  2u},
    {'5',  82u, 16u,  78u, 15u,  7u,  1u},
    {'6',  98u, 23u,  93u, 23u,  8u,  2u},
    {'7', 121u,  5u, 116u,  4u, 10u,  1u},
    {'8', 126u, 32u, 120u, 33u, 11u,  3u},
    {'9', 158u, 23u, 153u, 23u, 14u,  2u},
    {'N', 181u,  8u, 176u,  7u, 16u,  1u},
    {'D', 189u, 12u, 183u, 12u, 17u,  2u},
    {'P', 201u, 14u, 195u, 14u, 19u,  2u},
    {'R', 215u, 17u, 209u, 17u, 21u,  2u},
    {'S', 232u, 22u, 226u, 21u, 23u,  1u},
    {'A', 254u, 12u, 247u, 12u, 24u,  2u},
    {'-', 266u,  2u, 259u,  1u, 26u,  1u},
};

/* ---------------- Layout, Profile & Plugin State Structures ---------------- */

enum {
    KTM_MODE_FOLLOW = 0,
    KTM_MODE_SPORT  = 1,
    KTM_MODE_STREET = 2,
    KTM_MODE_ECO    = 3
};

typedef struct {
    int  is_rcr;
    int  is_pwr_ribbon;
    int  is_ktm_moto;
    int  disable_mode_fx;
    int  hide_ghost_zeros;
    int  forced_mode;
    char veh_name[40];
} KtmOptions;

typedef struct {
    int         id;
    const char *label;
    uint32_t    accent;
    uint32_t    title_col;
    uint32_t    gear_col;
    uint32_t    fill0;
    uint32_t    fill1;
    uint32_t    fill2;
    uint32_t    bevel0;
    uint32_t    bevel1;
    uint32_t    ember0;
    uint32_t    ember1;
} KtmModeProfile;

typedef struct {
    uint32_t title_col;
    uint32_t panel_base;
    uint8_t  base_r, base_g, base_b;
    uint32_t panel_edge;
    uint8_t  glow_r, glow_g, glow_b;
    uint8_t  rail_r, rail_g, rail_b;
    uint32_t confirm_box_col;
    int      page_index;
} KtmModeFxPalette;

typedef struct {
    int            active;
    float          t;
    KtmModeProfile prev_mode;
    KtmModeProfile next_mode;
    KtmModeProfile hud_mode;
    int            is_reswitch;
    float          reentry_start_dx_frac;
    float          resonance_rem;
} KtmModeFxState;

typedef struct {
    float W, H, sx, sy, u;
    float pad_x, inner_x, inner_w, inner_r;
    float top_y, top_h, top_bot;
    float bot_y, bot_h, bot_bot;
    float body_x, body_y, body_w, body_h, body_bot;
    float upper_h, row_gap, lower_y, lower_h;

    /* H88 Street upper stage */
    float gear_col_w, upper_gap, ribbon_area_w, ribbon_h, ribbon_y;
    float gear_cx, gear_cy, gear_w, gear_h;

    /* RC R Track upper stage */
    float rcr_wing_w, rcr_ribbon_h, rcr_ribbon_y;
    float rcr_gear_cx, rcr_gear_cy, rcr_gear_w, rcr_gear_h;

    /* Lower 4-module grid */
    float col_gap;
    float x1, w1, x2, w2, x3, w3, x4, w4;
    float card_top, card_h;

    /* Strictly disjoint 8-zone + full-body dirty rectangles */
    MiniDashRect z_top;
    MiniDashRect z_body;
    MiniDashRect z_ribbon;
    MiniDashRect z_gear;
    MiniDashRect z_pwr;
    MiniDashRect z_soc;
    MiniDashRect z_mode;
    MiniDashRect z_spd;
    MiniDashRect z_bot;
} KtmLayout;

typedef struct {
    int            inited;
    int            need_full;
    int            skip_restore;
    int            was_fx_active;
    int            sprites_resolved;
    float          smooth_speed;
    float          smooth_power;
    float          smooth_soc;
    float          smooth_ribbon;
    float          smooth_g;
    float          prev_raw_speed;

    /* Mode-switch VFX state machine */
    int            mode_inited;
    int            last_mode_id;
    KtmModeProfile last_mode_profile;
    KtmModeFxState mode_fx;

    /* Pre-resolved sprite IDs (-1 if asset absent) */
    int32_t        spr_scene[4];
    int32_t        spr_hero[2];
    int32_t        spr_rider[2];

    /* Quantized FNV-1a cache keys for 8 disjoint dirty zones */
    uint32_t       key_top;
    uint32_t       key_ribbon;
    uint32_t       key_gear;
    uint32_t       key_pwr;
    uint32_t       key_soc;
    uint32_t       key_mode;
    uint32_t       key_spd;
    uint32_t       key_bot;
} KtmH88State;

/* ---------------- Math, Color & String Helpers ---------------- */

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float roundf_k(float v) { return floorf(v + 0.5f); }

static float dampf(float cur, float target, float lambda, float dt) {
    if (fabsf(target - cur) < 1e-3f) return target;
    float k = 1.0f - expf(-lambda * clampf(dt, 0.0f, 0.25f));
    float next = cur + (target - cur) * k;
    return fabsf(target - next) < 1e-3f ? target : next;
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

static float smoothstepf(float x) {
    float c = clampf(x, 0.0f, 1.0f);
    return c * c * (3.0f - 2.0f * c);
}

static float ease_out_cubic(float t) {
    float c = clampf(t, 0.0f, 1.0f);
    float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

static float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static uint32_t mul_alpha(uint32_t argb, float k) {
    uint8_t a = (uint8_t)((argb >> 24) & 0xFFu);
    uint8_t na = (uint8_t)(clampf((float)a * clampf(k, 0.0f, 1.0f), 0.0f, 255.0f) + 0.5f);
    return md_with_alpha(argb, na);
}

static uint32_t lerp_rgb_opaque(uint32_t c0, uint32_t c1, float t) {
    float k = clampf(t, 0.0f, 1.0f);
    float r0 = (float)((c0 >> 16) & 0xFFu), g0 = (float)((c0 >> 8) & 0xFFu), b0 = (float)(c0 & 0xFFu);
    float r1 = (float)((c1 >> 16) & 0xFFu), g1 = (float)((c1 >> 8) & 0xFFu), b1 = (float)(c1 & 0xFFu);
    uint8_t r = (uint8_t)(r0 + (r1 - r0) * k + 0.5f);
    uint8_t g = (uint8_t)(g0 + (g1 - g0) * k + 0.5f);
    uint8_t b = (uint8_t)(b0 + (b1 - b0) * k + 0.5f);
    return md_argb(255, r, g, b);
}

/* Exact obsidian matte canvas color at scanline y matching host_clear_grad_v3(#08090C, #050507, #040406) */
static uint32_t obsidian_bg_at_y(float y, float H) {
    const uint32_t ct = md_argb(255, 8, 9, 12);
    const uint32_t cm = md_argb(255, 5, 5, 7);
    const uint32_t cb = md_argb(255, 4, 4, 6);
    float t = clampf(y / maxf(1.0f, H - 1.0f), 0.0f, 1.0f);
    return (t < 0.5f) ? lerp_rgb_opaque(ct, cm, t * 2.0f) : lerp_rgb_opaque(cm, cb, (t - 0.5f) * 2.0f);
}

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

static void parse_ktm_options(const MiniDashTelemetry *t, KtmOptions *opt) {
    memset(opt, 0, sizeof(*opt));
    opt->forced_mode = KTM_MODE_FOLLOW;
    const char *raw = (t && t->callsign[0]) ? t->callsign : "ZEEHO AE5";

    if (contains_token_ci(raw, "[RCR]") || contains_token_ci(raw, "RC R") || contains_token_ci(raw, "990")) {
        opt->is_rcr = 1;
    }
    if (contains_token_ci(raw, "[PWR]") || contains_token_ci(raw, "KW_RIBBON")) {
        opt->is_pwr_ribbon = 1;
    }
    if (contains_token_ci(raw, "[KTM]") || contains_token_ci(raw, "[MOTO]")) {
        opt->is_ktm_moto = 1;
    }
    if (contains_token_ci(raw, "[NOFX]")) {
        opt->disable_mode_fx = 1;
    }
    if (contains_token_ci(raw, "[NOZERO]")) {
        opt->hide_ghost_zeros = 1;
    }
    if (contains_token_ci(raw, "[SPORT]"))       opt->forced_mode = KTM_MODE_SPORT;
    else if (contains_token_ci(raw, "[STREET]")) opt->forced_mode = KTM_MODE_STREET;
    else if (contains_token_ci(raw, "[ECO]"))    opt->forced_mode = KTM_MODE_ECO;

    /* Copy clean display name stripping any [...] option tags */
    size_t out_i = 0;
    int in_bracket = 0;
    for (size_t i = 0; raw[i] && out_i + 1 < sizeof(opt->veh_name); ++i) {
        if (raw[i] == '[') {
            in_bracket = 1;
            continue;
        }
        if (raw[i] == ']') {
            in_bracket = 0;
            continue;
        }
        if (!in_bracket) {
            opt->veh_name[out_i++] = raw[i];
        }
    }
    while (out_i > 0 && opt->veh_name[out_i - 1] == ' ') {
        --out_i;
    }
    opt->veh_name[out_i] = '\0';
    if (opt->veh_name[0] == '\0') {
        snprintf(opt->veh_name, sizeof(opt->veh_name), "%s",
                 opt->is_rcr ? "KTM 990 RC R" : (opt->is_ktm_moto ? "KTM DUKE" : "ZEEHO AE5"));
    }
}

static void resolve_mode_profile(const MiniDashTelemetry *t, const KtmOptions *opt, KtmModeProfile *out) {
    int mode = opt->forced_mode;

    if (mode == KTM_MODE_FOLLOW) {
        /* 标准三档：0=eco, 1=sport, 2=street；其余取值统一按 sport 处理 */
        switch (t->driving_mode) {
            case 0:  mode = KTM_MODE_ECO;    break;
            case 2:  mode = KTM_MODE_STREET; break;
            default: mode = KTM_MODE_SPORT;  break;
        }
    }

    out->id = mode;
    if (mode == KTM_MODE_STREET) {
        /* Updated v1.0.5 Titanium White / Slate palette */
        out->label     = "STREET";
        out->accent    = md_argb(255, 212, 220, 232);
        out->title_col = md_argb(255, 241, 245, 249);
        out->gear_col  = md_argb(255, 226, 232, 240);
        out->fill0     = md_argb(255, 70, 82, 100);
        out->fill1     = md_argb(255, 146, 161, 184);
        out->fill2     = md_argb(255, 214, 224, 238);
        out->bevel0    = md_argb(255, 104, 119, 142);
        out->bevel1    = md_argb(255, 241, 245, 249);
        out->ember0    = md_argb(87, 214, 224, 238);
        out->ember1    = md_argb(31, 146, 161, 184);
        return;
    }
    if (mode == KTM_MODE_ECO) {
        /* New v1.0.5 ECO Emerald Green palette */
        out->label     = "ECO";
        out->accent    = md_argb(255, 40, 209, 124);
        out->title_col = md_argb(255, 56, 224, 139);
        out->gear_col  = md_argb(255, 40, 209, 124);
        out->fill0     = md_argb(255, 5, 59, 36);
        out->fill1     = md_argb(255, 14, 159, 87);
        out->fill2     = md_argb(255, 40, 209, 124);
        out->bevel0    = md_argb(255, 13, 102, 59);
        out->bevel1    = md_argb(255, 92, 240, 166);
        out->ember0    = md_argb(87, 40, 209, 124);
        out->ember1    = md_argb(31, 14, 159, 87);
        return;
    }

    /* Default: KTM Ready-to-Race SPORT (#FF5500) */
    out->id        = KTM_MODE_SPORT;
    out->label     = "SPORT";
    out->accent    = md_argb(255, 255, 85, 0);
    out->title_col = md_argb(255, 255, 94, 0);
    out->gear_col  = md_argb(255, 255, 68, 0);
    out->fill0     = md_argb(255, 148, 18, 0);
    out->fill1     = md_argb(255, 223, 54, 0);
    out->fill2     = md_argb(255, 255, 88, 0);
    out->bevel0    = md_argb(255, 188, 36, 0);
    out->bevel1    = md_argb(255, 255, 114, 43);
    out->ember0    = md_argb(92, 255, 78, 0);
    out->ember1    = md_argb(33, 200, 38, 0);
}

static MiniDashRect make_clamped_rect(int x0, int y0, int x1, int y1, int max_w, int max_h) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > max_w) x1 = max_w;
    if (y1 > max_h) y1 = max_h;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    MiniDashRect r;
    r.x = (int16_t)x0;
    r.y = (int16_t)y0;
    r.w = (int16_t)(x1 - x0);
    r.h = (int16_t)(y1 - y0);
    return r;
}

static void push_dirty(MiniDashRect *out, int *count, int max_dirty, MiniDashRect r) {
    if (out && count && *count < max_dirty && r.w > 0 && r.h > 0) {
        out[*count] = r;
        (*count)++;
    }
}

static void compute_layout(const MiniDashTelemetry *t, const KtmOptions *opt, KtmLayout *L) {
    L->W  = (float)(t->screen_w ? t->screen_w : 1024);
    L->H  = (float)(t->screen_h ? t->screen_h : 600);
    L->sx = L->W / 1024.0f;
    L->sy = L->H / 600.0f;
    L->u  = minf(L->sx, L->sy);

    L->pad_x   = roundf_k(clampf(L->W * 0.022f, 14.0f * L->u, 36.0f * L->u));
    L->inner_x = L->pad_x;
    L->inner_w = maxf(240.0f, L->W - L->pad_x * 2.0f);
    L->inner_r = L->inner_x + L->inner_w;

    L->top_h   = roundf_k(clampf(L->H * 0.088f, 34.0f * L->u, 50.0f * L->u));
    L->top_y   = roundf_k(4.0f * L->sy);
    L->top_bot = L->top_y + L->top_h;

    L->bot_h   = roundf_k(clampf(L->H * 0.072f, 28.0f * L->u, 42.0f * L->u));
    L->bot_y   = L->H - L->bot_h - roundf_k(2.0f * L->sy);
    L->bot_bot = L->bot_y + L->bot_h;

    L->body_x   = L->inner_x;
    L->body_y   = L->top_bot + roundf_k(6.0f * L->sy);
    L->body_bot = L->bot_y - roundf_k(6.0f * L->sy);
    L->body_w   = L->inner_w;
    L->body_h   = maxf(160.0f, L->body_bot - L->body_y);

    L->upper_h = roundf_k(L->body_h * 0.455f);
    L->row_gap = roundf_k(clampf(L->body_h * 0.042f, 10.0f * L->sy, 24.0f * L->sy));
    L->lower_y = L->body_y + L->upper_h + L->row_gap;
    L->lower_h = maxf(92.0f, L->body_bot - L->lower_y);

    /* H88 Street upper stage */
    L->gear_col_w    = roundf_k(clampf(L->body_w * 0.195f, 118.0f * L->u, 260.0f * L->u));
    L->upper_gap     = roundf_k(clampf(L->body_w * 0.022f, 14.0f * L->u, 30.0f * L->u));
    L->ribbon_area_w = maxf(200.0f, L->body_w - L->gear_col_w - L->upper_gap);
    L->ribbon_h      = roundf_k(clampf(L->upper_h * 0.64f, 78.0f * L->sy, 148.0f * L->sy));
    L->ribbon_y      = L->body_y + roundf_k((L->upper_h - L->ribbon_h) * 0.48f);

    float max_gear_h = roundf_k(clampf(L->upper_h * 0.84f, 84.0f * L->sy, 186.0f * L->sy));
    L->gear_h  = minf(max_gear_h, roundf_k(L->gear_col_w * 1.12f));
    L->gear_w  = roundf_k(L->gear_h * 0.78f);
    L->gear_cx = (L->body_x + L->ribbon_area_w + L->upper_gap) + L->gear_col_w - L->gear_w * 0.5f - roundf_k(4.0f * L->u);
    L->gear_cy = L->body_y + L->upper_h * 0.49f;

    /* RC R Track upper stage */
    float center_gap  = roundf_k(clampf(L->body_w * 0.022f, 14.0f * L->u, 28.0f * L->u));
    float rcr_max_gh  = roundf_k(clampf(L->upper_h * 0.88f, 86.0f * L->sy, 192.0f * L->sy));
    float rcr_gbox_w  = roundf_k(clampf(L->body_w * 0.145f, 90.0f * L->u, 180.0f * L->u));
    L->rcr_gear_h     = minf(rcr_max_gh, roundf_k(rcr_gbox_w * 1.15f));
    L->rcr_gear_w     = roundf_k(L->rcr_gear_h * 0.78f);
    L->rcr_gear_cx    = L->body_x + L->body_w * 0.5f;
    L->rcr_gear_cy    = L->body_y + L->upper_h * 0.49f;
    L->rcr_wing_w     = maxf(120.0f, roundf_k((L->body_w - rcr_gbox_w - center_gap * 2.0f) * 0.5f));
    L->rcr_ribbon_h   = roundf_k(clampf(L->upper_h * 0.62f, 74.0f * L->sy, 140.0f * L->sy));
    L->rcr_ribbon_y   = L->body_y + roundf_k((L->upper_h - L->rcr_ribbon_h) * 0.48f);

    /* Lower 4-module grid */
    L->col_gap = roundf_k(clampf(L->body_w * 0.018f, 10.0f * L->u, (opt->is_rcr ? 22.0f : 24.0f) * L->u));
    float avail_w = maxf(300.0f, L->body_w - L->col_gap * 3.0f);
    if (opt->is_rcr) {
        L->w1 = roundf_k(avail_w * 0.265f);
        L->w2 = roundf_k(avail_w * 0.245f);
        L->w3 = roundf_k(avail_w * 0.180f);
    } else {
        L->w1 = roundf_k(avail_w * 0.245f);
        L->w2 = roundf_k(avail_w * 0.255f);
        L->w3 = roundf_k(avail_w * 0.185f);
    }
    L->w4 = maxf(120.0f, avail_w - L->w1 - L->w2 - L->w3);
    L->x1 = L->body_x;
    L->x2 = L->x1 + L->w1 + L->col_gap;
    L->x3 = L->x2 + L->w2 + L->col_gap;
    L->x4 = L->x3 + L->w3 + L->col_gap;

    L->card_top = L->lower_y + roundf_k(L->lower_h * 0.06f);
    L->card_h   = maxf(82.0f, L->lower_h - roundf_k(L->lower_h * 0.10f));

    /* Compute 8 strictly non-overlapping screen-space dirty rectangles */
    int mw = (int)L->W;
    int mh = (int)L->H;
    int y_top_end   = (int)floorf(L->top_bot) - 1;
    int y_up_start  = (int)ceilf(L->top_bot) + 2;
    int y_up_end    = (int)floorf(L->lower_y) - 3;
    int y_lo_start  = y_up_end + 2;
    int y_lo_end    = (int)floorf(L->bot_y) - 2;
    int y_bot_start = (int)ceilf(L->bot_y) + 2;

    int split_up_x = (int)floorf(L->body_x + L->ribbon_area_w + L->upper_gap * 0.5f);
    int split_c12  = (int)floorf(L->x1 + L->w1 + L->col_gap * 0.5f);
    int split_c23  = (int)floorf(L->x2 + L->w2 + L->col_gap * 0.5f);
    int split_c34  = (int)floorf(L->x3 + L->w3 + L->col_gap * 0.5f);

    L->z_top  = make_clamped_rect(0, 0, mw, y_top_end, mw, mh);
    L->z_body = make_clamped_rect(0, y_up_start, mw, y_lo_end, mw, mh);
    if (opt->is_rcr) {
        L->z_ribbon = make_clamped_rect(0, y_up_start, mw, y_up_end, mw, mh);
        L->z_gear   = make_clamped_rect(0, 0, 0, 0, mw, mh);
    } else {
        L->z_ribbon = make_clamped_rect(0, y_up_start, split_up_x - 1, y_up_end, mw, mh);
        L->z_gear   = make_clamped_rect(split_up_x + 1, y_up_start, mw, y_up_end, mw, mh);
    }
    L->z_pwr  = make_clamped_rect(0,              y_lo_start, split_c12 - 1, y_lo_end, mw, mh);
    L->z_soc  = make_clamped_rect(split_c12 + 1,  y_lo_start, split_c23 - 1, y_lo_end, mw, mh);
    L->z_mode = make_clamped_rect(split_c23 + 1,  y_lo_start, split_c34 - 1, y_lo_end, mw, mh);
    L->z_spd  = make_clamped_rect(split_c34 + 1,  y_lo_start, mw,            y_lo_end, mw, mh);
    L->z_bot  = make_clamped_rect(0, y_bot_start, mw, mh, mw, mh);
}

/* ---------------- KISKA Chamfered Vector Glyph & Micro-Icon Renderers ---------------- */

static const KiskaGlyphMeta *find_kiska_glyph(char ch) {
    for (size_t i = 0; i < sizeof(kKiskaGlyphs) / sizeof(kKiskaGlyphs[0]); ++i) {
        if (kKiskaGlyphs[i].ch == ch) return &kKiskaGlyphs[i];
    }
    return &kKiskaGlyphs[16]; /* '-' */
}

static void draw_kiska_glyph(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             char ch, float cx, float cy, float w, float h,
                             uint32_t fill_col, uint32_t outline_col, float outline_lw) {
    const KiskaGlyphMeta *gm = find_kiska_glyph(ch);
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    float sx = w * 0.01f;
    float sy = h * 0.01f;

    /* 1. Optional dark contour outline on ribbon digits */
    if ((outline_col >> 24) != 0u && outline_lw > 0.1f) {
        for (uint8_t r = 0; r < gm->ring_cnt; ++r) {
            const KiskaRingSpan *rs = &kKiskaRings[gm->ring_off + r];
            for (uint8_t k = 0; k < rs->pt_cnt; ++k) {
                const KiskaPtU8 *p0 = &kKiskaRingPts[rs->pt_off + k];
                const KiskaPtU8 *p1 = &kKiskaRingPts[rs->pt_off + ((k + 1u) % rs->pt_cnt)];
                api->draw_line(ctx,
                               x0 + (float)p0->x * sx, y0 + (float)p0->y * sy,
                               x0 + (float)p1->x * sx, y0 + (float)p1->y * sy,
                               outline_lw, outline_col);
            }
        }
    }

    /* 2. Exact ear-clipped triangle partition */
    for (uint8_t i = 0; i < gm->tri_cnt; ++i) {
        const KiskaTriU8 *tr = &kKiskaTris[gm->tri_off + i];
        api->fill_triangle(ctx,
                           x0 + (float)tr->x0 * sx, y0 + (float)tr->y0 * sy,
                           x0 + (float)tr->x1 * sx, y0 + (float)tr->y1 * sy,
                           x0 + (float)tr->x2 * sx, y0 + (float)tr->y2 * sy,
                           fill_col);
    }

    /* 3. Internal diagonal seam weld (inset 1.8px from endpoints so caps never protrude) */
    uint8_t fa = (uint8_t)((fill_col >> 24) & 0xFFu);
    if (fa > 0 && h >= 24.0f) {
        float seam_lw = minf(2.15f, maxf(1.2f, h * 0.016f));
        float inset   = seam_lw * 0.85f;
        for (uint8_t i = 0; i < gm->seam_cnt; ++i) {
            const KiskaSegU8 *sg = &kKiskaSeams[gm->seam_off + i];
            float ax = x0 + (float)sg->x0 * sx;
            float ay = y0 + (float)sg->y0 * sy;
            float bx = x0 + (float)sg->x1 * sx;
            float by = y0 + (float)sg->y1 * sy;
            float dx = bx - ax;
            float dy = by - ay;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > inset * 2.2f) {
                float ux = (dx / len) * inset;
                float uy = (dy / len) * inset;
                api->draw_line(ctx, ax + ux, ay + uy, bx - ux, by - uy, seam_lw, fill_col);
            }
        }
    }
}

static void draw_kiska_num_str(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                               const char *str, float cx, float cy, float cw, float ch_h,
                               uint32_t fill_col, uint32_t outline_col, float spacing_ratio) {
    size_t n = strlen(str);
    if (n == 0) return;
    float gap = roundf_k(cw * spacing_ratio);
    float total_w = (float)n * cw + (float)(n - 1u) * gap;
    float start_x = cx - total_w * 0.5f + cw * 0.5f;
    float olw = maxf(2.0f, ch_h * 0.12f);
    for (size_t i = 0; i < n; ++i) {
        draw_kiska_glyph(ctx, api, str[i], start_x + (float)i * (cw + gap), cy, cw, ch_h,
                         fill_col, outline_col, olw);
    }
}

static void draw_kiska_speed3(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float right_edge, float cy, float h,
                              int speed_val, int show_ghost_zeros) {
    float w   = roundf_k(h * 0.65f);
    float gap = roundf_k(h * 0.09f);
    char chs[3];
    int  ghosts[3];

    if (speed_val < 0) {
        chs[0] = '-'; chs[1] = '-'; chs[2] = '-';
        ghosts[0] = 1; ghosts[1] = 1; ghosts[2] = 0;
    } else {
        if (speed_val > 999) speed_val = 999;
        chs[0] = (char)('0' + (speed_val / 100) % 10);
        chs[1] = (char)('0' + (speed_val / 10) % 10);
        chs[2] = (char)('0' + (speed_val % 10));
        int lead = (speed_val < 10) ? 2 : ((speed_val < 100) ? 1 : 0);
        ghosts[0] = (lead >= 1);
        ghosts[1] = (lead >= 2);
        ghosts[2] = 0;
    }

    const uint32_t ghost_col = md_argb(255, 33, 36, 43);
    const uint32_t white_col = md_argb(255, 255, 255, 255);
    for (int i = 0; i < 3; ++i) {
        if (ghosts[i] && !show_ghost_zeros) continue;
        float cx = right_edge - (float)(2 - i) * (w + gap) - w * 0.5f;
        draw_kiska_glyph(ctx, api, chs[i], cx, cy, w, h,
                         ghosts[i] ? ghost_col : white_col, 0u, 0.0f);
    }
}

static void draw_kiska_gear_glyph(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                  float cx, float cy, float w, float h,
                                  uint8_t gear, const KtmModeProfile *mp,
                                  int is_fault, uint8_t fault_alpha) {
    char ch = (gear == 1u) ? 'D' : ((gear == 2u) ? 'R' : 'P');
    uint32_t col = (ch == 'P' || ch == 'N') ? md_argb(255, 68, 217, 96) : mp->gear_col;
    if (is_fault) {
        col = md_argb(fault_alpha, 255, 51, 51);
    }
    draw_kiska_glyph(ctx, api, ch, cx, cy, w, h, col, 0u, 0.0f);
}

static void draw_energy_pump_icon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                  float cx, float cy, float size, uint32_t col) {
    float w = size * 0.72f;
    float h = size * 0.92f;
    float x = cx - w * 0.5f;
    float y = cy - h * 0.5f;
    api->stroke_round_rect(ctx, x, y, w, h, 2.0f, 1.6f, col);
    api->fill_round_rect(ctx, x + w * 0.18f, y + h * 0.16f, w * 0.64f, h * 0.28f, 1.0f, col);
    api->draw_line(ctx, x + w, y + h * 0.35f, x + w + size * 0.24f, y + h * 0.52f, 1.5f, col);
    api->draw_line(ctx, x + w + size * 0.24f, y + h * 0.52f, x + w + size * 0.24f, y + h * 0.85f, 1.5f, col);
}

static void draw_tire_axle_icon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float cx, float cy, float r, uint32_t col) {
    api->stroke_circle(ctx, cx, cy, r, 1.6f, col);
    api->fill_circle(ctx, cx, cy, maxf(1.5f, r * 0.32f), col);
}

static void draw_phone_bat_icon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float x, float y, float w, float h,
                                int pct, int has_pct, int is_charging) {
    float cap_w  = maxf(2.0f, roundf_k(w * 0.10f));
    float body_w = w - cap_w;
    int warn     = has_pct && pct <= 20;
    uint32_t bd  = md_argb(255, 124, 132, 146);
    uint32_t col = is_charging ? md_argb(255, 68, 217, 96)
                               : (warn ? md_argb(255, 255, 59, 48) : md_argb(255, 203, 211, 224));
    api->stroke_round_rect(ctx, x, y, body_w, h, 2.0f, 1.2f, bd);
    api->fill_round_rect(ctx, x + body_w, y + h * 0.28f, cap_w, h * 0.44f, 1.0f, bd);
    if (has_pct && pct > 0) {
        float inner_w = maxf(1.0f, roundf_k((body_w - 4.0f) * clampf((float)pct / 100.0f, 0.0f, 1.0f)));
        api->fill_round_rect(ctx, x + 2.0f, y + 2.0f, inner_w, h - 4.0f, 1.0f, col);
    }
}

static void draw_kiska_slip_arc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float cx, float cy, float r, float ratio,
                                int is_regen, uint32_t accent, float u) {
    const float start_deg = -105.0f;
    const float sweep_deg = 210.0f;
    uint32_t col = is_regen ? md_argb(255, 0, 230, 118) : accent;
    float lw = maxf(2.5f, roundf_k(3.5f * u));

    api->draw_arc(ctx, cx, cy, r, lw, start_deg, sweep_deg, md_argb(255, 35, 40, 51), 0);
    if (ratio > 0.01f) {
        api->draw_arc(ctx, cx, cy, r, lw + 0.5f, start_deg, sweep_deg * clampf(ratio, 0.0f, 1.0f), col, 0);
    }

    const float degs[3] = { -105.0f, 0.0f, 105.0f };
    float tr1 = r - lw * 0.8f;
    float tr2 = r + lw * 0.8f;
    for (int i = 0; i < 3; ++i) {
        float rad = DEG2RAD(degs[i]);
        api->draw_line(ctx, cx + cosf(rad) * tr1, cy + sinf(rad) * tr1,
                       cx + cosf(rad) * tr2, cy + sinf(rad) * tr2,
                       maxf(1.0f, 1.2f * u), md_argb(255, 158, 167, 182));
    }

    api->draw_arc(ctx, cx - r * 0.12f, cy, r * 0.46f, maxf(1.2f, 1.6f * u),
                  -55.0f, 110.0f, md_argb(255, 176, 184, 198), 1);
    api->fill_circle(ctx, cx - r * 0.18f, cy, maxf(2.0f, 2.5f * u), col);

    /* Vector '+' above & '-' below arc */
    float sym_r = maxf(2.5f, 3.0f * u);
    float py_plus = cy - r - 6.0f * u;
    float py_min  = cy + r + 6.0f * u;
    api->draw_line(ctx, cx - sym_r, py_plus, cx + sym_r, py_plus, 1.3f * u, md_argb(255, 220, 226, 236));
    api->draw_line(ctx, cx, py_plus - sym_r, cx, py_plus + sym_r, 1.3f * u, md_argb(255, 220, 226, 236));
    api->draw_line(ctx, cx - sym_r, py_min,  cx + sym_r, py_min,  1.3f * u, md_argb(255, 138, 146, 160));
}

static void draw_turn_pill(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           float cx, float cy, int dir, int blink_on, float u) {
    uint32_t grn = md_argb(255, 0, 230, 118);
    uint32_t fg  = blink_on ? grn : md_with_alpha(grn, 60);
    float pw = 28.0f * u;
    float ph = 20.0f * u;
    if (blink_on) {
        api->fill_round_rect(ctx, cx - pw * 0.5f, cy - ph * 0.5f, pw, ph, 3.0f * u, md_with_alpha(grn, 42));
    }
    api->stroke_round_rect(ctx, cx - pw * 0.5f, cy - ph * 0.5f, pw, ph, 3.0f * u, 1.2f * u, fg);
    float d = (dir < 0) ? -1.0f : 1.0f;
    api->fill_triangle(ctx,
                       cx + d * 7.0f * u, cy,
                       cx - d * 1.5f * u, cy - 4.8f * u,
                       cx - d * 1.5f * u, cy + 4.8f * u,
                       fg);
    float sx = (dir < 0) ? (cx - 1.5f * u) : (cx - 6.8f * u);
    api->fill_round_rect(ctx, sx, cy - 1.8f * u, 8.2f * u, 3.6f * u, 0.8f * u, fg);
}

/* ---------------- Formatting Helpers ---------------- */

static void format_kiska_power(int32_t power_w, int valid,
                               char *num_out, size_t ncap,
                               char *unit_out, size_t ucap,
                               char *full_out, size_t fcap) {
    if (!valid) {
        snprintf(num_out, ncap, "--");
        snprintf(unit_out, ucap, "kW");
        snprintf(full_out, fcap, "-- kW");
        return;
    }
    int32_t abs_w = power_w < 0 ? -power_w : power_w;
    if (abs_w >= 1000) {
        if (abs_w >= 10000) {
            snprintf(num_out, ncap, "%.1f", (float)power_w / 1000.0f);
        } else {
            snprintf(num_out, ncap, "%.2f", (float)power_w / 1000.0f);
        }
        snprintf(unit_out, ucap, "kW");
    } else {
        snprintf(num_out, ncap, "%d", (int)power_w);
        snprintf(unit_out, ucap, "W");
    }
    snprintf(full_out, fcap, "%s %s", num_out, unit_out);
}

static void format_trip_duration(char *buf, size_t cap, int32_t sec) {
    if (sec <= 0) {
        snprintf(buf, cap, "--");
        return;
    }
    int mins = sec / 60;
    int hrs  = mins / 60;
    if (hrs > 0) {
        snprintf(buf, cap, "%d时%02d分", hrs, mins % 60);
    } else {
        snprintf(buf, cap, "%d分", mins > 0 ? mins : 1);
    }
}

static const char *compass_cardinal_en(int deg) {
    static const char *const DIRS[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    int norm = ((deg % 360) + 360) % 360;
    int idx  = ((norm + 22) / 45) % 8;
    return DIRS[idx];
}

/* ---------------- Ribbon & Twin-Wing Renderers ---------------- */

static void fill_grad3_h(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                         float x, float y, float w, float h,
                         uint32_t c0, uint32_t c1, uint32_t c2, float mid_frac) {
    if (w <= 0.5f || h <= 0.5f) return;
    float w0 = roundf_k(w * clampf(mid_frac, 0.1f, 0.9f));
    if (w0 < 1.0f) {
        api->fill_grad_h(ctx, x, y, w, h, 0.0f, c0, c2);
        return;
    }
    float w1 = w - w0;
    api->fill_grad_h(ctx, x, y, w0, h, 0.0f, c0, c1);
    if (w1 > 0.5f) {
        api->fill_grad_h(ctx, x + w0, y, w1, h, 0.0f, c1, c2);
    }
}

static void draw_kiska_linear_ribbon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     const KtmLayout *L, const KtmModeProfile *mp,
                                     float ribbon_val, float redline_val,
                                     int is_pwr_mode, int is_regen, float scale_max) {
    float u = L->u;
    float rx = L->body_x;
    float ry = L->ribbon_y;
    float rw = L->ribbon_area_w;
    float rh = L->ribbon_h;

    float anchor_gap = roundf_k(clampf(rh * 0.075f, 5.0f * u, 10.0f * u));
    float anchor_w   = maxf(3.0f, roundf_k(3.5f * u));
    api->fill_round_rect(ctx, rx, ry, anchor_w, rh, 1.0f, md_argb(255, 238, 242, 247));

    float bx   = rx + anchor_w + anchor_gap;
    float by   = ry;
    float bw   = maxf(100.0f, rw - anchor_w - anchor_gap);
    float bh   = rh;
    float cham = roundf_k(clampf(bh * 0.08f, 4.0f * u, 9.0f * u));

    /* 1. Dark metallic track background */
    fill_grad3_h(ctx, api, bx, by, bw, bh,
                 md_argb(255, 16, 18, 22), md_argb(255, 22, 25, 32), md_argb(255, 17, 19, 24), 0.55f);

    /* 2. Active fill gradient + inner top bevel strip */
    const float span_frac = 0.935f;
    float val_clamped = clampf(ribbon_val, 0.0f, 10.35f);
    float fill_ratio  = clampf((val_clamped / 10.0f) * span_frac, 0.0f, 1.0f);
    float cursor_x    = bx + bw * fill_ratio;

    uint32_t f0 = (is_pwr_mode && is_regen) ? md_argb(255, 5, 59, 36)   : mp->fill0;
    uint32_t f1 = (is_pwr_mode && is_regen) ? md_argb(255, 0, 168, 89)  : mp->fill1;
    uint32_t f2 = (is_pwr_mode && is_regen) ? md_argb(255, 0, 230, 118) : mp->fill2;
    uint32_t b0 = (is_pwr_mode && is_regen) ? md_argb(255, 8, 92, 56)   : mp->bevel0;
    uint32_t b1 = (is_pwr_mode && is_regen) ? md_argb(255, 77, 255, 158): mp->bevel1;
    uint32_t e0 = (is_pwr_mode && is_regen) ? md_argb(87, 0, 230, 118)  : mp->ember0;
    uint32_t e1 = (is_pwr_mode && is_regen) ? md_argb(31, 0, 168, 89)   : mp->ember1;

    if (cursor_x > bx + 1.0f) {
        float fill_w  = cursor_x - bx;
        float bevel_h = maxf(2.0f, roundf_k(bh * 0.105f));
        fill_grad3_h(ctx, api, bx, by, fill_w, bh, f0, f1, f2, 0.45f);
        api->fill_grad_h(ctx, bx, by, fill_w, bevel_h, 0.0f, b0, b1);
    }

    /* 3. Forward warm-ember glow falloff ahead of the cursor blade */
    float glow_w = minf(bx + bw - cursor_x, bw * 0.21f);
    if (glow_w > 4.0f && val_clamped > 0.08f) {
        float gw0 = roundf_k(glow_w * 0.40f);
        api->fill_grad_h(ctx, cursor_x, by, gw0, bh, 0.0f, e0, e1);
        if (glow_w - gw0 > 1.0f) {
            api->fill_grad_h(ctx, cursor_x + gw0, by, glow_w - gw0, bh, 0.0f, e1, md_with_alpha(e1, 0));
        }
    }

    /* 4. Top border rail (neutral slate up to redline, blazing red-orange from redline to end) */
    float rail_h      = maxf(2.0f, roundf_k(bh * 0.028f));
    float red_start_x = bx + bw * ((redline_val / 10.0f) * span_frac);
    if (red_start_x > bx) {
        api->fill_round_rect(ctx, bx, by, red_start_x - bx, rail_h, 0.0f, md_argb(255, 74, 80, 92));
    }
    if (bx + bw > red_start_x) {
        api->fill_round_rect(ctx, red_start_x, by, bx + bw - red_start_x, rail_h, 0.0f, md_argb(255, 255, 56, 0));
    }

    /* 5. Bottom hairline + emerald regen indicator strip */
    api->fill_round_rect(ctx, bx, by + bh - 1.0f, bw, 1.0f, 0.0f, md_argb(255, 42, 47, 56));
    if (is_regen) {
        float rg_h = maxf(2.0f, roundf_k(bh * 0.04f));
        api->fill_round_rect(ctx, bx, by + bh - rg_h, bw * 0.5f, rg_h, 0.0f, md_argb(255, 0, 230, 118));
    }

    /* 6. Inward ticks & KISKA custom chamfered scale numerals 1..10 */
    float major_h = roundf_k(bh * 0.205f);
    float minor_h = roundf_k(bh * 0.11f);
    float tick_w  = maxf(1.4f, roundf_k(1.8f * u));
    float dig_h   = roundf_k(clampf(bh * 0.23f, 10.0f * u, 30.0f * u));
    float dig_w   = roundf_k(dig_h * 0.72f);
    float dig_y   = by + bh * 0.50f;

    for (int i = 1; i <= 10; ++i) {
        float fi = (float)i;
        float tx = bx + bw * ((fi / 10.0f) * span_frac);
        int is_red     = (fi >= redline_val);
        int is_lit     = (fi <= val_clamped + 0.06f);
        int near_ahead = (!is_lit && (fi - val_clamped) <= 1.45f);
        uint32_t tick_col = is_red ? md_argb(255, 255, 56, 0)
                                   : (is_lit ? md_argb(255, 8, 9, 11) : md_argb(255, 64, 70, 82));

        api->fill_round_rect(ctx, tx - tick_w * 0.5f, by + rail_h, tick_w, major_h, 0.0f, tick_col);
        api->fill_round_rect(ctx, tx - tick_w * 0.5f, by + bh - major_h, tick_w, major_h, 0.0f, tick_col);

        if (i < 10) {
            float mfi = fi + 0.5f;
            float mx  = bx + bw * ((mfi / 10.0f) * span_frac);
            uint32_t m_col = (mfi >= redline_val) ? md_argb(153, 255, 56, 0)
                           : ((mfi <= val_clamped) ? md_argb(191, 8, 9, 11) : md_argb(115, 70, 77, 90));
            api->fill_round_rect(ctx, mx - 0.6f, by + rail_h, 1.2f, minor_h, 0.0f, m_col);
        }

        uint32_t num_col = md_argb(255, 108, 115, 128);
        uint32_t out_col = 0u;
        if (is_red) {
            num_col = md_argb(255, 255, 61, 0);
            out_col = md_argb(255, 8, 9, 12);
        } else if (is_lit) {
            num_col = md_argb(255, 9, 10, 13);
        } else if (near_ahead) {
            num_col = md_argb(255, 255, 255, 255);
            out_col = md_argb(255, 8, 9, 12);
        }

        char nbuf[4];
        snprintf(nbuf, sizeof(nbuf), "%d", i);
        draw_kiska_num_str(ctx, api, nbuf, tx, dig_y, dig_w, dig_h, num_col, out_col, 0.14f);
    }

    /* 7. Crisp pure-white vertical cursor blade */
    if (val_clamped > 0.03f) {
        float blade_w = maxf(2.5f, roundf_k(3.2f * u));
        api->fill_round_rect(ctx, cursor_x - blade_w * 0.5f, by, blade_w, bh, 0.0f, md_argb(255, 255, 255, 255));
    }

    /* 8. Micro scale unit caption tucked at bottom-right */
    float unit_px = 11.5f * u;
    float unit_x  = bx + bw - roundf_k(cham * 0.55f + 2.0f * u);
    char utop[20], ubot[16];
    if (is_pwr_mode) {
        snprintf(utop, sizeof(utop), "%s", is_regen ? "REGEN" : "X 0.6");
        snprintf(ubot, sizeof(ubot), "KW");
    } else {
        int step_u = (int)roundf_k(scale_max / 10.0f);
        snprintf(utop, sizeof(utop), "X %d", step_u > 0 ? step_u : 10);
        snprintf(ubot, sizeof(ubot), "KM/H");
    }
    api->draw_text(ctx, unit_x, by + bh - 22.0f * u, unit_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 228, 232, 239), utop);
    api->draw_text(ctx, unit_x, by + bh - 9.0f * u, unit_px, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 180, 188, 200), ubot);

    /* 9. Right 45-degree KISKA chamfer corner masks (exact obsidian matte scanline match) */
    uint32_t bg_tr = obsidian_bg_at_y(by, L->H);
    uint32_t bg_br = obsidian_bg_at_y(by + bh, L->H);
    api->fill_triangle(ctx, bx + bw - cham, by - 1.0f, bx + bw + 1.5f, by - 1.0f, bx + bw + 1.5f, by + cham, bg_tr);
    api->fill_triangle(ctx, bx + bw - cham, by + bh + 1.0f, bx + bw + 1.5f, by + bh + 1.0f, bx + bw + 1.5f, by + bh - cham, bg_br);
}

static void draw_rcr_wing_ribbon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 const KtmLayout *L, const KtmModeProfile *mp,
                                 float bx, float by, float bw, float bh, int is_rtl,
                                 float ribbon_val, float redline_val, int is_pwr_mode, int is_regen) {
    float u    = L->u;
    float cham = roundf_k(clampf(bh * 0.12f, 6.0f * u, 13.0f * u));

    fill_grad3_h(ctx, api, bx, by, bw, bh,
                 md_argb(255, 16, 18, 22), md_argb(255, 22, 25, 32), md_argb(255, 16, 18, 22), 0.50f);

    float val_clamped = clampf(ribbon_val, 0.0f, 10.0f);
    float fill_frac   = clampf(val_clamped / 10.6f, 0.0f, 0.96f);

    uint32_t f0 = (is_pwr_mode && is_regen) ? md_argb(255, 5, 59, 36)   : mp->fill0;
    uint32_t f1 = (is_pwr_mode && is_regen) ? md_argb(255, 0, 168, 89)  : mp->fill1;
    uint32_t f2 = (is_pwr_mode && is_regen) ? md_argb(255, 0, 230, 118) : mp->fill2;
    uint32_t b0 = (is_pwr_mode && is_regen) ? md_argb(255, 8, 92, 56)   : mp->bevel0;
    uint32_t b1 = (is_pwr_mode && is_regen) ? md_argb(255, 77, 255, 158): mp->bevel1;
    uint32_t e0 = (is_pwr_mode && is_regen) ? md_argb(87, 0, 230, 118)  : mp->ember0;

    float bevel_h = maxf(2.0f, roundf_k(bh * 0.10f));
    if (!is_rtl) {
        float cx_pos = bx + bw * fill_frac;
        if (cx_pos > bx + 1.0f) {
            fill_grad3_h(ctx, api, bx, by, cx_pos - bx, bh, f0, f1, f2, 0.50f);
            api->fill_grad_h(ctx, bx, by, cx_pos - bx, bevel_h, 0.0f, b0, b1);
        }
        float gw = minf(bx + bw - cx_pos, bw * 0.18f);
        if (gw > 3.0f && val_clamped > 0.1f) {
            api->fill_grad_h(ctx, cx_pos, by, gw, bh, 0.0f, e0, md_with_alpha(e0, 0));
        }
    } else {
        float cx_pos = bx + bw * (1.0f - fill_frac);
        float fw = bx + bw - cx_pos;
        if (fw > 1.0f) {
            fill_grad3_h(ctx, api, cx_pos, by, fw, bh, f2, f1, f0, 0.50f);
            api->fill_grad_h(ctx, cx_pos, by, fw, bevel_h, 0.0f, b1, b0);
        }
        float gw = minf(cx_pos - bx, bw * 0.18f);
        if (gw > 3.0f && val_clamped > 0.1f) {
            api->fill_grad_h(ctx, cx_pos - gw, by, gw, bh, 0.0f, md_with_alpha(e0, 0), e0);
        }
    }

    float rail_h  = maxf(2.0f, roundf_k(bh * 0.03f));
    float major_h = roundf_k(bh * 0.21f);
    float tick_w  = maxf(1.2f, roundf_k(1.5f * u));
    float dig_h   = roundf_k(clampf(bh * 0.22f, 11.0f * u, 25.0f * u));
    float dig_w   = roundf_k(dig_h * 0.68f);
    float dig_y   = by + bh * 0.50f;

    api->fill_round_rect(ctx, bx, by, bw, rail_h, 0.0f, md_argb(255, 56, 62, 74));
    api->fill_round_rect(ctx, bx, by + bh - 1.0f, bw, 1.0f, 0.0f, md_argb(255, 38, 43, 52));

    for (int i = 1; i <= 10; ++i) {
        float fi     = (float)i;
        float t_norm = fi / 10.75f;
        float tx     = is_rtl ? (bx + bw * (1.0f - t_norm)) : (bx + bw * t_norm);
        int is_red     = (fi >= redline_val);
        int is_lit     = (fi <= val_clamped + 0.06f);
        int near_ahead = (!is_lit && (fi - val_clamped) <= 1.4f);
        uint32_t tick_col = is_red ? md_argb(255, 255, 61, 0)
                                   : (is_lit ? md_argb(255, 8, 9, 11) : md_argb(255, 64, 70, 82));

        api->fill_round_rect(ctx, tx - tick_w * 0.5f, by + rail_h, tick_w, major_h, 0.0f, tick_col);
        api->fill_round_rect(ctx, tx - tick_w * 0.5f, by + bh - major_h, tick_w, major_h, 0.0f, tick_col);

        uint32_t num_col = md_argb(255, 107, 114, 128);
        uint32_t out_col = 0u;
        if (is_red) {
            num_col = md_argb(255, 255, 61, 0);
            out_col = md_argb(255, 8, 9, 12);
        } else if (is_lit) {
            num_col = md_argb(255, 9, 10, 13);
        } else if (near_ahead) {
            num_col = md_argb(255, 255, 255, 255);
            out_col = md_argb(255, 8, 9, 12);
        }
        char nbuf[4];
        snprintf(nbuf, sizeof(nbuf), "%d", i);
        draw_kiska_num_str(ctx, api, nbuf, tx, dig_y, dig_w, dig_h, num_col, out_col, 0.14f);
    }

    if (val_clamped > 0.03f) {
        float blade_w  = maxf(2.2f, roundf_k(2.8f * u));
        float cursor_x = is_rtl ? (bx + bw * (1.0f - fill_frac)) : (bx + bw * fill_frac);
        api->fill_round_rect(ctx, cursor_x - blade_w * 0.5f, by, blade_w, bh, 0.0f, md_argb(255, 255, 255, 255));
    }

    /* Inner 45-degree chamfer mask facing central gear + signature 990 RC R orange redline bracket jaw */
    uint32_t bg_bot  = obsidian_bg_at_y(by + bh, L->H);
    uint32_t jaw_col = md_argb(255, 255, 61, 0);
    float red_zone_w = roundf_k(bw * maxf(0.18f, (10.75f - redline_val) / 10.75f));
    float jaw_lw     = maxf(2.0f, roundf_k(2.5f * u));

    if (!is_rtl) {
        api->fill_triangle(ctx, bx + bw - cham, by + bh + 1.5f, bx + bw + 1.5f, by + bh + 1.5f, bx + bw + 1.5f, by - 1.0f, bg_bot);
        float sx = bx + bw - red_zone_w;
        api->draw_line(ctx, sx, by, bx + bw, by, jaw_lw, jaw_col);
        api->draw_line(ctx, bx + bw, by, bx + bw - cham, by + bh, jaw_lw, jaw_col);
        api->draw_line(ctx, bx + bw - cham, by + bh, sx, by + bh, jaw_lw, jaw_col);
    } else {
        api->fill_triangle(ctx, bx - 1.5f, by - 1.0f, bx - 1.5f, by + bh + 1.5f, bx + cham, by + bh + 1.5f, bg_bot);
        float ex = bx + red_zone_w;
        api->draw_line(ctx, ex, by, bx, by, jaw_lw, jaw_col);
        api->draw_line(ctx, bx, by, bx + cham, by + bh, jaw_lw, jaw_col);
        api->draw_line(ctx, bx + cham, by + bh, ex, by + bh, jaw_lw, jaw_col);
    }
}

/* ---------------- Extended ABI v2.1 Safe Wrappers & Sprite Lookup ---------------- */

static int has_ext_api(const MiniDashHostApi *api) {
    return api != NULL && api->struct_size >= (uint32_t)sizeof(MiniDashHostApi);
}

static void safe_set_clip(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          float x, float y, float w, float h) {
    if (has_ext_api(api) && api->set_clip_rect != NULL) {
        int16_t ix = (int16_t)floorf(x);
        int16_t iy = (int16_t)floorf(y);
        int16_t iw = (int16_t)ceilf(x + w) - ix;
        int16_t ih = (int16_t)ceilf(y + h) - iy;
        if (iw < 0) iw = 0;
        if (ih < 0) ih = 0;
        api->set_clip_rect(ctx, ix, iy, iw, ih);
    }
}

static void safe_reset_clip(MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (has_ext_api(api) && api->set_clip_rect != NULL) {
        api->set_clip_rect(ctx, 0, 0, 0, 0);
    }
}

static void safe_fill_grad_v(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             float x, float y, float w, float h, float r,
                             uint32_t c_top, uint32_t c_bot) {
    if (w <= 0.5f || h <= 0.5f) return;
    if (has_ext_api(api) && api->fill_grad_v != NULL) {
        api->fill_grad_v(ctx, x, y, w, h, r, c_top, c_bot);
    } else {
        api->fill_round_rect(ctx, x, y, w, h, r, c_top);
    }
}

static void safe_elliptical_glow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 float cx, float cy, float rx, float ry,
                                 float rot_deg, uint32_t inner_argb) {
    if (rx <= 1.0f || ry <= 1.0f || (inner_argb >> 24) == 0u) return;
    if (has_ext_api(api) && api->draw_elliptical_glow != NULL) {
        api->draw_elliptical_glow(ctx, cx, cy, rx, ry, rot_deg, inner_argb);
    } else {
        api->draw_radial_glow(ctx, cx, cy, minf(rx, ry), inner_argb);
    }
}

static int safe_draw_sprite_rect(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 int32_t sprite_id, float x, float y, float w, float h,
                                 uint8_t alpha, float rot_deg) {
    if (sprite_id >= 0 && has_ext_api(api) && api->draw_sprite_rect != NULL) {
        api->draw_sprite_rect(ctx, sprite_id, x, y, w, h, alpha, rot_deg);
        return 1;
    }
    return 0;
}

static void resolve_mode_sprites(KtmH88State *st, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (st->sprites_resolved) return;
    for (int i = 0; i < 4; ++i) st->spr_scene[i] = -1;
    st->spr_hero[0] = st->spr_hero[1] = -1;
    st->spr_rider[0] = st->spr_rider[1] = -1;

    if (api && api->find_sprite != NULL) {
        st->spr_scene[KTM_MODE_SPORT]  = api->find_sprite(ctx, "assets/scene_sport.png");
        st->spr_scene[KTM_MODE_STREET] = api->find_sprite(ctx, "assets/scene_street.png");
        st->spr_scene[KTM_MODE_ECO]    = api->find_sprite(ctx, "assets/scene_eco.png");

        st->spr_hero[0]  = api->find_sprite(ctx, "assets/ae5_hero.png");
        st->spr_hero[1]  = api->find_sprite(ctx, "assets/moto_hero.png");
        st->spr_rider[0] = api->find_sprite(ctx, "assets/ae5_rider.png");
        st->spr_rider[1] = api->find_sprite(ctx, "assets/rider_pass.png");
    }
    st->sprites_resolved = 1;
}

/* ---------------- KISKA Native Ride Mode Switcher VFX Engine (v1.0.5) ---------------- */

#define MFX_SLIDE_IN_DUR      0.24f
#define MFX_FRESH_ROLL_START  0.13f
#define MFX_FRESH_ROLL_SWAP   0.21f
#define MFX_RESWITCH_T        0.08f
#define MFX_RESWITCH_SWAP     0.15f
#define MFX_PULSE_START       1.24f
#define MFX_PULSE_DUR         0.22f
#define MFX_CONFIRM_T         1.46f
#define MFX_SLIDE_OUT_START   1.82f
#define MFX_SLIDE_OUT_DUR     0.30f
#define MFX_TOTAL_DUR         2.12f
#define MFX_RESONANCE_DUR     0.28f

typedef struct {
    float start, dur, height, tyre_y, opacity;
} KtmRiderPass;

typedef struct {
    float        focus;
    float        ground;
    int          near_cnt;
    KtmRiderPass near_passes[2];
} KtmSceneSpec;

typedef struct {
    int          veh_idx; /* 0 = AE5, 1 = KTM */
    float        hero_aspect;
    float        rider_aspect;
    float        front_x, front_y;
    float        rear_x, rear_y;
} KtmVehicleSpec;

static const KtmVehicleSpec kVehicles[2] = {
    { /* 0: ZEEHO AE5 */
        0, 568.0f / 640.0f, 582.0f / 402.0f, 0.862f, 0.991f, 0.160f, 0.881f
    },
    { /* 1: KTM Street Moto */
        1, 640.0f / 521.0f, 612.0f / 431.0f, 0.844f, 0.985f, 0.141f, 0.909f
    }
};

static KtmSceneSpec get_mode_scene_spec(int mode_id) {
    KtmSceneSpec s;
    memset(&s, 0, sizeof(s));
    switch (mode_id) {
        case KTM_MODE_STREET:
            s.focus = 0.48f; s.ground = 0.829f;
            s.near_cnt = 2;
            s.near_passes[0] = (KtmRiderPass){ 0.12f, 0.31f, 0.71f, 1.16f, 0.89f };
            s.near_passes[1] = (KtmRiderPass){ 0.59f, 0.32f, 0.78f, 1.12f, 0.91f };
            break;
        case KTM_MODE_ECO:
            s.focus = 0.48f; s.ground = 0.822f;
            break;
        case KTM_MODE_SPORT:
        default:
            s.focus = 0.56f; s.ground = 0.829f;
            s.near_cnt = 2;
            s.near_passes[0] = (KtmRiderPass){ 0.13f, 0.34f, 0.85f, 1.05f, 0.98f };
            s.near_passes[1] = (KtmRiderPass){ 0.60f, 0.35f, 0.94f, 1.08f, 0.97f };
            break;
    }
    return s;
}

static void resolve_mode_fx_palette(const KtmModeProfile *mp, KtmModeFxPalette *pal) {
    int key = mp ? mp->id : KTM_MODE_SPORT;
    if (key == KTM_MODE_STREET) {
        pal->title_col = md_argb(255, 216, 221, 230);
        pal->base_r = 27; pal->base_g = 29; pal->base_b = 34;
        pal->panel_base = md_argb(255, 27, 29, 34);
        pal->panel_edge = md_argb(255, 17, 19, 24);
        pal->glow_r = 130; pal->glow_g = 138; pal->glow_b = 150;
        pal->rail_r = 204; pal->rail_g = 212; pal->rail_b = 224;
        pal->confirm_box_col = md_argb(255, 142, 149, 160);
        pal->page_index = 1;
        return;
    }
    if (key == KTM_MODE_ECO) {
        pal->title_col = md_argb(255, 56, 224, 139);
        pal->base_r = 7; pal->base_g = 27; pal->base_b = 18;
        pal->panel_base = md_argb(255, 7, 27, 18);
        pal->panel_edge = md_argb(255, 4, 16, 11);
        pal->glow_r = 22; pal->glow_g = 138; pal->glow_b = 82;
        pal->rail_r = 40; pal->rail_g = 209; pal->rail_b = 124;
        pal->confirm_box_col = md_argb(255, 36, 166, 101);
        pal->page_index = 0;
        return;
    }
    /* SPORT */
    pal->title_col = md_argb(255, 241, 104, 33);
    pal->base_r = 33; pal->base_g = 11; pal->base_b = 2;
    pal->panel_base = md_argb(255, 33, 11, 2);
    pal->panel_edge = md_argb(255, 18, 7, 3);
    pal->glow_r = 188; pal->glow_g = 68; pal->glow_b = 8;
    pal->rail_r = 238; pal->rail_g = 72; pal->rail_b = 24;
    pal->confirm_box_col = md_argb(255, 199, 103, 53);
    pal->page_index = 2;
}

static void init_idle_mode_fx(KtmModeFxState *fx, const KtmModeProfile *mp) {
    memset(fx, 0, sizeof(*fx));
    fx->prev_mode = *mp;
    fx->next_mode = *mp;
    fx->hud_mode  = *mp;
}

static void trigger_mode_switch_fx(KtmModeFxState *fx, const KtmModeProfile *prev, const KtmModeProfile *next) {
    if (fx->active) {
        float swap_t = fx->is_reswitch ? MFX_RESWITCH_SWAP : MFX_FRESH_ROLL_SWAP;
        KtmModeProfile cur_card = (fx->t >= swap_t) ? fx->next_mode : fx->prev_mode;
        KtmModeProfile cur_hud  = (fx->t >= MFX_CONFIRM_T) ? fx->next_mode : fx->hud_mode;
        float start_frac = 0.0f;
        if (fx->t >= MFX_SLIDE_OUT_START) {
            float pout = clampf((fx->t - MFX_SLIDE_OUT_START) / MFX_SLIDE_OUT_DUR, 0.0f, 1.0f);
            start_frac = smoothstepf(pout);
        } else if (fx->is_reswitch && fx->reentry_start_dx_frac > 0.0f) {
            float ppull = clampf((fx->t - MFX_RESWITCH_T) / 0.14f, 0.0f, 1.0f);
            start_frac = (1.0f - ease_out_cubic(ppull)) * fx->reentry_start_dx_frac;
        } else if (!fx->is_reswitch && fx->t < MFX_SLIDE_IN_DUR) {
            float pin = clampf(fx->t / MFX_SLIDE_IN_DUR, 0.0f, 1.0f);
            start_frac = 1.0f - ease_out_cubic(pin);
        }
        fx->prev_mode = cur_card;
        fx->next_mode = *next;
        fx->hud_mode  = cur_hud;
        fx->is_reswitch = 1;
        fx->reentry_start_dx_frac = start_frac;
        fx->t = MFX_RESWITCH_T;
        fx->resonance_rem = 0.0f;
    } else {
        fx->active = 1;
        fx->prev_mode = *prev;
        fx->next_mode = *next;
        fx->hud_mode  = *prev;
        fx->is_reswitch = 0;
        fx->reentry_start_dx_frac = 1.0f;
        fx->t = 0.0f;
        fx->resonance_rem = 0.0f;
    }
}

static void step_mode_switch_fx(KtmModeFxState *fx, float dt, int enabled) {
    if (!enabled) {
        fx->active = 0;
        fx->resonance_rem = 0.0f;
        return;
    }
    if (fx->active) {
        fx->t += dt;
        if (fx->t >= MFX_TOTAL_DUR) {
            fx->active = 0;
            fx->t = MFX_TOTAL_DUR;
            fx->hud_mode = fx->next_mode;
            fx->resonance_rem = MFX_RESONANCE_DUR;
        }
    } else if (fx->resonance_rem > 0.0f) {
        fx->resonance_rem = maxf(0.0f, fx->resonance_rem - dt);
    }
}

static float compute_drawer_offset_frac(const KtmModeFxState *fx) {
    float t = fx->t;
    if (t >= MFX_SLIDE_OUT_START) {
        return smoothstepf(clampf((t - MFX_SLIDE_OUT_START) / MFX_SLIDE_OUT_DUR, 0.0f, 1.0f));
    }
    if (!fx->is_reswitch) {
        return 1.0f - ease_out_cubic(clampf(t / MFX_SLIDE_IN_DUR, 0.0f, 1.0f));
    }
    if (fx->reentry_start_dx_frac > 0.0f) {
        float ppull = clampf((t - MFX_RESWITCH_T) / 0.14f, 0.0f, 1.0f);
        return (1.0f - ease_out_cubic(ppull)) * fx->reentry_start_dx_frac;
    }
    return 0.0f;
}

static void draw_kiska_back_arrow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                  float cx, float cy, float sz, uint32_t col) {
    float lw = maxf(1.6f, sz * 0.14f);
    float r  = sz * 0.24f;
    float lx = cx - sz * 0.34f;
    float rx = cx + sz * 0.22f;
    float ty = cy - sz * 0.16f;
    float by = cy + sz * 0.32f;

    api->draw_line(ctx, lx, ty, rx, ty, lw, col);
    api->draw_arc(ctx, rx, ty + r, r, lw, -90.0f, 180.0f, col, 1);
    api->draw_line(ctx, rx, by, cx - sz * 0.06f, by, lw, col);

    float ah = sz * 0.22f;
    api->draw_line(ctx, lx + ah, ty - ah * 0.78f, lx - sz * 0.04f, ty, lw, col);
    api->draw_line(ctx, lx - sz * 0.04f, ty, lx + ah, ty + ah * 0.78f, lw, col);
}

static void draw_kiska_checkmark(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 float cx, float cy, float w, float h,
                                 uint32_t col, float lw, uint32_t backing_col) {
    float x1 = cx - w * 0.48f, y1 = cy + h * 0.02f;
    float x2 = cx - w * 0.10f, y2 = cy + h * 0.44f;
    float x3 = cx + w * 0.50f, y3 = cy - h * 0.44f;
    if ((backing_col >> 24) != 0u) {
        api->draw_line(ctx, x1, y1, x2, y2, lw + 2.4f, backing_col);
        api->draw_line(ctx, x2, y2, x3, y3, lw + 2.4f, backing_col);
    }
    api->draw_line(ctx, x1, y1, x2, y2, lw, col);
    api->draw_line(ctx, x2, y2, x3, y3, lw, col);
}

static void draw_kiska_confirm_ctrl(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    float bx, float by, float bw, float bh, float br,
                                    float t, const KtmModeFxPalette *pal, float u) {
    float cx = bx + bw * 0.5f;
    float cy = by + bh * 0.5f;
    float cw = roundf_k(clampf(bh * 0.48f, 15.0f * u, 24.0f * u));
    float ch = roundf_k(cw * 0.72f);
    float lw = maxf(2.2f, roundf_k(2.8f * u));

    if (t >= MFX_CONFIRM_T) {
        float pop_p = clampf((t - MFX_CONFIRM_T) / 0.09f, 0.0f, 1.0f);
        float pop_s = (pop_p < 1.0f) ? (1.0f + 0.12f * sinf(pop_p * (float)M_PI)) : 1.0f;
        draw_kiska_checkmark(ctx, api, cx, cy, cw * 1.12f * pop_s, ch * 1.12f * pop_s,
                             md_argb(255, 255, 255, 255), lw + 0.5f, md_argb(255, 8, 9, 12));
        return;
    }

    float alpha = 1.0f;
    float scale = 1.0f;
    if (t >= MFX_PULSE_START) {
        float p = clampf((t - MFX_PULSE_START) / MFX_PULSE_DUR, 0.0f, 1.0f);
        if (p < 0.5f) {
            float k = p * 2.0f;
            alpha = lerpf(1.0f, 0.42f, k);
            scale = lerpf(1.0f, 0.96f, k);
        } else {
            float k = (p - 0.5f) * 2.0f;
            alpha = lerpf(0.42f, 0.78f, k);
            scale = lerpf(0.96f, 1.0f, k);
        }
    }
    float sw = bw * scale;
    float sh = bh * scale;
    api->fill_round_rect(ctx, cx - sw * 0.5f, cy - sh * 0.5f, sw, sh, br,
                         md_argb((uint8_t)(20.0f * alpha + 0.5f), pal->rail_r, pal->rail_g, pal->rail_b));
    api->stroke_round_rect(ctx, cx - sw * 0.5f, cy - sh * 0.5f, sw, sh, br,
                           maxf(1.4f, 1.8f * u), mul_alpha(pal->confirm_box_col, alpha));
    draw_kiska_checkmark(ctx, api, cx, cy, cw * scale, ch * scale,
                         mul_alpha(pal->confirm_box_col, alpha), lw, 0u);
}

static void draw_kiska_passing_riders(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      const KtmH88State *st,
                                      float card_x, float card_y, float card_w, float card_h,
                                      const KtmVehicleSpec *veh,
                                      const KtmRiderPass *passes, int pass_cnt,
                                      float scene_t) {
    int32_t rider_spr = st->spr_rider[veh->veh_idx];
    if (rider_spr < 0) rider_spr = st->spr_rider[1 - veh->veh_idx];
    if (rider_spr < 0) return;

    for (int i = 0; i < pass_cnt; ++i) {
        float p = (scene_t - passes[i].start) / passes[i].dur;
        if (p <= 0.0f || p >= 1.0f) continue;
        float depth = 0.92f + 0.12f * p;
        float rh = minf(card_h * passes[i].height,
                        card_w * 0.65f / veh->rider_aspect) * depth;
        float rw = rh * veh->rider_aspect;
        float cx = lerpf(card_x + card_w * 0.60f + rw * 0.28f,
                         card_x - rw * 0.64f, p);
        float contact_y = card_y + card_h * passes[i].tyre_y + rh * (p - 0.4f) * 0.10f;
        float cy = contact_y - rh * 0.49f;
        float alpha = passes[i].opacity * smoothstepf(p / 0.09f) * smoothstepf((1.0f - p) / 0.13f);
        if (cx - rw * 0.5f >= card_x + card_w * 0.64f || cx + rw * 0.72f <= card_x) continue;

        safe_elliptical_glow(ctx, api, cx + rw * 0.10f, contact_y - rh * 0.023f,
                             rw * 0.51f, rh * 0.11f, 0.0f,
                             md_argb((uint8_t)(alpha * 0.34f * 255.0f + 0.5f), 255, 45, 24));
        uint8_t a8 = (uint8_t)(clampf(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
        safe_draw_sprite_rect(ctx, api, rider_spr, cx - rw * 0.5f, cy - rh * 0.5f, rw, rh, a8, 0.0f);
    }
}

static void draw_kiska_mode_artwork(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    const KtmH88State *st,
                                    float card_x, float card_y, float card_w, float card_h,
                                    int mode_id, const KtmModeFxPalette *pal,
                                    float u, float scene_t, const KtmVehicleSpec *veh,
                                    float clip_min_x, float clip_max_x) {
    KtmSceneSpec sc = get_mode_scene_spec(mode_id);
    float art_w     = roundf_k(card_w * 0.64f);
    float subject_x = card_x + card_w * 0.274f;
    float photo_w   = maxf(art_w, card_h * 2.0f);
    float photo_h   = photo_w * 0.5f;
    float photo_x   = clampf(subject_x - photo_w * sc.focus, card_x + art_w - photo_w, card_x);

    float bh       = minf(card_h * 0.70f,
                          (card_w * 0.288f) / veh->hero_aspect);
    float bw       = bh * veh->hero_aspect;
    float ground_y = card_y + card_h * sc.ground;
    float bike_x   = subject_x - bw * 0.5f;
    float bike_y   = ground_y - bh * veh->front_y;

    float ax0 = maxf(clip_min_x, card_x);
    float ax1 = minf(clip_max_x, card_x + art_w);
    if (ax1 <= ax0 + 1.0f) return;

    safe_set_clip(ctx, api, ax0, card_y, ax1 - ax0, card_h);

    /* 1. Scene backdrop plate */
    int32_t scene_spr = (mode_id >= 1 && mode_id <= 3) ? st->spr_scene[mode_id] : -1;
    if (!safe_draw_sprite_rect(ctx, api, scene_spr, photo_x, card_y - (photo_h - card_h) * 0.35f,
                               photo_w, photo_h, 255, 0.0f)) {
        /* Graceful fallback if assets not loaded (e.g. cold P0 NVM slot) */
        safe_fill_grad_v(ctx, api, card_x, card_y, art_w, card_h, 0.0f,
                         md_argb(255, (uint8_t)(pal->base_r + 12), (uint8_t)(pal->base_g + 12), (uint8_t)(pal->base_b + 14)),
                         pal->panel_edge);
        safe_elliptical_glow(ctx, api, subject_x, card_y + card_h * 0.52f,
                             art_w * 0.52f, card_h * 0.42f, 0.0f,
                             md_argb(120, pal->glow_r, pal->glow_g, pal->glow_b));
    }

        /* 3. Parked vehicle hero with realistic ground umbra + front/rear tire contact shadows */
    int32_t hero_spr = st->spr_hero[veh->veh_idx];
    if (hero_spr < 0) hero_spr = st->spr_hero[1 - veh->veh_idx];
    if (hero_spr >= 0) {
        float fx = bike_x + bw * veh->front_x;
        float fy = bike_y + bh * veh->front_y;
        float rx = bike_x + bw * veh->rear_x;
        float ry = bike_y + bh * veh->rear_y;
        float pitch = atan2f(fy - ry, fx - rx) * (float)(180.0 / M_PI);
        safe_elliptical_glow(ctx, api, (fx + rx) * 0.5f - bw * 0.045f, (fy + ry) * 0.5f + bh * 0.004f,
                             bw * 0.57f, bh * 0.056f, pitch, md_argb(186, 0, 0, 0));
        safe_elliptical_glow(ctx, api, rx, ry, bw * 0.145f, bh * 0.024f, pitch, md_argb(209, 0, 0, 0));
        safe_elliptical_glow(ctx, api, fx, fy, bw * 0.180f, bh * 0.031f, pitch, md_argb(230, 0, 0, 0));
        safe_draw_sprite_rect(ctx, api, hero_spr, bike_x, bike_y, bw, bh, 255, 0.0f);
    }

    /* 4. Near foreground passing riders in front of parked bike (Sport, Street) */
    if (sc.near_cnt > 0) {
        draw_kiska_passing_riders(ctx, api, st, card_x, card_y, card_w, card_h, veh,
                                  sc.near_passes, sc.near_cnt, scene_t);
    }

    /* 6. Subtle bottom foot darkening vignette */
    float foot_h = card_h * 0.20f;
    safe_fill_grad_v(ctx, api, card_x, card_y + card_h - foot_h, art_w, foot_h, 0.0f,
                     md_argb(0, 5, 7, 10), md_argb(77, 5, 7, 10));

    /* 7. Seamless multi-stop horizontal dissolve from photograph into panelBase
     *    Clip each sub-segment to exact integer boundaries so 1px AA fringes never double-blend. */
    float dis_x = floorf(card_x + card_w * 0.365f);
    float dis_e = floorf(card_x + art_w - 6.0f * u);
    float dis_w = dis_e - dis_x;
    if (dis_w > 6.0f) {
        float x1 = floorf(dis_x + dis_w * 0.24f);
        float x2 = floorf(dis_x + dis_w * 0.64f);
        uint32_t c0 = md_argb(0,   pal->base_r, pal->base_g, pal->base_b);
        uint32_t c1 = md_argb(59,  pal->base_r, pal->base_g, pal->base_b);
        uint32_t c2 = md_argb(217, pal->base_r, pal->base_g, pal->base_b);
        uint32_t c3 = pal->panel_base;
        float s0_l = maxf(ax0, dis_x), s0_r = minf(ax1, x1);
        if (s0_r > s0_l) {
            safe_set_clip(ctx, api, s0_l, card_y, s0_r - s0_l, card_h);
            api->fill_grad_h(ctx, dis_x, card_y, maxf(1.0f, x1 - dis_x), card_h, 0.0f, c0, c1);
        }
        float s1_l = maxf(ax0, x1), s1_r = minf(ax1, x2);
        if (s1_r > s1_l) {
            safe_set_clip(ctx, api, s1_l, card_y, s1_r - s1_l, card_h);
            api->fill_grad_h(ctx, x1, card_y, maxf(1.0f, x2 - x1), card_h, 0.0f, c1, c2);
        }
        float s2_l = maxf(ax0, x2), s2_r = minf(ax1, dis_e);
        if (s2_r > s2_l) {
            safe_set_clip(ctx, api, s2_l, card_y, s2_r - s2_l, card_h);
            api->fill_grad_h(ctx, x2, card_y, maxf(1.0f, dis_e - x2), card_h, 0.0f, c2, c3);
        }
        float s3_l = maxf(ax0, dis_e), s3_r = ax1;
        if (s3_r > s3_l) {
            safe_set_clip(ctx, api, s3_l, card_y, s3_r - s3_l, card_h);
            api->fill_round_rect(ctx, dis_e - 1.0f, card_y, (card_x + art_w) - dis_e + 2.0f,
                                 card_h, 0.0f, c3);
        }
        safe_set_clip(ctx, api, ax0, card_y, ax1 - ax0, card_h);
    }
}

static void draw_kiska_compact_left_hud(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                        const KtmH88State *st, const MiniDashTelemetry *t,
                                        const KtmOptions *opt, const KtmModeProfile *hud_mode,
                                        float x, float y, float w, float h, float u, float sy,
                                        float alpha_mul, int has_power, int is_regen,
                                        int is_cruise, int any_fault, uint8_t fault_alpha) {
    if (alpha_mul <= 0.01f) return;

    float trim_w = maxf(2.0f, roundf_k(2.5f * u));
    api->fill_round_rect(ctx, x, y + roundf_k(h * 0.36f), trim_w, roundf_k(h * 0.32f), 1.0f,
                         mul_alpha(md_argb(255, 47, 54, 67), alpha_mul));

    float in_x = x + trim_w + roundf_k(8.0f * u);
    float in_w = maxf(100.0f, w - trim_w - roundf_k(10.0f * u));

    /* Upper band: Power-level digit + Slip/Power arc + Giant KISKA Gear */
    float upper_h  = roundf_k(h * 0.44f);
    float upper_cy = y + upper_h * 0.50f;

    float gear_h = roundf_k(clampf(upper_h * 0.78f, 56.0f * u, 148.0f * u));
    float gear_w = roundf_k(gear_h * 0.76f);
    float max_gw = roundf_k(in_w * 0.44f);
    if (gear_w > max_gw) {
        gear_w = max_gw;
        gear_h = roundf_k(gear_w / 0.76f);
    }
    float gear_cx = in_x + in_w - gear_w * 0.5f - roundf_k(2.0f * u);

    char gch = (t->gear == 1u) ? 'D' : ((t->gear == 2u) ? 'R' : 'P');
    uint32_t gcol = (gch == 'P' || gch == 'N') ? md_argb(255, 68, 217, 96) : hud_mode->gear_col;
    if (any_fault) gcol = md_argb(fault_alpha, 255, 51, 51);
    draw_kiska_glyph(ctx, api, gch, gear_cx, upper_cy, gear_w, gear_h, mul_alpha(gcol, alpha_mul), 0u, 0.0f);

    float arc_zone_w = maxf(48.0f, gear_cx - gear_w * 0.5f - in_x - roundf_k(10.0f * u));
    float arc_r = roundf_k(clampf(minf(arc_zone_w * 0.28f, upper_h * 0.24f), 14.0f * u, 28.0f * u));
    float p_rat = has_power ? clampf(fabsf(st->smooth_power) / 6000.0f, 0.0f, 1.0f) : 0.0f;
    if (arc_zone_w >= roundf_k(92.0f * u)) {
        int lvl_i = has_power ? (int)clampf(ceilf((fabsf(st->smooth_power) / 6000.0f) * 9.0f), 1.0f, 9.0f) : 0;
        char lvl_ch = (lvl_i >= 1 && lvl_i <= 9) ? (char)('0' + lvl_i) : '-';
        float lvl_h = roundf_k(clampf(arc_r * 2.1f, 30.0f * u, 64.0f * u));
        float lvl_w = roundf_k(lvl_h * 0.68f);
        uint32_t lcol = has_power ? md_argb(255, 255, 255, 255) : md_argb(255, 91, 97, 110);
        draw_kiska_glyph(ctx, api, lvl_ch, in_x + lvl_w * 0.5f, upper_cy, lvl_w, lvl_h,
                         mul_alpha(lcol, alpha_mul), 0u, 0.0f);
        float arc_cx = in_x + lvl_w + roundf_k(10.0f * u) + arc_r;
        draw_kiska_slip_arc(ctx, api, arc_cx, upper_cy, arc_r, p_rat, is_regen,
                            mul_alpha(hud_mode->accent, alpha_mul), u);
    } else {
        draw_kiska_slip_arc(ctx, api, in_x + arc_zone_w * 0.5f, upper_cy, arc_r, p_rat, is_regen,
                            mul_alpha(hud_mode->accent, alpha_mul), u);
    }

    /* Lower band: Mini RIDE MODE card + 3-digit KISKA Speed */
    float lower_y = y + upper_h + roundf_k(clampf(h * 0.04f, 8.0f * sy, 18.0f * sy));
    float lower_h = maxf(84.0f, (y + h) - lower_y);
    float stack_gap = roundf_k(clampf(lower_h * 0.07f, 8.0f * sy, 16.0f * sy));
    float mode_h    = roundf_k(clampf(lower_h * 0.38f, 52.0f * sy, 86.0f * sy));

    /* Mini Mode Box */
    float br    = roundf_k(3.0f * u);
    float pad_x = roundf_k(clampf(in_w * 0.08f, 8.0f * u, 14.0f * u));
    float pad_y = roundf_k(clampf(mode_h * 0.14f, 7.0f * u, 12.0f * u));
    api->fill_round_rect(ctx, in_x, lower_y, in_w, mode_h, br, mul_alpha(md_argb(255, 10, 12, 16), alpha_mul));
    api->stroke_round_rect(ctx, in_x, lower_y, in_w, mode_h, br, 1.0f,
                           mul_alpha(any_fault ? md_argb(255, 255, 51, 51) : md_argb(255, 42, 47, 58), alpha_mul));
    api->fill_round_rect(ctx, in_x + 1.0f, lower_y, in_w - 2.0f, maxf(2.0f, roundf_k(2.0f * u)), 0.0f,
                         mul_alpha(any_fault ? md_argb(255, 255, 51, 51) : hud_mode->accent, alpha_mul));
    api->draw_text(ctx, in_x + pad_x, lower_y + pad_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                   mul_alpha(md_argb(255, 135, 142, 155), alpha_mul), "RIDE MODE");
    if (is_cruise) {
        api->draw_text(ctx, in_x + in_w - pad_x, lower_y + pad_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0,
                       mul_alpha(md_argb(255, 68, 217, 96), alpha_mul), "CRUISE");
    }
    api->draw_text(ctx, in_x + pad_x, lower_y + roundf_k(mode_h * 0.66f), 20.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                   mul_alpha(hud_mode->title_col, alpha_mul), hud_mode->label);

    /* Compact 3-Digit Speed */
    float spd_y   = lower_y + mode_h + stack_gap;
    float spd_h   = maxf(46.0f, (y + h) - spd_y);
    float unit_y  = spd_y + roundf_k(spd_h * 0.04f);
    api->draw_text(ctx, in_x + in_w - roundf_k(2.0f * u), unit_y, 12.0f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0,
                   mul_alpha(md_argb(255, 184, 192, 206), alpha_mul), "km/h");

    float spd_top = unit_y + roundf_k(15.0f * u);
    float avail_h = maxf(36.0f, (spd_y + spd_h) - spd_top - roundf_k(4.0f * u));
    float max_by_w = (in_w * 0.98f) / 2.16f;
    float dig_h   = roundf_k(clampf(minf(avail_h * 0.88f, max_by_w), 36.0f * u, 160.0f * u));
    float w_dig   = roundf_k(dig_h * 0.65f);
    float gap     = roundf_k(dig_h * 0.09f);
    float r_edge  = in_x + in_w - roundf_k(2.0f * u);
    float cy_spd  = spd_top + avail_h * 0.52f;
    int spd_val   = (int)roundf_k(st->smooth_speed);
    if (spd_val < 0) spd_val = 0;
    if (spd_val > 999) spd_val = 999;
    char chs[3] = { (char)('0' + (spd_val / 100) % 10), (char)('0' + (spd_val / 10) % 10), (char)('0' + (spd_val % 10)) };
    int lead = (spd_val < 10) ? 2 : ((spd_val < 100) ? 1 : 0);
    int show_gz = !opt->hide_ghost_zeros;
    for (int i = 0; i < 3; ++i) {
        int is_g = (i == 0 && lead >= 1) || (i == 1 && lead >= 2);
        if (is_g && !show_gz) continue;
        float cx_d = r_edge - (float)(2 - i) * (w_dig + gap) - w_dig * 0.5f;
        uint32_t col = mul_alpha(is_g ? md_argb(255, 33, 36, 43) : md_argb(255, 255, 255, 255), alpha_mul);
        draw_kiska_glyph(ctx, api, chs[i], cx_d, cy_spd, w_dig, dig_h, col, 0u, 0.0f);
    }
}

static void draw_kiska_mode_drawer(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                   const KtmH88State *st, const MiniDashTelemetry *t,
                                   const KtmOptions *opt,
                                   float dock_y, float dock_h, float drawer_x, float card_w,
                                   float clip_min_x, float clip_max_x, float u,
                                   int has_soc, int has_power, int has_range, int has_volt,
                                   int is_low_soc, int is_regen, int ble_on,
                                   int tpms_f_ok, int tpms_r_ok) {
    const KtmModeFxState *fx = &st->mode_fx;
    float ft        = fx->t;
    float roll_s    = fx->is_reswitch ? MFX_RESWITCH_T : MFX_FRESH_ROLL_START;
    float roll_swap = fx->is_reswitch ? MFX_RESWITCH_SWAP : MFX_FRESH_ROLL_SWAP;
    const KtmModeProfile *vis_mode = (ft >= roll_swap) ? &fx->next_mode : &fx->prev_mode;
    KtmModeFxPalette pal, prev_pal, next_pal;
    resolve_mode_fx_palette(vis_mode, &pal);
    resolve_mode_fx_palette(&fx->prev_mode, &prev_pal);
    resolve_mode_fx_palette(&fx->next_mode, &next_pal);
    int is_confirmed = (ft >= MFX_CONFIRM_T);
    float scene_t    = maxf(0.0f, ft - roll_swap);

    /* 1. Floating Top Light Rail */
    float rail_h    = maxf(3.0f, roundf_k(3.5f * u));
    float rail_seam = maxf(2.0f, roundf_k(2.5f * u));
    float rail_y    = dock_y;
    uint32_t r_base = md_argb(255, pal.rail_r, pal.rail_g, pal.rail_b);
    uint32_t r_core = lerp_rgb_opaque(r_base, md_argb(255, 255, 255, 255), is_confirmed ? 0.22f : 0.08f);

    safe_set_clip(ctx, api, clip_min_x, dock_y, clip_max_x - clip_min_x, dock_h);
    if (is_confirmed) {
        fill_grad3_h(ctx, api, drawer_x, rail_y, card_w, rail_h,
                     md_argb(184, pal.rail_r, pal.rail_g, pal.rail_b),
                     r_core,
                     md_argb(184, pal.rail_r, pal.rail_g, pal.rail_b), 0.50f);
    } else {
        fill_grad3_h(ctx, api, drawer_x, rail_y, card_w, rail_h,
                     md_argb(15, pal.rail_r, pal.rail_g, pal.rail_b),
                     md_argb(107, pal.rail_r, pal.rail_g, pal.rail_b),
                     md_argb(15, pal.rail_r, pal.rail_g, pal.rail_b), 0.50f);
    }

    /* 2. Clipped Card Body */
    float card_y   = rail_y + rail_h + rail_seam;
    float card_h   = maxf(100.0f, dock_h - rail_h - rail_seam);
    float card_r   = roundf_k(5.0f * u);
    float card_rt  = drawer_x + card_w;
    float card_bot = card_y + card_h;

    float cx0 = maxf(clip_min_x, drawer_x);
    float cx1 = minf(clip_max_x, card_rt);
    if (cx1 <= cx0 + 1.0f) return;

    safe_set_clip(ctx, api, cx0, card_y, cx1 - cx0, card_h);

    /* Mode-tinted obsidian panel base */
    fill_grad3_h(ctx, api, drawer_x, card_y, card_w, card_h,
                 pal.panel_base, pal.panel_base, pal.panel_edge, 0.64f);

    /* Left 64% realistic scene + vehicle + passing riders / exploded parts / rain / radar */
    const KtmVehicleSpec *veh = &kVehicles[opt->is_ktm_moto ? 1 : 0];
    draw_kiska_mode_artwork(ctx, api, st, drawer_x, card_y, card_w, card_h,
                            vis_mode->id, &pal, u, scene_t, veh, cx0, cx1);

    /* Restore card body clip after artwork viewport */
    safe_set_clip(ctx, api, cx0, card_y, cx1 - cx0, card_h);

    /* Oblique mode glow pool at bottom-right */
    safe_elliptical_glow(ctx, api, card_rt - card_w * 0.15f, card_bot + card_h * 0.035f,
                         card_w * 0.63f, card_h * 0.54f, 0.0f,
                         md_argb(184, pal.glow_r, pal.glow_g, pal.glow_b));

    /* Downward inner ambient bloom from ignited top rail (Phase 3 & 4) */
    if (is_confirmed) {
        float bloom_h = roundf_k(clampf(card_h * 0.09f, 14.0f * u, 28.0f * u));
        safe_fill_grad_v(ctx, api, drawer_x, card_y, card_w, bloom_h, 0.0f,
                         md_argb(97, pal.rail_r, pal.rail_g, pal.rail_b),
                         md_argb(0, pal.rail_r, pal.rail_g, pal.rail_b));
    }

    /* 3. Far-Left Utility Column: Back Pill + 3-Dot Vertical Pagination Rail */
    float util_x  = drawer_x + roundf_k(12.0f * u);
    float back_sz = roundf_k(clampf(card_h * 0.145f, 28.0f * u, 42.0f * u));
    float back_y  = card_y + roundf_k(14.0f * u);
    api->fill_round_rect(ctx, util_x, back_y, back_sz, back_sz, roundf_k(4.0f * u), md_argb(36, 255, 255, 255));
    api->stroke_round_rect(ctx, util_x, back_y, back_sz, back_sz, roundf_k(4.0f * u), 1.0f, md_argb(77, 255, 255, 255));
    draw_kiska_back_arrow(ctx, api, util_x + back_sz * 0.5f, back_y + back_sz * 0.5f,
                          back_sz * 0.44f, md_argb(255, 255, 255, 255));

    int page_cnt = 3;
    int act_idx  = (pal.page_index < page_cnt) ? pal.page_index : (page_cnt - 1);
    float dot_w  = maxf(2.5f, roundf_k(3.2f * u));
    float dot_ah = roundf_k(clampf(card_h * 0.11f, 14.0f * u, 26.0f * u));
    float dot_ih = roundf_k(clampf(card_h * 0.024f, 5.0f * u, 8.0f * u));
    float dot_gp = roundf_k(4.0f * u);
    float dot_y  = back_y + back_sz + roundf_k(16.0f * u);
    float dot_x  = util_x + roundf_k(2.0f * u);
    for (int i = 0; i < page_cnt; ++i) {
        int is_a = (i == act_idx);
        float dh = is_a ? dot_ah : dot_ih;
        api->fill_round_rect(ctx, dot_x, dot_y, dot_w, dh, 1.5f,
                             is_a ? md_argb(255, 255, 255, 255) : md_argb(87, 255, 255, 255));
        dot_y += dh + dot_gp;
    }

    /* 4. Right Content Zone: Masked Vertical Title Roll + Confirm Control + 2-Row Live Telemetry */
    float content_x  = drawer_x + roundf_k(card_w * 0.471f);
    float right_pad  = roundf_k(clampf(card_w * 0.026f, 14.0f * u, 26.0f * u));
    float content_rt = card_rt - right_pad;
    float content_w  = maxf(120.0f, content_rt - content_x);

    float title_top  = card_y + roundf_k(card_h * 0.09f);
    float title_ch   = roundf_k(clampf(card_h * 0.21f, 34.0f * u, 74.0f * u));
    float title_cy   = title_top + title_ch * 0.5f;
    float title_px   = 36.0f * u;

    float btn_w = roundf_k(clampf(card_w * 0.135f, 62.0f * u, 114.0f * u));
    float btn_h = roundf_k(clampf(card_h * 0.165f, 32.0f * u, 52.0f * u));
    float btn_x = content_rt - btn_w;
    float btn_y = title_cy - btn_h * 0.5f;
    float btn_r = roundf_k(5.0f * u);
    float title_mw = maxf(70.0f, btn_x - content_x - roundf_k(12.0f * u));

    /* Masked Vertical Title Roll */
    float roll_p = clampf((ft - roll_s) / 0.18f, 0.0f, 1.0f);
    float roll_e = ease_out_cubic(roll_p);
    float tx0 = maxf(cx0, content_x - 2.0f);
    float tx1 = minf(cx1, content_x + title_mw + 2.0f);
    if (tx1 > tx0 + 1.0f) {
        safe_set_clip(ctx, api, tx0, title_top, tx1 - tx0, title_ch);
        if (roll_p < 0.999f) {
            api->draw_text(ctx, content_x, title_cy - roll_e * title_ch, title_px,
                           MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, prev_pal.title_col, fx->prev_mode.label);
            api->draw_text(ctx, content_x, title_cy + (1.0f - roll_e) * title_ch, title_px,
                           MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, next_pal.title_col, fx->next_mode.label);
        } else {
            api->draw_text(ctx, content_x, title_cy, title_px,
                           MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, next_pal.title_col, fx->next_mode.label);
        }
    }
    safe_set_clip(ctx, api, cx0, card_y, cx1 - cx0, card_h);

    /* Top-right confirm checkmark */
    draw_kiska_confirm_ctrl(ctx, api, btn_x, btn_y, btn_w, btn_h, btn_r, ft, &pal, u);

    /* 2-Row Live Telemetry Matrix (PWR/REGEN, PEAK, SOC, RANGE, VOLT / TRIP, FRONT, REAR) */
    char p_num[24], p_unit[8], p_full[32], pk_num[24], pk_unit[8], pk_full[32];
    int32_t disp_pwr_w = (int32_t)roundf_k(st->smooth_power);
    format_kiska_power(disp_pwr_w, has_power, p_num, sizeof(p_num), p_unit, sizeof(p_unit), p_full, sizeof(p_full));
    format_kiska_power(t->peak_power_w, ble_on && (t->peak_power_w > 0),
                       pk_num, sizeof(pk_num), pk_unit, sizeof(pk_unit), pk_full, sizeof(pk_full));

    char r1_vals[5][36];
    char r2_vals[3][36];
    snprintf(r1_vals[0], sizeof(r1_vals[0]), "%s", has_power ? p_full : "--");
    snprintf(r1_vals[1], sizeof(r1_vals[1]), "%s", (has_power && ble_on && t->peak_power_w > 0) ? pk_full : "--");
    if (has_soc)   snprintf(r1_vals[2], sizeof(r1_vals[2]), "%d%%", (int)roundf_k(st->smooth_soc));
    else           snprintf(r1_vals[2], sizeof(r1_vals[2]), "--");
    if (has_range) snprintf(r1_vals[3], sizeof(r1_vals[3]), "%d km", (int)roundf_k(t->range_km));
    else           snprintf(r1_vals[3], sizeof(r1_vals[3]), "--");
    if (has_volt)  snprintf(r1_vals[4], sizeof(r1_vals[4]), "%.1f V", t->batt_voltage_v);
    else           snprintf(r1_vals[4], sizeof(r1_vals[4]), "--");

    snprintf(r2_vals[0], sizeof(r2_vals[0]), "%.1f km", maxf(0.0f, t->trip_km));
    if (tpms_f_ok) snprintf(r2_vals[1], sizeof(r2_vals[1]), "%.1f bar", t->front_bar);
    else           snprintf(r2_vals[1], sizeof(r2_vals[1]), "--");
    if (tpms_r_ok) snprintf(r2_vals[2], sizeof(r2_vals[2]), "%.1f bar", t->rear_bar);
    else           snprintf(r2_vals[2], sizeof(r2_vals[2]), "--");

    int f_warn = tpms_f_ok && (t->front_bar < 1.9f || t->front_bar > 2.9f);
    int r_warn = tpms_r_ok && (t->rear_bar  < 1.9f || t->rear_bar  > 2.9f);

    const char *r1_lbls[5] = { is_regen ? "REGEN" : "PWR", "PEAK", "SOC", "RANGE", "VOLT" };
    const char *r2_lbls[3] = { "TRIP", "FRONT", "REAR" };
    uint32_t r1_cols[5] = {
        is_regen ? md_argb(255, 66, 231, 148) : (has_power ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186)),
        (has_power && ble_on && t->peak_power_w > 0) ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186),
        is_low_soc ? md_argb(255, 255, 98, 88) : (has_soc ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186)),
        has_range ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186),
        has_volt  ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186)
    };
    uint32_t r2_cols[3] = {
        md_argb(255, 255, 255, 255),
        f_warn ? md_argb(255, 255, 98, 88) : (tpms_f_ok ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186)),
        r_warn ? md_argb(255, 255, 98, 88) : (tpms_r_ok ? md_argb(255, 255, 255, 255) : md_argb(255, 166, 173, 186))
    };

    float col_gap = roundf_k(clampf(content_w * 0.025f, 6.0f * u, 14.0f * u));
    float col_w   = (content_w - col_gap * 4.0f) / 5.0f;
    float row_h   = card_h * 0.224f;
    float row1_y  = card_y + card_h * 0.421f;
    float row2_y  = card_y + card_h * 0.660f;
    const uint32_t lbl_col  = md_argb(255, 175, 183, 195);
    const uint32_t line_col = md_argb(64, 255, 255, 255);

    for (int i = 0; i < 5; ++i) {
        float cell_x = content_x + (float)i * (col_w + col_gap);
        api->draw_text(ctx, cell_x, row1_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0, lbl_col, r1_lbls[i]);
        api->draw_text(ctx, cell_x, row1_y + roundf_k(row_h * 0.56f), 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       r1_cols[i], r1_vals[i]);
        api->fill_round_rect(ctx, cell_x, row1_y + roundf_k(row_h * 0.88f), col_w, 1.0f, 0.0f, line_col);
    }
    for (int i = 0; i < 3; ++i) {
        float cell_x = content_x + (float)i * (col_w + col_gap);
        api->draw_text(ctx, cell_x, row2_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0, lbl_col, r2_lbls[i]);
        api->draw_text(ctx, cell_x, row2_y + roundf_k(row_h * 0.56f), 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       r2_cols[i], r2_vals[i]);
        api->fill_round_rect(ctx, cell_x, row2_y + roundf_k(row_h * 0.88f), col_w, 1.0f, 0.0f, line_col);
    }

    /* Crisp subtle outer hairline border */
    safe_set_clip(ctx, api, clip_min_x, dock_y, clip_max_x - clip_min_x, dock_h);
    api->stroke_round_rect(ctx, drawer_x, card_y, card_w, card_h, card_r, 1.0f, md_argb(26, 255, 255, 255));
}

static void shift_layout_x(KtmLayout *L, float dx) {
    L->inner_x     += dx;
    L->inner_r     += dx;
    L->body_x      += dx;
    L->gear_cx     += dx;
    L->rcr_gear_cx += dx;
    L->x1          += dx;
    L->x2          += dx;
    L->x3          += dx;
    L->x4          += dx;
}

/* Forward declarations for reusable normal-stage module renderers */
static void draw_zone_ribbon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             const KtmH88State *st, const KtmLayout *L,
                             const KtmOptions *opt, const KtmModeProfile *mp,
                             const MiniDashTelemetry *t, float redline_val,
                             float scale_max, int has_power, int is_regen,
                             int any_fault, uint8_t fault_alpha);
static void draw_zone_pwr(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const KtmH88State *st, const KtmLayout *L,
                          const KtmOptions *opt, const KtmModeProfile *mp,
                          const MiniDashTelemetry *t, int has_power, int is_regen,
                          int is_chg, int ble_on, int tpms_f_ok, int tpms_r_ok);
static void draw_zone_soc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const KtmH88State *st, const KtmLayout *L,
                          const MiniDashTelemetry *t, int has_soc, int has_range,
                          int has_volt, int is_low_soc, int is_chg, uint8_t low_alpha);
static void draw_zone_mode(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           const KtmH88State *st, const KtmLayout *L,
                           const KtmModeProfile *mp, const MiniDashTelemetry *t,
                           int is_fault, int abs_err, int stand_on, int is_cruise,
                           int any_fault, uint8_t fault_alpha, float mode_rail_sheen);
static void draw_zone_spd(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const KtmH88State *st, const KtmLayout *L, const KtmOptions *opt);

static void draw_normal_body_stage(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                   const KtmH88State *st, const KtmLayout *L,
                                   const KtmOptions *opt, const KtmModeProfile *mp,
                                   const MiniDashTelemetry *t,
                                   float redline_val, float scale_max,
                                   int has_soc, int has_power, int has_range, int has_volt,
                                   int is_chg, int is_cruise, int is_fault, int abs_err,
                                   int stand_on, int ble_on, int tpms_f_ok, int tpms_r_ok,
                                   int is_low_soc, int is_regen, int any_fault,
                                   uint8_t low_alpha, uint8_t fault_alpha, float mode_rail_sheen) {
    draw_zone_ribbon(ctx, api, st, L, opt, mp, t, redline_val, scale_max, has_power, is_regen, any_fault, fault_alpha);
    if (!opt->is_rcr) {
        draw_kiska_gear_glyph(ctx, api, L->gear_cx, L->gear_cy, L->gear_w, L->gear_h,
                              t->gear, mp, any_fault, fault_alpha);
    }
    draw_zone_pwr(ctx, api, st, L, opt, mp, t, has_power, is_regen, is_chg, ble_on, tpms_f_ok, tpms_r_ok);
    draw_zone_soc(ctx, api, st, L, t, has_soc, has_range, has_volt, is_low_soc, is_chg, low_alpha);
    draw_zone_mode(ctx, api, st, L, mp, t, is_fault, abs_err, stand_on, is_cruise, any_fault, fault_alpha, mode_rail_sheen);
    draw_zone_spd(ctx, api, st, L, opt);
}

static void draw_kiska_mode_switch_full_stage(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                              const KtmH88State *st, const KtmLayout *L,
                                              const KtmOptions *opt, const KtmModeProfile *mp,
                                              const MiniDashTelemetry *t,
                                              float redline_val, float scale_max,
                                              int has_soc, int has_power, int has_range, int has_volt,
                                              int is_chg, int is_cruise, int is_fault, int abs_err,
                                              int stand_on, int ble_on, int tpms_f_ok, int tpms_r_ok,
                                              int is_low_soc, int is_regen, int any_fault,
                                              uint8_t low_alpha, uint8_t fault_alpha) {
    const KtmModeFxState *fx = &st->mode_fx;
    float u = L->u;
    float divider_gap = roundf_k(clampf(L->body_w * 0.016f, 10.0f * u, 20.0f * u));
    float min_left_w  = roundf_k(clampf(L->body_w * 0.24f, 165.0f * u, 260.0f * u));
    float card_w      = roundf_k(clampf(L->body_w * 0.74f, 260.0f * u,
                                        maxf(260.0f * u, L->body_w - min_left_w - divider_gap)));
    float left_hud_w  = maxf(140.0f * u, L->body_w - card_w - divider_gap);
    float slide_span  = card_w + divider_gap;

    float dock_h = minf(L->body_h, roundf_k(card_w / 2.14f));
    float dock_y = L->body_y + roundf_k((L->body_h - dock_h) * 0.48f);

    float offset_frac   = compute_drawer_offset_frac(fx);
    float drawer_off_x  = roundf_k(offset_frac * slide_span);
    float body_r        = L->body_x + L->body_w;
    float drawer_x      = body_r - card_w + drawer_off_x;

    safe_set_clip(ctx, api, L->body_x, L->body_y, L->body_w, L->body_h);

    if (fx->t >= MFX_SLIDE_OUT_START) {
        /* Phase 4: Rigid push-coupled slide-out revealing returning main cluster */
        float p_out = clampf((fx->t - MFX_SLIDE_OUT_START) / MFX_SLIDE_OUT_DUR, 0.0f, 1.0f);
        float e_out = smoothstepf(p_out);
        float rev_r = maxf(L->body_x, drawer_x - divider_gap);
        float rev_w = maxf(0.0f, rev_r - L->body_x);

        float hud_alpha = 1.0f - smoothstepf(clampf(p_out / 0.22f, 0.0f, 1.0f));
        if (hud_alpha > 0.01f) {
            draw_kiska_compact_left_hud(ctx, api, st, t, opt, &fx->next_mode,
                                        L->body_x, dock_y, left_hud_w, dock_h, u, L->sy,
                                        hud_alpha, has_power, is_regen, is_cruise, any_fault, fault_alpha);
        }

        if (rev_w > 2.0f && p_out > 0.04f) {
            float cl_dx = -roundf_k((1.0f - e_out) * slide_span);
            KtmLayout L_sh = *L;
            shift_layout_x(&L_sh, cl_dx);
            safe_set_clip(ctx, api, L->body_x, L->body_y, rev_w, L->body_h);
            draw_normal_body_stage(ctx, api, st, &L_sh, opt, mp, t, redline_val, scale_max,
                                   has_soc, has_power, has_range, has_volt, is_chg, is_cruise,
                                   is_fault, abs_err, stand_on, ble_on, tpms_f_ok, tpms_r_ok,
                                   is_low_soc, is_regen, any_fault, low_alpha, fault_alpha, 0.0f);
        }
    } else {
        /* Phase 1-3: Push old main stage out -> clean swap to Left Live Compact HUD */
        if (!fx->is_reswitch && fx->t < MFX_SLIDE_IN_DUR) {
            float p_in  = clampf(fx->t / MFX_SLIDE_IN_DUR, 0.0f, 1.0f);
            float e_in  = ease_out_cubic(p_in);
            float rev_r = maxf(L->body_x, drawer_x - divider_gap);
            float rev_w = maxf(0.0f, rev_r - L->body_x);
            if (p_in < 0.45f && rev_w > 2.0f) {
                KtmLayout L_sh = *L;
                shift_layout_x(&L_sh, -roundf_k(e_in * slide_span));
                safe_set_clip(ctx, api, L->body_x, L->body_y, rev_w, L->body_h);
                draw_normal_body_stage(ctx, api, st, &L_sh, opt, &fx->prev_mode, t, redline_val, scale_max,
                                       has_soc, has_power, has_range, has_volt, is_chg, is_cruise,
                                       is_fault, abs_err, stand_on, ble_on, tpms_f_ok, tpms_r_ok,
                                       is_low_soc, is_regen, any_fault, low_alpha, fault_alpha, 0.0f);
            }
        }
        float hud_alpha = fx->is_reswitch
            ? 1.0f
            : smoothstepf(clampf((fx->t - 0.115f) / 0.105f, 0.0f, 1.0f));
        const KtmModeProfile *hud_m = (fx->t >= MFX_CONFIRM_T) ? &fx->next_mode : &fx->hud_mode;
        if (hud_alpha > 0.01f) {
            safe_set_clip(ctx, api, L->body_x, L->body_y, L->body_w, L->body_h);
            draw_kiska_compact_left_hud(ctx, api, st, t, opt, hud_m,
                                        L->body_x, dock_y, left_hud_w, dock_h, u, L->sy,
                                        hud_alpha, has_power, is_regen, is_cruise, any_fault, fault_alpha);
        }
    }

    if (drawer_x < body_r + 4.0f) {
        draw_kiska_mode_drawer(ctx, api, st, t, opt, dock_y, dock_h, drawer_x, card_w,
                               L->body_x, body_r, u,
                               has_soc, has_power, has_range, has_volt,
                               is_low_soc, is_regen, ble_on, tpms_f_ok, tpms_r_ok);
    }

    safe_reset_clip(ctx, api);
}

/* ---------------- Host Validation & Plugin Lifecycle ---------------- */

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

static int ktm_h88_init(void *state_ptr, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (!state_ptr || !validate_host_api(api)) {
        return -1;
    }
    KtmH88State *st = (KtmH88State *)state_ptr;
    memset(st, 0, sizeof(*st));
    st->need_full = 1;
    resolve_mode_sprites(st, ctx, api);
    return 0;
}

/*
 * Static layer pass (rendered once on theme load / resolution or palette change):
 * Pre-bakes KISKA obsidian matte anti-glare gradient and top/bottom structural hairlines
 * into static_fb so both normal 8-zone rendering and full-body Mode Switch VFX share a
 * spotless obsidian canvas with zero ghosting.
 */
static void ktm_h88_render_static(void *state_ptr, MiniDashHostCtx *ctx,
                                  const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    KtmH88State *st = (KtmH88State *)state_ptr;
    KtmOptions opt;
    KtmLayout L;
    parse_ktm_options(t, &opt);
    compute_layout(t, &opt, &L);

    const uint32_t hair_col = md_argb(255, 24, 28, 36);

    /* 1. KISKA Obsidian Matte Anti-Glare Canvas */
    api->clear_grad_v3(ctx, md_argb(255, 8, 9, 12), md_argb(255, 5, 5, 7), md_argb(255, 4, 4, 6));

    /* 2. Top Eyebrow & Bottom Health Bar structural separator hairlines */
    api->fill_round_rect(ctx, L.inner_x, L.top_bot, L.inner_w, 1.0f, 0.0f, hair_col);
    api->fill_round_rect(ctx, L.inner_x, L.bot_y,   L.inner_w, 1.0f, 0.0f, hair_col);

    st->need_full = 1;
}

static void maybe_restore(const KtmH88State *st, MiniDashHostCtx *ctx,
                          const MiniDashHostApi *api, MiniDashRect r) {
    if (!st->skip_restore && api->restore_static_rect && r.w > 0 && r.h > 0) {
        api->restore_static_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

/* ---------------- Normal-Stage Modular Zone Renderers ---------------- */

static void draw_zone_ribbon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             const KtmH88State *st, const KtmLayout *L,
                             const KtmOptions *opt, const KtmModeProfile *mp,
                             const MiniDashTelemetry *t, float redline_val,
                             float scale_max, int has_power, int is_regen,
                             int any_fault, uint8_t fault_alpha) {
    char buf[48];
    if (opt->is_rcr) {
        draw_rcr_wing_ribbon(ctx, api, L, mp, L->body_x, L->rcr_ribbon_y, L->rcr_wing_w, L->rcr_ribbon_h,
                             0, st->smooth_ribbon, redline_val, opt->is_pwr_ribbon && has_power, is_regen);
        draw_rcr_wing_ribbon(ctx, api, L, mp, L->body_x + L->body_w - L->rcr_wing_w, L->rcr_ribbon_y,
                             L->rcr_wing_w, L->rcr_ribbon_h, 1, st->smooth_ribbon, redline_val,
                             opt->is_pwr_ribbon && has_power, is_regen);
        draw_kiska_gear_glyph(ctx, api, L->rcr_gear_cx, L->rcr_gear_cy, L->rcr_gear_w, L->rcr_gear_h,
                              t->gear, mp, any_fault, fault_alpha);
        if (opt->is_pwr_ribbon && has_power) {
            snprintf(buf, sizeof(buf), "%s", is_regen ? "REGEN KW" : "X 0.6 KW");
        } else {
            int step_u = (int)roundf_k(scale_max / 10.0f);
            snprintf(buf, sizeof(buf), "X %d KM/H", step_u > 0 ? step_u : 10);
        }
        api->draw_text(ctx, L->inner_r - roundf_k(4.0f * L->u),
                       L->rcr_ribbon_y + L->rcr_ribbon_h + roundf_k(7.0f * L->sy),
                       11.5f * L->u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0, md_argb(255, 126, 134, 148), buf);
    } else {
        draw_kiska_linear_ribbon(ctx, api, L, mp, st->smooth_ribbon, redline_val,
                                 opt->is_pwr_ribbon && has_power, is_regen, scale_max);
    }
}

static void draw_zone_pwr(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const KtmH88State *st, const KtmLayout *L,
                          const KtmOptions *opt, const KtmModeProfile *mp,
                          const MiniDashTelemetry *t, int has_power, int is_regen,
                          int is_chg, int ble_on, int tpms_f_ok, int tpms_r_ok) {
    char buf[64];
    int f_warn = tpms_f_ok && (t->front_bar < 1.9f || t->front_bar > 2.9f);
    int r_warn = tpms_r_ok && (t->rear_bar  < 1.9f || t->rear_bar  > 2.9f);
    int any_tire_warn = f_warn || r_warn;
    int32_t disp_pwr_w = (int32_t)roundf_k(st->smooth_power);

    float u = L->u;
    float x = L->x1, y = L->card_top, w = L->w1, h = L->card_h;
    float r = roundf_k(3.0f * u);

    api->fill_round_rect(ctx, x, y, w, h, r, md_argb(255, 10, 12, 16));
    api->stroke_round_rect(ctx, x, y, w, h, r, any_tire_warn ? 1.5f : 1.0f,
                           any_tire_warn ? md_argb(255, 255, 51, 51) : md_argb(255, 38, 42, 51));

    char p_num[24], p_unit[8], p_full[32], pk_num[24], pk_unit[8], pk_full[32];
    format_kiska_power(disp_pwr_w, has_power, p_num, sizeof(p_num), p_unit, sizeof(p_unit), p_full, sizeof(p_full));
    format_kiska_power(t->peak_power_w, ble_on && (t->peak_power_w > 0),
                       pk_num, sizeof(pk_num), pk_unit, sizeof(pk_unit), pk_full, sizeof(pk_full));

    if (!opt->is_rcr) {
        float pad_x = roundf_k(clampf(w * 0.075f, 10.0f * u, 16.0f * u));
        float pad_y = roundf_k(clampf(h * 0.075f, 7.0f * u, 13.0f * u));
        uint32_t top_rail = is_regen ? md_argb(255, 0, 230, 118)
                          : (any_tire_warn ? md_argb(255, 255, 51, 51) : mp->accent);
        api->fill_round_rect(ctx, x + 1.0f, y, w - 2.0f, maxf(2.0f, roundf_k(2.0f * u)), 0.0f, top_rail);

        float mid_y = y + roundf_k(h * 0.52f);
        api->fill_round_rect(ctx, x + pad_x, mid_y, w - pad_x * 2.0f, 1.0f, 0.0f, md_argb(255, 28, 32, 41));

        const char *pwr_tag = is_regen ? "REGEN" : (is_chg ? "CHG" : "PWR");
        uint32_t tag_col    = is_regen ? md_argb(255, 0, 230, 118)
                            : (is_chg ? md_argb(255, 68, 217, 96) : mp->accent);
        uint32_t pwr_col    = is_regen ? md_argb(255, 0, 230, 118)
                            : (has_power ? md_argb(255, 255, 255, 255) : md_argb(255, 109, 116, 130));

        api->draw_text(ctx, x + pad_x, y + pad_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0, tag_col, pwr_tag);
        snprintf(buf, sizeof(buf), "PK %s", pk_full);
        api->draw_text(ctx, x + w - pad_x, y + pad_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0,
                       md_argb(255, 124, 131, 145), buf);

        float pwr_num_y = y + roundf_k((mid_y - y) * 0.55f);
        api->draw_text(ctx, x + pad_x, pwr_num_y, 36.0f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, pwr_col, p_num);
        api->draw_text(ctx, x + w - pad_x, pwr_num_y + 3.0f * u, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       md_argb(255, 141, 149, 163), p_unit);

        float bar_w = w - pad_x * 2.0f;
        float bar_h = maxf(4.0f, roundf_k(5.5f * u));
        float bar_y = mid_y - bar_h - roundf_k(7.0f * u);
        float cx_b  = x + pad_x + bar_w * 0.5f;
        api->fill_round_rect(ctx, x + pad_x, bar_y, bar_w, bar_h, 1.0f, md_argb(255, 23, 27, 34));
        if (has_power) {
            if (st->smooth_power >= 0.0f) {
                float fw = roundf_k((bar_w * 0.5f) * clampf(st->smooth_power / 6000.0f, 0.0f, 1.0f));
                if (fw > 1.0f) api->fill_round_rect(ctx, cx_b, bar_y, fw, bar_h, 1.0f, mp->accent);
            } else {
                float rw = roundf_k((bar_w * 0.5f) * clampf(fabsf(st->smooth_power) / 2000.0f, 0.0f, 1.0f));
                if (rw > 1.0f) api->fill_round_rect(ctx, cx_b - rw, bar_y, rw, bar_h, 1.0f, md_argb(255, 0, 230, 118));
            }
        }
        api->fill_round_rect(ctx, cx_b - 0.8f, bar_y - 1.0f, 1.6f, bar_h + 2.0f, 0.0f, md_argb(255, 216, 223, 232));

        float low_h   = y + h - mid_y;
        float t_lbl_y = mid_y + pad_y;
        draw_tire_axle_icon(ctx, api, x + pad_x + roundf_k(6.0f * u), t_lbl_y + roundf_k(6.0f * u),
                            roundf_k(6.0f * u), any_tire_warn ? md_argb(255, 255, 51, 51) : md_argb(255, 127, 135, 150));
        api->draw_text(ctx, x + pad_x + roundf_k(16.0f * u), t_lbl_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                       any_tire_warn ? md_argb(255, 255, 85, 85) : md_argb(255, 138, 145, 158), "TPMS BAR");

        if (tpms_f_ok || tpms_r_ok) {
            char ft[20], rt[20];
            if (tpms_f_ok && t->front_temp_c > -40) snprintf(ft, sizeof(ft), "%d°", (int)t->front_temp_c);
            else                                    snprintf(ft, sizeof(ft), "--");
            if (tpms_r_ok && t->rear_temp_c > -40)  snprintf(rt, sizeof(rt), "%d°", (int)t->rear_temp_c);
            else                                    snprintf(rt, sizeof(rt), "--");
            snprintf(buf, sizeof(buf), "%s/%s", ft, rt);
            api->draw_text(ctx, x + w - pad_x, t_lbl_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0,
                           md_argb(255, 110, 118, 133), buf);
        }

        float tp_y = mid_y + roundf_k(low_h * 0.65f);
        if (tpms_f_ok) snprintf(buf, sizeof(buf), "F %.1f", t->front_bar);
        else           snprintf(buf, sizeof(buf), "F --");
        api->draw_text(ctx, x + pad_x, tp_y, 20.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       f_warn ? md_argb(255, 255, 59, 48) : (tpms_f_ok ? md_argb(255, 241, 245, 249) : md_argb(255, 109, 116, 130)), buf);

        if (tpms_r_ok) snprintf(buf, sizeof(buf), "R %.1f", t->rear_bar);
        else           snprintf(buf, sizeof(buf), "R --");
        api->draw_text(ctx, x + w - pad_x, tp_y, 20.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       r_warn ? md_argb(255, 255, 59, 48) : (tpms_r_ok ? md_argb(255, 241, 245, 249) : md_argb(255, 109, 116, 130)), buf);
    } else {
        float pad_x = roundf_k(clampf(w * 0.065f, 9.0f * u, 14.0f * u));
        float pad_y = roundf_k(clampf(h * 0.07f, 6.0f * u, 12.0f * u));
        float left_split = roundf_k(w * 0.44f);
        float arc_r = roundf_k(clampf(minf(left_split * 0.21f, h * 0.185f), 14.0f * u, 24.0f * u));
        int lvl_i = has_power ? (int)clampf(ceilf((fabsf(st->smooth_power) / 6000.0f) * 9.0f), 1.0f, 9.0f) : 0;
        char lvl_ch = (lvl_i >= 1 && lvl_i <= 9) ? (char)('0' + lvl_i) : '-';
        float lvl_h = roundf_k(arc_r * 1.85f);
        float lvl_w = roundf_k(lvl_h * 0.70f);
        float up_mid_y = y + roundf_k(h * 0.36f);

        draw_kiska_glyph(ctx, api, lvl_ch, x + pad_x + lvl_w * 0.5f, up_mid_y, lvl_w, lvl_h,
                         has_power ? md_argb(255, 255, 255, 255) : md_argb(255, 91, 97, 110), 0u, 0.0f);
        float arc_cx = x + pad_x + lvl_w + roundf_k(10.0f * u) + arc_r;
        float p_rat  = has_power ? clampf(fabsf(st->smooth_power) / 6000.0f, 0.0f, 1.0f) : 0.0f;
        draw_kiska_slip_arc(ctx, api, arc_cx, up_mid_y, arc_r, p_rat, is_regen, mp->accent, u);

        float v_div_x = maxf(arc_cx + arc_r + roundf_k(10.0f * u), x + left_split + roundf_k(4.0f * u));
        api->fill_round_rect(ctx, v_div_x, y + pad_y, 1.0f, h - pad_y * 2.0f, 0.0f, md_argb(255, 28, 32, 41));

        float rx = v_div_x + roundf_k(10.0f * u);
        float rw = maxf(60.0f, x + w - pad_x - rx);
        api->draw_text(ctx, rx, y + pad_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                       is_regen ? md_argb(255, 0, 230, 118) : mp->accent, is_regen ? "REGEN" : "POWER");
        api->draw_text(ctx, rx, y + roundf_k(h * 0.33f), 20.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       has_power ? (is_regen ? md_argb(255, 0, 230, 118) : md_argb(255, 255, 255, 255))
                                 : md_argb(255, 109, 116, 130), p_full);

        float h_div_y = y + roundf_k(h * 0.53f);
        api->fill_round_rect(ctx, rx, h_div_y, rw, 1.0f, 0.0f, md_argb(255, 28, 32, 41));
        api->draw_text(ctx, rx, h_div_y + roundf_k(6.0f * u), 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                       any_tire_warn ? md_argb(255, 255, 85, 85) : md_argb(255, 138, 145, 158), "TPMS BAR");

        float tp_y = y + roundf_k(h * 0.83f);
        if (tpms_f_ok) snprintf(buf, sizeof(buf), "F %.1f", t->front_bar);
        else           snprintf(buf, sizeof(buf), "F --");
        api->draw_text(ctx, rx, tp_y, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       f_warn ? md_argb(255, 255, 59, 48) : (tpms_f_ok ? md_argb(255, 241, 245, 249) : md_argb(255, 109, 116, 130)), buf);

        if (tpms_r_ok) snprintf(buf, sizeof(buf), "R %.1f", t->rear_bar);
        else           snprintf(buf, sizeof(buf), "R --");
        api->draw_text(ctx, rx + rw, tp_y, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       r_warn ? md_argb(255, 255, 59, 48) : (tpms_r_ok ? md_argb(255, 241, 245, 249) : md_argb(255, 109, 116, 130)), buf);

        snprintf(buf, sizeof(buf), "PK %s", pk_full);
        api->draw_text(ctx, x + pad_x, y + h - pad_y - 4.0f * u, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       md_argb(255, 124, 131, 145), buf);
    }
}

static void draw_zone_soc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const KtmH88State *st, const KtmLayout *L,
                          const MiniDashTelemetry *t, int has_soc, int has_range,
                          int has_volt, int is_low_soc, int is_chg, uint8_t low_alpha) {
    char buf[48];
    int soc_disp = (int)roundf_k(st->smooth_soc);
    int rng_disp = has_range ? (int)roundf_k(t->range_km) : -1;

    float u = L->u;
    float x = L->x2, y = L->card_top, w = L->w2, h = L->card_h;
    float pad_x = roundf_k(clampf(w * 0.04f, 6.0f * u, 12.0f * u));
    float in_w  = maxf(80.0f, w - pad_x * 2.0f);
    float bx    = x + pad_x;

    float top_y   = y + roundf_k(h * 0.25f);
    float icon_sz = roundf_k(clampf(h * 0.14f, 15.0f * u, 24.0f * u));
    uint32_t soc_col = is_low_soc ? md_argb(low_alpha, 255, 59, 48)
                     : (is_chg ? md_argb(255, 0, 230, 118)
                               : (has_soc ? md_argb(255, 255, 255, 255) : md_argb(255, 109, 116, 130)));
    uint32_t ico_col = is_low_soc ? md_argb(255, 255, 59, 48)
                     : (is_chg ? md_argb(255, 0, 230, 118) : md_argb(255, 212, 219, 230));
    draw_energy_pump_icon(ctx, api, bx + icon_sz * 0.45f, top_y, icon_sz, ico_col);

    if (has_range) snprintf(buf, sizeof(buf), "%d km", rng_disp);
    else           snprintf(buf, sizeof(buf), "-- km");
    api->draw_text(ctx, bx + icon_sz + roundf_k(10.0f * u), top_y, 20.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   has_range ? md_argb(255, 244, 246, 249) : md_argb(255, 109, 116, 130), buf);

    if (has_soc) snprintf(buf, sizeof(buf), "%d%%", soc_disp);
    else         snprintf(buf, sizeof(buf), "--%%");
    api->draw_text(ctx, bx + in_w, top_y, 36.0f * u, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1, soc_col, buf);

    float bar_h = roundf_k(clampf(h * 0.115f, 13.0f * u, 21.0f * u));
    float bar_y = y + roundf_k(h * 0.48f);
    api->fill_round_rect(ctx, bx, bar_y, in_w, bar_h, 1.0f, md_argb(255, 32, 36, 44));

    float soc_ratio = has_soc ? clampf(st->smooth_soc / 100.0f, 0.0f, 1.0f) : 0.0f;
    uint32_t fill_c = is_low_soc ? md_argb(low_alpha, 255, 59, 48)
                    : (is_chg ? md_argb(255, 0, 230, 118) : md_argb(255, 220, 226, 236));
    if (soc_ratio > 0.01f) {
        float fw = roundf_k(in_w * soc_ratio);
        api->fill_round_rect(ctx, bx, bar_y, fw, bar_h, 1.0f, fill_c);
        api->fill_round_rect(ctx, bx + maxf(0.0f, fw - 2.0f), bar_y - 1.0f,
                             maxf(2.0f, roundf_k(2.5f * u)), bar_h + 2.0f, 0.0f, md_argb(255, 255, 255, 255));
    }
    api->fill_round_rect(ctx, bx + in_w * 0.5f - 0.7f, bar_y - 1.0f, 1.4f, bar_h + 2.0f, 0.0f, md_argb(255, 5, 5, 7));
    api->fill_round_rect(ctx, bx + in_w - 1.5f, bar_y - 2.0f, 1.5f, bar_h + 4.0f, 0.0f, md_argb(255, 158, 166, 181));
    api->stroke_round_rect(ctx, bx, bar_y, in_w, bar_h, 1.0f, 1.0f, md_argb(255, 53, 59, 71));

    float bot_y = y + roundf_k(h * 0.78f);
    if (has_volt) snprintf(buf, sizeof(buf), "%.1f V", t->batt_voltage_v);
    else          snprintf(buf, sizeof(buf), "-- V");
    api->draw_text(ctx, bx, bot_y, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   has_volt ? md_argb(255, 180, 188, 201) : md_argb(255, 109, 116, 130), buf);

    snprintf(buf, sizeof(buf), "TRIP %.1f km", maxf(0.0f, t->trip_km));
    api->draw_text(ctx, bx + in_w, bot_y, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 180, 188, 201), buf);
}

static void draw_zone_mode(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           const KtmH88State *st, const KtmLayout *L,
                           const KtmModeProfile *mp, const MiniDashTelemetry *t,
                           int is_fault, int abs_err, int stand_on, int is_cruise,
                           int any_fault, uint8_t fault_alpha, float mode_rail_sheen) {
    char buf[48];
    int lean_ok = ((t->flags & MD_FLAG_LEAN_VALID) != 0u) || (fabsf(t->lean_deg) > 0.05f);
    int lean_i  = lean_ok ? (int)roundf_k(fabsf(t->lean_deg)) : -1;
    int g_q100  = (int)roundf_k(st->smooth_g * 100.0f);

    float u = L->u;
    float x = L->x3, y = L->card_top, w = L->w3, h = L->card_h;
    float r = roundf_k(3.0f * u);
    float pad_x = roundf_k(clampf(w * 0.095f, 10.0f * u, 16.0f * u));
    float pad_y = roundf_k(clampf(h * 0.09f, 7.0f * u, 14.0f * u));

    api->fill_round_rect(ctx, x, y, w, h, r, md_argb(255, 10, 12, 16));
    uint32_t bd_col = any_fault ? md_argb(fault_alpha, 255, 51, 51)
                    : (is_cruise ? md_argb(255, 52, 199, 89) : md_argb(255, 42, 47, 58));
    api->stroke_round_rect(ctx, x, y, w, h, r, any_fault ? 1.5f : 1.0f, bd_col);

    float rail_h = maxf(2.0f, roundf_k(2.5f * u));
    api->fill_round_rect(ctx, x + 1.0f, y, w - 2.0f, rail_h, 0.0f,
                         any_fault ? md_argb(255, 255, 51, 51) : mp->accent);
    if (!any_fault && mode_rail_sheen > 0.01f) {
        uint8_t sa = (uint8_t)(clampf(0.72f * mode_rail_sheen, 0.0f, 1.0f) * 255.0f + 0.5f);
        fill_grad3_h(ctx, api, x + 1.0f, y, maxf(4.0f, w - 2.0f), rail_h,
                     md_argb(0, 255, 255, 255), md_argb(sa, 255, 255, 255), md_argb(0, 255, 255, 255), 0.50f);
    }

    api->draw_text(ctx, x + pad_x, y + pad_y + 2.0f * u, 11.5f * u,
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 0, md_argb(255, 135, 142, 155), "RIDE MODE");
    api->fill_round_rect(ctx, x + pad_x, y + roundf_k(h * 0.65f),
                         w - pad_x * 2.0f, 1.0f, 0.0f, md_argb(255, 29, 34, 43));

    api->draw_text(ctx, x + pad_x, y + roundf_k(h * 0.44f), 20.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                   mp->title_col, mp->label);

    float sub_y = y + roundf_k(h * 0.82f);
    if (is_fault) {
        api->draw_text(ctx, x + pad_x, sub_y, 15.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       md_argb(fault_alpha, 255, 59, 48), "FAULT ALERT");
    } else if (abs_err) {
        api->draw_text(ctx, x + pad_x, sub_y, 15.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       md_argb(fault_alpha, 255, 59, 48), "ABS FAULT");
    } else if (stand_on) {
        api->draw_text(ctx, x + pad_x, sub_y, 15.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       md_argb(255, 255, 184, 0), "SIDE STAND");
    } else if (is_cruise) {
        api->draw_text(ctx, x + pad_x, sub_y, 15.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       md_argb(255, 68, 217, 96), "CRUISE ON");
    } else {
        float gv = (float)g_q100 * 0.01f;
        const char *gsign = (g_q100 >= 0) ? "+" : "";
        if (lean_ok) snprintf(buf, sizeof(buf), "%d° · %s%.2fG", lean_i, gsign, gv);
        else         snprintf(buf, sizeof(buf), "%s%.2fG", gsign, gv);
        api->draw_text(ctx, x + pad_x, sub_y, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       md_argb(255, 180, 188, 200), buf);
    }
}

static void draw_zone_spd(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                          const KtmH88State *st, const KtmLayout *L, const KtmOptions *opt) {
    int spd_int  = (int)roundf_k(st->smooth_speed);
    int show_gz  = !opt->hide_ghost_zeros;
    float unit_y = L->lower_y + roundf_k(L->lower_h * 0.04f);
    api->draw_text(ctx, L->x4 + L->w4 - roundf_k(2.0f * L->u), unit_y,
                   15.5f * L->u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0, md_argb(255, 184, 192, 206), "km/h");

    float spd_top     = unit_y + roundf_k(20.0f * L->u);
    float spd_avail_h = maxf(48.0f, (L->lower_y + L->lower_h) - spd_top - roundf_k(4.0f * L->u));
    float max_by_w    = (L->w4 * 0.98f) / 2.16f;
    float dig_h       = roundf_k(clampf(minf(spd_avail_h * 0.88f, max_by_w), 38.0f * L->u, 210.0f * L->u));
    float right_edge  = L->x4 + L->w4 - roundf_k(2.0f * L->u);
    float center_y    = spd_top + spd_avail_h * 0.52f;
    draw_kiska_speed3(ctx, api, right_edge, center_y, dig_h, spd_int, show_gz);
}

/*
 * Dynamic incremental pass (called every frame):
 * Evaluates 8 strictly disjoint dirty zones in steady state, or full-body Mode Switch VFX
 * during mode transitions, restoring static background only for modified zones.
 */
static int ktm_h88_render_dynamic(void *state_ptr, MiniDashHostCtx *ctx,
                                  const MiniDashHostApi *api, const MiniDashTelemetry *t,
                                  MiniDashRect *dirty_out, int max_dirty) {
    if (!state_ptr || !t || !validate_host_api(api)) return -1;
    KtmH88State *st = (KtmH88State *)state_ptr;
    resolve_mode_sprites(st, ctx, api);

    KtmOptions opt;
    KtmLayout L;
    KtmModeProfile mp;
    parse_ktm_options(t, &opt);
    compute_layout(t, &opt, &L);
    resolve_mode_profile(t, &opt, &mp);

    char buf[96];
    int dirty_count = 0;

    float dt        = (t->dt_ms > 0u) ? ((float)t->dt_ms * 0.001f) : 0.016f;
    float now_sec   = (float)t->now_ms * 0.001f;
    float raw_speed = maxf(0.0f, t->speed_kmh);
    float raw_power = (float)t->power_w;
    float raw_soc   = clampf((float)t->soc_pct, 0.0f, 100.0f);
    float scale_max = maxf(40.0f, (t->scale_max_kmh > 0.0f) ? t->scale_max_kmh : 100.0f);

    int has_soc    = (t->flags & MD_FLAG_SOC_VALID) != 0u;
    int has_power  = (t->flags & MD_FLAG_POWER_VALID) != 0u;
    int has_range  = (t->flags & MD_FLAG_RANGE_VALID) != 0u;
    int has_volt   = (t->batt_voltage_v > 1.0f);
    int is_chg     = (t->flags & MD_FLAG_CHARGING) != 0u;
    int is_cruise  = (t->flags & MD_FLAG_CRUISE) != 0u;
    int is_fault   = (t->flags & MD_FLAG_FAULT) != 0u;
    int abs_err    = (t->flags & MD_FLAG_ABS_FAULT) != 0u;
    int stand_on   = (t->flags & MD_FLAG_SIDE_STAND) != 0u;
    int hi_beam    = (t->flags & MD_FLAG_HIGH_BEAM) != 0u;
    int lo_beam    = (t->flags & MD_FLAG_LOW_BEAM) != 0u;
    int ble_on     = (t->flags & MD_FLAG_BLE_CONNECTED) != 0u;
    int turn_l     = (t->flags & MD_FLAG_TURN_LEFT) != 0u;
    int turn_r     = (t->flags & MD_FLAG_TURN_RIGHT) != 0u;
    int blink_on   = ((t->now_ms / 400u) & 1u) == 0u;
    int show_tire  = (t->flags & MD_FLAG_SHOW_TIRE) != 0u;
    int tpms_f_ok  = show_tire && ((t->flags & MD_FLAG_TPMS_F_VALID) != 0u);
    int tpms_r_ok  = show_tire && ((t->flags & MD_FLAG_TPMS_R_VALID) != 0u);

    float target_ribbon = (opt.is_pwr_ribbon && has_power)
        ? ((fabsf(raw_power) / 6000.0f) * 10.0f)
        : ((raw_speed / scale_max) * 10.0f);

    if (!st->inited) {
        st->smooth_speed   = raw_speed;
        st->smooth_power   = raw_power;
        st->smooth_soc     = raw_soc;
        st->smooth_ribbon  = target_ribbon;
        st->smooth_g       = 0.0f;
        st->prev_raw_speed = raw_speed;
        st->inited         = 1;
    } else {
        float raw_g = 0.0f;
        if (t->dt_ms >= 5u && (raw_speed > 0.05f || st->prev_raw_speed > 0.05f)) {
            float dv_mps = (raw_speed - st->prev_raw_speed) / 3.6f;
            raw_g = clampf(dv_mps / (maxf(0.01f, dt) * 9.80665f), -1.50f, 1.50f);
        }
        st->prev_raw_speed = raw_speed;
        st->smooth_speed   = dampf(st->smooth_speed,  raw_speed,     14.0f, dt);
        st->smooth_power   = dampf(st->smooth_power,  raw_power,     11.0f, dt);
        st->smooth_soc     = dampf(st->smooth_soc,    raw_soc,        8.0f, dt);
        st->smooth_ribbon  = dampf(st->smooth_ribbon, target_ribbon, 14.0f, dt);
        st->smooth_g       = (raw_speed < 0.05f && fabsf(st->smooth_g) < 0.015f)
                           ? 0.0f
                           : dampf(st->smooth_g, raw_g, 6.0f, dt);
    }

    int is_low_soc = has_soc && (t->soc_pct <= 20);
    int is_regen   = has_power && (st->smooth_power < -15.0f);
    int any_fault  = is_fault || abs_err;
    float low_pulse   = is_low_soc ? (0.45f + 0.55f * (0.5f + 0.5f * sinf(now_sec * 7.2f))) : 1.0f;
    float fault_pulse = any_fault  ? (0.45f + 0.55f * (0.5f + 0.5f * sinf(now_sec * 8.5f))) : 1.0f;
    uint8_t low_alpha   = (uint8_t)(clampf(low_pulse,   0.0f, 1.0f) * 255.0f + 0.5f);
    uint8_t fault_alpha = (uint8_t)(clampf(fault_pulse, 0.0f, 1.0f) * 255.0f + 0.5f);
    const float redline_val = 8.5f;

    /* Step Mode-Switch VFX state machine (first frame settles immediately without false trigger) */
    int mode_fx_en = !opt.disable_mode_fx;
    if (!st->mode_inited) {
        st->last_mode_id      = mp.id;
        st->last_mode_profile = mp;
        init_idle_mode_fx(&st->mode_fx, &mp);
        st->mode_inited = 1;
    } else {
        if (mp.id != st->last_mode_id) {
            if (mode_fx_en && !any_fault) {
                trigger_mode_switch_fx(&st->mode_fx, &st->last_mode_profile, &mp);
            } else {
                init_idle_mode_fx(&st->mode_fx, &mp);
            }
            st->last_mode_id      = mp.id;
            st->last_mode_profile = mp;
        }
        step_mode_switch_fx(&st->mode_fx, dt, mode_fx_en && !any_fault);
    }

    int fx_active = st->mode_fx.active != 0;
    float mode_rail_sheen = (st->mode_fx.resonance_rem > 0.0f)
        ? clampf(st->mode_fx.resonance_rem / MFX_RESONANCE_DUR, 0.0f, 1.0f)
        : 0.0f;

    int force = st->need_full || ((t->flags & MD_FLAG_FORCE_REDRAW) != 0u);

    /* ======================== Zone 0: T2 Top Eyebrow Bar ======================== */
    int has_phone   = (t->flags & MD_FLAG_PHONE_VALID) != 0u;
    int top_bat_ok  = has_phone ? 1 : has_soc;
    int top_bat_pct = has_phone ? (int)t->phone_batt_pct : (int)t->soc_pct;
    int top_bat_chg = has_phone ? ((t->flags & MD_FLAG_PHONE_CHG) != 0u) : is_chg;
    int bat_temp_ok = (t->batt_temp_c > -39.5f);
    int bat_temp_i  = bat_temp_ok ? (int)roundf_k(t->batt_temp_c) : -999;

    uint32_t turn_vis = (uint32_t)((turn_l ? (blink_on ? 2u : 1u) : 0u)
                                 | ((turn_r ? (blink_on ? 2u : 1u) : 0u) << 2));
    uint32_t tell_mask = (uint32_t)(any_fault | (stand_on << 1) | (is_cruise << 2)
                                  | (is_regen << 3) | (is_chg << 4) | (hi_beam << 5)
                                  | (lo_beam << 6) | (ble_on << 7)
                                  | (((t->flags & MD_FLAG_RTC_VALID) != 0u) << 8)
                                  | (top_bat_ok << 9) | (top_bat_chg << 10));

    uint32_t k_top = 2166136261u;
    k_top = fnv1a_step(k_top, (turn_vis << 16) | tell_mask);
    k_top = fnv1a_step(k_top, ((uint32_t)t->clock_hour << 24) | ((uint32_t)t->clock_min << 16) | (uint32_t)(top_bat_pct & 0xFF));
    k_top = fnv1a_step(k_top, (uint32_t)(bat_temp_i + 500));
    k_top = fnv1a_str(k_top, opt.veh_name);

    if (force || k_top != st->key_top) {
        maybe_restore(st, ctx, api, L.z_top);
        float cy = L.top_y + L.top_h * 0.50f;
        float u  = L.u;

        const char *pill_txt = ble_on ? "KTM · BLE" : "GPS ONLY";
        float pill_px = 11.5f * u;
        float pill_w  = roundf_k(api->measure_text_w(ctx, pill_px, MD_FONT_BOLD, pill_txt) + 20.0f * u);
        float pill_h  = roundf_k(clampf(L.top_h * 0.56f, 20.0f * u, 27.0f * u));
        uint32_t pill_bd  = ble_on ? md_argb(255, 62, 69, 82)   : md_argb(255, 45, 90, 184);
        uint32_t pill_col = ble_on ? md_argb(255, 220, 226, 236) : md_argb(255, 77, 136, 255);
        api->stroke_round_rect(ctx, L.inner_x, cy - pill_h * 0.5f, pill_w, pill_h, 3.0f * u, 1.2f * u, pill_bd);
        api->draw_text(ctx, L.inner_x + pill_w * 0.5f, cy, pill_px, MD_FONT_BOLD, MD_ALIGN_CENTER, 1, pill_col, pill_txt);

        float clock_x = L.inner_x + pill_w + roundf_k(14.0f * u);
        if (t->flags & MD_FLAG_RTC_VALID) {
            snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned)t->clock_hour, (unsigned)t->clock_min);
        } else {
            snprintf(buf, sizeof(buf), "--:--");
        }
        api->draw_text(ctx, clock_x, cy, 15.5f * u, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, md_argb(255, 244, 246, 249), buf);

        if (bat_temp_ok) snprintf(buf, sizeof(buf), "%d°C", bat_temp_i);
        else             snprintf(buf, sizeof(buf), "--°C");
        api->draw_text(ctx, clock_x + roundf_k(56.0f * u), cy, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       md_argb(255, 154, 162, 176), buf);

        if (turn_l) draw_turn_pill(ctx, api, L.W * 0.5f - 138.0f * u, cy, -1, blink_on, u);
        if (turn_r) draw_turn_pill(ctx, api, L.W * 0.5f + 138.0f * u, cy,  1, blink_on, u);

        typedef struct { const char *lbl; uint32_t col; float w; } BadgeItem;
        BadgeItem badges[6];
        int bcnt = 0;
        if (is_fault)       badges[bcnt++] = (BadgeItem){ "FAULT",  md_argb(255, 255, 59, 48),  0.0f };
        else if (abs_err)   badges[bcnt++] = (BadgeItem){ "ABS",    md_argb(255, 255, 59, 48),  0.0f };
        if (stand_on)       badges[bcnt++] = (BadgeItem){ "STAND",  md_argb(255, 255, 184, 0),  0.0f };
        if (is_cruise)      badges[bcnt++] = (BadgeItem){ "CRUISE", md_argb(255, 68, 217, 96),  0.0f };
        if (is_regen)       badges[bcnt++] = (BadgeItem){ "REGEN",  md_argb(255, 0, 230, 118),  0.0f };
        if (is_chg)         badges[bcnt++] = (BadgeItem){ "CHG",    md_argb(255, 68, 217, 96),  0.0f };
        if (bcnt < 6 && hi_beam)      badges[bcnt++] = (BadgeItem){ "HI", md_argb(255, 77, 136, 255), 0.0f };
        else if (bcnt < 6 && lo_beam) badges[bcnt++] = (BadgeItem){ "LO", md_argb(255, 68, 217, 96),  0.0f };

        if (bcnt > 0) {
            float b_px  = 11.5f * u;
            float b_h   = roundf_k(clampf(L.top_h * 0.50f, 18.0f * u, 24.0f * u));
            float b_gap = roundf_k(8.0f * u);
            float tot_w = 0.0f;
            for (int i = 0; i < bcnt; ++i) {
                badges[i].w = roundf_k(api->measure_text_w(ctx, b_px, MD_FONT_BOLD, badges[i].lbl) + 16.0f * u);
                tot_w += badges[i].w;
            }
            tot_w += b_gap * (float)(bcnt - 1);
            float bx = L.inner_x + (L.inner_w - tot_w) * 0.5f;
            for (int i = 0; i < bcnt; ++i) {
                api->fill_round_rect(ctx, bx, cy - b_h * 0.5f, badges[i].w, b_h, 3.0f * u, md_argb(255, 14, 17, 22));
                api->stroke_round_rect(ctx, bx, cy - b_h * 0.5f, badges[i].w, b_h, 3.0f * u, 1.2f * u, badges[i].col);
                api->draw_text(ctx, bx + badges[i].w * 0.5f, cy, b_px, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                               badges[i].col, badges[i].lbl);
                bx += badges[i].w + b_gap;
            }
        }

        if (top_bat_ok) snprintf(buf, sizeof(buf), "%d%%", clampf((float)top_bat_pct, 0.0f, 100.0f) >= 0.0f ? top_bat_pct : 0);
        else            snprintf(buf, sizeof(buf), "--%%");
        uint32_t pct_col = (top_bat_ok && top_bat_pct <= 20) ? md_argb(255, 255, 59, 48) : md_argb(255, 203, 211, 224);
        api->draw_text(ctx, L.inner_r, cy, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, pct_col, buf);

        float bat_w = roundf_k(20.0f * u);
        float bat_h = roundf_k(11.0f * u);
        float bat_x = L.inner_r - roundf_k(44.0f * u) - bat_w;
        draw_phone_bat_icon(ctx, api, bat_x, cy - bat_h * 0.5f, bat_w, bat_h, top_bat_pct, top_bat_ok, top_bat_chg);

        snprintf(buf, sizeof(buf), "%s · %s", opt.veh_name, ble_on ? "VEH" : "GPS");
        api->draw_text(ctx, bat_x - roundf_k(12.0f * u), cy, 12.0f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       md_argb(255, 126, 134, 148), buf);

        st->key_top = k_top;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_top);
    }

    /* ======================== Body Stage: Mode Switch VFX OR 6 Disjoint Zones ======================== */
    if (fx_active) {
        maybe_restore(st, ctx, api, L.z_body);
        draw_kiska_mode_switch_full_stage(ctx, api, st, &L, &opt, &mp, t,
                                          redline_val, scale_max,
                                          has_soc, has_power, has_range, has_volt,
                                          is_chg, is_cruise, is_fault, abs_err,
                                          stand_on, ble_on, tpms_f_ok, tpms_r_ok,
                                          is_low_soc, is_regen, any_fault, low_alpha, fault_alpha);
        st->was_fx_active = 1;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_body);
    } else {
        int exiting_fx = st->was_fx_active;
        if (exiting_fx) {
            maybe_restore(st, ctx, api, L.z_body);
            st->was_fx_active = 0;
        }
        int body_force = force || exiting_fx;

        /* Zone 1: Upper Linear Ribbon / RC R Twin Wings */
        uint32_t k_rib = 2166136261u;
        k_rib = fnv1a_step(k_rib, float_bits(st->smooth_ribbon));
        k_rib = fnv1a_step(k_rib, float_bits(scale_max));
        k_rib = fnv1a_step(k_rib, mp.fill2 ^ mp.accent);
        k_rib = fnv1a_step(k_rib, (uint32_t)((opt.is_rcr << 8) | (opt.is_pwr_ribbon << 7) | (is_regen << 6)));
        if (opt.is_rcr) {
            k_rib = fnv1a_step(k_rib, ((uint32_t)t->gear << 16) | ((uint32_t)any_fault << 8) | fault_alpha);
        }
        if (body_force || k_rib != st->key_ribbon) {
            if (!exiting_fx) maybe_restore(st, ctx, api, L.z_ribbon);
            draw_zone_ribbon(ctx, api, st, &L, &opt, &mp, t, redline_val, scale_max,
                             has_power, is_regen, any_fault, fault_alpha);
            st->key_ribbon = k_rib;
            if (!exiting_fx) push_dirty(dirty_out, &dirty_count, max_dirty, L.z_ribbon);
        }

        /* Zone 2: Giant Right KISKA Gear (H88 Street) */
        if (!opt.is_rcr) {
            uint32_t k_gear = 2166136261u;
            k_gear = fnv1a_step(k_gear, ((uint32_t)t->gear << 16) | ((uint32_t)any_fault << 8) | fault_alpha);
            k_gear = fnv1a_step(k_gear, mp.gear_col);
            if (body_force || k_gear != st->key_gear) {
                if (!exiting_fx) maybe_restore(st, ctx, api, L.z_gear);
                draw_kiska_gear_glyph(ctx, api, L.gear_cx, L.gear_cy, L.gear_w, L.gear_h,
                                      t->gear, &mp, any_fault, fault_alpha);
                st->key_gear = k_gear;
                if (!exiting_fx) push_dirty(dirty_out, &dirty_count, max_dirty, L.z_gear);
            }
        }

        /* Zone 3: Module 1 — Power & Dual Tire Box */
        int f_warn = tpms_f_ok && (t->front_bar < 1.9f || t->front_bar > 2.9f);
        int r_warn = tpms_r_ok && (t->rear_bar  < 1.9f || t->rear_bar  > 2.9f);
        int any_tire_warn = f_warn || r_warn;
        int32_t disp_pwr_w = (int32_t)roundf_k(st->smooth_power);

        uint32_t k_pwr = 2166136261u;
        k_pwr = fnv1a_step(k_pwr, (uint32_t)(has_power ? disp_pwr_w : -999999));
        k_pwr = fnv1a_step(k_pwr, (uint32_t)(ble_on ? t->peak_power_w : -1));
        k_pwr = fnv1a_step(k_pwr, (uint32_t)((tpms_f_ok ? (int)roundf_k(t->front_bar * 10.0f) : -1) << 16)
                                 ^ (uint32_t)(tpms_r_ok ? (int)roundf_k(t->rear_bar * 10.0f) : -1));
        k_pwr = fnv1a_step(k_pwr, (uint32_t)(((tpms_f_ok ? t->front_temp_c : -999) << 16)
                                            ^ (tpms_r_ok ? t->rear_temp_c : -999)));
        k_pwr = fnv1a_step(k_pwr, mp.accent ^ (uint32_t)((is_regen << 4) | (is_chg << 3) | (any_tire_warn << 2) | opt.is_rcr));

        if (body_force || k_pwr != st->key_pwr) {
            if (!exiting_fx) maybe_restore(st, ctx, api, L.z_pwr);
            draw_zone_pwr(ctx, api, st, &L, &opt, &mp, t, has_power, is_regen, is_chg, ble_on, tpms_f_ok, tpms_r_ok);
            st->key_pwr = k_pwr;
            if (!exiting_fx) push_dirty(dirty_out, &dirty_count, max_dirty, L.z_pwr);
        }

        /* Zone 4: Module 2 — SOC & Range Module */
        int soc_disp = (int)roundf_k(st->smooth_soc);
        int rng_disp = has_range ? (int)roundf_k(t->range_km) : -1;
        int v_disp10 = has_volt  ? (int)roundf_k(t->batt_voltage_v * 10.0f) : -1;
        int trp_d10  = (int)roundf_k(t->trip_km * 10.0f);

        uint32_t k_soc = 2166136261u;
        k_soc = fnv1a_step(k_soc, (uint32_t)(has_soc ? soc_disp : -1));
        k_soc = fnv1a_step(k_soc, float_bits(st->smooth_soc));
        k_soc = fnv1a_step(k_soc, (uint32_t)rng_disp);
        k_soc = fnv1a_step(k_soc, (uint32_t)((v_disp10 << 16) ^ trp_d10));
        k_soc = fnv1a_step(k_soc, ((uint32_t)low_alpha << 8) | (uint32_t)((is_low_soc << 1) | is_chg));

        if (body_force || k_soc != st->key_soc) {
            if (!exiting_fx) maybe_restore(st, ctx, api, L.z_soc);
            draw_zone_soc(ctx, api, st, &L, t, has_soc, has_range, has_volt, is_low_soc, is_chg, low_alpha);
            st->key_soc = k_soc;
            if (!exiting_fx) push_dirty(dirty_out, &dirty_count, max_dirty, L.z_soc);
        }

        /* Zone 5: Module 3 — Ride Mode Box (+ post-settle rail resonance sheen) */
        int lean_ok  = ((t->flags & MD_FLAG_LEAN_VALID) != 0u) || (fabsf(t->lean_deg) > 0.05f);
        int lean_i   = lean_ok ? (int)roundf_k(fabsf(t->lean_deg)) : -1;
        int g_q100   = (int)roundf_k(st->smooth_g * 100.0f);
        int sheen_q  = (int)roundf_k(mode_rail_sheen * 100.0f);

        uint32_t k_mode = 2166136261u;
        k_mode = fnv1a_str(k_mode, mp.label);
        k_mode = fnv1a_step(k_mode, mp.accent ^ mp.title_col);
        k_mode = fnv1a_step(k_mode, (uint32_t)(((lean_i + 10) << 16) ^ (g_q100 + 500)));
        k_mode = fnv1a_step(k_mode, ((uint32_t)fault_alpha << 16) | ((uint32_t)sheen_q << 8)
                                  | (uint32_t)((is_fault << 3) | (abs_err << 2) | (stand_on << 1) | is_cruise));

        if (body_force || k_mode != st->key_mode) {
            if (!exiting_fx) maybe_restore(st, ctx, api, L.z_mode);
            draw_zone_mode(ctx, api, st, &L, &mp, t, is_fault, abs_err, stand_on, is_cruise,
                           any_fault, fault_alpha, mode_rail_sheen);
            st->key_mode = k_mode;
            if (!exiting_fx) push_dirty(dirty_out, &dirty_count, max_dirty, L.z_mode);
        }

        /* Zone 6: Module 4 — 3-Digit KISKA Speed */
        int spd_int  = (int)roundf_k(st->smooth_speed);
        int show_gz  = !opt.hide_ghost_zeros;
        uint32_t k_spd = 2166136261u;
        k_spd = fnv1a_step(k_spd, (uint32_t)((spd_int << 1) | show_gz));

        if (body_force || k_spd != st->key_spd) {
            if (!exiting_fx) maybe_restore(st, ctx, api, L.z_spd);
            draw_zone_spd(ctx, api, st, &L, &opt);
            st->key_spd = k_spd;
            if (!exiting_fx) push_dirty(dirty_out, &dirty_count, max_dirty, L.z_spd);
        }

        if (exiting_fx) {
            push_dirty(dirty_out, &dirty_count, max_dirty, L.z_body);
        }
    }

    /* ======================== Zone 7: T3 Bottom Vehicle Health Bar ======================== */
    int odo_i   = (int)roundf_k(t->odo_km);
    int dur_m   = t->trip_duration_sec / 60;
    int mot_ok  = (t->motor_temp_c > -80);
    int mot_i   = mot_ok ? (int)t->motor_temp_c : -999;
    int vdf_ok  = ((t->flags & MD_FLAG_VDIFF_VALID) != 0u) || (t->batt_vdiff_v > 0.0005f);
    int vdf_mv  = vdf_ok ? (int)roundf_k((t->batt_vdiff_v > 5.0f) ? t->batt_vdiff_v : (t->batt_vdiff_v * 1000.0f)) : -1;
    int hdg_ok  = (t->flags & MD_FLAG_HDG_VALID) != 0u;
    int hdg_deg = hdg_ok ? (((t->heading_deg % 360) + 360) % 360) : -1;

    uint32_t k_bot = 2166136261u;
    k_bot = fnv1a_step(k_bot, (uint32_t)odo_i);
    k_bot = fnv1a_step(k_bot, (uint32_t)dur_m);
    k_bot = fnv1a_step(k_bot, (uint32_t)(((mot_i + 300) << 16) ^ (bat_temp_i + 300)));
    k_bot = fnv1a_step(k_bot, (uint32_t)((vdf_mv << 12) ^ (hdg_deg + 2)));

    if (force || k_bot != st->key_bot) {
        maybe_restore(st, ctx, api, L.z_bot);
        float u    = L.u;
        float cy   = L.bot_y + L.bot_h * 0.54f;
        float colw = L.inner_w / 5.0f;

        char v0[32], v1[32], v2[44], v3[32], v4[32];
        snprintf(v0, sizeof(v0), "%d km", odo_i);
        format_trip_duration(v1, sizeof(v1), t->trip_duration_sec);

        char ms[20], bs[20];
        if (mot_ok)      snprintf(ms, sizeof(ms), "%d°", mot_i);
        else             snprintf(ms, sizeof(ms), "--");
        if (bat_temp_ok) snprintf(bs, sizeof(bs), "%d°", bat_temp_i);
        else             snprintf(bs, sizeof(bs), "--");
        snprintf(v2, sizeof(v2), "%s / %s", ms, bs);

        uint32_t cell_col = md_argb(255, 109, 116, 130);
        if (vdf_ok && vdf_mv >= 0) {
            snprintf(v3, sizeof(v3), "Δ%dmV", vdf_mv);
            if (vdf_mv <= 20)      cell_col = md_argb(255, 68, 217, 96);
            else if (vdf_mv <= 45) cell_col = md_argb(255, 92, 152, 255);
            else if (vdf_mv <= 75) cell_col = md_argb(255, 255, 184, 0);
            else                   cell_col = md_argb(255, 255, 59, 48);
        } else {
            snprintf(v3, sizeof(v3), "--");
        }

        if (hdg_ok) snprintf(v4, sizeof(v4), "%d° %s", hdg_deg, compass_cardinal_en(hdg_deg));
        else        snprintf(v4, sizeof(v4), "--");

        const char *lbls[5] = { "ODO", "TIME", "MOT/BAT", "CELL", "HDG" };
        const char *vals[5] = { v0, v1, v2, v3, v4 };
        const uint32_t val_col = md_argb(255, 212, 220, 232);
        const uint32_t lbl_col = md_argb(255, 110, 117, 130);

        for (int i = 0; i < 4; ++i) {
            float cx = L.inner_x + colw * (float)i;
            api->draw_text(ctx, cx, cy, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, lbl_col, lbls[i]);
            float lw = api->measure_text_w(ctx, 11.5f * u, MD_FONT_BOLD, lbls[i]);
            api->draw_text(ctx, cx + lw + roundf_k(7.0f * u), cy, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                           (i == 3) ? cell_col : val_col, vals[i]);
        }
        float vw = api->measure_text_w(ctx, 15.5f * u, MD_FONT_BOLD, vals[4]);
        api->draw_text(ctx, L.inner_r, cy, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, val_col, vals[4]);
        api->draw_text(ctx, L.inner_r - vw - roundf_k(8.0f * u), cy, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       lbl_col, lbls[4]);

        st->key_bot = k_bot;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_bot);
    }

    st->need_full = 0;
    return dirty_count;
}

static void ktm_h88_render_full(void *state_ptr, MiniDashHostCtx *ctx,
                                const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    KtmH88State *st = (KtmH88State *)state_ptr;
    ktm_h88_render_static(st, ctx, api, t);
    st->skip_restore = 1;
    ktm_h88_render_dynamic(st, ctx, api, t, NULL, 0);
    st->skip_restore = 0;
}

static const MiniDashThemePlugin kKtmH88Plugin = {
    MINIDASH_PLUGIN_ABI_VERSION,
    "ktm_h88",
    "KTM H88 · KISKA 竞速座舱",
    (uint32_t)sizeof(KtmH88State),
    ktm_h88_init,
    ktm_h88_render_static,
    ktm_h88_render_dynamic,
    ktm_h88_render_full
};

MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver) {
    if (host_abi_ver != MINIDASH_PLUGIN_ABI_VERSION) {
        return NULL;
    }
    return &kKtmH88Plugin;
}
