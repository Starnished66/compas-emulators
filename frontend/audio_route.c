#include "audio_route.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static bool device_valid(const char * device) {
    if (!device || !device[0] || strlen(device) >= AUDIO_ROUTE_DEVICE_MAX) return false;
    for (const char * p = device; *p; p++)
        if ((unsigned char) *p < 0x20 || (unsigned char) *p > 0x7e) return false;
    return true;
}

static bool parse_rate(const char * text, unsigned * rate) {
    if (!text || !text[0]) return false;
    char * end;
    unsigned long v = strtoul(text, &end, 10);
    if (*end || text[0] == '-' || v < AUDIO_ROUTE_RATE_MIN || v > AUDIO_ROUTE_RATE_MAX) return false;
    *rate = (unsigned) v;
    return true;
}

static bool parse_gain(const char * text, uint32_t * q16) {
    if (!text || !text[0]) return false;
    char * end;
    double v = strtod(text, &end);
    if (*end || !isfinite(v) || v < 0.0 || v > 1.0) return false;
    *q16 = (uint32_t) (v * AUDIO_GAIN_ONE + 0.5);
    return true;
}

audio_route_kind_t audio_route_parse(const char * output, const char * device, const char * rate,
                                     const char * gain, audio_route_t * out, const char ** problem) {
    memset(out, 0, sizeof(*out));
    out->kind = AUDIO_ROUTE_WIRED;
    *problem = NULL;
    if (!output || !output[0] || !strcmp(output, "wired")) return out->kind;
    bool usb = !strcmp(output, "usb");
    if (!usb && strcmp(output, "bluetooth")) {
        *problem = "unknown output name";
        return out->kind;
    }
    if (!device_valid(device)) {
        *problem = "missing or invalid device";
        return out->kind;
    }
    if (usb ? !parse_gain(gain, &out->gain_q16) : !parse_rate(rate, &out->rate)) {
        *problem = usb ? "missing or invalid gain" : "missing or invalid rate";
        out->gain_q16 = 0;
        out->rate = 0;
        return out->kind;
    }
    strcpy(out->device, device);
    out->kind = usb ? AUDIO_ROUTE_USB : AUDIO_ROUTE_BLUETOOTH;
    return out->kind;
}

uint32_t audio_route_output_gain(const audio_route_t * route) {
    return route->kind == AUDIO_ROUTE_USB ? route->gain_q16 : AUDIO_GAIN_ONE;
}

bool audio_route_fall_back_to_wired(audio_route_t * route) {
    if (route->kind == AUDIO_ROUTE_WIRED) return false;
    memset(route, 0, sizeof(*route));
    route->kind = AUDIO_ROUTE_WIRED;
    return true;
}

void audio_gain_apply(int16_t * samples, size_t count, uint32_t gain_q16) {
    if (gain_q16 == AUDIO_GAIN_ONE) return;
    if (gain_q16 == 0) {
        memset(samples, 0, count * sizeof(samples[0]));
        return;
    }
    for (size_t i = 0; i < count; i++) {
        int64_t v = ((int64_t) samples[i] * gain_q16) >> 16;
        samples[i] = (int16_t) (v > INT16_MAX ? INT16_MAX : v < INT16_MIN ? INT16_MIN : v);
    }
}
