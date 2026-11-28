#ifndef FRONTEND_AUDIO_PIPE_H
#define FRONTEND_AUDIO_PIPE_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

/* Audio output through an aplay subprocess (raw S16_LE stereo on its stdin),
 * for the Bluetooth and USB routes: the frontend links tinyalsa only, and
 * BlueALSA and the USB plugins need alsa-lib, which aplay brings. Spawned with
 * posix_spawn and no shell, so the device string is never interpreted.
 *
 * A blocking pipe write paces the game like a blocking device write does. The
 * pipe is shrunk to one page so it adds little latency beyond aplay's buffer.
 * There is no way to read the device fill or its underruns from here. */

#ifndef AUDIO_PIPE_APLAY
#define AUDIO_PIPE_APLAY "/usr/bin/aplay"
#endif
#define AUDIO_PIPE_RETRY_MS 2000   /* a first spawn may find the PCM still released by the player */
#define AUDIO_PIPE_ARGV_MAX 20

typedef struct {
    /* set by the caller before audio_pipe_open */
    const char * device;
    unsigned rate, period_us, buffer_us;
    void (*log)(const char * fmt, ...);
    /* state */
    pid_t pid;
    int fd;
    bool dead;               /* gave up: writes fail at once until the next open */
    char num[3][16];
    const char * argv[AUDIO_PIPE_ARGV_MAX];
} audio_pipe_t;

/* Fills p->argv from the parameters; exposed for the tests. */
void audio_pipe_build_argv(audio_pipe_t * p);

/* Spawns aplay and waits briefly to see that it stays up; retries while it
 * exits at once (device busy) for up to AUDIO_PIPE_RETRY_MS. False when it
 * could not be started: the caller falls back to another output. */
bool audio_pipe_open(audio_pipe_t * p);

/* Writes frames of interleaved stereo S16. If aplay is gone (EPIPE) it is
 * reaped and started again once, within the same bounded retry; false when
 * the audio could not be written (the pipe is then dead until reopened). */
bool audio_pipe_write(audio_pipe_t * p, const int16_t * data, unsigned frames);

/* Closes the pipe and reaps aplay; it is killed if it does not leave soon. */
void audio_pipe_close(audio_pipe_t * p);

#endif /* FRONTEND_AUDIO_PIPE_H */
