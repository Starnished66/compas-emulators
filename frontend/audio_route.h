#ifndef FRONTEND_AUDIO_ROUTE_H
#define FRONTEND_AUDIO_ROUTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Where the player wants the emulator's audio, from the environment it sets at
 * launch (docs/PROTOCOL.md). Pure parsing and the USB gain, no device access. */

typedef enum {
    AUDIO_ROUTE_WIRED,       /* tinyalsa card 0 device 0, as always */
    AUDIO_ROUTE_BLUETOOTH,   /* aplay to a BlueALSA PCM at exactly the negotiated rate */
    AUDIO_ROUTE_USB          /* aplay to a USB DAC PCM, the player's volume applied here */
} audio_route_kind_t;

#define AUDIO_ROUTE_DEVICE_MAX 96
#define AUDIO_ROUTE_RATE_MIN 8000u
#define AUDIO_ROUTE_RATE_MAX 192000u
#define AUDIO_GAIN_ONE 65536u    /* gain as 16.16 fixed point */

typedef struct {
    audio_route_kind_t kind;
    char device[AUDIO_ROUTE_DEVICE_MAX];
    unsigned rate;           /* Bluetooth only: the one rate the PCM may be opened at */
    uint32_t gain_q16;       /* USB only: 0..AUDIO_GAIN_ONE */
} audio_route_t;

/* Parses the three variables (any may be NULL). Unset or empty output, or
 * "wired", is the wired route with *problem left NULL. A malformed value of a
 * known route (missing device, rate outside 8000..192000, a USB gain that is
 * missing or not a finite number in [0,1]) or an unknown output name gives the
 * wired route and a short reason in *problem. Numbers use the C locale. */
audio_route_kind_t audio_route_parse(const char * output, const char * device, const char * rate,
                                     const char * gain, audio_route_t * out, const char ** problem);

/* The player's gain on this route: the USB gain, unity for every other route. */
uint32_t audio_route_output_gain(const audio_route_t * route);

/* A routed output that failed for good: the route becomes the wired one (and the
 * USB gain no longer applies). True when it changed, false when it already was wired. */
bool audio_route_fall_back_to_wired(audio_route_t * route);

/* Multiplies interleaved samples by gain_q16 / 65536 with saturation. A gain
 * of AUDIO_GAIN_ONE leaves them untouched, 0 gives silence. */
void audio_gain_apply(int16_t * samples, size_t count, uint32_t gain_q16);

#endif /* FRONTEND_AUDIO_ROUTE_H */
