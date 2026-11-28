#ifndef FRONTEND_AUDIO_VOLUME_H
#define FRONTEND_AUDIO_VOLUME_H

#include <stdbool.h>
#include <stdint.h>

/* The in-game volume: a software gain on every audio route, in steps. Step 0 is
 * mute, the top step is unity (the samples pass through untouched) and each step
 * below it is 2.5 dB quieter. The step is kept per emulator in the file "volume"
 * in its working directory, written atomically. */

#define AUDIO_VOLUME_STEPS 20            /* the top step; valid steps are 0..AUDIO_VOLUME_STEPS */
#define AUDIO_VOLUME_FILE "volume"
#define AUDIO_VOLUME_SAVE_DELAY_MS 1000  /* a change is written this long after the last one */

/* Q16 gain of a step (steps above the top count as the top). */
uint32_t audio_volume_gain_q16(unsigned step);

/* Product of two Q16 gains, rounded; unity times a gain is exactly that gain. */
uint32_t audio_volume_combine(uint32_t a_q16, uint32_t b_q16);

/* Text of the volume file: a plain decimal step, optional trailing white space.
 * False for anything else, including a step above the top. */
bool audio_volume_parse(const char * text, unsigned * step);

/* Reads and writes one volume file. Load gives false when the file is missing
 * or corrupt. Save writes a temp file, fsyncs it and renames it over the
 * target, so a power loss never leaves a truncated file. */
bool audio_volume_load_file(const char * path, unsigned * step);
bool audio_volume_save_file(const char * path, unsigned step);

/* ---- the session's volume, for the pause menu and the audio path ---- */

/* Chooses the folder of the volume file and loads it; the top step when there is none. */
void audio_volume_init(const char * dir);

/* Number of steps above mute (AUDIO_VOLUME_STEPS): the menu shows 0..count. */
unsigned audio_volume_step_count(void);
unsigned audio_volume_step_get(void);
/* Sets the step (clamped to the top) and schedules saving it. */
void audio_volume_step_set(unsigned step);
/* Moves the step by delta, clamped; returns the new step. */
unsigned audio_volume_step_change(int delta);
/* Sets the step for this run only, nothing is saved (--volume). */
void audio_volume_step_override(unsigned step);
/* The gain the audio path applies for the current step. */
uint32_t audio_volume_current_gain_q16(void);

/* Writes a pending change once it is AUDIO_VOLUME_SAVE_DELAY_MS old (now_ms is any
 * monotonic clock), or at once when force is true. Cheap when nothing is pending. */
void audio_volume_persist(uint64_t now_ms, bool force);

#endif /* FRONTEND_AUDIO_VOLUME_H */
