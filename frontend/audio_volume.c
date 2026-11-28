#define _GNU_SOURCE
#include "audio_volume.h"

#include "fileio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 65536 * 10^(-2.5 * (top - step) / 20); step 0 is mute. */
static const uint32_t gain_table[AUDIO_VOLUME_STEPS + 1] = {
    0, 276, 369, 491, 655, 874, 1165, 1554, 2072, 2764, 3685,
    4915, 6554, 8739, 11654, 15541, 20724, 27636, 36854, 49145, 65536
};

#define ONE 65536u

uint32_t audio_volume_gain_q16(unsigned step) {
    return gain_table[step > AUDIO_VOLUME_STEPS ? AUDIO_VOLUME_STEPS : step];
}

uint32_t audio_volume_combine(uint32_t a, uint32_t b) {
    if (a == ONE) return b;
    if (b == ONE) return a;
    return (uint32_t) (((uint64_t) a * b + ONE / 2) >> 16);
}

bool audio_volume_parse(const char * text, unsigned * step) {
    if (!text || !*text) return false;
    unsigned n = 0;
    const char * p = text;
    for (; *p >= '0' && *p <= '9'; p++) {
        n = n * 10u + (unsigned) (*p - '0');
        if (n > AUDIO_VOLUME_STEPS) return false;
    }
    if (p == text) return false;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p) return false;
    *step = n;
    return true;
}

bool audio_volume_load_file(const char * path, unsigned * step) {
    FILE * f = fopen(path, "r");
    if (!f) return false;
    char text[16];
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    bool ok = !ferror(f) && n < sizeof(text) - 1;
    fclose(f);
    text[n] = '\0';
    return ok && audio_volume_parse(text, step);
}

bool audio_volume_save_file(const char * path, unsigned step) {
    char text[16];
    int n = snprintf(text, sizeof(text), "%u\n", step);
    return fileio_write_atomic(path, text, (size_t) n);
}

static char volume_path[480];
static unsigned volume_step = AUDIO_VOLUME_STEPS;
static bool volume_dirty;
static uint64_t volume_changed_ms;
static bool volume_changed_known;

void audio_volume_init(const char * dir) {
    snprintf(volume_path, sizeof(volume_path), "%s/%s", dir && *dir ? dir : ".", AUDIO_VOLUME_FILE);
    volume_dirty = false;
    if (!audio_volume_load_file(volume_path, &volume_step)) volume_step = AUDIO_VOLUME_STEPS;
}

unsigned audio_volume_step_count(void) { return AUDIO_VOLUME_STEPS; }
unsigned audio_volume_step_get(void) { return volume_step; }

void audio_volume_step_override(unsigned step) {
    volume_step = step > AUDIO_VOLUME_STEPS ? AUDIO_VOLUME_STEPS : step;
}

void audio_volume_step_set(unsigned step) {
    unsigned before = volume_step;
    audio_volume_step_override(step);
    if (volume_step == before) return;
    volume_dirty = true;
    volume_changed_known = false;   /* the delay starts at the next audio_volume_persist call */
}

unsigned audio_volume_step_change(int delta) {
    int v = (int) volume_step + delta;
    audio_volume_step_set(v < 0 ? 0 : (unsigned) v);
    return volume_step;
}

uint32_t audio_volume_current_gain_q16(void) { return audio_volume_gain_q16(volume_step); }

void audio_volume_persist(uint64_t now_ms, bool force) {
    if (!volume_dirty) return;
    if (!volume_changed_known) {
        volume_changed_ms = now_ms;
        volume_changed_known = true;
    }
    if (!force && now_ms - volume_changed_ms < AUDIO_VOLUME_SAVE_DELAY_MS) return;
    volume_dirty = false;
    /* A folder that cannot be written only loses the setting for the next run. */
    (void) audio_volume_save_file(volume_path, volume_step);
}
