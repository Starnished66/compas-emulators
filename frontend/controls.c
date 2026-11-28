#include "controls.h"

#include "glyph5x7.h"
#include "libretro.h"

#include <math.h>
#include <string.h>

#define COLOR_PANEL 0x18E3
#define COLOR_DPAD 0x39E7
#define COLOR_DPAD_ARM 0x6B4D
#define COLOR_BUTTON_FACE 0xA145
#define COLOR_BUTTON_META 0x6B4D

/* The reference layout, in pixels of a 480 wide screen with a 432 row picture.
 * Lengths below are scaled by one factor to fit the real screen. */
#define REF_W 480
#define REF_MARGIN_L 20            /* D-pad, L bar */
#define REF_MARGIN_R 18            /* A, R bar */
#define REF_DPAD_CELL 73
#define REF_DPAD_Y 34              /* below the picture */
#define REF_BUTTON 110
#define REF_A_Y 18
#define REF_B_Y 160
#define REF_B_DX 52                /* B's left edge is this far left of A's */
#define REF_FACE_BOTTOM (REF_B_Y + REF_BUTTON)
#define REF_DIAMOND 70             /* X/Y diamond: four of these squares around one point */
#define REF_PILL_W 150
#define REF_PILL_H 52
#define REF_PILL_GAP 40
#define REF_PILL_TOP_GAP 16        /* below the lowest round button */
#define REF_PILL_BOTTOM_GAP 24     /* above the screen edge */
#define REF_FACE_BOTTOM_GAP 18
#define REF_BAR_H 40
#define REF_BAR_TOP 8
#define REF_BAR_BAND 48            /* rows the L/R bars take above the rest */
#define REF_BAR_GAP 20             /* between L and R */
#define REF_CORNER_W 110
#define REF_CORNER_H 60
#define REF_MENU_W 240
#define REF_MENU_H 200
#define REF_PICTURE_H 432
/* The pill row needs at least this fraction of the scale a corner layout would get, else corners. */
#define PILL_MIN_PERCENT 85
#define HINT_MAX_SCALE 2           /* keeps a hint to a few hundred pixels */

void fill_rect(canvas_t * c, int x0, int y0, int x1, int y1, uint16_t color) {
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < c->h; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < c->w; x++) c->px[(size_t) y * c->w + x] = color;
}

void fill_circle(canvas_t * c, int cx, int cy, int r, uint16_t color) {
    for (int dy = -r; dy <= r; dy++) {
        int half = (int) sqrt((double) (r * r - dy * dy));
        fill_rect(c, cx - half, cy + dy, cx + half + 1, cy + dy + 1, color);
    }
}

/* Halfway toward white on a dark pixel, toward black on a light one, so the same
 * mark shows over any picture without a fixed colour. */
static void tint_rect(canvas_t * c, int x0, int y0, int x1, int y1) {
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < c->h; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < c->w; x++) {
            uint16_t * p = &c->px[(size_t) y * c->w + x];
            uint16_t v = *p;
            *p = (v & 0x07E0) >= 0x0400 ? (uint16_t) ((v >> 1) & 0x7BEF)
                                        : (uint16_t) (((v >> 1) & 0x7BEF) + 0x7BEF);
        }
}

static void text_at(canvas_t * c, int cx, int cy, const char * text, int scale, uint16_t color, bool tint) {
    int width = (int) strlen(text) * GLYPH5X7_CELL_W * scale - GLYPH5X7_SPACING * scale;
    int x0 = cx - width / 2, y0 = cy - GLYPH5X7_ROWS * scale / 2;
    for (; *text; text++, x0 += GLYPH5X7_CELL_W * scale) {
        const uint8_t * rows = glyph5x7_rows(*text);
        for (int row = 0; row < GLYPH5X7_ROWS; row++)
            for (int col = 0; col < GLYPH5X7_COLS; col++)
                if (rows[row] & (1u << (GLYPH5X7_COLS - 1 - col))) {
                    int x = x0 + col * scale, y = y0 + row * scale;
                    if (tint) tint_rect(c, x, y, x + scale, y + scale);
                    else fill_rect(c, x, y, x + scale, y + scale, color);
                }
    }
}

void draw_text(canvas_t * c, int cx, int cy, const char * text, int scale, uint16_t color) {
    text_at(c, cx, cy, text, scale, color, false);
}

int text_fit_scale(int w, int h, int chars) {
    int by_height = h * 55 / 100 / GLYPH5X7_ROWS;
    int by_width = w * 85 / 100 / (chars * GLYPH5X7_CELL_W - GLYPH5X7_SPACING);
    int scale = by_height < by_width ? by_height : by_width;
    return scale < 1 ? 1 : scale;
}

/* ---- layout ---- */

/* A reference length at the layout's scale, rounded to nearest. */
static int px(const controls_t * c, int ref) {
    return (int) (((int64_t) ref * c->scale_permille + 500) / 1000);
}

static bool has(uint32_t buttons, unsigned id) {
    return (buttons >> id) & 1u;
}

static void add_item(controls_t * c, int x0, int y0, int x1, int y1, control_shape_t shape, unsigned bit,
                     const char * label) {
    c->items[c->count++] = (control_t) { x0, y0, x1, y1, shape, bit, label };
}

/* Rows the pill row layout needs below the picture, and the corner layout, in reference pixels. */
static int need_with_pills(bool bars) {
    return (bars ? REF_BAR_BAND : 0) + REF_FACE_BOTTOM + REF_PILL_TOP_GAP + REF_PILL_H + REF_PILL_BOTTOM_GAP;
}

static int need_without_pills(bool bars) {
    return (bars ? REF_BAR_BAND : 0) + REF_FACE_BOTTOM + REF_FACE_BOTTOM_GAP;
}

/* The scale (permille of the reference) and the pill-or-corner choice. The width
 * limits it to the screen, the rows below the picture to what fits. */
static void choose_scale(controls_t * c, bool bars, bool meta) {
    int avail = c->h > 0 ? c->h : 1;
    int by_width = c->w * 1000 / REF_W;
    int with_pills = avail * 1000 / need_with_pills(bars);
    int without = avail * 1000 / need_without_pills(bars);
    if (with_pills > by_width) with_pills = by_width;
    if (without > by_width) without = by_width;
    c->pill_row = meta && with_pills * 100 >= without * PILL_MIN_PERCENT;
    c->scale_permille = c->pill_row ? with_pills : without;
    if (c->scale_permille < 1) c->scale_permille = 1;
}

/* Rows left over below the layout, split above and below it. */
static int centering_shift(const controls_t * c, bool bars) {
    int need = c->pill_row ? need_with_pills(bars) : need_without_pills(bars);
    int spare = c->h - px(c, need);
    return spare > 0 ? spare / 2 : 0;
}

static void place_pair(controls_t * c, uint32_t buttons, int y0) {
    bool a = has(buttons, RETRO_DEVICE_ID_JOYPAD_A), b = has(buttons, RETRO_DEVICE_ID_JOYPAD_B);
    int size = px(c, REF_BUTTON);
    int a_x = c->w - px(c, REF_MARGIN_R) - size;
    int a_y = y0 + px(c, REF_A_Y), b_y = y0 + px(c, REF_B_Y);
    if (a) add_item(c, a_x, a_y, a_x + size, a_y + size, CONTROL_ROUND, RETRO_DEVICE_ID_JOYPAD_A, "A");
    if (b) {
        int b_x = a_x - px(c, REF_B_DX);
        add_item(c, b_x, b_y, b_x + size, b_y + size, CONTROL_ROUND, RETRO_DEVICE_ID_JOYPAD_B, "B");
    }
}

/* Y left, X top, A right, B bottom, around the point level with the D-pad's middle. */
static void place_diamond(controls_t * c, uint32_t buttons, int y0) {
    static const struct { unsigned bit; int dx, dy; const char * label; } slots[] = {
        { RETRO_DEVICE_ID_JOYPAD_Y, -1, 0, "Y" }, { RETRO_DEVICE_ID_JOYPAD_X, 0, -1, "X" },
        { RETRO_DEVICE_ID_JOYPAD_A, 1, 0, "A" },  { RETRO_DEVICE_ID_JOYPAD_B, 0, 1, "B" },
    };
    int d = px(c, REF_DIAMOND);
    int cx = c->w - px(c, REF_MARGIN_R) - d - d / 2;
    int cy = y0 + px(c, REF_DPAD_Y) + c->dpad_cell * 3 / 2;
    for (size_t i = 0; i < sizeof(slots) / sizeof(slots[0]); i++) {
        if (!has(buttons, slots[i].bit)) continue;
        int x = cx + slots[i].dx * d - d / 2, y = cy + slots[i].dy * d - d / 2;
        add_item(c, x, y, x + d, y + d, CONTROL_ROUND, slots[i].bit, slots[i].label);
    }
}

static void place_bars(controls_t * c, uint32_t buttons, int y0) {
    int y = y0 + px(c, REF_BAR_TOP), h = px(c, REF_BAR_H), half_gap = px(c, REF_BAR_GAP) / 2;
    if (has(buttons, RETRO_DEVICE_ID_JOYPAD_L))
        add_item(c, px(c, REF_MARGIN_L), y, c->w / 2 - half_gap, y + h, CONTROL_BAR, RETRO_DEVICE_ID_JOYPAD_L, "L");
    if (has(buttons, RETRO_DEVICE_ID_JOYPAD_R))
        add_item(c, c->w / 2 + half_gap, y, c->w - px(c, REF_MARGIN_R), y + h, CONTROL_BAR, RETRO_DEVICE_ID_JOYPAD_R, "R");
}

/* SELECT left, START right; one alone keeps its place. Pills under the buttons, or
 * zones in the bottom corners of the picture when the screen is too short. */
static void place_meta(controls_t * c, uint32_t buttons, int y0, bool bars) {
    bool sel = has(buttons, RETRO_DEVICE_ID_JOYPAD_SELECT), sta = has(buttons, RETRO_DEVICE_ID_JOYPAD_START);
    int x_sel, x_sta, y, w, h;
    if (c->pill_row) {
        w = px(c, REF_PILL_W);
        h = px(c, REF_PILL_H);
        x_sel = c->w / 2 - px(c, REF_PILL_GAP) / 2 - w;
        x_sta = x_sel + w + px(c, REF_PILL_GAP);
        y = y0 + px(c, (bars ? REF_BAR_BAND : 0) + REF_FACE_BOTTOM + REF_PILL_TOP_GAP);
    } else {
        int by_width = c->w * 1000 / REF_W;
        w = (int) ((int64_t) REF_CORNER_W * by_width / 1000);
        h = (int) ((int64_t) REF_CORNER_H * by_width / 1000);
        if (h > c->top) h = c->top;
        x_sel = 0;
        x_sta = c->w - w;
        y = c->top - h;
    }
    control_shape_t shape = c->pill_row ? CONTROL_PILL : CONTROL_HIDDEN;
    if (sel) add_item(c, x_sel, y, x_sel + w, y + h, shape, RETRO_DEVICE_ID_JOYPAD_SELECT, "SELECT");
    if (sta) add_item(c, x_sta, y, x_sta + w, y + h, shape, RETRO_DEVICE_ID_JOYPAD_START, "START");
}

/* The middle of the picture, in the reference's proportions. */
static void place_menu_zone(controls_t * c) {
    int w = c->w * REF_MENU_W / REF_W, h = c->top * REF_MENU_H / REF_PICTURE_H;
    c->menu_x0 = (c->w - w) / 2;
    c->menu_y0 = (c->top - h) / 2;
    c->menu_x1 = c->menu_x0 + w;
    c->menu_y1 = c->menu_y0 + h;
}

void controls_layout(controls_t * c, int w, int h, int game_h, uint32_t buttons) {
    memset(c, 0, sizeof(*c));
    c->top = game_h;
    c->w = w;
    c->h = h - game_h;
    bool bars = has(buttons, RETRO_DEVICE_ID_JOYPAD_L) || has(buttons, RETRO_DEVICE_ID_JOYPAD_R);
    bool meta = has(buttons, RETRO_DEVICE_ID_JOYPAD_SELECT) || has(buttons, RETRO_DEVICE_ID_JOYPAD_START);
    choose_scale(c, bars, meta);
    int y0 = c->top + centering_shift(c, bars);
    c->dpad_cell = px(c, REF_DPAD_CELL);
    c->dpad_x0 = px(c, REF_MARGIN_L);
    c->dpad_y0 = y0 + px(c, (bars ? REF_BAR_BAND : 0) + REF_DPAD_Y);
    int face_y0 = y0 + (bars ? px(c, REF_BAR_BAND) : 0);
    if (has(buttons, RETRO_DEVICE_ID_JOYPAD_X) || has(buttons, RETRO_DEVICE_ID_JOYPAD_Y))
        place_diamond(c, buttons, face_y0);
    else
        place_pair(c, buttons, face_y0);
    place_bars(c, buttons, y0);
    place_meta(c, buttons, y0, bars);
    place_menu_zone(c);
}

/* ---- touch ---- */

/* Each cell of the 3 x 3 grid [row][col]; the centre presses nothing. */
static uint16_t dpad_bits(const controls_t * c, int x, int y) {
    int size = c->dpad_cell * 3, col = (x - c->dpad_x0) / c->dpad_cell, row = (y - c->dpad_y0) / c->dpad_cell;
    if (x < c->dpad_x0 || y < c->dpad_y0 || x >= c->dpad_x0 + size || y >= c->dpad_y0 + size) return 0;
    uint16_t bits = 0;
    if (col == 0) bits |= 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
    if (col == 2) bits |= 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (row == 0) bits |= 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (row == 2) bits |= 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
    return bits;
}

uint16_t controls_touch(const controls_t * c, int x, int y) {
    for (int i = 0; i < c->count; i++) {
        const control_t * k = &c->items[i];
        if (x >= k->x0 && x < k->x1 && y >= k->y0 && y < k->y1) return (uint16_t) (1u << k->bit);
    }
    return dpad_bits(c, x, y);
}

bool controls_in_menu_zone(const controls_t * c, int x, int y) {
    return x >= c->menu_x0 && x < c->menu_x1 && y >= c->menu_y0 && y < c->menu_y1;
}

/* ---- drawing ---- */

static void draw_dpad(canvas_t * canvas, const controls_t * c) {
    int cell = c->dpad_cell, x0 = c->dpad_x0, y0 = c->dpad_y0 - c->top, inset = cell / 12;
    fill_rect(canvas, x0, y0, x0 + 3 * cell, y0 + 3 * cell, COLOR_DPAD);
    fill_rect(canvas, x0 + cell, y0 + inset, x0 + 2 * cell, y0 + 3 * cell - inset, COLOR_DPAD_ARM);
    fill_rect(canvas, x0 + inset, y0 + cell, x0 + 3 * cell - inset, y0 + 2 * cell, COLOR_DPAD_ARM);
}

/* A stadium: a rectangle whose short ends are half circles, drawn row by row so it stays inside its box. */
static void fill_pill(canvas_t * canvas, int x0, int y0, int x1, int y1, uint16_t color) {
    double r = (y1 - y0) / 2.0;
    for (int y = y0; y < y1; y++) {
        double dy = y + 0.5 - (y0 + r);
        int inset = (int) (r - sqrt(r * r - dy * dy) + 0.5);
        fill_rect(canvas, x0 + inset, y, x1 - inset, y + 1, color);
    }
}

static void draw_shape(canvas_t * canvas, const control_t * k, int top) {
    int x0 = k->x0, y0 = k->y0 - top, x1 = k->x1, y1 = k->y1 - top;
    if (k->shape == CONTROL_ROUND) fill_circle(canvas, (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 - 1, COLOR_BUTTON_FACE);
    else if (k->shape == CONTROL_PILL) fill_pill(canvas, x0, y0, x1, y1, COLOR_BUTTON_META);
    else if (k->shape == CONTROL_BAR) fill_rect(canvas, x0, y0, x1, y1, COLOR_BUTTON_META);
}

static void draw_label(canvas_t * canvas, const control_t * k, int top) {
    if (k->shape == CONTROL_HIDDEN) return;
    int w = k->x1 - k->x0, h = k->y1 - k->y0;
    int scale = text_fit_scale(w, h, k->shape == CONTROL_PILL ? 6 : 1);
    draw_text(canvas, (k->x0 + k->x1) / 2, (k->y0 + k->y1) / 2 - top, k->label, scale,
              k->shape == CONTROL_PILL ? COLOR_LABEL_DIM : COLOR_LABEL);
}

void controls_render(canvas_t * canvas, const controls_t * c) {
    fill_rect(canvas, 0, 0, canvas->w, canvas->h, COLOR_PANEL);
    draw_dpad(canvas, c);
    for (int i = 0; i < c->count; i++) draw_shape(canvas, &c->items[i], c->top);
    for (int i = 0; i < c->count; i++) draw_label(canvas, &c->items[i], c->top);
}

/* The corner zones have no drawing of their own, so the hint is written over the
 * picture itself: only the glyph pixels change, a few hundred per frame. */
void controls_draw_hints(canvas_t * canvas, const controls_t * c) {
    for (int i = 0; i < c->count; i++) {
        const control_t * k = &c->items[i];
        if (k->shape != CONTROL_HIDDEN) continue;
        int w = k->x1 - k->x0, h = k->y1 - k->y0;
        int scale = text_fit_scale(w, h, 6);   /* the same size for both, fitted to SELECT */
        int pill = text_fit_scale(px(c, REF_PILL_W), px(c, REF_PILL_H), 6);
        if (scale > pill) scale = pill;
        if (scale > HINT_MAX_SCALE) scale = HINT_MAX_SCALE;
        text_at(canvas, (k->x0 + k->x1) / 2, (k->y0 + k->y1) / 2, k->label, scale, 0, true);
    }
}
