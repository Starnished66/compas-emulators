# Compás Emulators

Emulator packages for [Compás](https://github.com/Starnished66/compas-player), the music player firmware for HiBy
R1, R3 Pro II and R3II 2025. The player lists them in its store, installs them in the `.emulators` folder of the SD card and
launches games from the SD card. The interface between the two is [docs/PROTOCOL.md](docs/PROTOCOL.md).

Supported displays are HiBy R1 (480×800), R3 Pro II (480×720), and R3 II 2025 (320×480).
TempoTec V1 is excluded from emulator support because its 240×320 display is too small for these controls.

| Emulator | Systems (games folder under `Games/`) | Core | Core license |
| --- | --- | --- | --- |
| QuickNES | NES (`NES`: .nes) | [QuickNES_Core](https://github.com/libretro/QuickNES_Core) | LGPL-2.1-or-later |
| gpSP | Game Boy Advance (`GBA`: .gba .agb), dynamic recompiler, built-in BIOS | [gpsp](https://github.com/libretro/gpsp) | GPL-2.0-or-later |
| Gearsystem | Master System (`MasterSystem`: .sms), Game Gear (`GameGear`: .gg), SG-1000 (`SG-1000`: .sg) | [Gearsystem](https://github.com/drhelius/Gearsystem) | GPL-3.0 |
| Gearboy | Game Boy (`GB`: .gb .dmg), Game Boy Color (`GBC`: .gbc .cgb) | [Gearboy](https://github.com/drhelius/Gearboy) | GPL-3.0 |
| Beetle WonderSwan | WonderSwan (`WonderSwan`: .ws), WonderSwan Color (`WonderSwanColor`: .wsc) | [beetle-wswan-libretro](https://github.com/libretro/beetle-wswan-libretro) | GPL-2.0-or-later |
| PrBoom | Doom engine (`Doom`: .wad), ships with Freedoom Phase 1 (BSD-3-Clause) in the package | [libretro-prboom](https://github.com/libretro/libretro-prboom) | GPL-2.0 (most files "or later") |
| Beetle PCE Fast | PC Engine / TurboGrafx-16 HuCards (`PCEngine`: .pce) | [beetle-pce-fast-libretro](https://github.com/libretro/beetle-pce-fast-libretro) | GPL-2.0-or-later |

None needs a BIOS. Compressed archives (.zip, .7z) are not supported. Each package ships the core's license text next
to the executable.

PrBoom applies a tracked upstream-source patch when fetched: composite texture allocations register their
cache owner pointers, so purging under the 8 MiB threshold clears stale entries before they are reused.
Gearboy also applies a tracked core patch so restored clock state includes elapsed time between sessions without
counting the previous session twice.

## Controls

On screen, one layout serves every emulator (it follows the Game Boy layout, scaled to the panel). The game picture is
at the top; below it, on the left, an 8-way D-pad: a 3x3 grid where the corners press two directions, the middle
presses nothing, and a thumb can slide between cells without lifting. On the right, A and B as round buttons on a
diagonal (B lower and to the left). Emulators with X or Y get a diamond (Y left, X top, A right, B bottom) in the same
place, with smaller buttons. L and R are wide bars above the D-pad and buttons. SELECT and START are pills under
everything. When the panel is too short for that row (a tall picture on the R3 Pro II or the R3 II 2025, which has the
smallest screen), they become invisible zones in the bottom left and right corners of the picture instead. A tap in
the middle of the picture opens the pause menu. Which buttons exist is per emulator (the `frontend.buttons` list in its
`emulator.json`). Touches on several controls at once work, each one on its own.

Physical keys (the same on all boards):

| Key | Default | Emulators with L/R | Emulators with X/Y and no L/R |
| --- | --- | --- | --- |
| Volume up | A | A | A |
| Volume down | B | B | B |
| Play/pause | START | START | START |
| Previous | SELECT | L | SELECT |
| Next | A | R | X |
| Power, short press | open or close the pause menu | | |
| Power, hold 1 s | exit, from anywhere | | |

A key whose button the emulator does not have does nothing. gpSP has L and R, so SELECT is touch only there.

### Doom (PrBoom)

All eight buttons are used (classic gamepad layout of the core): the D-pad moves forward and back (up, down) and turns
(left, right); B held makes left and right strafe; A uses and opens doors (and confirms in menus); X fires; Y runs;
L and R strafe left and right; SELECT shows or hides the automap; START opens the menu (B or SELECT goes back in menus).
The package carries `prboom.wad` (the engine's own data, built from the core's repository) and Freedoom 0.13.0
(`freedoom1.wad`, BSD-3-Clause) as a bundled game, installed under `games/Doom/` inside the
emulator's folder and listed next to the WADs you copy into `Games/Doom` on the SD card (your own Doom, Doom II or
other WADs work; an add-on WAD needs its game's IWAD in the same folder). `freedoom2.wad` is not bundled: its larger
maps run out of memory on the R1 next to the player. The settings in its `emulator.json` use the
core's 320x200 16-bit renderer, no threaded rendering, WADs memory-mapped, and a 16 MB asset cache to fit the
device's memory.

### Pause menu

Tap the middle of the game picture (a quick tap, under about 300 ms and 24 px of movement, in the middle third of the
game area both ways) or press the power key briefly. The game stops, the sound is silenced, and a dimmed picture shows
the rows RESUME, SAVE STATE, LOAD STATE, SETTINGS, RESET and EXIT. Tap a row to use it; the power key closes the menu.

- SAVE STATE writes one slot, `<game name>.state`, next to the ROM, and stays in the menu showing SAVED or FAILED.
- LOAD STATE restores it and resumes; it is greyed out when there is no state file. A state of another size shows FAILED.
- Both are greyed out for a core that cannot save states.
- SETTINGS opens the settings page (below).
- RESET restarts the game and resumes. EXIT leaves the emulator (battery saves are written as usual).

### Settings

The settings page lists Volume, Grid and the core's own options, one row each: the name on top, the value under it
between `<` and `>`. Tap the left quarter of a row for the previous value and the rest for the next one (they wrap
around). On the volume bar a tap in the middle sets that step, `<` and `>` move one step (0 is mute, 20 is full).
BACK, UP and DOWN sit along the bottom, and a swipe also moves the list when it does not fit one screen. Leaving the
page (BACK or the power key) saves the choices and the core reads its options again at once.

- **Grid** is `off`, `lcd` (a thin darker gap, 75% brightness, between the scaled pixels) or `dots` (deeper gaps at
  50%, and with 4x pixels also rounded corners). It exists only where the picture is scaled by an exact 3x or 4x in
  RGB565, such as Game Boy and Game Gear on a 480 pixel wide screen; elsewhere the row is greyed out and the picture
  is drawn as usual. `off` costs nothing.
- **Core options** are what the core lists through `RETRO_ENVIRONMENT_SET_VARIABLES` (`Description; v1|v2|...`, the
  first value is the core's default). Each emulator's `settings` list (see below) picks which of them the page
  shows, in that order; options the emulator's `options` pin are never shown. Every shipped emulator has a short list
  (3 to 6 options: palette, aspect or overscan, sprite limit and the like).

The choices are kept per emulator in the file `settings` in the emulator folder: plain `grid=lcd` and
`option.<core key>=<value>` lines, written atomically and read before the core starts. Unknown keys are ignored, options not in
the emulator's `settings` list are not applied, and a value the core no longer offers is dropped. The volume has its own file, `volume`.

Battery RAM is saved beside the ROM as `<game name>.srm`. Cores with a battery-backed real-time clock, including Gearboy MBC3 games, also save `<game name>.rtc`. Keep both files when backing up a game. The clock can then retain its state and account for elapsed time between sessions; existing `.srm` saves remain unchanged. RTC sidecars are core-specific, so files from another emulator are not assumed compatible.

## Emulator settings in `emulator.json`

The player ignores unknown manifest keys, so each emulator keeps its frontend settings in a `frontend` object:

```json
"frontend": { "buttons": ["b", "a", "l", "r", "select", "start"], "options": { "gpsp_drc": "enabled" } }
```

`buttons` lists the on-screen buttons (any of a, b, x, y, l, r, select, start; the D-pad is always drawn; the default
is the NES set `b, a, select, start`). `options` are the answers the frontend gives when the core asks for its options
(`RETRO_ENVIRONMENT_GET_VARIABLE`) and the player cannot change them. `option_defaults` has the same form but only
sets where an option starts: the player can change it in the settings. The answer to a core's request is the
pinned `options`, then the player's value (only for options on the settings page), then `option_defaults`, then the
first value the core lists for that option (its declared default, which the page shows too). Only a key the core
never lists gets no answer.
For example Gearboy declares `"option_defaults": { "gearboy_sgb_border": "Disabled" }` so Super Game Boy games keep
the plain 160x144 picture.

`settings` is the ordered list of core option keys the pause menu's settings page shows after Volume and Grid:
`"settings": ["gearboy_palette", "gearboy_sgb_border"]`. Only those options can be changed, and only their saved values
are applied; a key the core does not declare is skipped (with a log line), and so is a pinned `options` key. Without
`settings` the page lists every option the core declares that is not pinned. Keep it to what a player on a small
handheld would change: picture, a few gameplay switches, nothing that risks timing. The frontend reads the file from
its working directory, which the player sets to the emulator's folder.

`frameskip` (`off` by default, `auto` or `half`) drops the video of some frames while the audio of every frame is kept:
`auto` skips the frame after one whose `retro_run` took longer than the frame time (never two in a row), `half` every
second frame. The core is told through `RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE` (not answered while `frameskip` is
`off`), and `skip_options` are option answers used instead of `options` during a skipped frame, for a core that cannot
skip drawing but has options that turn parts of it off. For testing, the executable also takes `--opt key=value`,
`--skip-opt key=value` and `--frameskip MODE` over the manifest, and `--bench N` reports rendered against total frames
(`--budget-ms N` gives the `auto` policy another frame time).

`--stats-interval N` enables an interactive stderr report every N seconds (disabled by default). Its frame rate is
emulated frames per second against the core's current target; presenter frames shown are not counted. Core time
includes the native-frame copy callback. Scaling time is reported separately: it runs on the presenter thread
during interactive play and synchronously in headless benchmarks or pause snapshots. Audio time is elapsed time in
the audio write path, including blocking pacing, and is not CPU time. The report also gives process CPU use, audio
underruns since the last report, and RSS and swap from `/proc`. A report interval restarts after pause-menu activity
or an audio-rate reopen. For listening benchmarks, leave periodic statistics disabled and avoid synchronous SD
telemetry: logging and SD writes during play can themselves cause audio underruns. Collect final session counters
after exit and distinguish startup interruptions from steady-state results.

`audio_stretch` (`false` by default) is for a core that cannot always keep up with real time. The frontend paces the
game on blocking audio writes, so a slow core drains the device buffer and the audio crackles. With `audio_stretch`
the frontend reads the buffer fill after every write and, only while the fill is low, lowers the resampling ratio
(down to 0.75) so the game plays slightly slower and lower instead; the ratio is exactly 1.0 and the audio path
unchanged while the core keeps up. At the end of a session (stderr) it logs the minimum and average
ratio, the share of time stretched and the average fill, and every 10 s while stretched the current ratio and fill.
Underruns are counted from the device itself (a write failing with EPIPE; the device is opened with `PCM_NORESTART`
so tinyalsa reports it, `frontend/xrun.c`), never estimated from the fill. Native-resolution video is copied into a bounded latest-frame queue
(`frontend/present.c`); the presenter scales only the newest waiting frame and then writes/pans the framebuffer.
The core never waits for scaling or display refresh during steady-state play. Source buffers may be reused
immediately, and geometry changes safely drain and resize the queue. The session log ends with core, scaling,
audio and pan timings.
`--audio-stretch on|off` overrides the manifest. The controller is `frontend/stretch.c`.

`frontend.code_residency` defaults to `true`, which pins the frontend's executable code pages resident after
`emulator.json` is loaded and command-line overrides are applied. Set it to `false` or pass
`--code-residency off` to disable pinning; `--code-residency on` enables it for that run.

`audio_buffer_ms` defaults to 46, with `--audio-buffer-ms N` overriding the manifest (integer 0..2000).
Four power-of-two periods approximate the requested total latency; 46 ms selects 512-frame periods at
44.1/48 kHz. A refused configuration retries with the established 1024-frame periods. Three real underruns
in a nonstandard period size switch permanently to 1024 for that session, including later rate changes.
Set 0 to select 1024 from the start; gpSP ships this safe-buffer setting. Requested latency is not a guarantee
of the device's negotiated behavior. The frontend checks the actual period geometry after opening PCM. If the
driver changes it, the frontend reopens with start/stop thresholds set to the negotiated total frame capacity
and the wake-up threshold set to the negotiated period size, then verifies that geometry stayed stable. Invalid
or repeatedly changing geometry fails the open instead of running with mismatched thresholds.
Audio underrun counters remain cumulative across device reopens. No frames or audio are skipped by this policy.

Audio output follows the player's route (`docs/PROTOCOL.md`). Wired output is the tinyalsa path described above. With
a Bluetooth or USB route (`COMPAS_AUDIO_*` environment) the frontend pipes raw S16_LE to an `aplay` subprocess
(`frontend/audio_pipe.c`, route parsing and the USB gain in `frontend/audio_route.c`). Bluetooth is resampled to,
and opened at, the negotiated rate only; USB gets the player's volume applied in the frontend. The pipe paces the
game like a blocking device write does, but the device fill and underruns cannot be read through it, so
`audio_stretch` is off and underruns are reported as not measured. If the routed output cannot be opened the
frontend falls back to the wired one and logs why. The same happens during play: when `aplay` dies and cannot be
restarted (headphones off, DAC unplugged) the frame in flight is dropped, the route becomes wired, the resampler is
set up for the wired rate and the tinyalsa device is opened with all the wired policies above. The USB gain no
longer applies after that, since the wired volume is the codec's.

`bt_buffer_ms` (default 100, integer 0..2000, `--bt-buffer-ms N` overrides it, 0 is the default) is the total
buffer of a Bluetooth route: four equal periods of whole frames at the negotiated rate (1200 frames at 48 kHz), each
at least 64 and at most 4096 frames. The pipe to `aplay` stays one page. USB keeps using `audio_buffer_ms`. The
session log states the period and buffer. Lower values cut delay but leave the link less room for jitter.

In-game volume (`frontend/audio_volume.c`) is a software gain on every route: steps 0 to 20, step 0 is mute, step 20
(the default) is unity and passes the samples through untouched, and each step down is 2.5 dB quieter. On USB it
multiplies the player's gain. The step is kept per emulator in the file `volume` in the emulator folder, written
atomically about a second after the last change and when audio closes. `--volume N` sets it for one run without
saving. The pause menu uses `audio_volume_step_get`, `audio_volume_step_set` and `audio_volume_step_count`.
`volume_keys` in the `frontend` object is `"buttons"` (the default: Vol+ and Vol- are A and B) or `"volume"`
(they change the in-game volume and never reach the core).

The shared nearest-neighbor scaler (`frontend/video_scale.c`) has exact 2x, 3x and 4x RGB565 paths with
paired aligned stores and repeated-row copies, a 320-to-480 specialization, and mapped fallbacks for other
sizes and RGB1555/XRGB8888 input. Aspect ratio, margins and pixel output are unchanged. The queue and
scaler are shared by all seven shipped emulators. Emulator cores and the hot frontend/scaler objects use
`-O3`; other frontend helpers remain at `-O2`. No emulation timing shortcut or additional fast-math flag is enabled.

Device builds also attempt to pin read-only main-executable text pages (`frontend/residency.c`) to reduce
code-page faults during memory pressure. Pinning is best effort and bounded by 4 MiB, one eighth of available
memory, and the process memlock limit. It excludes writable data, heaps, the read-only tail beyond the last
code page and libraries; missing permissions never prevent a game from starting. Actual speed and latency
improvements still require device measurements.

WonderSwan ships upstream's 60 Hz mode enabled, leaves the core's audio sample rate at its upstream default,
and limits the game area to 55% of screen height to leave room for controls. Its eight visible buttons are
B, A, X, Y, L, R, Select and Start, in both orientations. Select manually toggles the core's rotation for portrait
games such as Judgement Silversword; portrait orientation is not forced for all games.

These settings reduce rendering work and avoid known buffer-threshold mismatches; they do not guarantee
hiccup-free audio for every game or device. Continued listening and representative gameplay tests remain necessary.

## Layout

```
frontend/            shared libretro frontend (video, touch, audio, pause menu, settings), one copy used by every emulator
emulators/<id>/      emulator.json, core.mk (how to fetch and build the core), license text
tools/build_index.py builds dist/ (assets named <id>--<file>) and dist/index.json, checks manifests
tools/smoke.sh       runs each executable under qemu-mipsel on a test ROM
tools/fetch_test_roms.sh, tools/make_test_roms.py   test ROMs for the smoke test (tests/roms, gitignored)
docs/                PROTOCOL.md, ADDING_AN_EMULATOR.md
```

Each emulator is a single static executable: the frontend plus its core, linked together. The frontend takes the ROM
path as its argument (`<exec> <rom>`) and `--bench N` to run N frames headless.

## Building

Needs git, make, python3 and the `mipsel-linux-musl-` cross toolchain (GCC with musl, found on `PATH`; override the
prefix with `CROSS_PREFIX`). `.github/scripts/install-toolchain.sh DIR` downloads the one CI uses and checks its
SHA-256. From a checkout next to compas-player, its toolchain works:

```
PATH=../compas-player/toolchains/mipsel-linux-musl-cross/bin:$PATH make
```

| Command | Result |
| --- | --- |
| `make` | `build/target/<id>/<id>`, a static stripped MIPS32 executable per emulator |
| `make check` | checks every manifest against the player's rules (needs Python 3) |
| `make smoke` | runs every executable under `qemu-mipsel` on a test ROM (`tools/fetch_test_roms.sh` fetches them); skipped if qemu is missing |
| `make package TAG=v...` | stages each emulator and writes `dist/` with `index.json`; `TAG` defaults to `dev` |

Cores and tinyalsa are fetched into `third_party/` (gitignored), pinned by commit (each `emulators/<id>/core.mk` has
its URL and SHA). Tracked compatibility patches are declared in the relevant `core.mk` and applied after fetching.
`make distclean` removes the fetched sources.

`tools/build_index.py --validate dist` re-checks a finished `dist/` against the protocol, including every file's size
and SHA-256.

## Releasing

Push a tag `v*` (for example `v2026.10.16.1`). The Release workflow builds, runs the self-test, validates the index and
creates a GitHub release with every file in `dist/` as an asset. The player reads
`https://github.com/Starnished66/compas-emulators/releases/latest/download/index.json`.

## Installing by hand

Copy the files of an emulator from a release into `.emulators/<id>/` on the SD card (keeping the `dest` paths of the
index, for example `games/Doom/freedoom1.wad`), and put games in `Games/<games folder>` on the SD card.

## Experimental cores

`make experimental` builds `experimental/<id>` (Sega Mega Drive / Genesis: ClownMDEmu and BlastEm) for speed
measurements on the device only. They are not in `EMULATORS` and are never packaged.
`tools/clownmd_variants.sh` builds ClownMDEmu speed-test variants (compiler flags, run options, frameskip) into
`build/target/clownmd-variants/` with a `VARIANTS.txt`, and `tools/clownmd_bench.sh` times them under qemu.

Emulators in `HELD` (`Makefile`) are built and can be staged with `make stage-<id>` but are not in `make package`
until moved to `EMULATORS`.

## Adding an emulator

See [docs/ADDING_AN_EMULATOR.md](docs/ADDING_AN_EMULATOR.md).

## License

The frontend is derived from Compás player code and is GPL-3.0 ([LICENSE](LICENSE)). The cores keep their own licenses
(table above) and tinyalsa is BSD-style; each package ships those notices next to its executable. The WonderSwan core
contains an NEC V30MZ emulator that asks for credit to its author, given in `LICENSE.WonderSwan`.

For compiler ablations, use a fresh build directory and a per-core final flag override,
for example `make BUILD=build/pce-o2 CORE_OPT_pce="-O2 -fno-unroll-loops" stage-pce`.
Changing compiler flags requires a fresh build directory. Device timing, audio and
memory measurements decide the selected policy; host/QEMU speed is not a substitute.
