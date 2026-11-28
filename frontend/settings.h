#ifndef FRONTEND_SETTINGS_H
#define FRONTEND_SETTINGS_H

#include "video_scale.h"

#include <stdbool.h>
#include <stddef.h>

/* The player's choices for one emulator: the pixel grid and the core's own
 * options. They live in the file "settings" in the emulator's working directory,
 * plain "key=value" lines (grid=lcd, option.<core key>=<value>), and are read before
 * the core starts. Keys this build does not know are ignored; the next save drops
 * them. The in-game volume has its own file (audio_volume.h).
 *
 * The core lists its options through SET_VARIABLES ("Description; v1|v2|..."; the
 * first value is the core's default). The frontend answers GET_VARIABLE, in
 * order, with the manifest's pinned "options", the player's value (only for
 * options on the settings page), the manifest's "option_defaults", then the
 * first value the core listed (settings_effective_value). A key the core never
 * listed gets no answer. The settings page shows the same value. */

#define SETTINGS_FILE "settings"
#define SETTINGS_MAX_OPTIONS 256
#define SETTINGS_TEXT 64               /* longest key or value kept, with its end */

typedef struct {
    char * key;
    char * desc;
    char * store;                      /* the values, NUL separated, owned */
    const char ** value;               /* count entries inside store */
    int count;
    char def[SETTINGS_TEXT];           /* declared default, "" when there is none */
    bool hidden;                       /* pinned or left off the manifest's list: never shown, changed or applied */
} settings_option_t;

typedef struct {
    char key[SETTINGS_TEXT];
    char value[SETTINGS_TEXT];
} settings_pair_t;

typedef struct settings {
    settings_option_t * options;
    int option_count;
    settings_pair_t * pairs;           /* what the player chose, kept by key even before the core lists it */
    int pair_count, pair_cap;
    video_grid_t grid;
    bool dirty;                        /* something changed since the last save */
} settings_t;

void settings_init(settings_t * s);
void settings_free(settings_t * s);

/* Parses the text of a settings file into s (which should be freshly initialised). */
void settings_parse(settings_t * s, const char * text, size_t len);
/* Reads the file at path; false when it is missing or empty. */
bool settings_load(settings_t * s, const char * path);
/* Writes the file atomically and clears dirty. Only grid and the player's values
 * for options the core listed are written. */
bool settings_save(settings_t * s, const char * path);

/* Forgets the core's options (a core may list them again) without touching the player's values. */
void settings_clear_options(settings_t * s);
/* Adds one SET_VARIABLES entry. def is the manifest's declared default or NULL
 * (shown when the player chose nothing), hidden marks a pinned option. False for a
 * malformed entry or a full table. */
bool settings_add_variable(settings_t * s, const char * key, const char * spec, const char * def, bool hidden);

/* The option with this key (hidden or not), or NULL. */
const settings_option_t * settings_find(const settings_t * s, const char * key);
/* Call after all options are added: lists only the keys given (n of them), in that order,
 * and hides every other option. A key the core did not add, or that is hidden already, is skipped. */
void settings_show_only(settings_t * s, const char * const * keys, int n);

/* Number of options that are listed (not hidden); settings_listed(s, n) is the n-th one. */
int settings_listed_count(const settings_t * s);
const settings_option_t * settings_listed(const settings_t * s, int n);

/* The value in force for a key the core listed: the player's value (not for a
 * hidden option), else the manifest's default if the core offers it, else the
 * core's first value. NULL for a key the core did not list. Used by both the
 * page and GET_VARIABLE, so they cannot disagree. */
const char * settings_effective_value(const settings_t * s, const char * key);
/* Index into o->value of settings_effective_value. */
int settings_current(const settings_t * s, const settings_option_t * o);
/* Moves an option one value forward (dir > 0) or back, wrapping around. */
void settings_step(settings_t * s, const settings_option_t * o, int dir);

/* Moves the grid mode one forward or back, wrapping around. */
void settings_step_grid(settings_t * s, int dir);

#endif /* FRONTEND_SETTINGS_H */
