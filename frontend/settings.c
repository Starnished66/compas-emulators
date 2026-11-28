#include "settings.h"

#include "fileio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREFIX_OPTION "option."
#define GRID_NAMES { "off", "lcd", "dots" }

void settings_init(settings_t * s) {
    memset(s, 0, sizeof(*s));
}

static void free_option(settings_option_t * o) {
    free(o->key);
    free(o->desc);
    free(o->store);
    free(o->value);
}

void settings_clear_options(settings_t * s) {
    for (int i = 0; i < s->option_count; i++) free_option(&s->options[i]);
    free(s->options);
    s->options = NULL;
    s->option_count = 0;
}

void settings_free(settings_t * s) {
    settings_clear_options(s);
    free(s->pairs);
    settings_init(s);
}

/* ---- the player's values ---- */

static settings_pair_t * find_pair(const settings_t * s, const char * key) {
    for (int i = 0; i < s->pair_count; i++)
        if (strcmp(s->pairs[i].key, key) == 0) return &s->pairs[i];
    return NULL;
}

static bool set_pair(settings_t * s, const char * key, const char * value) {
    if (strlen(key) >= SETTINGS_TEXT || strlen(value) >= SETTINGS_TEXT) return false;
    settings_pair_t * p = find_pair(s, key);
    if (!p) {
        if (s->pair_count == s->pair_cap) {
            int cap = s->pair_cap ? s->pair_cap * 2 : 16;
            settings_pair_t * grown = realloc(s->pairs, (size_t) cap * sizeof(*grown));
            if (!grown) return false;
            s->pairs = grown;
            s->pair_cap = cap;
        }
        p = &s->pairs[s->pair_count++];
        strcpy(p->key, key);
    }
    strcpy(p->value, value);
    return true;
}

static const char * const grid_names[VIDEO_GRID_MODES] = GRID_NAMES;

static void parse_line(settings_t * s, char * line) {
    char * eq = strchr(line, '=');
    if (!eq) return;
    *eq = '\0';
    const char * key = line, * value = eq + 1;
    if (strcmp(key, "grid") == 0) {
        for (int g = 0; g < VIDEO_GRID_MODES; g++)
            if (strcmp(value, grid_names[g]) == 0) s->grid = (video_grid_t) g;
    } else if (strncmp(key, PREFIX_OPTION, strlen(PREFIX_OPTION)) == 0 && key[strlen(PREFIX_OPTION)]) {
        set_pair(s, key + strlen(PREFIX_OPTION), value);
    }
}

void settings_parse(settings_t * s, const char * text, size_t len) {
    char line[2 * SETTINGS_TEXT + 16];
    for (size_t i = 0; i < len;) {
        size_t n = 0;
        for (; i < len && text[i] != '\n'; i++)
            if (n < sizeof(line) - 1) line[n++] = text[i];
        i++;
        while (n && line[n - 1] == '\r') n--;
        line[n] = '\0';
        parse_line(s, line);
    }
}

bool settings_load(settings_t * s, const char * path) {
    size_t len;
    char * text = fileio_read_all(path, &len);
    if (!text) return false;
    settings_parse(s, text, len);
    free(text);
    return true;
}

/* ---- the core's options ---- */

/* The core's text is copied: it may free it once the call returns. spec is
 * "Description; v1|v2|..."; blanks after the semicolon are skipped. */
bool settings_add_variable(settings_t * s, const char * key, const char * spec, const char * def, bool hidden) {
    const char * semi = spec ? strchr(spec, ';') : NULL;
    if (!key || !*key || !semi || s->option_count >= SETTINGS_MAX_OPTIONS) return false;
    const char * list = semi + 1;
    while (*list == ' ') list++;
    if (!*list) return false;
    settings_option_t * grown = realloc(s->options, (size_t) (s->option_count + 1) * sizeof(*grown));
    if (!grown) return false;
    s->options = grown;
    settings_option_t * o = &s->options[s->option_count];
    memset(o, 0, sizeof(*o));
    o->key = strdup(key);
    o->desc = strndup(spec, (size_t) (semi - spec));
    o->store = strdup(list);
    int count = 1;
    for (const char * c = list; *c; c++) count += *c == '|';
    o->value = malloc((size_t) count * sizeof(*o->value));
    if (!o->key || !o->desc || !o->store || !o->value) {
        free_option(o);
        return false;
    }
    char * v = o->store;
    for (;;) {
        o->value[o->count++] = v;
        char * bar = strchr(v, '|');
        if (!bar) break;
        *bar = '\0';
        v = bar + 1;
    }
    if (def) snprintf(o->def, sizeof(o->def), "%s", def);
    o->hidden = hidden;
    s->option_count++;
    /* A value the core no longer offers is not kept. */
    settings_pair_t * p = find_pair(s, key);
    if (p) {
        int i = 0;
        while (i < o->count && strcmp(o->value[i], p->value) != 0) i++;
        if (i == o->count) *p = s->pairs[--s->pair_count];
    }
    return true;
}

const settings_option_t * settings_find(const settings_t * s, const char * key) {
    for (int i = 0; i < s->option_count; i++)
        if (strcmp(s->options[i].key, key) == 0) return &s->options[i];
    return NULL;
}

void settings_show_only(settings_t * s, const char * const * keys, int n) {
    int next = 0;
    for (int k = 0; k < n; k++) {
        for (int i = next; i < s->option_count; i++) {
            if (s->options[i].hidden || strcmp(s->options[i].key, keys[k]) != 0) continue;
            settings_option_t found = s->options[i];
            memmove(&s->options[next + 1], &s->options[next], (size_t) (i - next) * sizeof(found));
            s->options[next++] = found;
            break;
        }
    }
    for (int i = next; i < s->option_count; i++) s->options[i].hidden = true;
}

int settings_listed_count(const settings_t * s) {
    int n = 0;
    for (int i = 0; i < s->option_count; i++) n += !s->options[i].hidden;
    return n;
}

const settings_option_t * settings_listed(const settings_t * s, int n) {
    for (int i = 0; i < s->option_count; i++)
        if (!s->options[i].hidden && n-- == 0) return &s->options[i];
    return NULL;
}

const char * settings_effective_value(const settings_t * s, const char * key) {
    const settings_option_t * o = settings_find(s, key);
    if (!o) return NULL;
    const settings_pair_t * p = find_pair(s, key);
    if (p && !o->hidden) return p->value; /* a hidden option is not the player's to change */
    for (int i = 0; i < o->count; i++)
        if (strcmp(o->value[i], o->def) == 0) return o->value[i];
    return o->value[0];
}

int settings_current(const settings_t * s, const settings_option_t * o) {
    const char * now = settings_effective_value(s, o->key);
    for (int i = 0; i < o->count; i++)
        if (strcmp(o->value[i], now) == 0) return i;
    return 0;
}

void settings_step(settings_t * s, const settings_option_t * o, int dir) {
    int next = (settings_current(s, o) + (dir < 0 ? o->count - 1 : 1)) % o->count;
    if (set_pair(s, o->key, o->value[next])) s->dirty = true;
}

void settings_step_grid(settings_t * s, int dir) {
    s->grid = (video_grid_t) (((int) s->grid + (dir < 0 ? VIDEO_GRID_MODES - 1 : 1)) % VIDEO_GRID_MODES);
    s->dirty = true;
}

/* ---- saving ---- */

bool settings_save(settings_t * s, const char * path) {
    size_t cap = 64 + (size_t) s->option_count * (2 * SETTINGS_TEXT + 16);
    char * text = malloc(cap);
    if (!text) return false;
    size_t n = (size_t) snprintf(text, cap, "grid=%s\n", grid_names[s->grid]);
    for (int i = 0; i < s->option_count; i++) {
        const settings_option_t * o = &s->options[i];
        const settings_pair_t * p = find_pair(s, o->key);
        if (p && !o->hidden) n += (size_t) snprintf(text + n, cap - n, PREFIX_OPTION "%s=%s\n", p->key, p->value);
    }
    bool ok = fileio_write_atomic(path, text, n);
    free(text);
    if (ok) s->dirty = false;
    return ok;
}
