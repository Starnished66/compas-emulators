# Adding an emulator

Any libretro core that is plain C or C++ and can be linked statically can be added. The shared frontend in
`frontend/` provides video, touch and key input, audio, saves and the quit controls; a new emulator only supplies
the core.

1. Create `emulators/<id>/` (id matches `^[a-z0-9][a-z0-9_-]{0,31}$`).
2. Add `emulators/<id>/emulator.json`, following [PROTOCOL.md](PROTOCOL.md). `id` must equal the folder name and
   `exec` must equal the id (the Makefile stages the executable under the id).
3. Add the license text of the core as `emulators/<id>/LICENSE.<Name>`. Every `LICENSE.*` file in the folder is
   shipped with the package, together with the repository `LICENSE` and tinyalsa's notice.
4. Add `emulators/<id>/core.mk`, modelled on `emulators/quicknes/core.mk`. It must:
   - fetch the core into `third_party/<id>` pinned by commit, using `$(call git_fetch,dir,url,commit)` as the rule
     for a file that exists after the fetch (set `<id>_READY` to that file);
   - set `<id>_SRCS` to the core's source list (`.c`, `.cc`, `.cpp` and `.S` are supported), with paths under
     `third_party/<id>/`. Take the list from the core's own `Makefile.common` by `include`-ing it after the fetch
     (set the variables it expects, such as `CORE_DIR`, and clear `SOURCES_C`/`SOURCES_CXX` first), not by globbing;
   - set `<id>_CFLAGS` and `<id>_CXXFLAGS` (core defines and include paths) and `<id>_INC` (the include path
     holding `libretro.h`). Copy the defines and optimisation flags of the core's own Linux or MIPS platform in its
     Makefile; leave out `-fPIC` and LTO, the core is linked statically. Do not patch the core.
5. Add the id to `EMULATORS` in the `Makefile`. Extra files (engine data, bundled games) are listed in
   `<id>_EXTRA` as `source=path-in-the-package`; bundled games go under `games/<games_dir>/`, fetched with a checksum
   (see `emulators/prboom/core.mk`). A package holds at most 16 files of at most 64 MiB each.
6. Add the `frontend` object to `emulator.json` if the system needs other buttons than the NES set (README.md), and
   core option answers: `options` pins an answer the player must not change (a package decision, such as a
   dynarec switch), `option_defaults` only sets where an option starts and stays editable in the pause menu's
   settings page. Answer order: pinned `options`, the player's value, `option_defaults`, then the first value the core
   lists for the option (what the page shows), so a core's internal default never differs from the page. `settings` is the ordered list of option keys that page shows (about 4 to 8: palette, aspect or
   overscan, sprite limit; leave out debug, accessory, link and timing options); without it the page lists every option the
   core declares through `SET_VARIABLES` that is not pinned. Options outside the list cannot be changed and their saved
   values are not applied. The touch layout is the same for every emulator
   (`frontend/controls.c`, README.md "Controls"): pick buttons from a, b, x, y, l, r, select, start and nothing else
   needs doing. It is sized from the picture the core outputs, so a tall picture gets smaller controls, and the
   `game_height_percent` cap (default 68) keeps the controls from being squeezed further.
7. Add a test ROM to `tools/smoke.sh` (a freely licensed one downloaded in `tools/fetch_test_roms.sh`, or a tiny
   original one from `tools/make_test_roms.py`), then run `make`, `make smoke` and `make check`, and try the
   executable on a device. `make check` validates the manifests; the
   smoke test runs `--bench` under qemu and reports a save state round trip for each core.

Things learned the hard way:

- Every `core.mk` is included into the same Makefile: the shared names a core's `Makefile.common` wants (`CORE_DIR`,
  `SOURCE_DIR`, `SOURCES_C`...) are overwritten by the next core. Use `:=` for lists taken from it, and build the
  flags from `<id>_DIR`, never from those shared names (a lazy `=` flag would see the last core's value).
- `tools/build_index.py --check-manifests emulators` applies the limits of the player's own parser, which are
  stricter than PROTOCOL.md in places (system id <= 15, system name <= 32, catalog <= 64 KiB). Run `make check`.
- Check the license of every compiled source file, not only the repository: some cores bundle a CPU or sound chip
  emulator under different terms. Ship notices for them in the `LICENSE.*` file.
- A core with a MIPS dynamic recompiler (gpSP) must be built with the `-fPIC -DPIC` its MIPS platforms use: the
  recompiled code then loads `$t9` before calling C helpers, which PIC MIPS code needs. Its translation cache is a
  writable and executable `.jit` segment of the executable.
- A slow core can set `frontend.frameskip` (README.md); a core that honors `RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE`
  then skips drawing on skipped frames, any other can list `skip_options` that make its rendering cheaper.
- A core that may run below real time can set `frontend.audio_stretch` (README.md): the audio is then stretched
  only while the device buffer runs low.
- Cores that render audio at a rate the codec lacks (gpSP: 32768 Hz) are resampled to 48000 Hz by the frontend.
- Cores load their own save state data; `--bench` serializes, runs 30 frames, restores, and compares. A core that
  fails the comparison (Gearsystem differs in a few bytes) still loads its states, but check it by hand.

A core written in C only still links through the C++ driver; add its sources as `.cpp` or extend the object rules
in the `Makefile` with a C pattern. The frontend supports the libretro API features the cores here use (video refresh in 0RGB1555, RGB565 or
XRGB8888 with any geometry and runtime geometry changes, batched or single-sample audio, joypad input on port 0,
battery RAM saves, save states, core options answered from `emulator.json` and the player's settings; cores must list them through
`SET_VARIABLES`, which is what they do while `GET_CORE_OPTIONS_VERSION` is unanswered); a core that needs more (disk control,
hardware rendering, other input devices) needs frontend work first.

Changing anything under `frontend/` affects every emulator. Release by pushing a tag `v*`; the player's catalog
always reads the latest release.
