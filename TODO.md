# BDD3-NX TODO

Handoff list. Read `JOURNEY.md` first for the recon findings and design decisions.

## Current state (works)

- `cargo +nightly-x86_64-pc-windows-gnu run -q -p xtask -- build` -> `dist/bdd3-nx.nro` (about 8.2 MB).
- User confirmed the NRO boots and runs in Eden with the game data at `sdmc:/switch/bdd3/`.
- Engine: QSS-M 1.6.5 (QuakeSpasm Spiked Multiplayer, Quake 1 lineage) + libnx/SDL2/EGL/Mesa GL layer.
- `progs.dat` from the game's `id1/pak0.pak` resolves all 96 builtins in QSS-M 1.6.5.
- No game code or game data is tracked in git. Keep it that way (`og game/`, `dist/`, `target/` are ignored).

## P0 - required for a complete 1:1 port

- [ ] **deko3d renderer backend.** The original engine uses OpenGL 1.x immediate-mode calls
  (glBegin/glEnd in `gl_draw.c`, `gl_rmain.c`, `gl_rmodel.c`, `gl_rsurf.c`, `gl_part*.c`,
  `gl_rmisc.c`). Add a deko3d (`<deko3d.h>`, devkitPro `deko3d` 0.5.0 is installed) rendering
  path that replaces the Mesa GL draw path on Switch: command lists + swapchain on the
  fullscreen window, texture uploads (WAL/BC compressed or RGBA8), shaders as DKSH (port the
  GLSL 110 shaders in `gl_shaders.c` or emulate the fixed-function combos), world surfaces,
  alias models, sprites, particles, 2D/HUD, gamma/overbright. Keep the GL path buildable as
  reference/fallback. Verify visuals against the PC game screenshots.
- [ ] **BDD3 fork engine features missing from upstream QSS-M 1.6.5.** `AVIAO3GAME.exe`
  (2,287,104 bytes) is a QSS-M 1.6.2 fork with extra features not in upstream 1.6.5:
  `campaign.json` (29 maps), `horde.json`, `help.json`, `lore.json`, `localization/loc_*.txt`
  menus, commands `menu_campaign`, `menu_horde`, `menu_lore`, `horde_load_save_disabled`,
  `campaign` / `campaign_valid` cvars. QC only references the `campaign` cvar; the menus are
  engine-side. Recover the fork logic (decompile/strings of `AVIAO3GAME.exe`; REA tooling not
  connected here - use Ghidra/objdump) and reimplement it in the engine so menus, campaign
  progression, horde mode, lore/help screens and localization match the PC game 1:1.
- [ ] **Music.** `id1/MusicPak.pk3` is a ZIP with the soundtrack. The build has no Vorbis/MP3
  decoder: devkitPro portlibs installed here lack `libvorbisfile`/`libvorbis`/`libogg`/`libmpg123`
  (xtask prints "no music codec portlibs found; building with WAV only"). Install those portlibs
  (or bundle a decoder in the repo), enable `USE_CODEC_VORBIS`/`USE_CODEC_MP3` in xtask, and make
  the engine load music from `MusicPak.pk3` (ZIP) the way the PC fork does (likely a PAK-like
  virtual file or extracted to `id1/music/` on first run; check `AVIAO3GAME.exe` strings).
- [ ] **Verify gameplay 1:1 in Eden.** Check the main menu/demo background (`startdemos mydemo`
  in `autoexec.cfg`), starting a campaign map, saves (`sv_autoload 0`), `mg1` mod folder,
  `qssm.pak` particle configs, `cl_contentfilter`, `cl_nopext`, water alpha, fov 110. Report
  any mismatch with the PC version.

## P1 - polish and open questions

- [ ] `ex_draw_point/line/arrow/circle/bounds/worldtext/sphere/cylinder` are `#0` builtins in
  the game's `progs.dat` but inactive (commented out) in QSS-M 1.6.5. Confirm the QC never
  calls them; if it does, enable them from the fork.
- [ ] Input parity: port the Quakespasm-NX-Modern `in_sdl.c` patches (gyro via
  `hidGetSixAxisSensorHandles`, controller button layout, no OSK text mode) if the current
  SDL2 gamecontroller mapping feels wrong on hardware. Default binds already come from the
  game's `config.cfg` (A jump, X use, LB/RB impulses, + = menu).
- [ ] Real hardware test (not only Eden): SD card paths, performance, sleep/home exit.
- [ ] Audio output check (SDL2 audio, 48 kHz) and volume/music cvar wiring.
- [ ] `mg1/pak0.pak` (has its own `progs.dat`, 434,618 bytes): make sure the mod loads and runs.
- [ ] Cleanup: harmless dead branch for an empty icon path in `xtask/src/main.rs`; stale
  Makefiles from QSS-M in `engine/Quake/` are unused by xtask.

## Build / test notes

- Build: `cargo +nightly-x86_64-pc-windows-gnu run -q -p xtask -- build` (from repo root).
  `--debug`, `--jobs N`, `--no-link` are supported. `cargo ... -p xtask -- env` prints paths.
- Host Rust must be the `windows-gnu` toolchain on this machine (the default MSVC toolchain
  has no working host linker). `xtask` compiles C files directly with `aarch64-none-elf-gcc`
  and links with `aarch64-none-elf-g++ -specs=<dkp>/libnx/switch.specs`; it sets
  `DEVKITPRO=C:/devkitPro` for the linker.
- Eden SD card folder: `C:/Users/Charlie/AppData/Roaming/eden/sdmc`. NRO goes to
  `switch/bdd3-nx.nro`, game data (copy of `og game/AVIAOZIN3/` without exe/dll) goes to
  `switch/bdd3/`. Runtime errors are written to `sdmc:/switch/bdd3/error.log`.
- Don't run commands that rewrite git history or deploy without the user's OK.
