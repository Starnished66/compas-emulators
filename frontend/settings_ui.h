#ifndef FRONTEND_SETTINGS_UI_H
#define FRONTEND_SETTINGS_UI_H

#include "controls.h"
#include "settings.h"

#include <stdbool.h>

/* The settings page of the pause menu: Volume, Grid and the core's own options,
 * one row each (the description on top, the value under it between < and >),
 * with BACK, UP and DOWN buttons along the bottom. Only the rows that fit are
 * drawn; UP and DOWN, or a swipe, move the window. Tapping the left quarter of
 * a row steps its value back, the rest steps it forward; on the volume bar a tap in the
 * middle sets that step. Everything is laid out from the screen size so the
 * drawing and the touch test share one geometry. */

typedef enum {
    SETTINGS_UI_NONE,     /* nothing happened */
    SETTINGS_UI_REDRAW,   /* the window moved */
    SETTINGS_UI_CHANGED,  /* a value changed (and the page needs redrawing) */
    SETTINGS_UI_BACK
} settings_ui_result_t;

typedef struct {
    settings_t * s;
    bool grid_available;              /* the picture's geometry can have a grid */
    int w, h;
    int scale;                        /* text scale */
    int title_h, bar_h, row_h, gap, margin;
    int per_page;                     /* rows that fit */
    int rows;                         /* Volume, Grid and the listed options */
    int first;                        /* first row shown */
} settings_ui_t;

void settings_ui_open(settings_ui_t * ui, settings_t * s, int w, int h, bool grid_available);

/* Paints the whole page into a canvas of the screen size. */
void settings_ui_render(const settings_ui_t * ui, canvas_t * c);

/* A finished touch from (x0, y0) to (x, y). */
settings_ui_result_t settings_ui_touch(settings_ui_t * ui, int x0, int y0, int x, int y);

#endif /* FRONTEND_SETTINGS_UI_H */
