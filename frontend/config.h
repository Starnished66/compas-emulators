#ifndef FRONTEND_CONFIG_H
#define FRONTEND_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Per-emulator frontend settings, read from the "frontend" object of the
 * emulator's emulator.json (docs/PROTOCOL.md leaves unknown keys to the
 * emulator):
 *
 *   "frontend": { "buttons": ["b", "a", "select", "start"],
 *                 "options": { "core_option_key": "value" },
 *                 "option_defaults": { "core_option_key": "value" },
 *                 "settings": ["core_option_key", "another_key"],
 *                 "frameskip": "auto",
 *                 "skip_options": { "core_option_key": "value" },
 *                 "game_height_percent": 68,
 *                 "audio_stretch": false,
 *                 "code_residency": true,
 *                 "bt_buffer_ms": 100,
 *                 "volume_keys": "buttons" }
 *
 * "buttons" lists the libretro joypad buttons that get on-screen controls
 * (a, b, x, y, l, r, select, start; the D-pad is always present).
 * "options" are the answers to RETRO_ENVIRONMENT_GET_VARIABLE: a package decision
 * the player cannot change, and the pause menu does not list them.
 * "option_defaults" are answers used until the player picks another value in the
 * pause menu's settings; the core's first listed value applies to a key in neither list.
 * "settings" is the ordered list of core options the pause menu's settings page
 * shows. Only those can be changed and only their saved values are applied; keys the
 * core does not declare are ignored and so are pinned "options". Without it the
 * page shows every option the core declares that is not pinned.
 * "frameskip" is "off" (the default), "auto" (the video of the frame after
 * one that ran over its time budget is skipped, never two in a row) or "half"
 * (every second frame's video is skipped). Audio is never skipped. The core is
 * told through RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE; "skip_options"
 * are the option answers that replace "options" while a frame's video is
 * skipped, for a core that cannot skip rendering by itself but has options
 * that turn parts of it off.
 * "game_height_percent" (integer 40..80, default 68) caps the game viewport
 * height as a percentage of the display, retaining the original aspect ratio.
 * "audio_stretch" (true or false, default false): when the emulator falls
 * behind real time the audio is stretched (played slower and lower) so the
 * device buffer never runs dry; see stretch.h. Nothing changes while the
 * emulator keeps up.
 * "code_residency" (true or false, default true): pin executable code pages
 * resident in memory after settings and command-line overrides are applied.
 * "bt_buffer_ms" (integer 0..2000, default 100): total audio buffer of a Bluetooth
 * route, four equal periods of whole frames; 0 is the default. Lower is less delay
 * but gives the link less room.
 * "volume_keys" is "buttons" (the default: Vol+/Vol- are the A and B buttons) or
 * "volume" (they change the in-game volume and do not reach the core). */

#define FRONTEND_MAX_OPTIONS 32
#define FRONTEND_OPTION_TEXT 64

typedef struct {
    char key[FRONTEND_OPTION_TEXT];
    char value[FRONTEND_OPTION_TEXT];
} frontend_option_t;

typedef enum {
    FRAMESKIP_OFF,
    FRAMESKIP_AUTO,
    FRAMESKIP_HALF,
} frameskip_mode_t;

typedef struct {
    unsigned game_height_percent; /* viewport height cap, 40..80; default 68 */
    uint32_t buttons; /* bit n set: RETRO_DEVICE_ID_JOYPAD_<n> has a control */
    int option_count;
    frontend_option_t options[FRONTEND_MAX_OPTIONS];
    int default_count;
    frontend_option_t defaults[FRONTEND_MAX_OPTIONS];
    bool has_settings; /* "settings" is present: it is the whole list the player may change */
    int settings_count;
    char settings[FRONTEND_MAX_OPTIONS][FRONTEND_OPTION_TEXT];
    frameskip_mode_t frameskip;
    bool audio_stretch;
    bool code_residency;
    uint32_t bt_buffer_ms; /* Bluetooth route total buffer; 100 by default */
    bool volume_keys; /* Vol+/Vol- change the in-game volume instead of being A/B */
    uint32_t audio_buffer_ms; /* target total buffer duration; 0 selects safe 1024-frame periods */
    int skip_option_count;
    frontend_option_t skip_options[FRONTEND_MAX_OPTIONS];
} frontend_config_t;

/* The NES layout: B, A, SELECT, START and no options. */
void frontend_config_default(frontend_config_t * cfg);

/* Parses the manifest text. On any problem returns false, leaves *cfg at the
 * defaults and writes a short reason to error. A manifest without a
 * "frontend" object is fine and gives the defaults. */
bool frontend_config_parse(const char * json, size_t length, frontend_config_t * cfg, char * error, size_t error_size);

/* Value of a core option, or NULL when the manifest does not set it. */
const char * frontend_config_option(const frontend_config_t * cfg, const char * key);

/* Declared default of a core option ("option_defaults"), or NULL. */
const char * frontend_config_option_default(const frontend_config_t * cfg, const char * key);

/* Value of a core option while a frame's video is skipped, or NULL. */
const char * frontend_config_skip_option(const frontend_config_t * cfg, const char * key);

/* Sets (or replaces) a core option answer, or with skip an answer used while video is skipped;
 * false when the table is full. */
bool frontend_config_set_option(frontend_config_t * cfg, const char * key, const char * value, bool skip);

/* "off", "auto" or "half"; false for anything else. */
bool frontend_config_parse_frameskip(const char * text, frameskip_mode_t * mode);

/* Strict base-10 integer in 0..2000. */
bool frontend_config_parse_audio_buffer_ms(const char * text, uint32_t * value);

/* "on" or "off" for --code-residency. */
bool frontend_config_parse_code_residency(const char * text, bool * enabled);

#endif /* FRONTEND_CONFIG_H */
