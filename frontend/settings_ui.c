#include "settings_ui.h"

#include "audio_volume.h"
#include "glyph5x7.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define SWIPE_MIN_PX 40
#define COLOR_PAGE 0x1082
#define COLOR_BAR 0x321F           /* the filled part of the volume bar */
#define COLOR_BAR_TRACK 0x10A2
#define TEXT_MAX 48

enum { ROW_VOLUME, ROW_GRID, ROW_FIRST_OPTION };

typedef struct {
    char label[TEXT_MAX], value[TEXT_MAX];
    bool enabled, is_volume;
} row_view_t;

static int cell(const settings_ui_t * ui) { return GLYPH5X7_CELL_W * ui->scale; }
static int text_h(const settings_ui_t * ui) { return GLYPH5X7_ROWS * ui->scale; }
/* Space above, between and under a row's two lines, beyond the 2 px border. */
static int row_pad(const settings_ui_t * ui) { return ui->scale * 2 + 2; }

void settings_ui_open(settings_ui_t * ui, settings_t * s, int w, int h, bool grid_available) {
    *ui = (settings_ui_t) { .s = s, .grid_available = grid_available, .w = w, .h = h };
    ui->scale = w >= 400 ? 3 : 2;
    ui->gap = h / 120 + 2;
    ui->margin = w / 40 + 2;
    ui->title_h = h * 7 / 100;
    ui->bar_h = h * 9 / 100;
    ui->row_h = 2 * text_h(ui) + 3 * row_pad(ui);
    int avail = h - ui->title_h - ui->bar_h - 3 * ui->gap;
    ui->per_page = avail / (ui->row_h + ui->gap);
    if (ui->per_page < 1) ui->per_page = 1;
    ui->rows = ROW_FIRST_OPTION + settings_listed_count(s);
}

static int max_first(const settings_ui_t * ui) {
    return ui->rows > ui->per_page ? ui->rows - ui->per_page : 0;
}

static int rows_shown(const settings_ui_t * ui) {
    return ui->rows - ui->first < ui->per_page ? ui->rows - ui->first : ui->per_page;
}

static int row_y0(const settings_ui_t * ui, int slot) {
    return ui->title_h + ui->gap + slot * (ui->row_h + ui->gap);
}

/* ---- what a row says ---- */

static const char * const grid_label[VIDEO_GRID_MODES] = { "OFF", "LCD", "DOTS" };

static void volume_text(char * out, size_t size) {
    unsigned step = audio_volume_step_get();
    if (step == 0) snprintf(out, size, "MUTE");
    else snprintf(out, size, "%u/%u", step, audio_volume_step_count());
}

static void row_view(const settings_ui_t * ui, int row, row_view_t * v) {
    *v = (row_view_t) { .enabled = true };
    if (row == ROW_VOLUME) {
        snprintf(v->label, sizeof(v->label), "VOLUME");
        volume_text(v->value, sizeof(v->value));
        v->is_volume = true;
    } else if (row == ROW_GRID) {
        snprintf(v->label, sizeof(v->label), "GRID");
        v->enabled = ui->grid_available;
        snprintf(v->value, sizeof(v->value), "%s", ui->grid_available ? grid_label[ui->s->grid] : "UNAVAILABLE");
    } else {
        const settings_option_t * o = settings_listed(ui->s, row - ROW_FIRST_OPTION);
        snprintf(v->label, sizeof(v->label), "%s", o->desc);
        snprintf(v->value, sizeof(v->value), "%s", o->value[settings_current(ui->s, o)]);
    }
}

/* Upper case (the font has no lower case), cut to max chars with "..." at the end. */
static void fit_text(char * text, int max) {
    for (char * p = text; *p; p++) *p = (char) toupper((unsigned char) *p);
    if ((int) strlen(text) <= max) return;
    if (max < 4) max = 4;
    strcpy(text + max - 3, "...");
}

/* ---- drawing ---- */

static void draw_box(canvas_t * c, int x0, int y0, int x1, int y1) {
    fill_rect(c, x0, y0, x1, y1, COLOR_MENU_EDGE);
    fill_rect(c, x0 + 2, y0 + 2, x1 - 2, y1 - 2, COLOR_MENU_ROW);
}

static void draw_value_line(const settings_ui_t * ui, canvas_t * c, const row_view_t * v, int x0, int x1, int cy, uint16_t color) {
    int quarter = (x1 - x0) / 4;
    int arrow_cx = cell(ui) * 3 / 2;
    draw_text(c, x0 + arrow_cx, cy, "<", ui->scale, color);
    draw_text(c, x1 - arrow_cx, cy, ">", ui->scale, color);
    char text[TEXT_MAX];
    snprintf(text, sizeof(text), "%s", v->value);
    if (v->is_volume) {
        int bar_x0 = x0 + quarter, bar_x1 = x1 - quarter, half = text_h(ui) / 2 + ui->scale;
        unsigned step = audio_volume_step_get(), count = audio_volume_step_count();
        fill_rect(c, bar_x0, cy - half, bar_x1, cy + half, COLOR_BAR_TRACK);
        fill_rect(c, bar_x0, cy - half, bar_x0 + (bar_x1 - bar_x0) * (int) step / (int) count, cy + half, COLOR_BAR);
    }
    fit_text(text, ((x1 - x0) - 2 * 3 * cell(ui)) / cell(ui));
    draw_text(c, (x0 + x1) / 2, cy, text, ui->scale, color);
}

static void draw_row(const settings_ui_t * ui, canvas_t * c, int row, int y0) {
    row_view_t v;
    row_view(ui, row, &v);
    int x0 = ui->margin, x1 = ui->w - ui->margin, pad = row_pad(ui);
    draw_box(c, x0, y0, x1, y0 + ui->row_h);
    uint16_t color = v.enabled ? COLOR_LABEL : COLOR_MENU_OFF;
    fit_text(v.label, ((x1 - x0) - 2 * pad) / cell(ui));
    draw_text(c, (x0 + x1) / 2, y0 + pad + text_h(ui) / 2, v.label, ui->scale, v.enabled ? COLOR_LABEL_DIM : COLOR_MENU_OFF);
    draw_value_line(ui, c, &v, x0, x1, y0 + ui->row_h - pad - text_h(ui) / 2, color);
}

/* The three buttons under the rows: BACK takes the left, UP and DOWN share the rest. */
typedef struct { int x0, x1; const char * label; bool enabled; } button_t;

static void buttons(const settings_ui_t * ui, button_t out[3]) {
    int inner = ui->w - 2 * ui->margin - 2 * ui->gap;
    int back = inner * 4 / 10, up = inner * 3 / 10, x = ui->margin;
    out[0] = (button_t) { x, x + back, "BACK", true };
    x += back + ui->gap;
    out[1] = (button_t) { x, x + up, "UP", ui->first > 0 };
    x += up + ui->gap;
    out[2] = (button_t) { x, ui->w - ui->margin, "DOWN", ui->first < max_first(ui) };
}

void settings_ui_render(const settings_ui_t * ui, canvas_t * c) {
    fill_rect(c, 0, 0, c->w, c->h, COLOR_PAGE);
    draw_text(c, ui->w / 2, ui->title_h / 2, "SETTINGS", ui->scale, COLOR_LABEL);
    if (ui->rows > ui->per_page) {
        char range[40];
        snprintf(range, sizeof(range), "%d-%d/%d", ui->first + 1, ui->first + rows_shown(ui), ui->rows);
        draw_text(c, ui->w - ui->margin - (int) strlen(range) * cell(ui) / 2, ui->title_h / 2, range, ui->scale > 2 ? 2 : 1, COLOR_LABEL_DIM);
    }
    for (int slot = 0; slot < rows_shown(ui); slot++) draw_row(ui, c, ui->first + slot, row_y0(ui, slot));
    button_t b[3];
    buttons(ui, b);
    int y0 = ui->h - ui->bar_h - ui->gap, y1 = ui->h - ui->gap;
    for (int i = 0; i < 3; i++) {
        draw_box(c, b[i].x0, y0, b[i].x1, y1);
        draw_text(c, (b[i].x0 + b[i].x1) / 2, (y0 + y1) / 2, b[i].label, ui->scale, b[i].enabled ? COLOR_LABEL : COLOR_MENU_OFF);
    }
}

/* ---- touch ---- */

static bool scroll(settings_ui_t * ui, int dir) {
    int first = ui->first + dir * (ui->per_page > 1 ? ui->per_page - 1 : 1);
    if (first > max_first(ui)) first = max_first(ui);
    if (first < 0) first = 0;
    bool moved = first != ui->first;
    ui->first = first;
    return moved;
}

/* The row at a screen point (the slot's rows only), or -1. */
static int row_at(const settings_ui_t * ui, int x, int y) {
    if (x < ui->margin || x >= ui->w - ui->margin) return -1;
    for (int slot = 0; slot < rows_shown(ui); slot++)
        if (y >= row_y0(ui, slot) && y < row_y0(ui, slot) + ui->row_h) return ui->first + slot;
    return -1;
}

static int button_at(const settings_ui_t * ui, int x, int y) {
    if (y < ui->h - ui->bar_h - ui->gap || y >= ui->h - ui->gap) return -1;
    button_t b[3];
    buttons(ui, b);
    for (int i = 0; i < 3; i++)
        if (x >= b[i].x0 && x < b[i].x1) return i;
    return -1;
}

/* Sets the volume from a tap on the bar, bar_x0..bar_x1 being the bar. */
static void set_volume_at(int x, int bar_x0, int bar_x1) {
    int span = bar_x1 - bar_x0 - 1, count = (int) audio_volume_step_count();
    int step = span > 0 ? ((x - bar_x0) * count + span / 2) / span : 0;
    audio_volume_step_set((unsigned) (step < 0 ? 0 : step > count ? count : step));
}

static settings_ui_result_t tap_row(settings_ui_t * ui, int row, int x) {
    int x0 = ui->margin, x1 = ui->w - ui->margin, quarter = (x1 - x0) / 4;
    int dir = x < x0 + quarter ? -1 : 1;
    if (row == ROW_VOLUME) {
        unsigned before = audio_volume_step_get();
        if (x >= x0 + quarter && x < x1 - quarter) set_volume_at(x, x0 + quarter, x1 - quarter);
        else audio_volume_step_change(dir);
        return audio_volume_step_get() != before ? SETTINGS_UI_CHANGED : SETTINGS_UI_NONE;
    }
    if (row == ROW_GRID) {
        if (!ui->grid_available) return SETTINGS_UI_NONE;
        settings_step_grid(ui->s, dir);
    } else {
        settings_step(ui->s, settings_listed(ui->s, row - ROW_FIRST_OPTION), dir);
    }
    return SETTINGS_UI_CHANGED;
}

settings_ui_result_t settings_ui_touch(settings_ui_t * ui, int x0, int y0, int x, int y) {
    int dy = y - y0, adx = x > x0 ? x - x0 : x0 - x;
    if ((dy >= SWIPE_MIN_PX || dy <= -SWIPE_MIN_PX) && (dy > adx || -dy > adx))
        return scroll(ui, dy < 0 ? 1 : -1) ? SETTINGS_UI_REDRAW : SETTINGS_UI_NONE;
    int b = button_at(ui, x0, y0);
    if (b >= 0 && b == button_at(ui, x, y)) {
        if (b == 0) return SETTINGS_UI_BACK;
        return scroll(ui, b == 1 ? -1 : 1) ? SETTINGS_UI_REDRAW : SETTINGS_UI_NONE;
    }
    int row = row_at(ui, x0, y0);
    if (row >= 0 && row == row_at(ui, x, y)) return tap_row(ui, row, x);
    return SETTINGS_UI_NONE;
}
