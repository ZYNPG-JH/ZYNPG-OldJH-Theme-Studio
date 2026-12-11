/*
 * 阿基拉 1988 · 曜红光轨 (com.zeewho.style.akira-88) — 纯 C99 零堆分配布局插件 (ABI v2.1)
 *
 * 移植自 zeewho-labs/themes/themes/com.zeewho.style.akira-88/theme.js
 * - 零 malloc / free，全部运行状态、64 点示波环形缓冲与 12 分区脏矩形缓存存放在固定结构体 Akira88State 中
 * - 支持静态层缓存 (on_render_static) + 严格不重叠分区脏矩形增量刷新 (on_render_dynamic)
 * - 完整复刻新东京切角与斜杠零矢量字形引擎 (0..9, D, P, R, G, !, -)、
 *   偏心 240° 敞口计时表冠、Zaratsu 暗钛微雕 51 刻度、三层长曝光双向绯红光轨地平线、
 *   64 点磷光功率示波器与陶瓷双转子 2WD 胎压蓝图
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
#define AKIRA_HIST_LEN 64

/* ---------------- Pre-Triangulated Akira Chamfered & Slashed-Zero Vector Glyphs ---------------- */

typedef struct { uint8_t x0, y0, x1, y1, x2, y2; } AkiraTriU8;
typedef struct { uint8_t x0, y0, x1, y1; } AkiraSegU8;
typedef struct { uint8_t x, y; } AkiraPtU8;
typedef struct { uint16_t pt_off; uint8_t pt_cnt; } AkiraRingSpan;
typedef struct {
    char     ch;
    uint16_t tri_off;
    uint8_t  tri_cnt;
    uint16_t seam_off;
    uint8_t  seam_cnt;
    uint8_t  ring_off;
    uint8_t  ring_cnt;
} AkiraGlyphMeta;

static const AkiraTriU8 kAkiraTris[248] = {
    { 4, 14, 22,  0, 78,  0}, {78,  0, 77, 19, 74, 16}, { 4, 14, 78,  0, 74, 16}, { 4, 14, 74, 16, 26, 16},
    { 4, 14, 26, 16, 23, 19}, { 4, 14, 23, 19, 23, 81}, {77, 81, 77, 19, 78,  0}, {77, 81, 78,  0, 96, 14},
    {77, 81, 96, 14, 96, 86}, {74, 84, 77, 81, 96, 86}, {26, 84, 74, 84, 96, 86}, {26, 84, 96, 86, 78,100},
    {26, 84, 78,100, 22,100}, {23, 81, 26, 84, 22,100}, { 4, 14, 23, 81, 22,100}, {22,100,  4, 86,  4, 14},
    {23, 84, 23, 70, 66, 16}, {23, 84, 66, 16, 77, 16}, {23, 84, 77, 16, 77, 29}, {77, 29, 34, 84, 23, 84},
    {15, 16, 44,  0, 64,  0}, {64, 85, 86, 85, 86,100}, {64, 85, 86,100, 18,100}, {18,100, 18, 85, 43, 85},
    {64, 85, 18,100, 43, 85}, {64,  0, 64, 85, 43, 85}, {64,  0, 43, 85, 43, 19}, {15, 16, 64,  0, 43, 19},
    {43, 19, 24, 29, 15, 16}, { 5, 19, 20,  0, 78,  0}, {78,  0, 95, 13, 95, 41}, {78,  0, 95, 41, 80, 53},
    {30, 85, 95, 85, 95,100}, {30, 85, 95,100,  6,100}, {80, 53, 30, 85,  6,100}, {80, 53,  6,100,  6, 77},
    {80, 53,  6, 77, 20, 66}, {80, 53, 20, 66, 70, 37}, {80, 53, 70, 37, 75, 32}, {78,  0, 80, 53, 75, 32},
    {78,  0, 75, 32, 75, 19}, {78,  0, 75, 19, 70, 15}, {78,  0, 70, 15, 28, 15}, { 5, 19, 78,  0, 28, 15},
    {28, 15, 19, 28,  5, 19}, { 5, 13, 20,  0, 79,  0}, { 5, 13, 79,  0, 95, 13}, {95, 13, 95, 37, 82, 48},
    {82, 48, 95, 59, 95, 87}, {82, 48, 95, 87, 79,100}, {79,100, 20,100,  5, 87}, { 5, 87, 18, 75, 27, 85},
    {79,100,  5, 87, 27, 85}, {79,100, 27, 85, 70, 85}, {79,100, 70, 85, 75, 80}, {82, 48, 79,100, 75, 80},
    {82, 48, 75, 80, 75, 61}, {95, 13, 82, 48, 75, 61}, {95, 13, 75, 61, 69, 56}, {69, 56, 35, 56, 35, 42},
    {69, 56, 35, 42, 69, 42}, {69, 56, 69, 42, 75, 37}, {95, 13, 69, 56, 75, 37}, {95, 13, 75, 37, 75, 20},
    {95, 13, 75, 20, 70, 15}, { 5, 13, 95, 13, 70, 15}, { 5, 13, 70, 15, 27, 15}, {27, 15, 18, 25,  5, 13},
    { 5, 63, 54,  0, 57, 20}, { 5, 63, 57, 20, 26, 63}, {57, 20, 54,  0, 77,  0}, {57, 63, 57, 20, 77,  0},
    {57, 63, 77,  0, 77, 63}, {77, 63, 95, 63, 95, 78}, {57, 63, 77, 63, 95, 78}, {26, 63, 57, 63, 95, 78},
    { 5, 63, 26, 63, 95, 78}, { 5, 63, 95, 78, 77, 78}, {77, 78, 77,100, 57,100}, {77, 78, 57,100, 57, 78},
    { 5, 63, 77, 78, 57, 78}, {57, 78,  5, 78,  5, 63}, {10,  0, 91,  0, 91, 15}, {10,  0, 91, 15, 30, 15},
    {10, 53, 10,  0, 30, 15}, {10, 53, 30, 15, 30, 39}, {10, 53, 30, 39, 79, 39}, {10, 53, 79, 39, 95, 52},
    {95, 52, 95, 87, 79,100}, {79,100, 20,100,  5, 87}, { 5, 87, 18, 75, 27, 85}, {79,100,  5, 87, 27, 85},
    {79,100, 27, 85, 70, 85}, {79,100, 70, 85, 75, 80}, {95, 52, 79,100, 75, 80}, {95, 52, 75, 80, 75, 58},
    {95, 52, 75, 58, 69, 53}, {95, 52, 69, 53, 10, 53}, { 5, 14, 24,  0, 80,  0}, { 5, 14, 80,  0, 93, 11},
    {93, 11, 80, 23, 72, 15}, { 5, 14, 93, 11, 72, 15}, { 5, 14, 72, 15, 30, 15}, { 5, 14, 30, 15, 24, 20},
    { 5, 14, 24, 20, 24, 42}, {79, 42, 75, 60, 72, 57}, {24, 42, 79, 42, 72, 57}, {24, 42, 72, 57, 26, 57},
    { 5, 14, 24, 42, 26, 57}, { 5, 14, 26, 57, 24, 60}, { 5, 14, 24, 60, 24, 82}, {75, 82, 75, 60, 79, 42},
    {75, 82, 79, 42, 95, 54}, {75, 82, 95, 54, 95, 87}, {72, 85, 75, 82, 95, 87}, {26, 85, 72, 85, 95, 87},
    {26, 85, 95, 87, 79,100}, {26, 85, 79,100, 21,100}, {24, 82, 26, 85, 21,100}, { 5, 14, 24, 82, 21,100},
    {21,100,  5, 87,  5, 14}, { 8, 15,  8,  0, 93,  0}, {93,  0, 93, 15, 50,100}, {93,  0, 50,100, 28,100},
    {93,  0, 28,100, 70, 15}, {93,  0, 70, 15,  8, 15}, { 6, 12, 21,  0, 79,  0}, {79,  0, 75, 18, 73, 15},
    { 6, 12, 79,  0, 73, 15}, { 6, 12, 73, 15, 27, 15}, { 6, 12, 27, 15, 25, 18}, { 6, 12, 25, 18, 25, 39},
    {75, 39, 75, 18, 79,  0}, {75, 39, 79,  0, 94, 12}, {75, 39, 94, 12, 94, 39}, {73, 41, 75, 39, 94, 39},
    {73, 41, 94, 39, 83, 48}, {27, 41, 73, 41, 83, 48}, {83, 48, 76, 59, 74, 56}, {27, 41, 83, 48, 74, 56},
    {27, 41, 74, 56, 26, 56}, {25, 39, 27, 41, 26, 56}, { 6, 12, 25, 39, 26, 56}, { 6, 12, 26, 56, 24, 59},
    {76, 82, 76, 59, 83, 48}, {76, 82, 83, 48, 95, 58}, {74, 85, 76, 82, 95, 58}, {74, 85, 95, 58, 95, 87},
    {26, 85, 74, 85, 95, 87}, {26, 85, 95, 87, 79,100}, {26, 85, 79,100, 21,100}, {24, 82, 26, 85, 21,100},
    {24, 59, 24, 82, 21,100}, {24, 59, 21,100,  5, 87}, {24, 59,  5, 87,  5, 58}, {24, 59,  5, 58, 17, 48},
    { 6, 12, 24, 59, 17, 48}, {17, 48,  6, 39,  6, 12}, { 5, 13, 21,  0, 79,  0}, {79,  0, 76, 18, 74, 15},
    { 5, 13, 79,  0, 74, 15}, { 5, 13, 74, 15, 26, 15}, { 5, 13, 26, 15, 24, 18}, { 5, 13, 24, 18, 24, 40},
    { 5, 13, 24, 40, 26, 43}, {76, 40, 76, 18, 79,  0}, {76, 40, 79,  0, 95, 13}, {74, 43, 76, 40, 95, 13},
    {74, 43, 95, 13, 95, 86}, {95, 86, 75,100, 20,100}, {95, 86, 20,100,  7, 89}, { 7, 89, 20, 77, 28, 85},
    {95, 86,  7, 89, 28, 85}, {95, 86, 28, 85, 70, 85}, {95, 86, 70, 85, 76, 80}, {95, 86, 76, 80, 76, 58},
    {74, 43, 95, 86, 76, 58}, {26, 43, 74, 43, 76, 58}, {26, 43, 76, 58, 21, 58}, { 5, 13, 26, 43, 21, 58},
    {21, 58,  5, 45,  5, 13}, { 8,  0, 72,  0, 94, 18}, {94, 18, 74, 25, 64, 17}, { 8,  0, 94, 18, 64, 17},
    { 8,  0, 64, 17, 29, 17}, { 8,100,  8,  0, 29, 17}, { 8,100, 29, 17, 29, 83}, { 8,100, 29, 83, 64, 83},
    {74, 75, 74, 25, 94, 18}, {74, 75, 94, 18, 94, 82}, {64, 83, 74, 75, 94, 82}, { 8,100, 64, 83, 94, 82},
    {94, 82, 72,100,  8,100}, {10,  0, 78,  0, 94, 14}, {94, 14, 74, 21, 69, 17}, {10,  0, 94, 14, 69, 17},
    {10,  0, 69, 17, 31, 17}, {10,100, 10,  0, 31, 17}, {10,100, 31, 17, 31, 45}, {74, 41, 74, 21, 94, 14},
    {74, 41, 94, 14, 94, 49}, {69, 45, 74, 41, 94, 49}, {31, 45, 69, 45, 94, 49}, {31, 45, 94, 49, 78, 63},
    {31, 45, 78, 63, 31, 63}, {10,100, 31, 45, 31, 63}, {31, 63, 31,100, 10,100}, { 8,  0, 76,  0, 92, 14},
    {92, 14, 72, 21, 67, 17}, { 8,  0, 92, 14, 67, 17}, { 8,  0, 67, 17, 29, 17}, { 8,100,  8,  0, 29, 17},
    { 8,100, 29, 17, 29, 43}, {72, 39, 72, 21, 92, 14}, {72, 39, 92, 14, 92, 46}, {67, 43, 72, 39, 92, 46},
    {29, 43, 67, 43, 92, 46}, {29, 43, 92, 46, 76, 60}, {76, 60, 94,100, 71,100}, {76, 60, 71,100, 55, 60},
    {29, 43, 76, 60, 55, 60}, {29, 43, 55, 60, 29, 60}, { 8,100, 29, 43, 29, 60}, {29, 60, 29,100,  8,100},
    { 5, 14, 22,  0, 80,  0}, { 5, 14, 80,  0, 93, 12}, {93, 12, 80, 24, 71, 16}, { 5, 14, 93, 12, 71, 16},
    { 5, 14, 71, 16, 30, 16}, { 5, 14, 30, 16, 25, 21}, { 5, 14, 25, 21, 25, 79}, {75, 58, 50, 58, 50, 43},
    {75, 58, 50, 43, 94, 43}, {75, 79, 75, 58, 94, 43}, {75, 79, 94, 43, 94, 87}, {70, 84, 75, 79, 94, 87},
    {30, 84, 70, 84, 94, 87}, {30, 84, 94, 87, 78,100}, {30, 84, 78,100, 22,100}, {25, 79, 30, 84, 22,100},
    { 5, 14, 25, 79, 22,100}, {22,100,  5, 86,  5, 14}, {42, 68, 40,  0, 60,  0}, {60,  0, 58, 68, 42, 68},
    {40,100, 40, 80, 60, 80}, {60, 80, 60,100, 40,100}, {16, 57, 16, 43, 84, 43}, {84, 43, 84, 57, 16, 57},
};

static const AkiraSegU8 kAkiraSeams[239] = {
    { 4, 14, 22,100}, { 4, 14, 23, 19}, { 4, 14, 23, 81}, { 4, 14, 26, 16}, { 4, 14, 74, 16}, { 4, 14, 78,  0},
    {22,100, 23, 81}, {22,100, 26, 84}, {23, 84, 66, 16}, {23, 84, 77, 16}, {23, 84, 77, 29}, {26, 84, 78,100},
    {26, 84, 96, 86}, {74, 16, 78,  0}, {74, 84, 96, 86}, {77, 19, 78,  0}, {77, 81, 78,  0}, {77, 81, 96, 14},
    {77, 81, 96, 86}, {15, 16, 43, 19}, {15, 16, 64,  0}, {18,100, 43, 85}, {18,100, 64, 85}, {43, 19, 64,  0},
    {43, 85, 64,  0}, {43, 85, 64, 85}, {64, 85, 86,100}, { 5, 19, 28, 15}, { 5, 19, 78,  0}, { 6, 77, 80, 53},
    { 6,100, 30, 85}, { 6,100, 80, 53}, {20, 66, 80, 53}, {28, 15, 78,  0}, {30, 85, 95,100}, {70, 15, 78,  0},
    {70, 37, 80, 53}, {75, 19, 78,  0}, {75, 32, 78,  0}, {75, 32, 80, 53}, {78,  0, 80, 53}, {78,  0, 95, 41},
    { 5, 13, 27, 15}, { 5, 13, 70, 15}, { 5, 13, 79,  0}, { 5, 13, 95, 13}, { 5, 87, 27, 85}, { 5, 87, 79,100},
    {27, 85, 79,100}, {35, 42, 69, 56}, {69, 42, 69, 56}, {69, 56, 75, 37}, {69, 56, 95, 13}, {70, 15, 95, 13},
    {70, 85, 79,100}, {75, 20, 95, 13}, {75, 37, 95, 13}, {75, 61, 82, 48}, {75, 61, 95, 13}, {75, 80, 79,100},
    {75, 80, 82, 48}, {79,100, 82, 48}, {82, 48, 95, 13}, {82, 48, 95, 87}, { 5, 63, 26, 63}, { 5, 63, 57, 20},
    { 5, 63, 57, 78}, { 5, 63, 77, 78}, { 5, 63, 95, 78}, {26, 63, 95, 78}, {54,  0, 57, 20}, {57, 20, 77,  0},
    {57, 63, 77,  0}, {57, 63, 77, 63}, {57, 63, 95, 78}, {57, 78, 77, 78}, {57,100, 77, 78}, {77, 63, 95, 78},
    { 5, 87, 27, 85}, { 5, 87, 79,100}, {10,  0, 30, 15}, {10,  0, 91, 15}, {10, 53, 30, 15}, {10, 53, 30, 39},
    {10, 53, 79, 39}, {10, 53, 95, 52}, {27, 85, 79,100}, {69, 53, 95, 52}, {70, 85, 79,100}, {75, 58, 95, 52},
    {75, 80, 79,100}, {75, 80, 95, 52}, {79,100, 95, 52}, { 5, 14, 21,100}, { 5, 14, 24, 20}, { 5, 14, 24, 42},
    { 5, 14, 24, 60}, { 5, 14, 24, 82}, { 5, 14, 26, 57}, { 5, 14, 30, 15}, { 5, 14, 72, 15}, { 5, 14, 80,  0},
    { 5, 14, 93, 11}, {21,100, 24, 82}, {21,100, 26, 85}, {24, 42, 26, 57}, {24, 42, 72, 57}, {26, 85, 79,100},
    {26, 85, 95, 87}, {72, 15, 93, 11}, {72, 57, 79, 42}, {72, 85, 95, 87}, {75, 60, 79, 42}, {75, 82, 79, 42},
    {75, 82, 95, 54}, {75, 82, 95, 87}, { 8, 15, 93,  0}, {28,100, 93,  0}, {50,100, 93,  0}, {70, 15, 93,  0},
    { 5, 58, 24, 59}, { 5, 87, 24, 59}, { 6, 12, 17, 48}, { 6, 12, 24, 59}, { 6, 12, 25, 18}, { 6, 12, 25, 39},
    { 6, 12, 26, 56}, { 6, 12, 27, 15}, { 6, 12, 73, 15}, { 6, 12, 79,  0}, {17, 48, 24, 59}, {21,100, 24, 59},
    {21,100, 24, 82}, {21,100, 26, 85}, {25, 39, 26, 56}, {26, 56, 27, 41}, {26, 85, 79,100}, {26, 85, 95, 87},
    {27, 41, 74, 56}, {27, 41, 83, 48}, {73, 15, 79,  0}, {73, 41, 83, 48}, {73, 41, 94, 39}, {74, 56, 83, 48},
    {74, 85, 95, 58}, {74, 85, 95, 87}, {75, 18, 79,  0}, {75, 39, 79,  0}, {75, 39, 94, 12}, {75, 39, 94, 39},
    {76, 59, 83, 48}, {76, 82, 83, 48}, {76, 82, 95, 58}, { 5, 13, 21, 58}, { 5, 13, 24, 18}, { 5, 13, 24, 40},
    { 5, 13, 26, 15}, { 5, 13, 26, 43}, { 5, 13, 74, 15}, { 5, 13, 79,  0}, { 7, 89, 28, 85}, { 7, 89, 95, 86},
    {20,100, 95, 86}, {21, 58, 26, 43}, {26, 43, 76, 58}, {28, 85, 95, 86}, {70, 85, 95, 86}, {74, 15, 79,  0},
    {74, 43, 76, 58}, {74, 43, 95, 13}, {74, 43, 95, 86}, {76, 18, 79,  0}, {76, 40, 79,  0}, {76, 40, 95, 13},
    {76, 58, 95, 86}, {76, 80, 95, 86}, { 8,  0, 29, 17}, { 8,  0, 64, 17}, { 8,  0, 94, 18}, { 8,100, 29, 17},
    { 8,100, 29, 83}, { 8,100, 64, 83}, { 8,100, 94, 82}, {64, 17, 94, 18}, {64, 83, 94, 82}, {74, 25, 94, 18},
    {74, 75, 94, 18}, {74, 75, 94, 82}, {10,  0, 31, 17}, {10,  0, 69, 17}, {10,  0, 94, 14}, {10,100, 31, 17},
    {10,100, 31, 45}, {10,100, 31, 63}, {31, 45, 31, 63}, {31, 45, 78, 63}, {31, 45, 94, 49}, {69, 17, 94, 14},
    {69, 45, 94, 49}, {74, 21, 94, 14}, {74, 41, 94, 14}, {74, 41, 94, 49}, { 8,  0, 29, 17}, { 8,  0, 67, 17},
    { 8,  0, 92, 14}, { 8,100, 29, 17}, { 8,100, 29, 43}, { 8,100, 29, 60}, {29, 43, 29, 60}, {29, 43, 55, 60},
    {29, 43, 76, 60}, {29, 43, 92, 46}, {55, 60, 76, 60}, {67, 17, 92, 14}, {67, 43, 92, 46}, {71,100, 76, 60},
    {72, 21, 92, 14}, {72, 39, 92, 14}, {72, 39, 92, 46}, { 5, 14, 22,100}, { 5, 14, 25, 21}, { 5, 14, 25, 79},
    { 5, 14, 30, 16}, { 5, 14, 71, 16}, { 5, 14, 80,  0}, { 5, 14, 93, 12}, {22,100, 25, 79}, {22,100, 30, 84},
    {30, 84, 78,100}, {30, 84, 94, 87}, {50, 43, 75, 58}, {70, 84, 94, 87}, {71, 16, 93, 12}, {75, 58, 94, 43},
    {75, 79, 94, 43}, {75, 79, 94, 87}, {40,100, 60, 80}, {42, 68, 60,  0}, {16, 57, 84, 43},
};

static const AkiraPtU8 kAkiraRingPts[266] = {
    {22,  0}, {78,  0}, {96, 14}, {96, 86}, {78,100}, {22,100}, { 4, 86}, { 4, 14}, {26, 16}, {74, 16},
    {77, 19}, {77, 81}, {74, 84}, {26, 84}, {23, 81}, {23, 19}, {23, 70}, {66, 16}, {77, 16}, {77, 29},
    {34, 84}, {23, 84}, {44,  0}, {64,  0}, {64, 85}, {86, 85}, {86,100}, {18,100}, {18, 85}, {43, 85},
    {43, 19}, {24, 29}, {15, 16}, {20,  0}, {78,  0}, {95, 13}, {95, 41}, {80, 53}, {30, 85}, {95, 85},
    {95,100}, { 6,100}, { 6, 77}, {20, 66}, {70, 37}, {75, 32}, {75, 19}, {70, 15}, {28, 15}, {19, 28},
    { 5, 19}, {20,  0}, {79,  0}, {95, 13}, {95, 37}, {82, 48}, {95, 59}, {95, 87}, {79,100}, {20,100},
    { 5, 87}, {18, 75}, {27, 85}, {70, 85}, {75, 80}, {75, 61}, {69, 56}, {35, 56}, {35, 42}, {69, 42},
    {75, 37}, {75, 20}, {70, 15}, {27, 15}, {18, 25}, { 5, 13}, {54,  0}, {77,  0}, {77, 63}, {95, 63},
    {95, 78}, {77, 78}, {77,100}, {57,100}, {57, 78}, { 5, 78}, { 5, 63}, {57, 20}, {26, 63}, {57, 63},
    {10,  0}, {91,  0}, {91, 15}, {30, 15}, {30, 39}, {79, 39}, {95, 52}, {95, 87}, {79,100}, {20,100},
    { 5, 87}, {18, 75}, {27, 85}, {70, 85}, {75, 80}, {75, 58}, {69, 53}, {10, 53}, {24,  0}, {80,  0},
    {93, 11}, {80, 23}, {72, 15}, {30, 15}, {24, 20}, {24, 42}, {79, 42}, {95, 54}, {95, 87}, {79,100},
    {21,100}, { 5, 87}, { 5, 14}, {26, 57}, {72, 57}, {75, 60}, {75, 82}, {72, 85}, {26, 85}, {24, 82},
    {24, 60}, { 8,  0}, {93,  0}, {93, 15}, {50,100}, {28,100}, {70, 15}, { 8, 15}, {21,  0}, {79,  0},
    {94, 12}, {94, 39}, {83, 48}, {95, 58}, {95, 87}, {79,100}, {21,100}, { 5, 87}, { 5, 58}, {17, 48},
    { 6, 39}, { 6, 12}, {27, 15}, {73, 15}, {75, 18}, {75, 39}, {73, 41}, {27, 41}, {25, 39}, {25, 18},
    {26, 56}, {74, 56}, {76, 59}, {76, 82}, {74, 85}, {26, 85}, {24, 82}, {24, 59}, {21,  0}, {79,  0},
    {95, 13}, {95, 86}, {75,100}, {20,100}, { 7, 89}, {20, 77}, {28, 85}, {70, 85}, {76, 80}, {76, 58},
    {21, 58}, { 5, 45}, { 5, 13}, {26, 15}, {74, 15}, {76, 18}, {76, 40}, {74, 43}, {26, 43}, {24, 40},
    {24, 18}, { 8,  0}, {72,  0}, {94, 18}, {94, 82}, {72,100}, { 8,100}, {29, 17}, {64, 17}, {74, 25},
    {74, 75}, {64, 83}, {29, 83}, {10,  0}, {78,  0}, {94, 14}, {94, 49}, {78, 63}, {31, 63}, {31,100},
    {10,100}, {31, 17}, {69, 17}, {74, 21}, {74, 41}, {69, 45}, {31, 45}, { 8,  0}, {76,  0}, {92, 14},
    {92, 46}, {76, 60}, {94,100}, {71,100}, {55, 60}, {29, 60}, {29,100}, { 8,100}, {29, 17}, {67, 17},
    {72, 21}, {72, 39}, {67, 43}, {29, 43}, {22,  0}, {80,  0}, {93, 12}, {80, 24}, {71, 16}, {30, 16},
    {25, 21}, {25, 79}, {30, 84}, {70, 84}, {75, 79}, {75, 58}, {50, 58}, {50, 43}, {94, 43}, {94, 87},
    {78,100}, {22,100}, { 5, 86}, { 5, 14}, {40,  0}, {60,  0}, {58, 68}, {42, 68}, {40, 80}, {60, 80},
    {60,100}, {40,100}, {16, 43}, {84, 43}, {84, 57}, {16, 57},
};

static const AkiraRingSpan kAkiraRings[27] = {
    {  0u, 8u}, {  8u, 8u}, { 16u, 6u}, { 22u,11u}, { 33u,18u}, { 51u,25u}, { 76u,11u}, { 87u, 3u},
    { 90u,18u}, {108u,15u}, {123u, 8u}, {131u, 7u}, {138u,14u}, {152u, 8u}, {160u, 8u}, {168u,15u},
    {183u, 8u}, {191u, 6u}, {197u, 6u}, {203u, 8u}, {211u, 6u}, {217u,11u}, {228u, 6u}, {234u,20u},
    {254u, 4u}, {258u, 4u}, {262u, 4u},
};

static const AkiraGlyphMeta kAkiraGlyphs[16] = {
    {'0',   0u, 20u,   0u, 19u,  0u,  3u},
    {'1',  20u,  9u,  19u,  8u,  3u,  1u},
    {'2',  29u, 16u,  27u, 15u,  4u,  1u},
    {'3',  45u, 23u,  42u, 22u,  5u,  1u},
    {'4',  68u, 14u,  64u, 14u,  6u,  2u},
    {'5',  82u, 16u,  78u, 15u,  8u,  1u},
    {'6',  98u, 23u,  93u, 23u,  9u,  2u},
    {'7', 121u,  5u, 116u,  4u, 11u,  1u},
    {'8', 126u, 32u, 120u, 33u, 12u,  3u},
    {'9', 158u, 23u, 153u, 23u, 15u,  2u},
    {'D', 181u, 12u, 176u, 12u, 17u,  2u},
    {'P', 193u, 14u, 188u, 14u, 19u,  2u},
    {'R', 207u, 17u, 202u, 17u, 21u,  2u},
    {'G', 224u, 18u, 219u, 17u, 23u,  1u},
    {'!', 242u,  4u, 236u,  2u, 24u,  2u},
    {'-', 246u,  2u, 238u,  1u, 26u,  1u},
};

/* ---------------- Modes, Palettes, Options & Plugin State ---------------- */

enum {
    AKIRA_MODE_FOLLOW = 0,
    AKIRA_MODE_SPORT  = 1,
    AKIRA_MODE_STREET = 2,
    AKIRA_MODE_ECO    = 3
};

enum {
    AKIRA_PAL_FOLLOW = 0,
    AKIRA_PAL_RED    = 1,
    AKIRA_PAL_AMBER  = 2,
    AKIRA_PAL_JADE   = 3
};

typedef struct {
    int  forced_mode;
    int  forced_pal;
    int  hide_leading_zeros;
    int  hide_scope;
    char veh_name[40];
} AkiraOptions;

typedef struct {
    int         id;
    const char *en;
    const char *zh;
    uint8_t     r, g, b;
    uint8_t     br, bg, bb;
    uint8_t     hr, hg, hb;
    uint8_t     rr, rg, rb;
} AkiraPalette;

typedef struct {
    float x, y;
} Pt2f;

typedef struct {
    float W, H, sx, sy, u;
    float lip_w, lip_pad, side_gutter;
    float inner_x, inner_w, inner_r;

    float top_y, top_h, top_bot;
    float bot_y, bot_h, bot_bot;
    float body_x, body_y, body_w, body_h, body_bot;

    float dial_r, dial_cx, dial_cy;
    float wing_x, wing_w;
    float horizon_y;
    float portal_x0;
    float trail_y0, trail_y1;

    float upper_top, upper_bot, upper_h;
    float upper_split_x, left_col_w, right_col_x, right_col_w;

    float lower_top, lower_bot, lower_h;
    float low_split_x, pwr_w, tpms_x, tpms_w;

    /* 12 strictly pairwise disjoint dirty rectangles (<= MINIDASH_MAX_DIRTY_RECTS) */
    MiniDashRect z_top;
    MiniDashRect z_lip_l;
    MiniDashRect z_lip_r;
    MiniDashRect z_dial_top;
    MiniDashRect z_dial_mid;
    MiniDashRect z_dial_bot;
    MiniDashRect z_dial_clip; /* union bounding box for clipping inside dial renderer */
    MiniDashRect z_trail;
    MiniDashRect z_energy;
    MiniDashRect z_trip;
    MiniDashRect z_power;
    MiniDashRect z_tpms;
    MiniDashRect z_bot;
} AkiraLayout;

typedef struct {
    int      inited;
    int      need_full;
    int      skip_restore;
    int      sprites_resolved;
    int32_t  spr_titanium;

    float    smooth_speed;
    float    smooth_speed_vel;
    float    smooth_power;
    float    smooth_power_vel;
    float    smooth_soc;
    float    boost_mix;

    float    pal_r, pal_g, pal_b;
    float    bright_r, bright_g, bright_b;

    int      speed_display_int;
    int      power_use_kw;

    /* Fixed 64-point zero-heap ring buffer for phosphor power oscilloscope */
    float    power_hist[AKIRA_HIST_LEN];
    int      hist_head;
    float    hist_timer;
    uint32_t hist_hash;

    /* Per-zone quantized dirty-rect cache keys */
    uint32_t key_top;
    uint32_t key_lips;
    uint32_t key_dial;
    uint32_t key_trail;
    uint32_t key_energy;
    uint32_t key_trip;
    uint32_t key_power;
    uint32_t key_tpms;
    uint32_t key_bot;
} Akira88State;

static const AkiraPalette kPalSport = {
    AKIRA_MODE_SPORT, "SPORT", "运动",
    230, 30, 50,
    255, 84, 102,
    255, 242, 244,
    255, 106, 26
};

static const AkiraPalette kPalStreet = {
    AKIRA_MODE_STREET, "STREET", "街道",
    232, 168, 73,
    255, 210, 133,
    255, 248, 235,
    230, 30, 50
};

static const AkiraPalette kPalEco = {
    AKIRA_MODE_ECO, "ECO", "经济",
    46, 230, 184,
    139, 247, 218,
    238, 255, 249,
    232, 168, 73
};

/* ---------------- Math, Hash, Color & Clipping Helpers ---------------- */

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float roundf_a(float v) { return (v >= 0.0f) ? floorf(v + 0.5f) : ceilf(v - 0.5f); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static uint8_t clamp_u8(float v) {
    if (v <= 0.0f) return 0u;
    if (v >= 255.0f) return 255u;
    return (uint8_t)(v + 0.5f);
}

static uint32_t rgb_a(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return md_argb(a, r, g, b);
}

static float dampf(float cur, float target, float lambda, float dt) {
    if (fabsf(target - cur) < 1e-3f) return target;
    float k = 1.0f - expf(-lambda * clampf(dt, 0.0f, 0.25f));
    float next = cur + (target - cur) * k;
    return fabsf(target - next) < 1e-3f ? target : next;
}

static void step_spring(float *pos, float *vel, float target, float omega, float dt, float eps_pos, float eps_vel) {
    float diff = *pos - target;
    if (fabsf(diff) < eps_pos && fabsf(*vel) < eps_vel) {
        *pos = target;
        *vel = 0.0f;
        return;
    }
    float e = expf(-omega * dt);
    float b = *vel + omega * diff;
    float npos = target + (diff + b * dt) * e;
    float nvel = (*vel - omega * b * dt) * e;
    if (fabsf(npos - target) < eps_pos && fabsf(nvel) < eps_vel) {
        *pos = target;
        *vel = 0.0f;
    } else {
        *pos = npos;
        *vel = nvel;
    }
}

static int apply_speed_hysteresis(int curr_int, float smooth_val, float raw_val) {
    if (raw_val < 0.35f && smooth_val < 0.45f) return 0;
    float delta = fabsf(raw_val - smooth_val);
    float fast_ratio = clampf(delta / 0.75f, 0.0f, 1.0f);
    float deadband = 0.22f * (1.0f - fast_ratio);
    if (smooth_val > (float)curr_int + 0.5f + deadband ||
        smooth_val < (float)curr_int - 0.5f - deadband) {
        int v = (int)roundf_a(smooth_val);
        return v < 0 ? 0 : v;
    }
    return curr_int < 0 ? 0 : curr_int;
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

static void push_dirty(MiniDashRect *out, int *count, int max_dirty, MiniDashRect r) {
    if (out && count && *count < max_dirty && r.w > 0 && r.h > 0) {
        out[*count] = r;
        (*count)++;
    }
}

static void maybe_restore(const Akira88State *st, MiniDashHostCtx *ctx,
                          const MiniDashHostApi *api, MiniDashRect r) {
    if (!st->skip_restore && api->restore_static_rect && r.w > 0 && r.h > 0) {
        api->restore_static_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

/* ---------------- Extended ABI v2.1 Safe Wrappers ---------------- */

static int has_ext_api(const MiniDashHostApi *api) {
    return api != NULL && api->struct_size >= (uint32_t)sizeof(MiniDashHostApi);
}

static void safe_set_clip_rect(MiniDashHostCtx *ctx, const MiniDashHostApi *api, MiniDashRect r) {
    if (has_ext_api(api) && api->set_clip_rect != NULL) {
        api->set_clip_rect(ctx, r.x, r.y, r.w, r.h);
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

static void resolve_sprites(Akira88State *st, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (st->sprites_resolved) return;
    st->spr_titanium = -1;
    if (api && api->find_sprite != NULL) {
        st->spr_titanium = api->find_sprite(ctx, "assets/titanium_sheen.png");
        if (st->spr_titanium < 0) {
            st->spr_titanium = api->find_sprite(ctx, "titanium_sheen.png");
        }
    }
    st->sprites_resolved = 1;
}

/* ---------------- Callsign Option Parsing & Mode Resolution ---------------- */

static int ascii_toupper(int c) {
    return (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c;
}

static int str_contains_ci(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; ++p) {
        size_t k = 0;
        while (k < nlen && p[k] && ascii_toupper((unsigned char)p[k]) == ascii_toupper((unsigned char)needle[k])) {
            ++k;
        }
        if (k == nlen) return 1;
    }
    return 0;
}

static void parse_akira_options(const MiniDashTelemetry *t, AkiraOptions *opt) {
    memset(opt, 0, sizeof(*opt));
    const char *cs = (t && t->callsign[0]) ? t->callsign : "ZEEHO AE5";

    if (str_contains_ci(cs, "[ECO]"))         opt->forced_mode = AKIRA_MODE_ECO;
    else if (str_contains_ci(cs, "[STREET]")) opt->forced_mode = AKIRA_MODE_STREET;
    else if (str_contains_ci(cs, "[SPORT]"))  opt->forced_mode = AKIRA_MODE_SPORT;

    if (str_contains_ci(cs, "[RED]"))         opt->forced_pal = AKIRA_PAL_RED;
    else if (str_contains_ci(cs, "[AMBER]"))  opt->forced_pal = AKIRA_PAL_AMBER;
    else if (str_contains_ci(cs, "[JADE]"))   opt->forced_pal = AKIRA_PAL_JADE;

    if (str_contains_ci(cs, "[NOZERO]"))      opt->hide_leading_zeros = 1;
    if (str_contains_ci(cs, "[NOSCOPE]"))     opt->hide_scope = 1;

    /* Copy callsign while stripping any [...] option tags */
    size_t out_i = 0;
    int in_br = 0;
    for (const char *p = cs; *p && out_i + 1 < sizeof(opt->veh_name); ++p) {
        if (*p == '[') { in_br = 1; continue; }
        if (*p == ']') { in_br = 0; continue; }
        if (in_br) continue;
        if (*p == ' ' && (out_i == 0 || opt->veh_name[out_i - 1] == ' ')) continue;
        opt->veh_name[out_i++] = *p;
    }
    while (out_i > 0 && opt->veh_name[out_i - 1] == ' ') --out_i;
    opt->veh_name[out_i] = '\0';
    if (opt->veh_name[0] == '\0') {
        snprintf(opt->veh_name, sizeof(opt->veh_name), "ZEEHO AE5");
    }
}

static const AkiraPalette *resolve_mode_spec(const AkiraOptions *opt, uint8_t driving_mode) {
    if (opt->forced_mode == AKIRA_MODE_ECO)    return &kPalEco;
    if (opt->forced_mode == AKIRA_MODE_STREET) return &kPalStreet;
    if (opt->forced_mode == AKIRA_MODE_SPORT)  return &kPalSport;
    if (driving_mode == 0u) return &kPalEco;
    if (driving_mode == 2u) return &kPalStreet;
    return &kPalSport; /* 1=SPORT, unknown -> SPORT */
}

static const AkiraPalette *resolve_visual_palette(const AkiraOptions *opt, const AkiraPalette *mode_spec) {
    if (opt->forced_pal == AKIRA_PAL_RED)   return &kPalSport;
    if (opt->forced_pal == AKIRA_PAL_AMBER) return &kPalStreet;
    if (opt->forced_pal == AKIRA_PAL_JADE)  return &kPalEco;
    return mode_spec;
}

/* ---------------- Geometry & Strictly Disjoint Layout Computation ---------------- */

static void compute_layout(const MiniDashTelemetry *t, AkiraLayout *L) {
    memset(L, 0, sizeof(*L));
    L->W  = (float)(t->screen_w ? t->screen_w : 1024u);
    L->H  = (float)(t->screen_h ? t->screen_h : 600u);
    L->sx = L->W / 1024.0f;
    L->sy = L->H / 600.0f;
    L->u  = minf(L->sx, L->sy);

    float u = L->u;
    int iw = (int)L->W;
    int ih = (int)L->H;

    L->lip_w       = roundf_a(clampf(L->W * 0.012f, 7.0f * u, 15.0f * u));
    L->lip_pad     = roundf_a(clampf(L->W * 0.013f, 8.0f * u, 18.0f * u));
    L->side_gutter = L->lip_w + L->lip_pad;
    L->inner_x     = L->side_gutter;
    L->inner_w     = maxf(240.0f, L->W - L->side_gutter * 2.0f);
    L->inner_r     = L->inner_x + L->inner_w;

    L->top_h   = roundf_a(clampf(L->H * 0.084f, 32.0f * u, 52.0f * u));
    L->bot_h   = roundf_a(clampf(L->H * 0.072f, 28.0f * u, 44.0f * u));
    L->top_y   = roundf_a(2.0f * u);
    L->top_bot = L->top_y + L->top_h;
    L->bot_y   = L->H - L->bot_h - roundf_a(2.0f * u);
    L->bot_bot = L->bot_y + L->bot_h;

    L->body_x   = L->inner_x;
    L->body_y   = L->top_bot + roundf_a(5.0f * u);
    L->body_bot = L->bot_y - roundf_a(5.0f * u);
    L->body_w   = L->inner_w;
    L->body_h   = maxf(150.0f, L->body_bot - L->body_y);

    L->dial_cy = L->body_y + L->body_h * 0.50f;
    float max_r_w = L->body_w * 0.236f;
    float max_r_h = L->body_h * 0.468f;
    L->dial_r = roundf_a(minf(max_r_w, max_r_h));
    float lead_pad = roundf_a(clampf((L->body_w - L->dial_r * 4.0f) * 0.14f, 6.0f * u, 30.0f * u));
    L->dial_cx = L->body_x + L->dial_r + lead_pad;

    float wing_gap = roundf_a(clampf(L->body_w * 0.020f, 14.0f * u, 32.0f * u));
    L->wing_x = L->dial_cx + L->dial_r + wing_gap;
    L->wing_w = maxf(180.0f, L->inner_r - L->wing_x);

    L->horizon_y = roundf_a(L->dial_cy + L->dial_r * 0.02f);
    L->portal_x0 = L->dial_cx + roundf_a(L->dial_r * 0.675f);
    L->trail_y0  = L->horizon_y - roundf_a(30.0f * u);
    L->trail_y1  = L->horizon_y + roundf_a(30.0f * u);

    L->upper_top     = L->body_y + roundf_a(4.0f * u);
    L->upper_bot     = L->trail_y0 - roundf_a(4.0f * u);
    L->upper_h       = maxf(72.0f, L->upper_bot - L->upper_top);
    L->upper_split_x = L->wing_x + roundf_a(L->wing_w * 0.58f);
    L->left_col_w    = maxf(100.0f, L->upper_split_x - L->wing_x - roundf_a(14.0f * u));
    L->right_col_x   = L->upper_split_x + roundf_a(14.0f * u);
    L->right_col_w   = maxf(80.0f, L->inner_r - L->right_col_x);

    L->lower_top   = L->trail_y1 + roundf_a(4.0f * u);
    L->lower_bot   = L->body_bot - roundf_a(4.0f * u);
    L->lower_h     = maxf(76.0f, L->lower_bot - L->lower_top);
    L->low_split_x = L->wing_x + roundf_a(L->wing_w * 0.54f);
    L->pwr_w       = maxf(110.0f, L->low_split_x - L->wing_x - roundf_a(12.0f * u));
    L->tpms_x      = L->low_split_x + roundf_a(12.0f * u);
    L->tpms_w      = maxf(96.0f, L->inner_r - L->tpms_x);

    /* Integer partition coordinates guaranteeing 0-pixel overlap across all 12 zones */
    int ix_in   = (int)L->inner_x;
    int ix_ir   = (int)L->inner_r;
    int iy_topb = (int)L->top_bot;
    int iy_by0  = (int)L->body_y;
    int iy_by1  = (int)L->body_bot;
    int iy_boty = (int)L->bot_y;
    int ix_port = (int)L->portal_x0;
    int ix_wing = (int)L->wing_x;
    int ix_dr   = ix_wing - 4;
    int iy_ty0  = (int)L->trail_y0;
    int iy_ty1  = (int)L->trail_y1;
    int ix_usp  = (int)L->upper_split_x;
    int ix_lsp  = (int)L->low_split_x;

    L->z_top      = make_rect_i(0,       0,       iw,        iy_topb, iw, ih);
    L->z_lip_l    = make_rect_i(0,       iy_by0,  ix_in,     iy_by1,  iw, ih);
    L->z_lip_r    = make_rect_i(ix_ir,   iy_by0,  iw,        iy_by1,  iw, ih);
    L->z_dial_top = make_rect_i(ix_in,   iy_by0,  ix_dr,     iy_ty0,  iw, ih);
    L->z_dial_mid = make_rect_i(ix_in,   iy_ty0,  ix_port,   iy_ty1,  iw, ih);
    L->z_dial_bot = make_rect_i(ix_in,   iy_ty1,  ix_dr,     iy_by1,  iw, ih);
    L->z_dial_clip= make_rect_i(ix_in,   iy_by0,  ix_dr,     iy_by1,  iw, ih);
    L->z_trail    = make_rect_i(ix_port, iy_ty0,  ix_ir,     iy_ty1,  iw, ih);
    L->z_energy   = make_rect_i(ix_wing, iy_by0,  ix_usp-2,  iy_ty0,  iw, ih);
    L->z_trip     = make_rect_i(ix_usp+2,iy_by0,  ix_ir,     iy_ty0,  iw, ih);
    L->z_power    = make_rect_i(ix_wing, iy_ty1,  ix_lsp-2,  iy_by1,  iw, ih);
    L->z_tpms     = make_rect_i(ix_lsp+2,iy_ty1,  ix_ir,     iy_by1,  iw, ih);
    L->z_bot      = make_rect_i(0,       iy_boty+1, iw,      ih,      iw, ih);
}

/* ---------------- Vector Primitives & Akira Glyph Renderer ---------------- */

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

static const AkiraGlyphMeta *find_akira_glyph(char ch) {
    for (size_t i = 0; i < sizeof(kAkiraGlyphs) / sizeof(kAkiraGlyphs[0]); ++i) {
        if (kAkiraGlyphs[i].ch == ch) return &kAkiraGlyphs[i];
    }
    return &kAkiraGlyphs[15]; /* '-' */
}

static void draw_akira_glyph(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             char ch, float cx, float cy, float w, float h,
                             uint32_t fill_col, uint32_t stroke_col, float stroke_lw) {
    const AkiraGlyphMeta *gm = find_akira_glyph(ch);
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    float sx = w * 0.01f;
    float sy = h * 0.01f;
    uint8_t fa = (uint8_t)((fill_col >> 24) & 0xFFu);

    /* 1. Exact ear-clipped triangles */
    if (fa > 0u) {
        for (uint8_t i = 0; i < gm->tri_cnt; ++i) {
            const AkiraTriU8 *tr = &kAkiraTris[gm->tri_off + i];
            api->fill_triangle(ctx,
                               x0 + (float)tr->x0 * sx, y0 + (float)tr->y0 * sy,
                               x0 + (float)tr->x1 * sx, y0 + (float)tr->y1 * sy,
                               x0 + (float)tr->x2 * sx, y0 + (float)tr->y2 * sy,
                               fill_col);
        }
    }

    /* 2. Internal seam weld (only for opaque fills so translucent ghost zeros stay silky clean) */
    if (fa >= 240u && h >= 14.0f) {
        float seam_lw = minf(2.1f, maxf(1.05f, h * 0.018f));
        float inset   = seam_lw * 0.65f;
        for (uint8_t i = 0; i < gm->seam_cnt; ++i) {
            const AkiraSegU8 *sg = &kAkiraSeams[gm->seam_off + i];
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

    /* 3. Crisp ring outline (used on smoked-glass ghost leading zeros) */
    if (((stroke_col >> 24) & 0xFFu) > 0u && stroke_lw > 0.1f) {
        for (uint8_t r = 0; r < gm->ring_cnt; ++r) {
            const AkiraRingSpan *rs = &kAkiraRings[gm->ring_off + r];
            for (uint8_t k = 0; k < rs->pt_cnt; ++k) {
                const AkiraPtU8 *p0 = &kAkiraRingPts[rs->pt_off + k];
                const AkiraPtU8 *p1 = &kAkiraRingPts[rs->pt_off + ((k + 1u) % rs->pt_cnt)];
                api->draw_line(ctx,
                               x0 + (float)p0->x * sx, y0 + (float)p0->y * sy,
                               x0 + (float)p1->x * sx, y0 + (float)p1->y * sy,
                               stroke_lw, stroke_col);
            }
        }
    }
}

static void draw_akira_speed3(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float cx, float cy, float h,
                              int speed_val, int show_leading_zeros,
                              int is_park, int is_fault, float u) {
    float char_w  = roundf_a(h * 0.62f);
    float gap     = roundf_a(h * 0.095f);
    float total_w = char_w * 3.0f + gap * 2.0f;
    float start_x = cx - total_w * 0.5f + char_w * 0.5f;

    char chs[3];
    int  ghosts[3];
    if (speed_val < 0) {
        chs[0] = '-'; chs[1] = '-'; chs[2] = '-';
        ghosts[0] = 1; ghosts[1] = 0; ghosts[2] = 0;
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

    int vis_cnt = 0;
    for (int i = 0; i < 3; ++i) {
        if (!ghosts[i] || show_leading_zeros) ++vis_cnt;
    }
    float active_total_w = (float)vis_cnt * char_w + (float)(vis_cnt > 1 ? vis_cnt - 1 : 0) * gap;
    float cursor = show_leading_zeros ? start_x : (cx - active_total_w * 0.5f + char_w * 0.5f);

    uint32_t lit_col      = is_fault ? md_argb(255, 255, 46, 59)
                                     : (is_park ? md_argb(255, 122, 132, 148)
                                                : md_argb(255, 248, 250, 254));
    uint32_t shadow_col   = md_argb(150, 0, 0, 0);
    uint32_t ghost_fill   = md_argb(92, 18, 22, 30);
    uint32_t ghost_stroke = md_argb(66, 148, 168, 196);
    float    ghost_lw     = maxf(0.95f, 1.05f * u);

    for (int i = 0; i < 3; ++i) {
        if (ghosts[i] && !show_leading_zeros) continue;
        if (ghosts[i]) {
            draw_akira_glyph(ctx, api, chs[i], cursor, cy, char_w, h, ghost_fill, ghost_stroke, ghost_lw);
        } else {
            /* Subtle Space-Vision floating drop shadow */
            draw_akira_glyph(ctx, api, chs[i], cursor, cy + 3.0f * u, char_w, h, shadow_col, 0u, 0.0f);
            draw_akira_glyph(ctx, api, chs[i], cursor, cy, char_w, h, lit_col, 0u, 0.0f);
        }
        cursor += char_w + gap;
    }
}

/* ---------------- Formatting & Telemetry Helpers ---------------- */

static const char *compass_dir_zh(int deg) {
    static const char *const DIRS[8] = {
        "北", "东北", "东", "东南", "南", "西南", "西", "西北"
    };
    int norm = ((deg % 360) + 360) % 360;
    int idx = ((norm + 22) / 45) % 8;
    return DIRS[idx];
}

static void format_duration_zh(char *buf, size_t cap, int32_t sec) {
    if (sec < 0) {
        snprintf(buf, cap, "--");
        return;
    }
    int mins = sec / 60;
    int hrs  = mins / 60;
    int rem  = mins % 60;
    if (hrs > 0) {
        snprintf(buf, cap, "%d时%d分", hrs, rem);
    } else {
        snprintf(buf, cap, "%d分", rem);
    }
}

static void format_power_parts(float power_w, int has_power, int use_kw,
                               char *num_buf, size_t num_cap,
                               char *unit_buf, size_t unit_cap) {
    if (!has_power) {
        snprintf(num_buf, num_cap, "--");
        snprintf(unit_buf, unit_cap, "W");
        return;
    }
    if (use_kw) {
        float kw = power_w / 1000.0f;
        if (fabsf(power_w) >= 10000.0f) {
            snprintf(num_buf, num_cap, "%.1f", kw);
        } else {
            snprintf(num_buf, num_cap, "%.2f", kw);
        }
        snprintf(unit_buf, unit_cap, "kW");
    } else {
        snprintf(num_buf, num_cap, "%d", (int)roundf_a(power_w));
        snprintf(unit_buf, unit_cap, "W");
    }
}

static uint32_t compute_hist_hash(const Akira88State *st) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < AKIRA_HIST_LEN; ++i) {
        int idx = (st->hist_head + i) % AKIRA_HIST_LEN;
        int q = (int)roundf_a(st->power_hist[idx] * 0.1f); /* 10 W quantization */
        h = fnv1a_step(h, (uint32_t)(q + 32768));
    }
    return h;
}

static void init_power_history(Akira88State *st, float seed_power) {
    st->hist_head = 0;
    st->hist_timer = 0.0f;
    for (int i = 0; i < AKIRA_HIST_LEN; ++i) {
        float t = (float)i / (float)(AKIRA_HIST_LEN - 1);
        float wave = sinf(t * (float)M_PI * 3.0f) * 0.14f + cosf(t * (float)M_PI * 1.4f) * 0.08f;
        float val = (fabsf(seed_power) < 1.0f) ? 0.0f
                  : seed_power * (0.68f + 0.32f * t + wave * (1.0f - t * 0.65f));
        st->power_hist[i] = val;
    }
    st->hist_hash = compute_hist_hash(st);
}

static void push_power_history(Akira88State *st, float sample_w) {
    st->power_hist[st->hist_head] = sample_w;
    st->hist_head = (st->hist_head + 1) % AKIRA_HIST_LEN;
    st->hist_hash = compute_hist_hash(st);
}

/* ---------------- Architectural Sub-Renderers ---------------- */

static void draw_akira_capsule_emblem(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      float cx, float cy, float w, float h, float u) {
    float x = cx - w * 0.5f;
    float y = cy - h * 0.5f;
    float r = h * 0.5f;

    /* Left crimson lacquer half (rounded left cap) */
    api->fill_round_rect(ctx, x, y, w * 0.58f, h, r, md_argb(255, 230, 30, 50));
    /* Right Neo-Tokyo platinum silver-white half (rounded right cap) */
    api->fill_round_rect(ctx, cx - w * 0.08f, y, w * 0.58f, h, r, md_argb(255, 238, 243, 249));
    /* Clean central cobalt-dark enamel split seam */
    float seam_w = maxf(2.0f, 2.4f * u);
    api->fill_round_rect(ctx, cx - seam_w * 0.5f, y + 0.4f, seam_w, h - 0.8f, 0.0f, md_argb(255, 30, 76, 154));
    /* Lower cylindrical depth shading */
    safe_fill_grad_v(ctx, api, x + 1.0f, y + h * 0.55f, w - 2.0f, h * 0.45f, r * 0.5f,
                     md_argb(0, 0, 0, 0), md_argb(72, 0, 0, 0));
    /* Top porcelain specular highlight */
    api->draw_line(ctx, x + r * 0.72f, y + maxf(1.3f, h * 0.24f),
                   x + w - r * 0.72f, y + maxf(1.3f, h * 0.24f),
                   maxf(1.0f, 1.15f * u), md_argb(185, 255, 255, 255));
    /* Outer metallic bezel rim */
    api->stroke_round_rect(ctx, x, y, w, h, r, maxf(0.85f, 0.95f * u), md_argb(100, 255, 255, 255));
}

static void draw_turn_arrow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            float cx, float cy, int dir, int blink_on, float u) {
    uint32_t col = blink_on ? md_argb(255, 28, 224, 160) : md_argb(56, 28, 224, 160);
    float d = (dir < 0) ? -1.0f : 1.0f;
    if (blink_on) {
        api->draw_radial_glow(ctx, cx, cy, 13.0f * u, md_argb(65, 28, 224, 160));
    }
    api->fill_triangle(ctx,
                       cx + d * 9.5f * u, cy,
                       cx - d * 1.0f * u, cy - 6.2f * u,
                       cx - d * 1.0f * u, cy + 6.2f * u,
                       col);
    float sx = (dir < 0) ? (cx - 1.5f * u) : (cx - 8.5f * u);
    api->fill_round_rect(ctx, sx, cy - 2.4f * u, 10.0f * u, 4.8f * u, 1.2f * u, col);
}

static void draw_vertical_bat_icon(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                   float cx, float cy, float u, float ratio, int valid, uint32_t col) {
    float bw = 9.0f * u;
    float bh = 12.2f * u;
    float x0 = cx - bw * 0.5f;
    float y0 = cy - bh * 0.5f + 0.8f * u;
    /* Top battery terminal nub */
    api->fill_round_rect(ctx, cx - 2.0f * u, y0 - 2.0f * u, 4.0f * u, 1.8f * u, 0.6f * u, col);
    /* Outer shell */
    api->stroke_round_rect(ctx, x0, y0, bw, bh, 1.6f * u, 1.2f * u, col);
    if (valid && ratio > 0.01f) {
        float cl = clampf(ratio, 0.0f, 1.0f);
        float max_fh = bh - 3.6f * u;
        float fh = maxf(1.8f * u, max_fh * cl);
        api->fill_round_rect(ctx, x0 + 1.8f * u, y0 + bh - 1.8f * u - fh,
                             bw - 3.6f * u, fh, 0.7f * u, col);
    }
}

static void draw_kaneda_lip(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            const AkiraLayout *L, int is_right,
                            int mode_id, float boost_mix, int is_fault, uint8_t fault_a) {
    float u      = L->u;
    float lip_w  = L->lip_w;
    float top_y  = L->body_y + roundf_a(L->body_h * 0.04f);
    float h      = maxf(80.0f, roundf_a(L->body_h * 0.92f));
    float cham_y = roundf_a(clampf(lip_w * 2.1f, 14.0f * u, 30.0f * u));

    float sat_alpha = is_fault ? (0.72f + 0.28f * ((float)fault_a / 255.0f))
                               : ((mode_id == AKIRA_MODE_ECO) ? 0.66f
                               : ((mode_id == AKIRA_MODE_STREET) ? 0.82f : 0.98f));
    uint8_t a_main = clamp_u8(255.0f * sat_alpha);

    float x0 = is_right ? (L->W - lip_w) : 0.0f;
    float x1 = is_right ? L->W : lip_w;
    float inner_x = is_right ? x0 : x1;
    float outer_x = is_right ? x1 : x0;
    float bevel_x = is_right ? (x0 + lip_w * 0.34f) : (x1 - lip_w * 0.34f);

    /* Tapered aerodynamic fairing silhouette (2 end triangles + central body) */
    uint32_t c_deep  = md_argb(a_main, 64, 6, 12);
    uint32_t c_mid   = md_argb(a_main, 198, 22, 38);
    uint32_t c_crown = md_argb(a_main, 255, 76, 90);
    uint32_t c_edge  = md_argb(a_main, 118, 12, 22);

    /* Top chamfer triangle */
    api->fill_triangle(ctx, outer_x, top_y, inner_x, top_y + cham_y, outer_x, top_y + cham_y, c_mid);
    /* Bottom chamfer triangle */
    api->fill_triangle(ctx, outer_x, top_y + h - cham_y, inner_x, top_y + h - cham_y, outer_x, top_y + h, c_deep);

    /* Central lacquer column with horizontal metallic clearcoat bands */
    float mid_y = top_y + cham_y;
    float mid_h = maxf(4.0f, h - cham_y * 2.0f);
    if (!is_right) {
        api->fill_grad_h(ctx, x0, mid_y, lip_w * 0.68f, mid_h, 0.0f, c_deep, c_crown);
        api->fill_grad_h(ctx, x0 + lip_w * 0.68f, mid_y, lip_w * 0.32f, mid_h, 0.0f, c_crown, c_edge);
    } else {
        api->fill_grad_h(ctx, x0, mid_y, lip_w * 0.32f, mid_h, 0.0f, c_edge, c_crown);
        api->fill_grad_h(ctx, x0 + lip_w * 0.32f, mid_y, lip_w * 0.68f, mid_h, 0.0f, c_crown, c_deep);
    }

    /* Vertical clearcoat gloss gradient */
    safe_fill_grad_v(ctx, api, x0, mid_y, lip_w, mid_h, 0.0f,
                     md_argb(clamp_u8(62.0f * sat_alpha), 255, 225, 228),
                     md_argb(clamp_u8(92.0f * sat_alpha), 0, 0, 0));

    /* Sharp 1px clearcoat specular ridge along inner chamfer */
    api->draw_line(ctx, bevel_x, top_y + cham_y * 0.62f, bevel_x, top_y + h - cham_y * 0.62f,
                   maxf(1.0f, 1.15f * u), md_argb(clamp_u8(145.0f * sat_alpha), 255, 226, 230));
    /* Crisp outer angled chamfer edges */
    api->draw_line(ctx, outer_x, top_y, inner_x, top_y + cham_y, 1.0f * u, md_argb(clamp_u8(150.0f * sat_alpha), 255, 140, 150));
    api->draw_line(ctx, inner_x, top_y + h - cham_y, outer_x, top_y + h, 1.0f * u, md_argb(clamp_u8(120.0f * sat_alpha), 200, 60, 72));

    /* Dynamic ruby-crimson reflection bleeding inward within side gutter on boost */
    if (boost_mix > 0.08f) {
        float ruby_fac = (mode_id == AKIRA_MODE_SPORT) ? 0.34f : 0.18f;
        float wash_w = L->lip_pad;
        float wx = is_right ? (inner_x - wash_w) : inner_x;
        uint32_t w_in  = md_argb(clamp_u8(255.0f * ruby_fac * boost_mix), 230, 30, 50);
        uint32_t w_out = md_argb(0, 230, 30, 50);
        api->fill_grad_h(ctx, wx, top_y + cham_y * 0.5f, wash_w, h - cham_y, 0.0f,
                         is_right ? w_out : w_in, is_right ? w_in : w_out);
        api->draw_line(ctx, inner_x, top_y + cham_y, inner_x, top_y + h - cham_y,
                       maxf(1.2f, 1.5f * u), md_argb(clamp_u8(140.0f * boost_mix), 255, 110, 126));
    }

    /* Recessed titanium CNC countersunk micro-screws (top & bottom) */
    if (lip_w >= 8.0f) {
        float sx = x0 + lip_w * 0.5f;
        float sr = maxf(1.6f, lip_w * 0.19f);
        float sy_arr[2];
        sy_arr[0] = top_y + cham_y + 12.0f * u;
        sy_arr[1] = top_y + h - cham_y - 12.0f * u;
        for (int i = 0; i < 2; ++i) {
            float sy_pos = sy_arr[i];
            api->fill_circle(ctx, sx, sy_pos, sr + 0.8f, md_argb(220, 6, 7, 10));
            api->stroke_circle(ctx, sx, sy_pos, sr, 0.85f, md_argb(120, 218, 226, 238));
            api->draw_line(ctx, sx - sr * 0.55f, sy_pos - sr * 0.55f,
                           sx + sr * 0.55f, sy_pos + sr * 0.55f,
                           0.85f, md_argb(230, 20, 24, 30));
        }
    }
}

static void draw_micro_compass_arrow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     float cx, float cy, float r, float deg, uint32_t col) {
    float rad = DEG2RAD(deg);
    float cs  = cosf(rad);
    float sn  = sinf(rad);

    /* Rotate local arrow points around (cx, cy) */
    float lx[4] = { 0.0f,  r * 0.62f, 0.0f, -r * 0.62f };
    float ly[4] = { -r,    r * 0.78f, r * 0.34f, r * 0.78f };
    float wx[4], wy[4];
    for (int i = 0; i < 4; ++i) {
        wx[i] = cx + lx[i] * cs - ly[i] * sn;
        wy[i] = cy + lx[i] * sn + ly[i] * cs;
    }
    api->fill_triangle(ctx, wx[0], wy[0], wx[1], wy[1], wx[2], wy[2], col);
    api->fill_triangle(ctx, wx[0], wy[0], wx[2], wy[2], wx[3], wy[3], col);
}

/* ---------------- Zone 3: Eccentric 240-Deg Open Chronograph Bezel ---------------- */

static void draw_zone_dial(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           const Akira88State *st, const AkiraLayout *L,
                           const AkiraOptions *opt, const AkiraPalette *mode_spec,
                           const AkiraPalette *vis_pal, const MiniDashTelemetry *t,
                           float scale_max, int has_speed, int ble_on, int is_park,
                           int is_cruise, int is_fault, uint8_t fault_a,
                           uint8_t pr, uint8_t pg, uint8_t pb,
                           uint8_t br, uint8_t bg, uint8_t bb) {
    float u  = L->u;
    float cx = L->dial_cx;
    float cy = L->dial_cy;
    float r  = L->dial_r;

    const float start_deg = 105.0f;
    const float end_deg   = 345.0f;
    const float sweep_deg = 240.0f;

    float spd_frac    = has_speed ? clampf(st->smooth_speed / scale_max, 0.0f, 1.0f) : 0.0f;
    float active_deg  = start_deg + sweep_deg * spd_frac;
    float red_frac    = 0.85f; /* default 85% redline */
    float red_start   = start_deg + sweep_deg * red_frac;

    uint8_t ar = is_fault ? 255u : pr;
    uint8_t ag = is_fault ? 46u  : pg;
    uint8_t ab = is_fault ? 59u  : pb;
    uint8_t b_r = is_fault ? 255u : br;
    uint8_t b_g = is_fault ? 130u : bg;
    uint8_t b_b = is_fault ? 138u : bb;

    /* Subtle dynamic inner cavity glow (radius strictly kept left of portal_x0 = 418!) */
    float glow_r = minf(r * 0.66f, (L->portal_x0 - (cx - r * 0.08f)) - 4.0f);
    if (glow_r > 20.0f) {
        uint8_t ga = is_park ? 10u : clamp_u8((0.10f + 0.08f * st->boost_mix) * 255.0f);
        api->draw_radial_glow(ctx, cx - r * 0.08f, cy - r * 0.06f, glow_r, rgb_a(ar, ag, ab, ga));
    }

    /* Signature Akira crimson lacquer accent hairline nested on outer bezel rim */
    float bezel_lw = maxf(5.0f, r * 0.055f);
    uint32_t lacquer_rim = (mode_spec->id == AKIRA_MODE_SPORT)
        ? md_argb(215, 230, 30, 50)
        : md_argb(95, 196, 28, 44);
    api->draw_arc(ctx, cx, cy, r + 1.2f * u, maxf(1.2f, 1.6f * u),
                  start_deg + 6.0f, sweep_deg - 10.0f, lacquer_rim, 0u);

    /* Precision end-cap bevel tick at 345° (upper portal lip) */
    {
        float rad = DEG2RAD(end_deg);
        float cs = cosf(rad), sn = sinf(rad);
        api->draw_line(ctx,
                       cx + cs * (r - bezel_lw * 1.1f), cy + sn * (r - bezel_lw * 1.1f),
                       cx + cs * (r + 1.5f * u),        cy + sn * (r + 1.5f * u),
                       maxf(1.6f, 2.0f * u), rgb_a(ar, ag, ab, 218u));
    }

    /* Recessed Ceramic Glaze Redline Track & Dual-Zone Luminous Active Sweep */
    float track_r = r * 0.868f;
    float track_w = maxf(6.0f, r * 0.080f);

    uint8_t red_glaze_a = (mode_spec->id == AKIRA_MODE_ECO) ? 36u : 72u;
    uint8_t red_rim_a   = (mode_spec->id == AKIRA_MODE_ECO) ? 140u : 235u;
    api->draw_arc(ctx, cx, cy, track_r, track_w, red_start, end_deg - red_start,
                  rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, red_glaze_a), 0u);
    api->draw_arc(ctx, cx, cy, track_r + track_w * 0.44f, maxf(1.8f, 2.4f * u),
                  red_start, end_deg - red_start,
                  rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, red_rim_a), 0u);

    if (spd_frac > 0.008f && !is_park) {
        float main_end = minf(active_deg, red_start);
        if (main_end > start_deg + 0.5f) {
            float m_sw = main_end - start_deg;
            api->draw_arc(ctx, cx, cy, track_r, track_w * 1.24f, start_deg, m_sw, rgb_a(ar, ag, ab, 66u), 0u);
            api->draw_arc(ctx, cx, cy, track_r, track_w * 0.58f, start_deg, m_sw, rgb_a(ar, ag, ab, 214u), 0u);
            float hot_start = maxf(start_deg, main_end - 30.0f);
            api->draw_arc(ctx, cx, cy, track_r, track_w * 0.34f, hot_start, main_end - hot_start,
                          rgb_a(b_r, b_g, b_b, 245u), 0u);
        }
        if (active_deg > red_start + 0.4f) {
            float o_sw = active_deg - red_start;
            uint8_t or_ = (mode_spec->id == AKIRA_MODE_SPORT) ? 255u : vis_pal->rr;
            uint8_t og_ = (mode_spec->id == AKIRA_MODE_SPORT) ? 62u  : vis_pal->rg;
            uint8_t ob_ = (mode_spec->id == AKIRA_MODE_SPORT) ? 38u  : vis_pal->rb;
            api->draw_arc(ctx, cx, cy, track_r, track_w * 1.32f, red_start, o_sw, rgb_a(or_, og_, ob_, 96u), 0u);
            api->draw_arc(ctx, cx, cy, track_r, track_w * 0.64f, red_start, o_sw, rgb_a(or_, og_, ob_, 240u), 0u);
            api->draw_arc(ctx, cx, cy, track_r, track_w * 0.26f, red_start, o_sw, md_argb(235, 255, 224, 212), 0u);
        }
    }

    /* 51-Tick Grand Seiko Diamond-Cut Micro-Scale (10 majors * 5 subdivisions) */
    const int major_count = 10;
    const int sub_div     = 5;
    const int total_ticks = major_count * sub_div;
    float outer_tick_r = r * 0.916f;
    float major_in_r   = r * 0.802f;
    float mid_in_r     = r * 0.838f;
    float micro_in_r   = r * 0.865f;
    float label_r      = r * 0.684f;
    float label_fs     = 16.0f * u; /* snaps cleanly to FontUiMed17 */

    for (int i = 0; i <= total_ticks; ++i) {
        float frac  = (float)i / (float)total_ticks;
        float deg   = start_deg + sweep_deg * frac;
        float rad   = DEG2RAD(deg);
        float cos_a = cosf(rad);
        float sin_a = sinf(rad);

        int is_major      = (i % sub_div == 0);
        int major_idx     = i / sub_div;
        int is_hero_major = is_major && ((major_idx % 2) == 0);
        int is_red        = (frac >= red_frac - 0.002f);
        int is_lit        = (!is_park) && (frac <= spd_frac + 0.006f);

        if (is_hero_major) {
            float tip_r  = major_in_r - r * 0.012f;
            float half_w = maxf(1.4f, r * 0.011f);
            float px = -sin_a * half_w;
            float py =  cos_a * half_w;
            float x_out = cx + cos_a * outer_tick_r;
            float y_out = cy + sin_a * outer_tick_r;
            float x_in  = cx + cos_a * tip_r;
            float y_in  = cy + sin_a * tip_r;

            uint32_t baton_col = is_red
                ? (is_lit ? md_argb(255, 255, 130, 74) : rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, 224u))
                : (is_lit ? md_argb(255, 255, 255, 255) : md_argb(255, 196, 207, 222));

            Pt2f quad[4] = {
                { x_out + px,        y_out + py },
                { x_out - px,        y_out - py },
                { x_in  - px * 0.45f, y_in  - py * 0.45f },
                { x_in  + px * 0.45f, y_in  + py * 0.45f }
            };
            fill_convex_poly(ctx, api, quad, 4, baton_col);
            api->draw_line(ctx, x_out + px * 0.45f, y_out + py * 0.45f,
                           x_in + px * 0.20f, y_in + py * 0.20f,
                           0.85f, md_argb(184, 255, 255, 255));

            char nbuf[12];
            snprintf(nbuf, sizeof(nbuf), "%d", (int)roundf_a(scale_max * frac));
            float lx = cx + cos_a * label_r;
            float ly = cy + sin_a * label_r;
            uint32_t num_col = is_red
                ? (is_lit ? md_argb(255, 255, 138, 84) : rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, 210u))
                : (is_lit ? md_argb(255, 246, 250, 255) : md_argb(178, 168, 180, 198));
            api->draw_text(ctx, lx, ly, label_fs, is_lit ? MD_FONT_HEAVY : MD_FONT_BOLD,
                           MD_ALIGN_CENTER, 1, num_col, nbuf);
        } else if (is_major) {
            uint32_t col = is_red
                ? rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, is_lit ? 245u : 178u)
                : (is_lit ? md_argb(240, 246, 250, 255) : md_argb(143, 176, 188, 206));
            api->draw_line(ctx,
                           cx + cos_a * mid_in_r,     cy + sin_a * mid_in_r,
                           cx + cos_a * outer_tick_r, cy + sin_a * outer_tick_r,
                           maxf(1.4f, r * 0.0085f), col);
        } else {
            uint32_t col = is_red
                ? rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, is_lit ? 210u : 102u)
                : (is_lit ? rgb_a(b_r, b_g, b_b, 220u) : md_argb(72, 148, 162, 182));
            api->draw_line(ctx,
                           cx + cos_a * micro_in_r,   cy + sin_a * micro_in_r,
                           cx + cos_a * outer_tick_r, cy + sin_a * outer_tick_r,
                           maxf(0.85f, 0.95f * u), col);
        }
    }

    /* Zaratsu Faceted Floating Perimeter Sword Needle (zero occlusion of center digits) */
    if (!is_park) {
        float n_rad = DEG2RAD(active_deg);
        float cos_n = cosf(n_rad);
        float sin_n = sinf(n_rad);
        float px = -sin_n;
        float py =  cos_n;

        float tip_r      = r * 0.945f;
        float shoulder_r = r * 0.835f;
        float tail_r     = r * 0.772f;
        float half_base  = maxf(2.2f, r * 0.021f);
        int   in_red     = (spd_frac >= red_frac);

        uint32_t aura_col = in_red
            ? rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, 130u)
            : rgb_a(ar, ag, ab, 130u);
        api->draw_radial_glow(ctx, cx + cos_n * (r * 0.89f), cy + sin_n * (r * 0.89f), 14.0f * u, aura_col);

        /* Bright platinum upper facet */
        api->fill_triangle(ctx,
                           cx + cos_n * tip_r, cy + sin_n * tip_r,
                           cx + cos_n * shoulder_r + px * half_base, cy + sin_n * shoulder_r + py * half_base,
                           cx + cos_n * tail_r, cy + sin_n * tail_r,
                           md_argb(255, 255, 255, 255));
        /* Brushed titanium lower facet */
        api->fill_triangle(ctx,
                           cx + cos_n * tip_r, cy + sin_n * tip_r,
                           cx + cos_n * shoulder_r - px * half_base, cy + sin_n * shoulder_r - py * half_base,
                           cx + cos_n * tail_r, cy + sin_n * tail_r,
                           md_argb(255, 154, 167, 186));

        /* Luminous razor tip accent */
        uint32_t tip_col = (mode_spec->id == AKIRA_MODE_STREET)
            ? md_argb(255, 230, 30, 50)
            : (in_red ? rgb_a(vis_pal->rr, vis_pal->rg, vis_pal->rb, 255u) : rgb_a(ar, ag, ab, 255u));
        api->draw_line(ctx,
                       cx + cos_n * (r * 0.86f), cy + sin_n * (r * 0.86f),
                       cx + cos_n * tip_r,       cy + sin_n * tip_r,
                       maxf(1.8f, 2.2f * u), tip_col);
    }

    /* Giant Custom Polygon Vector Speed Digits */
    float spd_cx  = cx + r * 0.02f;
    float spd_cy  = cy - r * 0.08f;
    float dig_h   = roundf_a(clampf(r * 0.475f, 32.0f * u, 165.0f * u));
    int   spd_val = has_speed ? st->speed_display_int : -1;
    draw_akira_speed3(ctx, api, spd_cx, spd_cy, dig_h, spd_val,
                      !opt->hide_leading_zeros, is_park, is_fault, u);

    /* KM/H or STANDBY unit beneath digits */
    float unit_y = spd_cy + dig_h * 0.5f + roundf_a(maxf(8.0f, r * 0.075f));
    api->draw_text(ctx, spd_cx, unit_y, 16.0f * u, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   is_park ? md_argb(255, 232, 168, 73) : md_argb(214, 208, 220, 236),
                   is_park ? "STANDBY · 驻车" : "KM/H");

    /* Mechanical Calendar-Window Gear [P/D/R] + Bilingual Mode Engraving */
    float row_y  = unit_y + roundf_a(maxf(19.0f, r * 0.185f));
    float gear_h = roundf_a(clampf(r * 0.165f, 20.0f * u, 42.0f * u));
    float gear_w = roundf_a(gear_h * 1.06f);

    char gear_ch = 'D';
    if (is_fault)            gear_ch = '!';
    else if (!ble_on)        gear_ch = 'G';
    else if (t->gear == 0u)  gear_ch = 'P';
    else if (t->gear == 2u)  gear_ch = 'R';
    else                     gear_ch = 'D';

    uint32_t gear_col = is_fault ? md_argb(255, 255, 46, 59)
                      : (gear_ch == 'P' ? md_argb(255, 174, 184, 200)
                      : (gear_ch == 'R' ? md_argb(255, 245, 166, 35)
                      : (gear_ch == 'G' ? md_argb(255, 78, 168, 255)
                                        : md_argb(255, 255, 255, 255))));

    char mode_lbl[40];
    if (ble_on) {
        snprintf(mode_lbl, sizeof(mode_lbl), "%s · %s", mode_spec->en, mode_spec->zh);
    } else {
        snprintf(mode_lbl, sizeof(mode_lbl), "GPS · 独立测速");
    }
    float mode_fs = 20.0f * u; /* FontUiBold22 */
    float mode_tw = api->measure_text_w(ctx, mode_fs, MD_FONT_HEAVY, mode_lbl);
    float gap_gm  = roundf_a(maxf(8.0f, r * 0.055f));
    float tot_w   = gear_w + gap_gm + mode_tw;
    float gear_x  = spd_cx - tot_w * 0.5f;
    float gear_y  = row_y - gear_h * 0.5f;
    float win_r   = roundf_a(3.5f * u);

    safe_fill_grad_v(ctx, api, gear_x, gear_y, gear_w, gear_h, win_r,
                     md_argb(255, 14, 18, 26), md_argb(255, 11, 14, 20));
    uint32_t gear_bdr = is_fault
        ? md_argb(fault_a, 255, 46, 59)
        : ((gear_ch == 'R') ? md_argb(200, 245, 166, 35) : rgb_a(ar, ag, ab, 165u));
    api->stroke_round_rect(ctx, gear_x, gear_y, gear_w, gear_h, win_r, maxf(1.2f, 1.4f * u), gear_bdr);
    api->draw_line(ctx, gear_x + 3.0f, gear_y + 1.0f, gear_x + gear_w - 3.0f, gear_y + 1.0f,
                   1.0f, md_argb(76, 255, 255, 255));

    draw_akira_glyph(ctx, api, gear_ch, gear_x + gear_w * 0.5f, row_y,
                     gear_w * 0.52f, gear_h * 0.62f, gear_col, 0u, 0.0f);

    uint32_t mode_col = is_fault ? md_argb(255, 255, 46, 59)
                                 : (ble_on ? rgb_a(b_r, b_g, b_b, 255u) : md_argb(255, 92, 180, 255));
    api->draw_text(ctx, gear_x + gear_w + gap_gm, row_y, mode_fs, MD_FONT_HEAVY,
                   MD_ALIGN_LEFT, 1, mode_col, mode_lbl);

    if (is_fault || is_cruise) {
        float pill_y = row_y + gear_h * 0.5f + roundf_a(12.0f * u);
        const char *ptxt = is_fault ? "FAULT ALERT" : "CRUISE CONTROL";
        uint32_t pcol = is_fault ? md_argb(fault_a, 255, 46, 59) : md_argb(255, 56, 189, 248);
        api->draw_text(ctx, spd_cx, pill_y, 12.5f * u, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, pcol, ptxt);
    }
}

/* ---------------- Zone 4: 3-Layer Bidirectional Crimson Light-Trail Horizon ---------------- */

static void draw_zone_trail(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            const Akira88State *st, const AkiraLayout *L,
                            const AkiraPalette *mode_spec, const AkiraPalette *vis_pal,
                            int has_power, int is_park, int is_regen,
                            uint8_t pr, uint8_t pg, uint8_t pb,
                            uint8_t br, uint8_t bg, uint8_t bb,
                            float now_sec) {
    float u      = L->u;
    float x      = L->portal_x0 + roundf_a(6.0f * u);
    float w      = maxf(120.0f, L->inner_r - x);
    float mid_y  = L->horizon_y;
    float bar_h  = maxf(6.0f, roundf_a(12.0f * u));
    float half_h = bar_h * 0.5f;
    float track_r= roundf_a(bar_h * 0.42f);
    float zero_x = roundf_a(x + w * 0.20f);

    /* 1. Full-width architectural hairline horizon rule + dark milled VFD slot track */
    api->fill_grad_h(ctx, x, mid_y - 0.5f, w * 0.35f, 1.2f, 0.0f,
                     md_argb(20, 210, 224, 240), md_argb(76, 220, 234, 250));
    api->fill_grad_h(ctx, x + w * 0.35f, mid_y - 0.5f, w * 0.65f, 1.2f, 0.0f,
                     md_argb(76, 220, 234, 250), md_argb(30, 210, 224, 240));

    api->fill_round_rect(ctx, x, mid_y - half_h, w, bar_h, track_r, md_argb(230, 16, 20, 28));
    api->stroke_round_rect(ctx, x, mid_y - half_h, w, bar_h, track_r, 1.0f, md_argb(42, 205, 220, 240));

    /* Slanted 12° VFD cell dividers inside dark slot */
    float cell_step = maxf(7.0f, roundf_a(11.5f * u));
    float slant     = bar_h * 0.36f;
    for (float gx = x + cell_step; gx < x + w - slant - 2.0f; gx += cell_step) {
        api->draw_line(ctx, gx, mid_y + half_h - 1.0f, gx + slant, mid_y - half_h + 1.0f,
                       1.1f, md_argb(132, 4, 6, 10));
    }

    /* 2. Active Power Excursion */
    float cur_p    = (has_power && !is_park) ? st->smooth_power : 0.0f;
    float dot_r    = maxf(3.2f, 4.6f * u);
    float gap_zero = dot_r + 3.0f * u;

    if (has_power && !is_park && cur_p > 15.0f) {
        /* FORWARD POWER: 3-Layer Akira Long-Exposure Light Trail shooting RIGHT */
        float max_span = maxf(12.0f, (x + w) - (zero_x + gap_zero));
        float ratio    = clampf(powf(cur_p / 6200.0f, 0.84f), 0.04f, 1.0f);
        float beam_w   = maxf(bar_h * 1.1f, max_span * ratio);
        float start_x  = zero_x + gap_zero;
        float tip_x    = start_x + beam_w;
        int   hi_out   = (cur_p >= 4200.0f);

        uint8_t lr = (hi_out && mode_spec->id == AKIRA_MODE_SPORT) ? 255u : (hi_out ? clamp_u8(lerpf((float)br, 255.0f, 0.32f)) : br);
        uint8_t lg = (hi_out && mode_spec->id == AKIRA_MODE_SPORT) ? 118u : (hi_out ? clamp_u8(lerpf((float)bg, 255.0f, 0.32f)) : bg);
        uint8_t lb = (hi_out && mode_spec->id == AKIRA_MODE_SPORT) ? 134u : (hi_out ? clamp_u8(lerpf((float)bb, 255.0f, 0.32f)) : bb);
        uint8_t dr = clamp_u8(lerpf((float)pr, 18.0f, 0.54f));
        uint8_t dg = clamp_u8(lerpf((float)pg, 6.0f,  0.54f));
        uint8_t db = clamp_u8(lerpf((float)pb, 10.0f, 0.54f));

        /* Layer 1: Soft elliptical velvet glaze halo (zero rectangular box edges!) */
        safe_elliptical_glow(ctx, api, start_x + beam_w * 0.58f, mid_y,
                             maxf(bar_h * 2.4f, beam_w * 0.62f), bar_h * 2.3f, 0.0f,
                             rgb_a(pr, pg, pb, 74u));
        safe_elliptical_glow(ctx, api, tip_x, mid_y, bar_h * 4.4f, bar_h * 1.85f, 0.0f,
                             rgb_a(lr, lg, lb, 122u));

        /* Layer 2: Precision VFD Glaze Body with 12° slanted cell notches */
        float mid_seg = beam_w * 0.52f;
        api->fill_grad_h(ctx, start_x, mid_y - half_h, mid_seg + 1.0f, bar_h, track_r,
                         rgb_a(dr, dg, db, 226u), rgb_a(pr, pg, pb, 250u));
        api->fill_grad_h(ctx, start_x + mid_seg, mid_y - half_h, maxf(2.0f, beam_w - mid_seg), bar_h, track_r,
                         rgb_a(pr, pg, pb, 250u), rgb_a(lr, lg, lb, 255u));
        for (float gx = start_x + cell_step; gx < tip_x - 4.0f * u; gx += cell_step) {
            api->draw_line(ctx, gx, mid_y + half_h - 0.5f, gx + slant, mid_y - half_h + 0.5f,
                           1.0f, md_argb(106, 8, 6, 10));
        }

        /* Layer 3: Incandescent White-Hot Core Filament + Razor Diamond Tip */
        float core_h = maxf(2.0f, bar_h * 0.28f);
        api->fill_grad_h(ctx, start_x, mid_y - core_h * 0.5f, beam_w, core_h, core_h * 0.5f,
                         md_argb(72, 255, 255, 255),
                         md_argb(250, vis_pal->hr, vis_pal->hg, vis_pal->hb));
        float blade_w = maxf(2.4f, 3.2f * u);
        api->fill_round_rect(ctx, tip_x - blade_w * 0.5f, mid_y - half_h - 2.0f * u,
                             blade_w, bar_h + 4.0f * u, 1.0f, md_argb(255, 255, 255, 255));

        /* Dynamic long-exposure motion wisps trailing behind laser tip */
        if (beam_w > 22.0f * u) {
            float flow_spd = 0.95f + 1.5f * clampf(st->smooth_speed / 90.0f, 0.0f, 1.2f);
            for (int i = 0; i < 10; ++i) {
                float seed  = (float)((i * 37 + 13) % 23) / 23.0f;
                float phase = fmodf(now_sec * flow_spd * (0.72f + seed * 0.68f) + seed, 1.0f);
                if (phase < 0.0f) phase += 1.0f;
                float wx1  = lerpf(tip_x - 2.0f * u, start_x + 6.0f * u, phase);
                float wlen = minf(wx1 - start_x, (18.0f + 38.0f * (1.0f - phase)) * u);
                if (wlen < 4.0f) continue;
                int   lane = i % 3;
                float sgn  = ((i & 1) == 0) ? -1.0f : 1.0f;
                float wy   = mid_y + sgn * (half_h + (2.0f + (float)lane * 2.6f) * u);
                float wa   = sinf(phase * (float)M_PI) * (0.34f + 0.40f * ratio) * (lane == 0 ? 1.0f : 0.72f);
                uint8_t a8 = clamp_u8(clampf(wa, 0.0f, 0.82f) * 255.0f);
                uint32_t wcol = (lane == 0) ? md_argb(a8, vis_pal->hr, vis_pal->hg, vis_pal->hb)
                                            : rgb_a(lr, lg, lb, a8);
                api->draw_line(ctx, wx1 - wlen, wy, wx1, wy,
                               maxf(0.9f, (lane == 0 ? 1.35f : 0.95f) * u), wcol);
            }
        }
    } else if (has_power && !is_park && cur_p < -15.0f) {
        /* REGEN BRAKING: Reverse Electric Jade Light Trail shooting LEFT into Bezel */
        float max_span = maxf(10.0f, (zero_x - gap_zero) - x);
        float ratio    = clampf(powf(fabsf(cur_p) / 2000.0f, 0.80f), 0.12f, 1.0f);
        float beam_w   = maxf(bar_h * 1.1f, max_span * ratio);
        float end_x    = zero_x - gap_zero;
        float tip_x    = end_x - beam_w;

        safe_elliptical_glow(ctx, api, tip_x + beam_w * 0.45f, mid_y,
                             maxf(bar_h * 2.2f, beam_w * 0.75f), bar_h * 2.1f, 0.0f,
                             md_argb(92, 28, 224, 160));
        safe_elliptical_glow(ctx, api, tip_x, mid_y, bar_h * 3.0f, bar_h * 1.6f, 0.0f,
                             md_argb(115, 28, 224, 160));

        api->fill_grad_h(ctx, tip_x, mid_y - half_h, beam_w, bar_h, track_r,
                         md_argb(255, 184, 255, 232), md_argb(232, 14, 118, 86));
        float core_h = maxf(1.8f, bar_h * 0.28f);
        api->fill_round_rect(ctx, tip_x + 2.0f, mid_y - core_h * 0.5f, maxf(2.0f, beam_w - 4.0f), core_h,
                             core_h * 0.5f, md_argb(245, 232, 255, 247));
    }

    /* 3. Continuous Portal Conduit Bridge (drawn OVER dark slot, emerging from bezel into zero jewel!) */
    {
        float c_start = L->portal_x0 + 1.0f;
        float c_end   = zero_x - roundf_a(6.0f * u);
        if (c_end > c_start + 4.0f) {
            float span = c_end - c_start;
            uint8_t cr  = is_regen ? 28u  : pr;
            uint8_t cg  = is_regen ? 224u : pg;
            uint8_t cb  = is_regen ? 160u : pb;
            uint8_t cbr = is_regen ? 155u : br;
            uint8_t cbg = is_regen ? 255u : bg;
            uint8_t cbb = is_regen ? 226u : bb;

            float gate_x = L->dial_cx + roundf_a(L->dial_r * 0.86f);
            if (gate_x < c_start) gate_x = c_start;
            float g_gap = maxf(4.5f, 6.2f * u);
            if (c_end > gate_x + 4.0f) {
                api->fill_grad_h(ctx, gate_x, mid_y - g_gap, c_end - gate_x, 1.0f, 0.0f,
                                 md_argb(12, 220, 234, 250), md_argb(72, 220, 234, 250));
                api->fill_grad_h(ctx, gate_x, mid_y + g_gap, c_end - gate_x, 1.0f, 0.0f,
                                 md_argb(12, 220, 234, 250), md_argb(72, 220, 234, 250));
            }
            if (!is_park) {
                api->fill_grad_h(ctx, c_start, mid_y - 2.2f * u, span, 4.4f * u, 0.0f,
                                 rgb_a(cr, cg, cb, 0u), rgb_a(cbr, cbg, cbb, clamp_u8((0.28f + 0.16f * st->boost_mix) * 255.0f)));
            }
            api->fill_grad_h(ctx, c_start, mid_y - 0.5f, span, 1.0f, 0.0f,
                             rgb_a(cbr, cbg, cbb, 0u),
                             is_park ? rgb_a(cbr, cbg, cbb, 64u) : md_argb(240, 255, 255, 255));
        }
    }

    /* 4. Zero-Point Precision Jewel Node */
    api->fill_circle(ctx, zero_x, mid_y, dot_r + 2.2f * u, md_argb(255, 6, 8, 12));
    api->stroke_circle(ctx, zero_x, mid_y, dot_r + 1.3f * u, 1.1f,
                       is_regen ? md_argb(170, 28, 224, 160) : rgb_a(br, bg, bb, 166u));
    api->fill_circle(ctx, zero_x, mid_y, dot_r * 0.74f,
                     is_regen ? md_argb(255, 28, 224, 160)
                              : ((has_power && !is_park) ? md_argb(255, 255, 255, 255) : md_argb(255, 109, 120, 136)));

    /* 5. Scale captions cleanly above rail */
    float cap_y = mid_y - half_h - roundf_a(11.0f * u);
    api->draw_line(ctx, zero_x, mid_y - half_h - 3.5f * u, zero_x, mid_y - half_h,
                   1.0f, md_argb(118, 195, 210, 228));
    api->draw_text(ctx, zero_x, cap_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   md_argb(185, 188, 202, 220), "0");
    api->draw_text(ctx, x + w, cap_y, 11.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(165, 156, 170, 190), "6.0 kW");
}

/* ---------------- Zone 5: Energy / Expected Range / 16-Segment SOC Bar ---------------- */

static void draw_zone_energy(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             const Akira88State *st, const AkiraLayout *L,
                             const MiniDashTelemetry *t,
                             int has_range, int has_soc, int has_volt,
                             int is_low_soc, int is_chg, int is_regen,
                             uint8_t low_a, uint8_t pr, uint8_t pg, uint8_t pb) {
    float u   = L->u;
    float x   = L->wing_x;
    float top = L->upper_top;
    float w   = L->left_col_w;
    float h   = L->upper_h;
    char  buf[32];

    /* Header row */
    api->draw_text(ctx, x, top, 12.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                   is_low_soc ? md_argb(low_a, 255, 46, 59) : md_argb(255, 138, 151, 170),
                   "预计续航  RANGE");
    if (is_low_soc || is_chg) {
        api->draw_text(ctx, x + w, top, 12.5f * u, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 0,
                       is_low_soc ? md_argb(low_a, 255, 46, 59) : md_argb(255, 28, 224, 160),
                       is_low_soc ? "低电" : "充电中");
    }

    /* Hero Range + km + SOC% */
    float range_y = top + roundf_a(h * 0.37f);
    if (has_range) snprintf(buf, sizeof(buf), "%d", (int)roundf_a(t->range_km));
    else           snprintf(buf, sizeof(buf), "--");

    float range_fs = 46.0f * u; /* FontNumMed */
    uint32_t range_col = is_low_soc ? md_argb(255, 255, 46, 59)
                                    : (has_range ? md_argb(255, 246, 249, 252) : md_argb(255, 100, 111, 128));
    api->draw_text(ctx, x, range_y, range_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, range_col, buf);
    float r_num_w = api->measure_text_w(ctx, range_fs, MD_FONT_HEAVY, buf);
    api->draw_text(ctx, x + r_num_w + roundf_a(6.0f * u), range_y + roundf_a(8.0f * u),
                   18.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, md_argb(214, 186, 200, 218), "km");

    if (has_soc) snprintf(buf, sizeof(buf), "%d%%", (int)roundf_a(st->smooth_soc));
    else         snprintf(buf, sizeof(buf), "--%%");
    uint32_t soc_col = is_low_soc ? md_argb(low_a, 255, 46, 59)
                                  : (is_chg ? md_argb(255, 28, 224, 160)
                                            : (has_soc ? md_argb(255, 234, 240, 248) : md_argb(255, 100, 111, 128)));
    api->draw_text(ctx, x + w, range_y + roundf_a(3.0f * u), 28.0f * u, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1, soc_col, buf);

    /* 16-Segment Precision VFD Battery Bar */
    float bar_y = top + roundf_a(h * 0.65f);
    float bar_h = maxf(9.0f, roundf_a(clampf(h * 0.105f, 9.0f * u, 14.0f * u)));
    const int seg_cnt = 16;
    float seg_gap = maxf(2.0f, roundf_a(2.8f * u));
    float seg_w   = (w - seg_gap * (float)(seg_cnt - 1)) / (float)seg_cnt;
    float lit_ex  = has_soc ? clampf(st->smooth_soc / 100.0f, 0.0f, 1.0f) * (float)seg_cnt : 0.0f;

    for (int i = 0; i < seg_cnt; ++i) {
        float sx = x + (float)i * (seg_w + seg_gap);
        float ff = clampf(lit_ex - (float)i, 0.0f, 1.0f);
        api->fill_round_rect(ctx, sx, bar_y, seg_w, bar_h, 1.0f, md_argb(220, 26, 32, 44));
        if (ff > 0.05f) {
            uint32_t col;
            if (is_low_soc)  col = md_argb(low_a, 255, 46, 59);
            else if (is_chg) col = md_argb(255, 28, 224, 160);
            else             col = (i == (int)floorf(lit_ex)) ? md_argb(255, 255, 255, 255) : md_argb(255, 220, 229, 242);
            api->fill_round_rect(ctx, sx, bar_y, maxf(1.5f, seg_w * ff), bar_h, 1.0f, col);
        }
    }
    /* Hairline 20% reserve threshold tick + 50% midpoint index notch */
    float res_x = x + 3.0f * (seg_w + seg_gap) - seg_gap * 0.5f;
    api->draw_line(ctx, res_x, bar_y - 2.0f, res_x, bar_y + bar_h + 2.0f,
                   maxf(1.0f, 1.1f * u), is_low_soc ? md_argb(255, 255, 46, 59) : md_argb(175, 232, 118, 62));
    float mid_x = x + w * 0.5f;
    api->draw_line(ctx, mid_x, bar_y - 2.0f, mid_x, bar_y + bar_h + 2.0f,
                   1.0f, rgb_a(pr, pg, pb, 118u));

    /* Voltage & Current micro-row beneath SOC bar */
    float sub_y = bar_y + bar_h + roundf_a(maxf(14.0f, h * 0.13f));
    if (has_volt) snprintf(buf, sizeof(buf), "%.1f V", t->batt_voltage_v);
    else          snprintf(buf, sizeof(buf), "-- V");
    api->draw_text(ctx, x, sub_y, 16.0f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   has_volt ? md_argb(255, 200, 211, 226) : md_argb(255, 100, 111, 128), buf);

    if (has_volt || fabsf(t->batt_current_a) > 0.05f) {
        snprintf(buf, sizeof(buf), "%s%.1f A", (t->batt_current_a >= 0.0f) ? "+" : "", t->batt_current_a);
    } else {
        snprintf(buf, sizeof(buf), "-- A");
    }
    api->draw_text(ctx, x + w, sub_y, 16.0f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   is_regen ? md_argb(255, 28, 224, 160) : md_argb(255, 133, 147, 168), buf);
}

/* ---------------- Zone 6: Trip Distance + Avg Speed + Max Speed ---------------- */

static void draw_zone_trip(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           const AkiraLayout *L, const MiniDashTelemetry *t,
                           float smooth_speed, int has_speed) {
    float u   = L->u;
    float x   = L->right_col_x;
    float top = L->upper_top;
    float w   = L->right_col_w;
    float h   = L->upper_h;
    char  buf[32];

    api->draw_text(ctx, x, top, 12.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                   md_argb(255, 138, 151, 170), "本次里程  TRIP");

    float range_y = top + roundf_a(h * 0.37f);
    snprintf(buf, sizeof(buf), "%.1f", maxf(0.0f, t->trip_km));
    float trip_fs = 38.0f * u; /* FontNumMed */
    api->draw_text(ctx, x, range_y, trip_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                   md_argb(255, 242, 246, 252), buf);
    float tw = api->measure_text_w(ctx, trip_fs, MD_FONT_HEAVY, buf);
    api->draw_text(ctx, x + tw + roundf_a(5.0f * u), range_y + roundf_a(8.0f * u),
                   16.0f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, md_argb(204, 186, 200, 218), "km");

    float bar_y = top + roundf_a(h * 0.65f);
    float bar_h = maxf(9.0f, roundf_a(clampf(h * 0.105f, 9.0f * u, 14.0f * u)));
    float row1_y = bar_y + roundf_a(bar_h * 0.45f);
    float row2_y = bar_y + bar_h + roundf_a(maxf(14.0f, h * 0.13f));

    api->draw_text(ctx, x, row1_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   md_argb(255, 118, 132, 153), "均速");
    snprintf(buf, sizeof(buf), "%d km/h", (int)roundf_a(maxf(0.0f, t->avg_speed_kmh)));
    api->draw_text(ctx, x + w, row1_y, 16.0f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 220, 228, 240), buf);

    float max_spd = maxf(t->max_speed_kmh, has_speed ? smooth_speed : 0.0f);
    api->draw_text(ctx, x, row2_y, 13.5f * u, MD_FONT_REGULAR, MD_ALIGN_LEFT, 1,
                   md_argb(255, 118, 132, 153), "极速");
    snprintf(buf, sizeof(buf), "%d km/h", (int)roundf_a(maxf(0.0f, max_spd)));
    api->draw_text(ctx, x + w, row2_y, 16.0f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 196, 208, 224), buf);
}

/* ---------------- Zone 7: Real-Time Power + 64-Point Phosphor Oscilloscope ---------------- */

static void draw_phosphor_oscilloscope(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                       const Akira88State *st,
                                       float x, float y, float w, float h,
                                       int is_regen,
                                       uint8_t pr, uint8_t pg, uint8_t pb,
                                       uint8_t br, uint8_t bg, uint8_t bb,
                                       float u) {
    float r = roundf_a(3.5f * u);

    /* Deep concave CRT optical cavity + recessed inner top shadow */
    api->fill_round_rect(ctx, x, y, w, h, r, md_argb(226, 6, 9, 14));
    safe_fill_grad_v(ctx, api, x, y, w, roundf_a(h * 0.22f), r,
                     md_argb(122, 0, 0, 0), md_argb(0, 0, 0, 0));
    api->stroke_round_rect(ctx, x, y, w, h, r, 1.0f, md_argb(42, 186, 204, 226));
    api->draw_line(ctx, x + 4.0f, y + h - 0.8f, x + w - 4.0f, y + h - 0.8f,
                   0.9f, md_argb(32, 216, 232, 250));

    float pad_x  = roundf_a(6.0f * u);
    float pad_y  = roundf_a(6.0f * u);
    float r_marg = roundf_a(30.0f * u);
    float px0    = x + pad_x;
    float pw     = maxf(30.0f, w - pad_x - r_marg);
    float py0    = y + pad_y;
    float ph     = maxf(22.0f, h - pad_y * 2.0f);
    float zero_y = py0 + ph * 0.68f;

    /* Faint CRT coordinate grid */
    uint32_t grid_col = md_argb(22, 164, 184, 210);
    api->draw_line(ctx, px0, py0, px0 + pw, py0, 0.8f, grid_col);
    api->draw_line(ctx, px0, (py0 + zero_y) * 0.5f, px0 + pw, (py0 + zero_y) * 0.5f, 0.8f, grid_col);
    for (int c = 1; c < 4; ++c) {
        float vx = px0 + (pw * (float)c) / 4.0f;
        api->draw_line(ctx, vx, py0, vx, py0 + ph, 0.8f, grid_col);
    }

    /* Crisp dashed 0 W reference baseline */
    float dash_on = 4.0f * u;
    float dash_sp = 7.0f * u;
    for (float dx = px0; dx < px0 + pw; dx += dash_sp) {
        float x_end = minf(px0 + pw, dx + dash_on);
        api->draw_line(ctx, dx, zero_y, x_end, zero_y, 1.0f, md_argb(78, 206, 222, 242));
    }

    /* Axis labels */
    float ax_fs = 11.0f * u;
    api->draw_text(ctx, x + w - 4.0f * u, py0 + 4.0f, ax_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 136, 150, 170), "+6k");
    api->draw_text(ctx, x + w - 4.0f * u, zero_y, ax_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 196, 210, 228), "0");
    api->draw_text(ctx, x + w - 4.0f * u, py0 + ph - 4.0f, ax_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   md_argb(255, 28, 224, 160), "-2k");

    /* Compute 64 screen points from ring buffer */
    float gxs[AKIRA_HIST_LEN];
    float gys[AKIRA_HIST_LEN];
    for (int i = 0; i < AKIRA_HIST_LEN; ++i) {
        int idx = (st->hist_head + i) % AKIRA_HIST_LEN;
        float val = st->power_hist[idx];
        gxs[i] = px0 + (pw * (float)i) / (float)(AKIRA_HIST_LEN - 1);
        if (val >= 0.0f) {
            gys[i] = zero_y - clampf(val / 5800.0f, 0.0f, 1.0f) * (zero_y - py0);
        } else {
            gys[i] = zero_y + clampf(fabsf(val) / 1800.0f, 0.0f, 1.0f) * (py0 + ph - zero_y);
        }
    }

    uint8_t tr = is_regen ? 28u  : pr;
    uint8_t tg = is_regen ? 224u : pg;
    uint8_t tb = is_regen ? 160u : pb;
    uint32_t bright_stroke = is_regen ? md_argb(255, 28, 224, 160) : rgb_a(br, bg, bb, 255u);

    /* Vertical gradient phosphor fill under waveform (fast strip vertical gradients) */
    float strip_w = (pw / (float)(AKIRA_HIST_LEN - 1)) + 0.6f;
    for (int i = 0; i < AKIRA_HIST_LEN - 1; ++i) {
        float ym = 0.5f * (gys[i] + gys[i + 1]);
        if (ym < zero_y - 0.8f) {
            float sh = zero_y - ym;
            safe_fill_grad_v(ctx, api, gxs[i], ym, strip_w, sh, 0.0f,
                             rgb_a(tr, tg, tb, 82u), rgb_a(tr, tg, tb, 8u));
        } else if (ym > zero_y + 0.8f) {
            float sh = ym - zero_y;
            safe_fill_grad_v(ctx, api, gxs[i], zero_y, strip_w, sh, 0.0f,
                             rgb_a(tr, tg, tb, 14u), rgb_a(tr, tg, tb, 86u));
        }
    }

    /* Double-pass phosphor trace: soft under-glow + crisp luminous electron beam */
    uint32_t glow_col = rgb_a(tr, tg, tb, 86u);
    float glow_lw = maxf(3.0f, 3.8f * u);
    float beam_lw = maxf(1.4f, 1.8f * u);
    for (int i = 0; i < AKIRA_HIST_LEN - 1; ++i) {
        api->draw_line(ctx, gxs[i], gys[i], gxs[i + 1], gys[i + 1], glow_lw, glow_col);
    }
    for (int i = 0; i < AKIRA_HIST_LEN - 1; ++i) {
        api->draw_line(ctx, gxs[i], gys[i], gxs[i + 1], gys[i + 1], beam_lw, bright_stroke);
    }

    /* Live phosphor electron-beam head dot at rightmost sample */
    float last_x = gxs[AKIRA_HIST_LEN - 1];
    float last_y = gys[AKIRA_HIST_LEN - 1];
    api->fill_circle(ctx, last_x, last_y, maxf(3.4f, 4.2f * u), rgb_a(tr, tg, tb, 108u));
    api->fill_circle(ctx, last_x, last_y, maxf(2.0f, 2.5f * u), md_argb(255, 255, 255, 255));
}

static void draw_zone_power(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            const Akira88State *st, const AkiraLayout *L,
                            const AkiraOptions *opt, const AkiraPalette *mode_spec,
                            const MiniDashTelemetry *t,
                            int has_power, int ble_on, int is_regen,
                            uint8_t pr, uint8_t pg, uint8_t pb,
                            uint8_t br, uint8_t bg, uint8_t bb) {
    float u   = L->u;
    float x   = L->wing_x;
    float top = L->lower_top;
    float w   = L->pwr_w;
    float h   = L->lower_h;
    char  num_buf[24], unit_buf[12], peak_buf[48];

    const char *title = is_regen ? "实时功率 · REGEN" : "实时功率  POWER";
    api->draw_text(ctx, x, top, 12.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                   is_regen ? md_argb(255, 28, 224, 160) : md_argb(255, 138, 151, 170), title);

    /* Safe-clamped peak power readout */
    int has_peak = 0;
    float peak_w = 0.0f;
    if (ble_on) {
        if (is_regen) {
            float live_min = minf(0.0f, minf(has_power ? st->smooth_power : 0.0f, (float)t->power_w));
            if (live_min < 0.0f) { peak_w = live_min; has_peak = 1; }
        } else {
            float live_max = maxf(0.0f, maxf(has_power ? st->smooth_power : 0.0f, (float)t->power_w));
            float raw_pk   = maxf((float)t->peak_power_w, live_max);
            if (raw_pk > 0.0f) { peak_w = raw_pk; has_peak = 1; }
        }
    }
    int peak_use_kw = has_peak && (fabsf(peak_w) >= 1000.0f);
    format_power_parts(peak_w, has_peak, peak_use_kw, num_buf, sizeof(num_buf), unit_buf, sizeof(unit_buf));
    snprintf(peak_buf, sizeof(peak_buf), "峰值 %s %s", num_buf, unit_buf);
    api->draw_text(ctx, x + w, top, 12.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 0,
                   is_regen ? md_argb(215, 28, 224, 160) : md_argb(255, 132, 146, 166), peak_buf);

    /* Main live power readout */
    int draw_scope = !opt->hide_scope;
    format_power_parts(st->smooth_power, has_power, st->power_use_kw,
                       num_buf, sizeof(num_buf), unit_buf, sizeof(unit_buf));
    int hi_out = has_power && (st->smooth_power >= 4000.0f);
    uint32_t pwr_col = !has_power ? md_argb(255, 100, 111, 128)
                                  : (is_regen ? md_argb(255, 28, 224, 160)
                                              : ((hi_out && mode_spec->id == AKIRA_MODE_STREET)
                                                    ? md_argb(255, 255, 228, 176)
                                                    : md_argb(255, 248, 250, 254)));

    float pwr_fs = 38.0f * u; /* FontNumMed */
    float pwr_y  = top + roundf_a(h * (draw_scope ? 0.295f : 0.44f));
    api->draw_text(ctx, x, pwr_y, pwr_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, pwr_col, num_buf);
    float p_num_w = api->measure_text_w(ctx, pwr_fs, MD_FONT_HEAVY, num_buf);
    uint32_t u_col = is_regen ? md_argb(225, 28, 224, 160)
                              : ((hi_out && mode_spec->id == AKIRA_MODE_SPORT)
                                    ? md_argb(255, 255, 138, 150)
                                    : md_argb(214, 186, 200, 218));
    api->draw_text(ctx, x + p_num_w + roundf_a(6.0f * u), pwr_y + roundf_a(7.0f * u),
                   18.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, u_col, unit_buf);

    if (draw_scope) {
        float scope_y = top + roundf_a(h * 0.50f);
        float scope_h = maxf(40.0f, L->lower_bot - scope_y - roundf_a(2.0f * u));
        draw_phosphor_oscilloscope(ctx, api, st, x, scope_y, w, scope_h,
                                   is_regen, pr, pg, pb, br, bg, bb, u);
    } else {
        float sub_y = top + roundf_a(h * 0.78f);
        api->draw_text(ctx, x, sub_y, 13.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       md_argb(255, 154, 168, 188), "能耗 -- Wh/km");
        api->draw_text(ctx, x + w, sub_y, 13.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       md_argb(255, 196, 208, 224), "-- Wh");
    }
}

/* ---------------- Zone 8: Twin-Rotor 2WD TPMS Wireframe Blueprint ---------------- */

static void draw_ceramic_rotor_wheel(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     float cx, float cy, float w, float h,
                                     int is_warn, int has_val, uint8_t alert_a,
                                     uint8_t pr, uint8_t pg, uint8_t pb, float u) {
    float rx  = cx - w * 0.5f;
    float ry  = cy - h * 0.5f;
    float rad = minf(w * 0.44f, h * 0.30f);

    uint32_t bdr_col  = is_warn ? md_argb(alert_a, 255, 46, 59)
                                : (has_val ? md_argb(214, 220, 232, 248) : md_argb(108, 120, 134, 154));
    uint32_t fill_col = is_warn ? md_argb(clamp_u8(0.34f * (float)alert_a), 255, 46, 59)
                                : md_argb(240, 18, 23, 33);

    api->fill_round_rect(ctx, rx, ry, w, h, rad, fill_col);
    api->stroke_round_rect(ctx, rx, ry, w, h, rad, maxf(1.2f, 1.45f * u), bdr_col);

    /* Inner tire sidewall rim groove */
    float in_pad = maxf(2.0f, w * 0.17f);
    api->stroke_round_rect(ctx, rx + in_pad, ry + in_pad,
                           maxf(2.0f, w - in_pad * 2.0f), maxf(4.0f, h - in_pad * 2.0f),
                           maxf(1.0f, rad - in_pad * 0.6f), 0.85f, md_argb(78, 164, 180, 202));

    /* Twin parallel ceramic rotor brake discs */
    float roff = maxf(1.6f, w * 0.18f);
    uint32_t rcol = is_warn ? md_argb(255, 255, 46, 59) : rgb_a(pr, pg, pb, 220u);
    api->draw_line(ctx, cx - roff, ry + h * 0.24f, cx - roff, ry + h * 0.76f, maxf(1.0f, 1.2f * u), rcol);
    api->draw_line(ctx, cx + roff, ry + h * 0.24f, cx + roff, ry + h * 0.76f, maxf(1.0f, 1.2f * u), rcol);

    /* Precision axle crosshair & hub core pin */
    api->draw_line(ctx, rx - 2.2f * u, cy, rx + w + 2.2f * u, cy, 0.85f, md_argb(88, 200, 214, 234));
    api->fill_circle(ctx, cx, cy, maxf(1.4f, 1.7f * u), is_warn ? md_argb(255, 255, 255, 255) : md_argb(255, 220, 229, 242));

    if (is_warn) {
        api->stroke_round_rect(ctx, rx - 3.0f * u, ry - 3.0f * u,
                               w + 6.0f * u, h + 6.0f * u, rad + 2.0f, 1.15f,
                               md_argb(clamp_u8(0.72f * (float)alert_a), 255, 46, 59));
    }
}

static void draw_zone_tpms(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                           const AkiraLayout *L, const MiniDashTelemetry *t,
                           int f_ok, int r_ok, uint8_t alert_a,
                           uint8_t pr, uint8_t pg, uint8_t pb) {
    float u   = L->u;
    float x   = L->tpms_x;
    float top = L->lower_top;
    float w   = L->tpms_w;
    float h   = L->lower_h;

    int f_warn = f_ok && (t->front_bar < 1.9f || t->front_bar > 2.9f);
    int r_warn = r_ok && (t->rear_bar  < 1.9f || t->rear_bar  > 2.9f);
    int any_warn = f_warn || r_warn;

    api->draw_text(ctx, x, top, 12.5f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 0,
                   any_warn ? md_argb(alert_a, 255, 46, 59) : md_argb(255, 138, 151, 170),
                   "双轮胎压  2WD");

    /* Top-Down Kaneda Ceramic Twin-Rotor 2WD Blueprint */
    float diag_top = top + roundf_a(h * 0.19f);
    float diag_h   = maxf(58.0f, L->lower_bot - diag_top - roundf_a(2.0f * u));
    float diag_w   = roundf_a(clampf(w * 0.34f, 42.0f * u, 74.0f * u));
    float diag_cx  = x + diag_w * 0.46f;
    float wheel_h  = roundf_a(diag_h * 0.31f);
    float wheel_w  = maxf(13.0f, roundf_a(diag_w * 0.36f));
    float f_cy     = diag_top + wheel_h * 0.54f;
    float r_cy     = diag_top + diag_h - wheel_h * 0.54f;

    /* 1. Fork stanchions & rear swingarm linkages */
    float span    = r_cy - f_cy;
    float mid_y   = (f_cy + r_cy) * 0.5f;
    float cowl_hw = minf(diag_w * 0.44f, wheel_w * 1.38f);
    float fork_x  = wheel_w * 0.62f;
    uint32_t strut_col = md_argb(118, 184, 198, 218);
    api->draw_line(ctx, diag_cx - fork_x, f_cy, diag_cx - cowl_hw * 0.65f, mid_y - span * 0.18f, maxf(1.1f, 1.3f * u), strut_col);
    api->draw_line(ctx, diag_cx + fork_x, f_cy, diag_cx + cowl_hw * 0.65f, mid_y - span * 0.18f, maxf(1.1f, 1.3f * u), strut_col);
    api->draw_line(ctx, diag_cx - fork_x * 1.05f, r_cy, diag_cx - cowl_hw * 0.68f, mid_y + span * 0.22f, maxf(1.2f, 1.4f * u), strut_col);
    api->draw_line(ctx, diag_cx + fork_x * 1.05f, r_cy, diag_cx + cowl_hw * 0.68f, mid_y + span * 0.22f, maxf(1.2f, 1.4f * u), strut_col);

    /* 2. Sculpted Kaneda forward-swept crimson cowling */
    float nose_y = f_cy + wheel_h * 0.18f;
    float tail_y = r_cy - wheel_h * 0.14f;
    Pt2f cowl[9] = {
        { diag_cx,                  nose_y },
        { diag_cx + cowl_hw * 0.68f, nose_y + span * 0.14f },
        { diag_cx + cowl_hw,         mid_y  - span * 0.04f },
        { diag_cx + cowl_hw * 0.86f, mid_y  + span * 0.20f },
        { diag_cx + cowl_hw * 0.42f, tail_y },
        { diag_cx - cowl_hw * 0.42f, tail_y },
        { diag_cx - cowl_hw * 0.86f, mid_y  + span * 0.20f },
        { diag_cx - cowl_hw,         mid_y  - span * 0.04f },
        { diag_cx - cowl_hw * 0.68f, nose_y + span * 0.14f }
    };
    fill_convex_poly(ctx, api, cowl, 9, md_argb(40, 230, 30, 50));
    stroke_poly(ctx, api, cowl, 9, 1, maxf(1.0f, 1.2f * u), md_argb(184, 230, 30, 50));

    /* 3. Smoked cockpit canopy windscreen & central dorsal spine */
    Pt2f canopy[5] = {
        { diag_cx,                  nose_y + span * 0.12f },
        { diag_cx + cowl_hw * 0.36f, mid_y - span * 0.02f },
        { diag_cx + cowl_hw * 0.24f, mid_y + span * 0.22f },
        { diag_cx - cowl_hw * 0.24f, mid_y + span * 0.22f },
        { diag_cx - cowl_hw * 0.36f, mid_y - span * 0.02f }
    };
    fill_convex_poly(ctx, api, canopy, 5, md_argb(225, 10, 14, 22));
    stroke_poly(ctx, api, canopy, 5, 1, maxf(0.8f, 0.9f * u), md_argb(98, 198, 214, 236));
    api->draw_line(ctx, diag_cx, nose_y + span * 0.04f, diag_cx, tail_y - span * 0.06f, 0.9f, md_argb(88, 255, 220, 225));

    /* Twin crimson tail-light LED bars */
    api->draw_line(ctx, diag_cx - cowl_hw * 0.36f, tail_y - 1.0f, diag_cx - cowl_hw * 0.10f, tail_y - 1.0f,
                   maxf(1.3f, 1.6f * u), md_argb(255, 255, 51, 68));
    api->draw_line(ctx, diag_cx + cowl_hw * 0.10f, tail_y - 1.0f, diag_cx + cowl_hw * 0.36f, tail_y - 1.0f,
                   maxf(1.3f, 1.6f * u), md_argb(255, 255, 51, 68));

    /* 4. Front & Rear Ceramic Rotor Wheels */
    draw_ceramic_rotor_wheel(ctx, api, diag_cx, f_cy, wheel_w, wheel_h, f_warn, f_ok, alert_a, pr, pg, pb, u);
    draw_ceramic_rotor_wheel(ctx, api, diag_cx, r_cy, wheel_w, wheel_h, r_warn, r_ok, alert_a, pr, pg, pb, u);

    /* 5. Leader lines + Front & Rear Readouts */
    float text_x = x + diag_w + roundf_a(8.0f * u);
    float text_w = maxf(60.0f, x + w - text_x);

    for (int wi = 0; wi < 2; ++wi) {
        float wy      = (wi == 0) ? f_cy : r_cy;
        const char *tag = (wi == 0) ? "前" : "后";
        int ok        = (wi == 0) ? f_ok : r_ok;
        int warn      = (wi == 0) ? f_warn : r_warn;
        float bar_v   = (wi == 0) ? t->front_bar : t->rear_bar;
        int32_t tmp_v = (wi == 0) ? t->front_temp_c : t->rear_temp_c;

        uint32_t lcol = warn ? md_argb(alert_a, 255, 46, 59) : md_argb(84, 182, 198, 220);
        api->draw_line(ctx, diag_cx + wheel_w * 0.58f, wy, text_x - 4.0f * u, wy, 1.0f, lcol);
        api->fill_circle(ctx, text_x - 4.0f * u, wy, maxf(1.5f, 1.8f * u),
                         warn ? md_argb(255, 255, 46, 59) : rgb_a(pr, pg, pb, 255u));

        if (warn) {
            float box_h = roundf_a(36.0f * u);
            api->fill_round_rect(ctx, text_x - 3.0f * u, wy - box_h * 0.5f, text_w + 3.0f * u, box_h,
                                 4.0f * u, md_argb(clamp_u8(0.18f * (float)alert_a), 255, 46, 59));
            api->stroke_round_rect(ctx, text_x - 3.0f * u, wy - box_h * 0.5f, text_w + 3.0f * u, box_h,
                                   4.0f * u, 1.0f, md_argb(184, 255, 46, 59));
        }

        float tag_s = roundf_a(20.0f * u);
        api->fill_round_rect(ctx, text_x, wy - tag_s * 0.5f, tag_s, tag_s, 3.0f * u,
                             warn ? md_argb(255, 255, 46, 59) : md_argb(28, 255, 255, 255));
        api->draw_text(ctx, text_x + tag_s * 0.5f, wy, 12.0f * u, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                       warn ? md_argb(255, 255, 255, 255) : md_argb(255, 214, 224, 238), tag);

        char bbuf[16], tbuf[16];
        if (ok) snprintf(bbuf, sizeof(bbuf), "%.1f", bar_v);
        else    snprintf(bbuf, sizeof(bbuf), "--");
        if (ok && tmp_v > -80) snprintf(tbuf, sizeof(tbuf), "%d°", (int)tmp_v);
        else                   snprintf(tbuf, sizeof(tbuf), "--");

        float num_x  = text_x + tag_s + roundf_a(7.0f * u);
        float val_fs = 28.0f * u; /* FontNumBar */
        uint32_t vcol = warn ? md_argb(255, 255, 46, 59)
                             : (ok ? md_argb(255, 244, 248, 253) : md_argb(255, 100, 111, 128));
        api->draw_text(ctx, num_x, wy, val_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, vcol, bbuf);
        float num_w = api->measure_text_w(ctx, val_fs, MD_FONT_HEAVY, bbuf);
        api->draw_text(ctx, num_x + num_w + roundf_a(3.0f * u), wy + roundf_a(4.0f * u),
                       12.0f * u, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       warn ? md_argb(255, 255, 128, 134) : md_argb(255, 138, 151, 170), "bar");

        api->draw_text(ctx, text_x + text_w, wy, 15.5f * u, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                       md_argb(255, 154, 168, 188), tbuf);
    }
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

static int akira_88_init(void *state_ptr, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (!state_ptr || !validate_host_api(api)) {
        return -1;
    }
    Akira88State *st = (Akira88State *)state_ptr;
    memset(st, 0, sizeof(*st));
    st->need_full = 1;
    st->spr_titanium = -1;
    resolve_sprites(st, ctx, api);
    return 0;
}

/*
 * Static layer pass (rendered once on theme load / resolution change):
 * Pre-bakes the obsidian anti-glare gradient, brushed titanium sheen sprite (or procedural
 * hairline fallback), top/bottom/wing architectural hairlines, SOL corner marks, and the
 * recessed obsidian chronograph cavity + Zaratsu double-bevel titanium bezel.
 * Strictly mode-independent so driving_mode switches never drift from static_fb!
 */
static void akira_88_render_static(void *state_ptr, MiniDashHostCtx *ctx,
                                   const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    Akira88State *st = (Akira88State *)state_ptr;
    AkiraLayout L;
    compute_layout(t, &L);
    resolve_sprites(st, ctx, api);
    float u = L.u;

    /* 1. Deep Obsidian Anti-Glare Canvas */
    api->clear_grad_v3(ctx, md_argb(255, 9, 12, 18), md_argb(255, 5, 6, 8), md_argb(255, 3, 4, 6));

    /* 2. Brushed Titanium Sheen Sprite (or pure-procedural subtle micro-brushed fallback) */
    if (!safe_draw_sprite_rect(ctx, api, st->spr_titanium, 0.0f, 0.0f, L.W, L.H, 230u, 0.0f)) {
        for (float y = 2.0f; y < L.H; y += 6.0f * u) {
            api->fill_round_rect(ctx, 0.0f, y, L.W, 1.0f, 0.0f, md_argb(5, 200, 216, 238));
        }
    }

    /* 3. Top Eyebrow & Bottom Engineering Bus architectural hairline dividers */
    float mid_x = L.inner_x + L.inner_w * 0.5f;
    api->fill_grad_h(ctx, L.inner_x, L.top_bot, L.inner_w * 0.5f, 1.0f, 0.0f,
                     md_argb(20, 210, 224, 240), md_argb(62, 210, 224, 240));
    api->fill_grad_h(ctx, mid_x, L.top_bot, L.inner_w * 0.5f, 1.0f, 0.0f,
                     md_argb(62, 210, 224, 240), md_argb(20, 210, 224, 240));

    api->fill_grad_h(ctx, L.inner_x, L.bot_y, L.inner_w * 0.5f, 1.0f, 0.0f,
                     md_argb(20, 210, 224, 240), md_argb(62, 210, 224, 240));
    api->fill_grad_h(ctx, mid_x, L.bot_y, L.inner_w * 0.5f, 1.0f, 0.0f,
                     md_argb(62, 210, 224, 240), md_argb(20, 210, 224, 240));

    /* 4. Right Wing Vertical Zaratsu Hairline Dividers (sitting strictly in 4px gaps between zones) */
    {
        float uh_half = (L.upper_h - 12.0f * u) * 0.5f;
        safe_fill_grad_v(ctx, api, L.upper_split_x, L.upper_top + 6.0f * u, 1.0f, uh_half, 0.0f,
                         md_argb(0, 210, 224, 240), md_argb(56, 210, 224, 240));
        safe_fill_grad_v(ctx, api, L.upper_split_x, L.upper_top + 6.0f * u + uh_half, 1.0f, uh_half, 0.0f,
                         md_argb(56, 210, 224, 240), md_argb(0, 210, 224, 240));

        float lh_half = (L.lower_h - 8.0f * u) * 0.5f;
        safe_fill_grad_v(ctx, api, L.low_split_x, L.lower_top + 4.0f * u, 1.0f, lh_half, 0.0f,
                         md_argb(0, 210, 224, 240), md_argb(56, 210, 224, 240));
        safe_fill_grad_v(ctx, api, L.low_split_x, L.lower_top + 4.0f * u + lh_half, 1.0f, lh_half, 0.0f,
                         md_argb(56, 210, 224, 240), md_argb(0, 210, 224, 240));
    }

    /* 5. SOL Optical Corner Registration Crosshairs (in static layer inside 5px margin) */
    {
        float arm = roundf_a(8.0f * u);
        float lw  = maxf(1.0f, 1.0f * u);
        uint32_t col_tl = md_argb(82, 230, 30, 50);
        uint32_t col_c  = md_argb(46, 186, 200, 220);
        float x0 = L.inner_x, x1 = L.inner_r;
        float y0 = L.top_bot + 2.0f * u, y1 = L.bot_y - 2.0f * u;
        api->draw_line(ctx, x0, y0, x0 + arm, y0, lw, col_tl);
        api->draw_line(ctx, x0, y0, x0, y0 + arm, lw, col_tl);
        api->draw_line(ctx, x1 - arm, y0, x1, y0, lw, col_c);
        api->draw_line(ctx, x1, y0, x1, y0 + arm, lw, col_c);
        api->draw_line(ctx, x0, y1, x0 + arm, y1, lw, col_c);
        api->draw_line(ctx, x0, y1 - arm, x0, y1, lw, col_c);
        api->draw_line(ctx, x1 - arm, y1, x1, y1, lw, col_c);
        api->draw_line(ctx, x1, y1 - arm, x1, y1, lw, col_c);
    }

    /* 6. Recessed Space-Vision Obsidian Chrono Cavity + Zaratsu Double-Bevel Outer Bezel */
    {
        float cx = L.dial_cx;
        float cy = L.dial_cy;
        float r  = L.dial_r;

        api->fill_circle(ctx, cx, cy, r * 0.96f, md_argb(255, 6, 8, 12));
        api->stroke_circle(ctx, cx, cy, r * 0.74f, maxf(0.8f, 0.9f * u), md_argb(22, 186, 200, 220));
        api->stroke_circle(ctx, cx, cy, r * 0.56f, maxf(0.7f, 0.8f * u), md_argb(14, 186, 200, 220));

        /* 135° cold-silver Zaratsu inner rehaut bevel highlight */
        api->draw_arc(ctx, cx, cy, r * 0.922f, maxf(0.9f, 1.1f * u), 135.0f, 160.0f, md_argb(88, 232, 242, 255), 0u);
        api->draw_arc(ctx, cx, cy, r * 0.922f, maxf(0.8f, 0.9f * u), 295.0f,  50.0f, md_argb(36, 186, 204, 228), 0u);

        /* Subtle SOL axis crosshairs at 9, 12, 6 o'clock */
        uint32_t cross_col = md_argb(42, 195, 210, 228);
        api->draw_line(ctx, cx - r * 0.76f, cy, cx - r * 0.68f, cy, 1.0f, cross_col);
        api->draw_line(ctx, cx, cy - r * 0.76f, cx, cy - r * 0.68f, 1.0f, cross_col);
        api->draw_line(ctx, cx, cy + r * 0.68f, cx, cy + r * 0.76f, 1.0f, cross_col);

        /* Zaratsu Double-Bevel Brushed Titanium Outer Bezel (105° -> 345°, sweep 240°) */
        float bezel_lw = maxf(5.0f, r * 0.055f);
        float bezel_r  = r - bezel_lw * 0.5f;
        api->draw_arc(ctx, cx, cy, bezel_r, bezel_lw + 3.2f * u, 104.0f, 242.0f, md_argb(255, 2, 3, 5), 0u);
        api->draw_arc(ctx, cx, cy, bezel_r, bezel_lw,            105.0f, 240.0f, md_argb(255, 35, 41, 52), 0u);
        api->draw_arc(ctx, cx, cy, r - 0.8f, maxf(1.0f, 1.3f * u), 105.0f, 240.0f, md_argb(128, 232, 240, 250), 0u);
        api->draw_arc(ctx, cx, cy, r - bezel_lw + 0.8f, maxf(0.8f, 1.0f * u), 105.0f, 240.0f, md_argb(68, 146, 160, 180), 0u);

        /* Lower-right stabilizer counter-collar (34° -> 95°) framing the open 3-o'clock portal */
        api->draw_arc(ctx, cx, cy, bezel_r, bezel_lw * 0.62f, 34.0f, 61.0f, md_argb(255, 23, 28, 36), 0u);
        api->draw_arc(ctx, cx, cy, r - bezel_lw * 0.20f, maxf(0.8f, 1.0f * u), 34.0f, 61.0f, md_argb(62, 210, 224, 242), 0u);
        float rad34 = DEG2RAD(34.0f);
        api->draw_line(ctx,
                       cx + cosf(rad34) * (r - bezel_lw * 0.9f), cy + sinf(rad34) * (r - bezel_lw * 0.9f),
                       cx + cosf(rad34) * (r + 1.0f * u),        cy + sinf(rad34) * (r + 1.0f * u),
                       maxf(1.2f, 1.6f * u), md_argb(116, 210, 224, 242));

        /* Dark recessed VFD track groove (105° -> 345°) */
        float track_r = r * 0.868f;
        float track_w = maxf(6.0f, r * 0.080f);
        api->draw_arc(ctx, cx, cy, track_r, track_w, 105.0f, 240.0f, md_argb(235, 18, 22, 30), 0u);

        /* Subtle 35° sapphire crystal sheen highlight in upper-left quadrant */
        safe_elliptical_glow(ctx, api, cx - r * 0.34f, cy - r * 0.38f, r * 0.52f, r * 0.26f, -35.0f,
                             md_argb(12, 220, 236, 255));
    }

    st->need_full = 1;
}

static int akira_88_render_dynamic(void *state_ptr, MiniDashHostCtx *ctx,
                                   const MiniDashHostApi *api, const MiniDashTelemetry *t,
                                   MiniDashRect *dirty_out, int max_dirty) {
    if (!state_ptr || !t || !validate_host_api(api)) return -1;
    Akira88State *st = (Akira88State *)state_ptr;
    AkiraOptions opt;
    AkiraLayout L;
    parse_akira_options(t, &opt);
    compute_layout(t, &L);
    resolve_sprites(st, ctx, api);

    float dt      = clampf((float)(t->dt_ms ? t->dt_ms : 16u) * 0.001f, 0.001f, 0.25f);
    float now_sec = (float)t->now_ms * 0.001f;

    int ble_on     = (t->flags & MD_FLAG_BLE_CONNECTED) != 0u;
    int has_soc    = (t->flags & MD_FLAG_SOC_VALID) != 0u;
    int has_range  = (t->flags & MD_FLAG_RANGE_VALID) != 0u;
    int has_power  = (t->flags & MD_FLAG_POWER_VALID) != 0u;
    int has_volt   = (t->batt_voltage_v > 5.0f);
    int has_speed  = 1;
    int is_chg     = (t->flags & MD_FLAG_CHARGING) != 0u;
    int is_cruise  = (t->flags & MD_FLAG_CRUISE) != 0u;
    int is_fault   = ((t->flags & MD_FLAG_FAULT) != 0u);
    int abs_err    = ((t->flags & MD_FLAG_ABS_FAULT) != 0u);
    int stand_on   = ((t->flags & MD_FLAG_SIDE_STAND) != 0u);
    int hi_beam    = ((t->flags & MD_FLAG_HIGH_BEAM) != 0u);
    int lo_beam    = ((t->flags & MD_FLAG_LOW_BEAM) != 0u);
    int turn_l     = ((t->flags & MD_FLAG_TURN_LEFT) != 0u);
    int turn_r     = ((t->flags & MD_FLAG_TURN_RIGHT) != 0u);
    int tpms_f_ok  = (t->flags & MD_FLAG_TPMS_F_VALID) != 0u;
    int tpms_r_ok  = (t->flags & MD_FLAG_TPMS_R_VALID) != 0u;
    int show_tire  = (t->flags & MD_FLAG_SHOW_TIRE) != 0u;

    float raw_speed = maxf(0.0f, t->speed_kmh);
    float scale_max = maxf(40.0f, t->scale_max_kmh > 10.0f ? t->scale_max_kmh : 100.0f);
    float raw_soc   = has_soc ? clampf((float)t->soc_pct, 0.0f, 100.0f) : 0.0f;
    float raw_power = has_power ? (float)t->power_w : 0.0f;
    int   is_park   = (ble_on && t->gear == 0u && raw_speed < 0.5f);
    int   is_low_soc = has_soc && (t->soc_pct <= 20);
    int   raw_regen  = has_power && (raw_power < -15.0f);

    const AkiraPalette *mode_spec = resolve_mode_spec(&opt, t->driving_mode);
    const AkiraPalette *vis_pal   = resolve_visual_palette(&opt, mode_spec);

    float boost_target = (!raw_regen && !is_park)
        ? clampf(maxf((raw_speed - 62.0f) / 28.0f,
                      has_power ? (raw_power - 3200.0f) / 2200.0f : 0.0f),
                 0.0f, 1.0f)
        : 0.0f;

    /* First-frame instant settle vs smooth critically-damped runtime tracking */
    if (!st->inited) {
        st->smooth_speed     = raw_speed;
        st->smooth_speed_vel = 0.0f;
        st->smooth_power     = raw_power;
        st->smooth_power_vel = 0.0f;
        st->smooth_soc       = raw_soc;
        st->boost_mix        = boost_target;
        st->pal_r            = (float)vis_pal->r;
        st->pal_g            = (float)vis_pal->g;
        st->pal_b            = (float)vis_pal->b;
        st->bright_r         = (float)vis_pal->br;
        st->bright_g         = (float)vis_pal->bg;
        st->bright_b         = (float)vis_pal->bb;
        st->speed_display_int= (int)roundf_a(raw_speed);
        st->power_use_kw     = (fabsf(raw_power) >= 1000.0f);
        init_power_history(st, (has_power && !is_park) ? raw_power : 0.0f);
        st->inited = 1;
    } else {
        step_spring(&st->smooth_speed, &st->smooth_speed_vel, raw_speed, 15.0f, dt, 0.02f, 0.08f);
        if (st->smooth_speed < 0.0f) st->smooth_speed = 0.0f;
        step_spring(&st->smooth_power, &st->smooth_power_vel, raw_power, 13.0f, dt, 1.0f, 5.0f);

        st->smooth_soc = dampf(st->smooth_soc, raw_soc, 8.5f, dt);
        st->boost_mix  = dampf(st->boost_mix, boost_target, 6.5f, dt);

        st->pal_r    = dampf(st->pal_r,    (float)vis_pal->r,  8.0f, dt);
        st->pal_g    = dampf(st->pal_g,    (float)vis_pal->g,  8.0f, dt);
        st->pal_b    = dampf(st->pal_b,    (float)vis_pal->b,  8.0f, dt);
        st->bright_r = dampf(st->bright_r, (float)vis_pal->br, 8.0f, dt);
        st->bright_g = dampf(st->bright_g, (float)vis_pal->bg, 8.0f, dt);
        st->bright_b = dampf(st->bright_b, (float)vis_pal->bb, 8.0f, dt);

        st->speed_display_int = apply_speed_hysteresis(st->speed_display_int, st->smooth_speed, raw_speed);
        st->power_use_kw = st->power_use_kw ? (fabsf(st->smooth_power) >= 900.0f)
                                            : (fabsf(st->smooth_power) >= 1000.0f);

        /* Advance 64-pt phosphor ring buffer (faster decay when parked at 0 W for rapid idle convergence) */
        float step_sec = (is_park && fabsf(st->smooth_power) < 1.0f) ? 0.045f : 0.085f;
        st->hist_timer += dt;
        if (st->hist_timer >= step_sec) {
            st->hist_timer = 0.0f;
            float sample = (has_power && !is_park) ? st->smooth_power : 0.0f;
            push_power_history(st, sample);
        }
    }

    uint8_t pr = clamp_u8(st->pal_r);
    uint8_t pg = clamp_u8(st->pal_g);
    uint8_t pb = clamp_u8(st->pal_b);
    uint8_t br = clamp_u8(st->bright_r);
    uint8_t bg = clamp_u8(st->bright_g);
    uint8_t bb = clamp_u8(st->bright_b);

    int is_regen = has_power && !is_park && (st->smooth_power < -15.0f);
    int any_tire_warn = show_tire && ((tpms_f_ok && (t->front_bar < 1.9f || t->front_bar > 2.9f)) ||
                                      (tpms_r_ok && (t->rear_bar  < 1.9f || t->rear_bar  > 2.9f)));

    /* Pulse alphas only depend on now_sec when an alert is actually active (guarantees 0-dirty idle!) */
    uint8_t alert_a = 255u;
    if (is_low_soc || is_fault || any_tire_warn) {
        float pulse = 0.52f + 0.48f * (0.5f + 0.5f * sinf(now_sec * 7.4f));
        alert_a = clamp_u8(pulse * 255.0f);
    }
    uint8_t low_a   = is_low_soc ? alert_a : 255u;
    uint8_t fault_a = is_fault   ? alert_a : 255u;

    int blink_on = (turn_l || turn_r) ? (((t->now_ms / 380u) & 1u) == 0u) : 0;
    int force    = st->need_full || ((t->flags & MD_FLAG_FORCE_REDRAW) != 0u);
    int dirty_count = 0;
    char buf[64];

    /* ======================== Zone 0: T2 Top Eyebrow Bar ======================== */
    int phone_ok  = (t->flags & MD_FLAG_PHONE_VALID) != 0u;
    int top_bat_ok  = phone_ok || has_soc;
    int top_bat_pct = phone_ok ? (int)t->phone_batt_pct : (has_soc ? (int)roundf_a(st->smooth_soc) : -1);
    int top_bat_chg = phone_ok ? ((t->flags & MD_FLAG_PHONE_CHG) != 0u) : is_chg;
    int rtc_ok      = (t->flags & MD_FLAG_RTC_VALID) != 0u;

    uint32_t k_top = 2166136261u;
    k_top = fnv1a_str(k_top, opt.veh_name);
    k_top = fnv1a_step(k_top, (uint32_t)((ble_on << 16) | (rtc_ok << 15) |
                                         ((rtc_ok ? t->clock_hour : 99u) << 8) |
                                         (rtc_ok ? t->clock_min : 99u)));
    k_top = fnv1a_step(k_top, (uint32_t)((top_bat_ok << 16) | ((top_bat_pct + 2) << 4) | top_bat_chg));
    k_top = fnv1a_step(k_top, (uint32_t)((turn_l << 12) | (turn_r << 11) | (blink_on << 10) |
                                         (is_fault << 9) | (abs_err << 8) | (stand_on << 7) |
                                         (hi_beam << 6) | (lo_beam << 5) | (is_cruise << 4) |
                                         (is_regen << 3) | (is_chg << 2)));
    k_top = fnv1a_step(k_top, (uint32_t)fault_a);

    if (force || k_top != st->key_top) {
        maybe_restore(st, ctx, api, L.z_top);
        safe_set_clip_rect(ctx, api, L.z_top);
        float u  = L.u;
        float cy = L.top_y + L.top_h * 0.50f;

        /* Left: ● BLE · VEH pill + Vehicle Callsign */
        const char *pill_txt = ble_on ? "BLE · VEH" : "GPS · 独立";
        float pill_fs = 12.5f * u;
        float pill_tw = api->measure_text_w(ctx, pill_fs, MD_FONT_BOLD, pill_txt);
        float pill_w  = roundf_a(pill_tw + 24.0f * u);
        float pill_h  = roundf_a(clampf(L.top_h * 0.56f, 20.0f * u, 28.0f * u));
        float pill_r  = roundf_a(3.5f * u);
        api->fill_round_rect(ctx, L.inner_x, cy - pill_h * 0.5f, pill_w, pill_h, pill_r, md_argb(218, 16, 20, 28));
        api->stroke_round_rect(ctx, L.inner_x, cy - pill_h * 0.5f, pill_w, pill_h, pill_r, 1.0f,
                               ble_on ? md_argb(72, 210, 224, 240) : md_argb(142, 78, 168, 255));
        api->fill_circle(ctx, L.inner_x + 8.0f * u, cy, maxf(2.2f, 2.7f * u),
                         ble_on ? md_argb(255, 28, 224, 160) : md_argb(255, 78, 168, 255));
        api->draw_text(ctx, L.inner_x + pill_w * 0.5f + 4.0f * u, cy, pill_fs, MD_FONT_BOLD,
                       MD_ALIGN_CENTER, 1, ble_on ? md_argb(255, 220, 229, 242) : md_argb(255, 110, 192, 255), pill_txt);

        api->draw_text(ctx, L.inner_x + pill_w + roundf_a(12.0f * u), cy, pill_fs, MD_FONT_BOLD,
                       MD_ALIGN_LEFT, 1, md_argb(255, 118, 132, 153), opt.veh_name);

        /* Center: Akira Capsule Emblem + Monospaced Clock */
        if (rtc_ok) snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned)t->clock_hour, (unsigned)t->clock_min);
        else        snprintf(buf, sizeof(buf), "--:--");
        float clk_fs = 20.0f * u; /* FontUiBold22 */
        float clk_w  = api->measure_text_w(ctx, clk_fs, MD_FONT_HEAVY, buf);
        float cap_w  = roundf_a(clampf(L.top_h * 0.44f, 16.0f * u, 24.0f * u));
        float cap_h  = roundf_a(cap_w * 0.44f);
        float cap_g  = roundf_a(9.0f * u);
        float grp_w  = cap_w + cap_g + clk_w;
        float grp_x  = L.inner_x + (L.inner_w - grp_w) * 0.5f;

        draw_akira_capsule_emblem(ctx, api, grp_x + cap_w * 0.5f, cy, cap_w, cap_h, u);
        api->draw_text(ctx, grp_x + cap_w + cap_g, cy, clk_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       md_argb(255, 246, 249, 252), buf);

        /* Turn arrows flanking center clock (only when active) */
        if (turn_l) {
            draw_turn_arrow(ctx, api, grp_x - roundf_a(36.0f * u), cy, -1, blink_on, u);
        }
        if (turn_r) {
            draw_turn_arrow(ctx, api, grp_x + grp_w + roundf_a(36.0f * u), cy, +1, blink_on, u);
        }

        /* Right: Vertical Battery Icon + % + Archive Callsign NT-88 */
        if (top_bat_ok && top_bat_pct >= 0) snprintf(buf, sizeof(buf), "%d%%", top_bat_pct);
        else                                snprintf(buf, sizeof(buf), "--%%");
        uint32_t bat_col = (top_bat_ok && top_bat_pct <= 20) ? md_argb(255, 255, 46, 59)
                                                             : (top_bat_chg ? md_argb(255, 28, 224, 160)
                                                                            : md_argb(255, 207, 217, 232));
        float bat_fs = 16.0f * u;
        api->draw_text(ctx, L.inner_r, cy, bat_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, bat_col, buf);
        float right_cur = L.inner_r - api->measure_text_w(ctx, bat_fs, MD_FONT_BOLD, buf) - roundf_a(8.0f * u);
        draw_vertical_bat_icon(ctx, api, right_cur - 5.0f * u, cy, u,
                               top_bat_ok ? ((float)top_bat_pct * 0.01f) : 0.0f, top_bat_ok, bat_col);
        right_cur -= roundf_a(20.0f * u);

        /* Active status micro-lamps right of center clock (only when active -> zero idle clutter) */
        struct { const char *txt; uint32_t col; } lamps[8];
        int n_lamps = 0;
        if (is_fault)  { lamps[n_lamps].txt = "FAULT";  lamps[n_lamps].col = md_argb(fault_a, 255, 46, 59); ++n_lamps; }
        if (abs_err)   { lamps[n_lamps].txt = "ABS";    lamps[n_lamps].col = md_argb(255, 245, 166, 35);    ++n_lamps; }
        if (stand_on)  { lamps[n_lamps].txt = "STAND";  lamps[n_lamps].col = md_argb(255, 245, 166, 35);    ++n_lamps; }
        if (hi_beam)   { lamps[n_lamps].txt = "HI";     lamps[n_lamps].col = md_argb(255, 56, 189, 248);    ++n_lamps; }
        if (lo_beam)   { lamps[n_lamps].txt = "LO";     lamps[n_lamps].col = md_argb(255, 28, 224, 160);    ++n_lamps; }
        if (is_cruise) { lamps[n_lamps].txt = "CRUISE"; lamps[n_lamps].col = md_argb(255, 56, 189, 248);    ++n_lamps; }
        if (is_regen)  { lamps[n_lamps].txt = "REGEN";  lamps[n_lamps].col = md_argb(255, 28, 224, 160);    ++n_lamps; }
        if (is_chg)    { lamps[n_lamps].txt = "CHG";    lamps[n_lamps].col = md_argb(255, 28, 224, 160);    ++n_lamps; }

        float lamp_x = grp_x + grp_w + roundf_a((turn_r ? 62.0f : 16.0f) * u);
        float max_lamp_r = right_cur - roundf_a(74.0f * u);
        float lh = roundf_a(pill_h * 0.86f);
        for (int i = 0; i < n_lamps; ++i) {
            float ltw = api->measure_text_w(ctx, 12.0f * u, MD_FONT_HEAVY, lamps[i].txt);
            float lw  = roundf_a(ltw + 14.0f * u);
            if (lamp_x + lw > max_lamp_r) break;
            api->fill_round_rect(ctx, lamp_x, cy - lh * 0.5f, lw, lh, 3.0f * u, md_argb(230, 10, 12, 18));
            api->stroke_round_rect(ctx, lamp_x, cy - lh * 0.5f, lw, lh, 3.0f * u, 1.1f, lamps[i].col);
            api->draw_text(ctx, lamp_x + lw * 0.5f, cy, 12.0f * u, MD_FONT_HEAVY,
                           MD_ALIGN_CENTER, 1, lamps[i].col, lamps[i].txt);
            lamp_x += lw + roundf_a(7.0f * u);
        }

        /* Archive Callsign NT-88 */
        if (right_cur - 60.0f * u > lamp_x) {
            api->draw_line(ctx, right_cur, cy - pill_h * 0.34f, right_cur, cy + pill_h * 0.34f,
                           1.0f, md_argb(52, 186, 200, 220));
            api->draw_text(ctx, right_cur - roundf_a(10.0f * u), cy, pill_fs, MD_FONT_BOLD,
                           MD_ALIGN_RIGHT, 1, md_argb(184, 154, 168, 188), "NT-88");
        }

        safe_reset_clip(ctx, api);
        st->key_top = k_top;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_top);
    }

    /* ======================== Zones 1 & 2: Left & Right Kaneda Crimson Lacquer Lips ======================== */
    uint32_t k_lips = 2166136261u;
    k_lips = fnv1a_step(k_lips, float_bits(st->boost_mix));
    k_lips = fnv1a_step(k_lips, (uint32_t)((mode_spec->id << 16) | (is_fault << 8) | fault_a));

    if (force || k_lips != st->key_lips) {
        maybe_restore(st, ctx, api, L.z_lip_l);
        safe_set_clip_rect(ctx, api, L.z_lip_l);
        draw_kaneda_lip(ctx, api, &L, 0, mode_spec->id, st->boost_mix, is_fault, fault_a);
        safe_reset_clip(ctx, api);

        maybe_restore(st, ctx, api, L.z_lip_r);
        safe_set_clip_rect(ctx, api, L.z_lip_r);
        draw_kaneda_lip(ctx, api, &L, 1, mode_spec->id, st->boost_mix, is_fault, fault_a);
        safe_reset_clip(ctx, api);

        st->key_lips = k_lips;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_lip_l);
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_lip_r);
    }

    /* ======================== Zone 3: Eccentric 240-Deg Open Chronograph Bezel ======================== */
    uint32_t k_dial = 2166136261u;
    k_dial = fnv1a_step(k_dial, float_bits(st->smooth_speed));
    k_dial = fnv1a_step(k_dial, float_bits(st->boost_mix));
    k_dial = fnv1a_step(k_dial, (uint32_t)st->speed_display_int);
    k_dial = fnv1a_step(k_dial, float_bits(scale_max));
    k_dial = fnv1a_step(k_dial, (uint32_t)((pr << 16) | (pg << 8) | pb));
    k_dial = fnv1a_step(k_dial, (uint32_t)((br << 16) | (bg << 8) | bb));
    k_dial = fnv1a_step(k_dial, (uint32_t)((mode_spec->id << 20) | (vis_pal->id << 16) | (t->gear << 12) |
                                           (ble_on << 10) | (is_park << 9) | (is_cruise << 8) |
                                           (is_fault << 7) | (opt.hide_leading_zeros << 6)));
    k_dial = fnv1a_step(k_dial, (uint32_t)fault_a);

    if (force || k_dial != st->key_dial) {
        maybe_restore(st, ctx, api, L.z_dial_top);
        maybe_restore(st, ctx, api, L.z_dial_mid);
        maybe_restore(st, ctx, api, L.z_dial_bot);
        safe_set_clip_rect(ctx, api, L.z_dial_clip);

        draw_zone_dial(ctx, api, st, &L, &opt, mode_spec, vis_pal, t,
                       scale_max, has_speed, ble_on, is_park, is_cruise, is_fault, fault_a,
                       pr, pg, pb, br, bg, bb);

        safe_reset_clip(ctx, api);
        st->key_dial = k_dial;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_dial_top);
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_dial_mid);
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_dial_bot);
    }

    /* ======================== Zone 4: 3-Layer Bidirectional Light-Trail Horizon ======================== */
    int has_wisps = (has_power && !is_park && st->smooth_power > 15.0f);
    uint32_t k_trail = 2166136261u;
    k_trail = fnv1a_step(k_trail, float_bits((has_power && !is_park) ? st->smooth_power : 0.0f));
    k_trail = fnv1a_step(k_trail, float_bits(st->boost_mix));
    k_trail = fnv1a_step(k_trail, has_wisps ? float_bits(now_sec) : 0u);
    k_trail = fnv1a_step(k_trail, has_wisps ? float_bits(st->smooth_speed) : 0u);
    k_trail = fnv1a_step(k_trail, (uint32_t)((pr << 16) | (pg << 8) | pb));
    k_trail = fnv1a_step(k_trail, (uint32_t)((br << 16) | (bg << 8) | bb));
    k_trail = fnv1a_step(k_trail, (uint32_t)((mode_spec->id << 16) | (vis_pal->id << 12) |
                                             (has_power << 9) | (is_park << 8) | (is_regen << 7)));

    if (force || k_trail != st->key_trail) {
        maybe_restore(st, ctx, api, L.z_trail);
        safe_set_clip_rect(ctx, api, L.z_trail);

        draw_zone_trail(ctx, api, st, &L, mode_spec, vis_pal,
                        has_power, is_park, is_regen, pr, pg, pb, br, bg, bb, now_sec);

        safe_reset_clip(ctx, api);
        st->key_trail = k_trail;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_trail);
    }

    /* ======================== Zone 5: Energy / Range / 16-Seg SOC ======================== */
    int rng_q    = has_range ? (int)roundf_a(t->range_km) : -1;
    int volt_q10 = has_volt  ? (int)roundf_a(t->batt_voltage_v * 10.0f) : -1;
    int amp_q10  = (int)roundf_a(t->batt_current_a * 10.0f);

    uint32_t k_energy = 2166136261u;
    k_energy = fnv1a_step(k_energy, has_soc ? float_bits(st->smooth_soc) : 0xFFFFFFFFu);
    k_energy = fnv1a_step(k_energy, (uint32_t)(rng_q + 10));
    k_energy = fnv1a_step(k_energy, (uint32_t)((volt_q10 + 10) << 16) ^ (uint32_t)(amp_q10 + 10000));
    k_energy = fnv1a_step(k_energy, (uint32_t)((has_soc << 14) | (has_range << 13) | (has_volt << 12) |
                                               (is_low_soc << 11) | (is_chg << 10) | (is_regen << 9) | low_a));
    k_energy = fnv1a_step(k_energy, (uint32_t)((pr << 16) | (pg << 8) | pb));

    if (force || k_energy != st->key_energy) {
        maybe_restore(st, ctx, api, L.z_energy);
        safe_set_clip_rect(ctx, api, L.z_energy);

        draw_zone_energy(ctx, api, st, &L, t, has_range, has_soc, has_volt,
                         is_low_soc, is_chg, is_regen, low_a, pr, pg, pb);

        safe_reset_clip(ctx, api);
        st->key_energy = k_energy;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_energy);
    }

    /* ======================== Zone 6: Trip Distance + Avg / Max Speed ======================== */
    int trip_q10 = (int)roundf_a(maxf(0.0f, t->trip_km) * 10.0f);
    int avg_i    = (int)roundf_a(maxf(0.0f, t->avg_speed_kmh));
    int max_i    = (int)roundf_a(maxf(0.0f, maxf(t->max_speed_kmh, has_speed ? st->smooth_speed : 0.0f)));

    uint32_t k_trip = 2166136261u;
    k_trip = fnv1a_step(k_trip, (uint32_t)trip_q10);
    k_trip = fnv1a_step(k_trip, (uint32_t)((avg_i << 16) | (max_i & 0xFFFF)));

    if (force || k_trip != st->key_trip) {
        maybe_restore(st, ctx, api, L.z_trip);
        safe_set_clip_rect(ctx, api, L.z_trip);

        draw_zone_trip(ctx, api, &L, t, st->smooth_speed, has_speed);

        safe_reset_clip(ctx, api);
        st->key_trip = k_trip;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_trip);
    }

    /* ======================== Zone 7: Real-Time Power + 64-Pt Oscilloscope ======================== */
    uint32_t k_power = 2166136261u;
    k_power = fnv1a_step(k_power, has_power ? float_bits(st->smooth_power) : 0xFFFFFFFFu);
    k_power = fnv1a_step(k_power, (uint32_t)(ble_on ? t->peak_power_w + 100000 : 0));
    k_power = fnv1a_step(k_power, (uint32_t)(ble_on ? t->power_w + 100000 : 0));
    k_power = fnv1a_step(k_power, st->hist_hash);
    k_power = fnv1a_step(k_power, (uint32_t)((pr << 16) | (pg << 8) | pb));
    k_power = fnv1a_step(k_power, (uint32_t)((br << 16) | (bg << 8) | bb));
    k_power = fnv1a_step(k_power, (uint32_t)((mode_spec->id << 8) | (st->power_use_kw << 4) |
                                             (is_regen << 3) | (opt.hide_scope << 2) | (has_power << 1) | ble_on));

    if (force || k_power != st->key_power) {
        maybe_restore(st, ctx, api, L.z_power);
        safe_set_clip_rect(ctx, api, L.z_power);

        draw_zone_power(ctx, api, st, &L, &opt, mode_spec, t,
                        has_power, ble_on, is_regen, pr, pg, pb, br, bg, bb);

        safe_reset_clip(ctx, api);
        st->key_power = k_power;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_power);
    }

    /* ======================== Zone 8: Twin-Rotor 2WD TPMS Blueprint ======================== */
    int f_bar_q = tpms_f_ok ? (int)roundf_a(t->front_bar * 10.0f) : -1;
    int r_bar_q = tpms_r_ok ? (int)roundf_a(t->rear_bar  * 10.0f) : -1;
    int f_tmp_q = tpms_f_ok ? (int)t->front_temp_c : -999;
    int r_tmp_q = tpms_r_ok ? (int)t->rear_temp_c  : -999;

    uint32_t k_tpms = 2166136261u;
    k_tpms = fnv1a_step(k_tpms, (uint32_t)((show_tire << 24) | ((f_bar_q + 5) << 12) | (r_bar_q + 5)));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)(((f_tmp_q + 200) << 16) ^ (r_tmp_q + 200)));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)((pr << 16) | (pg << 8) | pb));
    k_tpms = fnv1a_step(k_tpms, (uint32_t)(any_tire_warn ? alert_a : 255u));

    if (force || k_tpms != st->key_tpms) {
        maybe_restore(st, ctx, api, L.z_tpms);
        safe_set_clip_rect(ctx, api, L.z_tpms);

        if (show_tire) {
            draw_zone_tpms(ctx, api, &L, t, tpms_f_ok, tpms_r_ok, alert_a, pr, pg, pb);
        }

        safe_reset_clip(ctx, api);
        st->key_tpms = k_tpms;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_tpms);
    }

    /* ======================== Zone 9: T3 Bottom Engineering Bus ======================== */
    int odo_i   = (int)roundf_a(maxf(0.0f, t->odo_km));
    int mot_ok  = (t->motor_temp_c > -80);
    int mot_i   = mot_ok ? (int)t->motor_temp_c : -999;
    int bat_ok  = (t->batt_temp_c > -39.5f);
    int bat_i   = bat_ok ? (int)roundf_a(t->batt_temp_c) : -999;
    int vdf_ok  = ((t->flags & MD_FLAG_VDIFF_VALID) != 0u) || (t->batt_vdiff_v > 0.0005f);
    int vdf_mv  = vdf_ok ? (int)roundf_a((t->batt_vdiff_v > 5.0f) ? t->batt_vdiff_v : (t->batt_vdiff_v * 1000.0f)) : -1;
    int dur_m   = (t->trip_duration_sec >= 0) ? (t->trip_duration_sec / 60) : -1;
    int hdg_ok  = (t->flags & MD_FLAG_HDG_VALID) != 0u;
    int hdg_deg = hdg_ok ? (((t->heading_deg % 360) + 360) % 360) : -1;

    uint32_t k_bot = 2166136261u;
    k_bot = fnv1a_step(k_bot, (uint32_t)odo_i);
    k_bot = fnv1a_step(k_bot, (uint32_t)(((mot_i + 300) << 16) ^ (bat_i + 300)));
    k_bot = fnv1a_step(k_bot, (uint32_t)(((vdf_mv + 5) << 16) ^ (dur_m + 5)));
    k_bot = fnv1a_step(k_bot, (uint32_t)(hdg_deg + 2));
    k_bot = fnv1a_step(k_bot, (uint32_t)((pr << 16) | (pg << 8) | pb));

    if (force || k_bot != st->key_bot) {
        maybe_restore(st, ctx, api, L.z_bot);
        safe_set_clip_rect(ctx, api, L.z_bot);
        float u    = L.u;
        float cy   = L.bot_y + L.bot_h * 0.54f;
        float colw = L.inner_w / 5.0f;

        char v0[32], v1[40], v2[32], v3[32], v4[32];
        snprintf(v0, sizeof(v0), "%d km", odo_i);

        char ms[16], bs[16];
        if (mot_ok) snprintf(ms, sizeof(ms), "%d°", mot_i); else snprintf(ms, sizeof(ms), "--");
        if (bat_ok) snprintf(bs, sizeof(bs), "%d°", bat_i); else snprintf(bs, sizeof(bs), "--");
        snprintf(v1, sizeof(v1), "%s / %s", ms, bs);

        uint32_t vdf_col = md_argb(255, 100, 111, 128);
        if (vdf_ok && vdf_mv >= 0) {
            snprintf(v2, sizeof(v2), "Δ%dmV", vdf_mv);
            if (vdf_mv <= 20)      vdf_col = md_argb(255, 46, 230, 184);
            else if (vdf_mv <= 45) vdf_col = md_argb(255, 92, 184, 255);
            else if (vdf_mv <= 75) vdf_col = md_argb(255, 232, 168, 73);
            else                   vdf_col = md_argb(255, 255, 46, 59);
        } else {
            snprintf(v2, sizeof(v2), "--");
        }

        format_duration_zh(v3, sizeof(v3), t->trip_duration_sec);
        if (hdg_ok) snprintf(v4, sizeof(v4), "%d° %s", hdg_deg, compass_dir_zh(hdg_deg));
        else        snprintf(v4, sizeof(v4), "--");

        const char *lbls[5] = { "总里程", "电机/电池", "电芯压差", "时长", "航向" };
        const char *vals[5] = { v0, v1, v2, v3, v4 };
        const uint32_t lbl_col = md_argb(255, 118, 132, 153);
        const uint32_t val_col = md_argb(255, 220, 228, 240);
        float lbl_fs = 12.5f * u;
        float val_fs = 15.5f * u;

        for (int i = 0; i < 4; ++i) {
            float cx = L.inner_x + colw * (float)i;
            api->draw_text(ctx, cx, cy, lbl_fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1, lbl_col, lbls[i]);
            float lw = api->measure_text_w(ctx, lbl_fs, MD_FONT_BOLD, lbls[i]);
            api->draw_text(ctx, cx + lw + roundf_a(7.0f * u), cy, val_fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                           (i == 2) ? vdf_col : val_col, vals[i]);
        }

        /* Last item (Heading) right-aligned with rotated micro-compass arrow */
        float vw = api->measure_text_w(ctx, val_fs, MD_FONT_BOLD, vals[4]);
        api->draw_text(ctx, L.inner_r, cy, val_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, val_col, vals[4]);
        if (hdg_ok) {
            float comp_x = L.inner_r - vw - roundf_a(12.0f * u);
            draw_micro_compass_arrow(ctx, api, comp_x, cy, maxf(4.5f, 5.5f * u),
                                     (float)hdg_deg, rgb_a(pr, pg, pb, 255u));
            api->draw_text(ctx, comp_x - roundf_a(10.0f * u), cy, lbl_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                           lbl_col, lbls[4]);
        } else {
            api->draw_text(ctx, L.inner_r - vw - roundf_a(8.0f * u), cy, lbl_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                           lbl_col, lbls[4]);
        }

        safe_reset_clip(ctx, api);
        st->key_bot = k_bot;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_bot);
    }

    st->need_full = 0;
    return dirty_count;
}

static void akira_88_render_full(void *state_ptr, MiniDashHostCtx *ctx,
                                 const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    Akira88State *st = (Akira88State *)state_ptr;
    akira_88_render_static(st, ctx, api, t);
    st->skip_restore = 1;
    akira_88_render_dynamic(st, ctx, api, t, NULL, 0);
    st->skip_restore = 0;
}

static const MiniDashThemePlugin kAkira88Plugin = {
    MINIDASH_PLUGIN_ABI_VERSION,
    "akira_88",
    "阿基拉 1988 · 曜红光轨",
    (uint32_t)sizeof(Akira88State),
    akira_88_init,
    akira_88_render_static,
    akira_88_render_dynamic,
    akira_88_render_full
};

MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver) {
    if (host_abi_ver != MINIDASH_PLUGIN_ABI_VERSION) {
        return NULL;
    }
    return &kAkira88Plugin;
}
