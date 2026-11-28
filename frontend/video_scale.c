#include "video_scale.h"

#include <string.h>

typedef uint32_t __attribute__((may_alias)) video_scale_pair_t;

static uint16_t read_pixel(const uint8_t *row, int x, video_scale_format_t format) {
    if (format == VIDEO_SCALE_XRGB8888) {
        uint32_t p;
        memcpy(&p, row + (size_t)x * 4, sizeof(p));
        return (uint16_t)(((p >> 8) & 0xf800) | ((p >> 5) & 0x07e0) | ((p >> 3) & 0x001f));
    }
    uint16_t p;
    memcpy(&p, row + (size_t)x * 2, sizeof(p));
    if (format == VIDEO_SCALE_RGB565) return p;
    return (uint16_t)(((p & 0x7fe0) << 1) | (p & 0x001f));
}

/* One destination row of an exact 2x/3x/4x RGB565 scale: each pair of source
 * pixels is emitted as the replication pattern. line is 8-byte aligned. */
static void build_exact_line(uint16_t *line, const uint8_t *srow, int src_w, int factor) {
    int x = 0;
    video_scale_pair_t *pairs = (video_scale_pair_t *)line;
    for (; x + 1 < src_w; x += 2) {
        uint16_t p[2];
        memcpy(p, srow + (size_t)x * 2u, sizeof(p));
        int o = x * factor;
        uint32_t p0p0 = p[0] | ((uint32_t)p[0] << 16);
        uint32_t p1p1 = p[1] | ((uint32_t)p[1] << 16);
        pairs[o / 2] = p0p0;
        if (factor == 2) {
            pairs[o / 2 + 1] = p1p1;
        } else if (factor == 3) {
            pairs[o / 2 + 1] = p[0] | ((uint32_t)p[1] << 16);
            pairs[o / 2 + 2] = p1p1;
        } else {
            pairs[o / 2 + 1] = p0p0;
            pairs[o / 2 + 2] = p1p1;
            pairs[o / 2 + 3] = p1p1;
        }
    }
    if (x < src_w) {
        uint16_t p;
        memcpy(&p, srow + (size_t)x * 2u, sizeof(p));
        for (int n = 0; n < factor; n++) line[x * factor + n] = p;
    }
}

bool video_scale_init(video_scale_t *ctx, int src_w, int src_h, int dst_w, int max_game_h) {
    if (!ctx || src_w < 1 || src_h < 1 || dst_w < 1 || max_game_h < 1 ||
        dst_w > VIDEO_SCALE_MAX_WIDTH || max_game_h > VIDEO_SCALE_MAX_HEIGHT ||
        src_w > VIDEO_SCALE_MAX_WIDTH || src_h > VIDEO_SCALE_MAX_HEIGHT) return false;
    ctx->src_w = src_w;
    ctx->src_h = src_h;
    ctx->dst_w = dst_w;
    ctx->grid = VIDEO_GRID_OFF;
    ctx->max_game_h = max_game_h;
    int h = (int)((int64_t)src_h * dst_w / src_w);
    int w = dst_w;
    if (h > max_game_h) {
        h = max_game_h;
        w = (int)((int64_t)src_w * h / src_h);
        if (w < 1) w = 1;
        if (w > dst_w) w = dst_w;
    }
    ctx->draw_w = w;
    ctx->draw_x0 = (dst_w - w) / 2;
    ctx->game_h = h < 1 ? 1 : h;
    for (int x = 0; x < w; x++) ctx->xmap[x] = (int)((int64_t)x * src_w / w);
    for (int y = 0; y < ctx->game_h; y++) ctx->ymap[y] = (int)((int64_t)y * src_h / ctx->game_h);
    return true;
}

void video_scale_set_grid(video_scale_t *ctx, video_grid_t grid) {
    ctx->grid = grid < VIDEO_GRID_MODES ? grid : VIDEO_GRID_OFF;
}

int video_scale_grid_factor(const video_scale_t *ctx, video_scale_format_t format) {
    if (format != VIDEO_SCALE_RGB565 || ctx->draw_x0 != 0 || ctx->draw_w % ctx->src_w != 0) return 0;
    int factor = ctx->draw_w / ctx->src_w;
    if (factor < 3 || factor > 4 || ctx->game_h != ctx->src_h * factor) return 0;
    return factor;
}

/* ---- pixel grid ---- */

#define GRID_MASK_HALF 0x7BEF7BEFu   /* per-channel mask after >> 1 */
#define GRID_MASK_QUARTER 0x39E739E7u /* per-channel mask after >> 2 */

/* 75% and 50% brightness of one RGB565 pixel. */
static uint16_t grid_75(uint16_t p) { return (uint16_t)(p - ((p >> 2) & 0x39E7)); }
static uint16_t grid_50(uint16_t p) { return (uint16_t)((p >> 1) & 0x7BEF); }

/* The same for two pixels at a time; n is even or the last pixel is left to the caller. */
static void grid_darken_row(uint16_t *line, int n, bool half) {
    video_scale_pair_t *pairs = (video_scale_pair_t *)line;
    for (int i = 0; i < n / 2; i++) {
        uint32_t v = pairs[i];
        pairs[i] = half ? (v >> 1) & GRID_MASK_HALF : v - ((v >> 2) & GRID_MASK_QUARTER);
    }
    if (n & 1) line[n - 1] = half ? grid_50(line[n - 1]) : grid_75(line[n - 1]);
}

/* Row kinds inside one block of factor rows. */
enum { GRID_PLAIN, GRID_GAP, GRID_ROUND };

/* Kind of each row of a block. The last row is the gap. With dots at 4x the
 * first and the last lit row also lose their corner pixels. */
static void grid_row_kinds(video_grid_t mode, int factor, uint8_t kinds[4]) {
    for (int r = 0; r < factor; r++) kinds[r] = GRID_PLAIN;
    kinds[factor - 1] = GRID_GAP;
    if (mode == VIDEO_GRID_DOTS && factor == 4) kinds[0] = kinds[2] = GRID_ROUND;
}

/* Derives the plain line (gap column darkened) from the undarkened one. */
static void grid_plain_line(uint16_t *out, const uint16_t *base, int src_w, int factor, bool dots) {
    memcpy(out, base, (size_t)src_w * (size_t)factor * sizeof(*out));
    for (int x = 0; x < src_w; x++) {
        uint16_t *gap = &out[x * factor + factor - 1];
        *gap = dots ? grid_50(*gap) : grid_75(*gap);
    }
}

/* Adds the rounded corners: the first and last lit pixel of each block. */
static void grid_round_line(uint16_t *out, const uint16_t *plain, int src_w, int factor) {
    memcpy(out, plain, (size_t)src_w * (size_t)factor * sizeof(*out));
    for (int x = 0; x < src_w; x++) {
        out[x * factor] = grid_75(out[x * factor]);
        out[x * factor + factor - 2] = grid_75(out[x * factor + factor - 2]);
    }
}

static bool render_grid(const video_scale_t *ctx, const uint8_t *src, size_t pitch, uint8_t *out,
                        size_t dst_stride, int factor) {
    uint16_t base[VIDEO_SCALE_MAX_WIDTH] __attribute__((aligned(8)));
    uint16_t plain[VIDEO_SCALE_MAX_WIDTH] __attribute__((aligned(8)));
    uint16_t rounded[VIDEO_SCALE_MAX_WIDTH] __attribute__((aligned(8)));
    uint16_t gap[VIDEO_SCALE_MAX_WIDTH] __attribute__((aligned(8)));
    const bool dots = ctx->grid == VIDEO_GRID_DOTS;
    const uint16_t *lines[3] = { plain, gap, rounded };
    uint8_t kinds[4];
    grid_row_kinds(ctx->grid, factor, kinds);
    for (int sy = 0; sy < ctx->src_h; sy++) {
        build_exact_line(base, src + (size_t)sy * pitch, ctx->src_w, factor);
        grid_plain_line(plain, base, ctx->src_w, factor, dots);
        memcpy(gap, base, (size_t)ctx->dst_w * sizeof(*gap));
        grid_darken_row(gap, ctx->dst_w, dots);
        if (dots && factor == 4) grid_round_line(rounded, plain, ctx->src_w, factor);
        for (int r = 0; r < factor; r++)
            memcpy(out + (size_t)(sy * factor + r) * dst_stride * 2u, lines[kinds[r]],
                   (size_t)ctx->dst_w * sizeof(uint16_t));
    }
    return true;
}

bool video_scale_render(const video_scale_t *ctx, const void *src, size_t pitch,
                        video_scale_format_t format, void *dst, size_t dst_stride) {
    if (!ctx || !src || !dst || ctx->src_w < 1 || ctx->src_h < 1 || ctx->draw_w < 1 ||
        ctx->draw_w > ctx->dst_w || ctx->dst_w > VIDEO_SCALE_MAX_WIDTH ||
        ctx->game_h < 1 || ctx->game_h > VIDEO_SCALE_MAX_HEIGHT || dst_stride < (size_t)ctx->dst_w ||
        (format != VIDEO_SCALE_RGB565 && format != VIDEO_SCALE_RGB1555 && format != VIDEO_SCALE_XRGB8888)) return false;
    size_t bpp = format == VIDEO_SCALE_XRGB8888 ? 4u : 2u;
    if ((size_t)ctx->src_w > SIZE_MAX / bpp || pitch < (size_t)ctx->src_w * bpp ||
        ((size_t)ctx->src_h > 1u && pitch > SIZE_MAX / (size_t)ctx->src_h) ||
        dst_stride > SIZE_MAX / 2u / (size_t)ctx->game_h) return false;

    const uint8_t *bytes = (const uint8_t *)src;
    uint8_t *out = (uint8_t *)dst;
    int grid_factor = ctx->grid != VIDEO_GRID_OFF ? video_scale_grid_factor(ctx, format) : 0;
    if (grid_factor) return render_grid(ctx, bytes, pitch, out, dst_stride, grid_factor);
    uint16_t line[VIDEO_SCALE_MAX_WIDTH] __attribute__((aligned(8)));
    int last_sy = -1;
    for (int y = 0; y < ctx->game_h; y++) {
        int sy = ctx->ymap[y];
        uint8_t *drow = out + (size_t)y * dst_stride * 2u;
        if (sy != last_sy) {
            memset(line, 0, (size_t)ctx->dst_w * sizeof(*line));
            const uint8_t *srow = bytes + (size_t)sy * pitch;
            /* Preserve the existing 320 -> 480 RGB565 row specialization. */
            if (format == VIDEO_SCALE_RGB565 && ctx->draw_x0 == 0 && ctx->src_w % 4 == 0 &&
                ctx->draw_w * 2 == ctx->src_w * 3) {
                for (int x = 0; x < ctx->src_w; x += 4) {
                    uint16_t s[4];
                    memcpy(s, srow + (size_t)x * 2u, sizeof(s));
                    line[x * 3 / 2] = s[0]; line[x * 3 / 2 + 1] = s[0];
                    line[x * 3 / 2 + 2] = s[1]; line[x * 3 / 2 + 3] = s[2];
                    line[x * 3 / 2 + 4] = s[2]; line[x * 3 / 2 + 5] = s[3];
                }
            } else if (format == VIDEO_SCALE_RGB565 && ctx->draw_x0 == 0 &&
                       ctx->draw_w % ctx->src_w == 0 && ctx->draw_w / ctx->src_w >= 2 &&
                       ctx->draw_w / ctx->src_w <= 4) {
                build_exact_line(line, srow, ctx->src_w, ctx->draw_w / ctx->src_w);
            } else if (format == VIDEO_SCALE_RGB565 && ctx->draw_w % 2 == 0 &&
                       ctx->draw_x0 % 2 == 0) {
                /* Mapped RGB565 fallback: retain two destination pixels per store. */
                video_scale_pair_t *pairs = (video_scale_pair_t *)(line + ctx->draw_x0);
                for (int x = 0; x < ctx->draw_w; x += 2) {
                    uint16_t p[2];
                    memcpy(&p[0], srow + (size_t)ctx->xmap[x] * 2u, sizeof(p[0]));
                    memcpy(&p[1], srow + (size_t)ctx->xmap[x + 1] * 2u, sizeof(p[1]));
                    pairs[x / 2] = p[0] | ((uint32_t)p[1] << 16);
                }
            } else {
                for (int x = 0; x < ctx->draw_w; x++)
                    line[ctx->draw_x0 + x] = read_pixel(srow, ctx->xmap[x], format);
            }
            last_sy = sy;
        }
        /* memcpy is valid for aligned and unaligned targets and leaves stride padding intact. */
        memcpy(drow, line, (size_t)ctx->dst_w * sizeof(*line));
    }
    return true;
}
