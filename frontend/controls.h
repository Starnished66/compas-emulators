#ifndef CONTROLS_H
#define CONTROLS_H

/* On-screen controls: one layout for every emulator, modelled on the Game Boy
 * layout. The picture sits at the top, the controls below it: an 8-way D-pad
 * (a 3x3 grid with a dead centre) on the left, A and B on the right (B lower and
 * to the left), SELECT and START as pills under them, and with X/Y a diamond
 * in place of A/B. L and R are wide bars above all that. When the screen has no
 * room for the pill row, SELECT and START become invisible zones in the bottom
 * corners of the picture, hinted by controls_draw_hints. The same geometry serves the drawing and the touch
 * test, so what is drawn is what is pressed. Every coordinate is a screen pixel. */

#include <stdbool.h>
#include <stdint.h>

#define COLOR_LABEL 0xFFFF         /* RGB565, shared with the pause menu */
#define COLOR_LABEL_DIM 0xC618
#define COLOR_MENU_ROW 0x2965      /* pause menu and settings rows */
#define COLOR_MENU_EDGE 0x8410
#define COLOR_MENU_OFF 0x5AEB      /* a row that does nothing now */

typedef struct {
    uint16_t * px;
    int w, h;
} canvas_t;

void fill_rect(canvas_t * c, int x0, int y0, int x1, int y1, uint16_t color);
void fill_circle(canvas_t * c, int cx, int cy, int r, uint16_t color);
/* Draws text centered on (cx, cy) at an integer scale. */
void draw_text(canvas_t * c, int cx, int cy, const char * text, int scale, uint16_t color);
/* Largest scale at which `chars` characters fit a box of w x h (at most 55% of
 * the height, 85% of the width), at least 1. */
int text_fit_scale(int w, int h, int chars);

typedef enum {
    CONTROL_ROUND,    /* A, B, X, Y: a circle inside its square zone */
    CONTROL_PILL,     /* SELECT, START under the buttons */
    CONTROL_BAR,      /* L, R */
    CONTROL_HIDDEN    /* SELECT, START over the picture: a zone only, nothing drawn */
} control_shape_t;

typedef struct {
    int x0, y0, x1, y1;          /* touch zone, x1 and y1 exclusive */
    control_shape_t shape;
    unsigned bit;                /* RETRO_DEVICE_ID_JOYPAD_* */
    const char * label;
} control_t;

#define CONTROLS_MAX_ITEMS 8     /* A, B, X, Y, L, R, SELECT, START */

typedef struct {
    int top, w, h;               /* the control area: rows top .. top + h of a w-wide screen */
    int scale_permille;          /* lengths relative to the 480 px reference layout */
    bool pill_row;               /* SELECT and START are pills, not corner zones */
    int dpad_x0, dpad_y0, dpad_cell;   /* the D-pad is 3 x 3 cells of dpad_cell */
    control_t items[CONTROLS_MAX_ITEMS];
    int count;
    int menu_x0, menu_y0, menu_x1, menu_y1;   /* tapping here over the picture opens the pause menu */
} controls_t;

/* Lays the controls out below a picture game_h rows tall on a w x h screen.
 * buttons: bit n set = RETRO_DEVICE_ID_JOYPAD_<n> exists; the D-pad always does. */
void controls_layout(controls_t * c, int w, int h, int game_h, uint32_t buttons);

/* Joypad bits (1 << RETRO_DEVICE_ID_JOYPAD_*) one contact at screen (x, y) presses. */
uint16_t controls_touch(const controls_t * c, int x, int y);

/* Paints the control area into a canvas c->w wide and c->h tall (row 0 is screen row c->top). */
void controls_render(canvas_t * canvas, const controls_t * c);

/* Marks the SELECT/START corner zones over the picture: the labels, tinted halfway
 * toward white or black so they show on any picture, no box. canvas row 0 is
 * screen row 0, w is at least the screen width. Call it after the picture is
 * drawn, every frame, since the picture repaint erases it. */
void controls_draw_hints(canvas_t * canvas, const controls_t * c);

/* True when (x, y) is in the pause menu's tap zone. */
bool controls_in_menu_zone(const controls_t * c, int x, int y);

#endif
