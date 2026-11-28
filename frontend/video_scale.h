#ifndef VIDEO_SCALE_H
#define VIDEO_SCALE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VIDEO_SCALE_MAX_WIDTH 1024
#define VIDEO_SCALE_MAX_HEIGHT 2048

typedef enum {
    VIDEO_SCALE_RGB565,
    VIDEO_SCALE_RGB1555,
    VIDEO_SCALE_XRGB8888
} video_scale_format_t;

/* Pixel grid look for exact integer scales: the last row and column of every
 * scaled pixel block are darkened, like the gaps of an LCD. */
typedef enum {
    VIDEO_GRID_OFF,
    VIDEO_GRID_LCD,    /* thin gaps at 75% brightness */
    VIDEO_GRID_DOTS,   /* deeper gaps (50%), and with 4x blocks rounded corners */
    VIDEO_GRID_MODES
} video_grid_t;

typedef struct {
    int src_w, src_h;
    video_grid_t grid;
    int dst_w, max_game_h;
    int draw_w, draw_x0, game_h;
    int xmap[VIDEO_SCALE_MAX_WIDTH];
    int ymap[VIDEO_SCALE_MAX_HEIGHT];
} video_scale_t;

/* Width-fit scaler with the frontend's integer aspect and nearest maps. */
bool video_scale_init(video_scale_t *ctx, int src_w, int src_h, int dst_w, int max_game_h);

/* Chooses the grid look for later renders. video_scale_init resets it to off. */
void video_scale_set_grid(video_scale_t *ctx, video_grid_t grid);

/* The integer factor (3 or 4) a grid can be drawn at for this geometry and
 * format, or 0 when it cannot (2x has no room for gaps; mapped scales and
 * the other pixel formats are left as they are). A render with a grid set on a
 * geometry that returns 0 draws without one. */
int video_scale_grid_factor(const video_scale_t *ctx, video_scale_format_t format);

/* dst_stride and pitch are in pixels and bytes respectively. Renders only the
 * game_h rows and dst_w pixels within each destination stride. */
bool video_scale_render(const video_scale_t *ctx, const void *src, size_t pitch,
                        video_scale_format_t format, void *dst, size_t dst_stride);

#endif
