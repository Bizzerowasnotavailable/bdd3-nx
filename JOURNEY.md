# BDD3-NX journey

Port log for the Nintendo Switch NRO of BDD3. Goal: 1:1 engine port (no remake) that runs
the game's own files from `sdmc:/switch/bdd3/`, built only from code in this repo.

## Findings

### Game (recon of `og game/AVIAOZIN3/`, untracked)

- `AVIAO3.exe` is a launcher; `AVIAO3GAME.exe` is the real engine.
- Engine is **QSS-M 1.6.2** (QuakeSpasm-Spiked-Multiplayer fork; Quake 1 lineage, GPL-2.0).
  Strings: `QSS-M 1.6.2`, `LOC_LoadFile`, `localization/loc_english.txt`, `campaign.json`,
  `horde.json`, `help.json`, `lore.json`, menu commands `menu_campaign`, `menu_horde`,
  `menu_lore`, `horde_load_save_disabled`.
- `id1/pak0.pak`: `progs.dat` (v6, 583,062 bytes, 3,338 functions, 39,436 statements,
  286 fielddefs, 261 entity fields), maps `start.bsp`, `1MAPA1.bsp`, ...; `pak1.pak`,
  `pak2.pak`, `mg1/pak0.pak` (mod with its own progs), `qssm.pak` (particle configs),
  loose `id1/maps/*.bsp|.lit`, `id1/MusicPak.pk3` (ZIP music), JSON data, localization,
  fonts, gfx, `autoexec.cfg` (fov 110, `startdemos mydemo`, r_particles 2,
  r_viewmodel_quake 1, r_lerpmove/models 0, r_wateralpha 0.5, ...), `config.cfg`
  (QSS-M 1.6.2, controller binds included: ABUTTON jump, XBUTTON use, shoulders impulses).
- `progs.dat` audit (builtins in function table: 77 explicit `#N` + 19 `#0` names):
  - explicit `#N` are the standard Quake/QSS-M server builtins (`#1`..`#230`, including
    `strlen`, `substring`, `strconv`, `chr2str`, `strpad`, `infoadd/infoget`,
    `strcasecmp/strncasecmp`, `checkextension`), all present in QSS-M 1.6.5's
    `pr_ssqcbuiltins[]`.
  - `#0` names are the rerelease `ex_*` builtins (`ex_centerprint`, `ex_bprint`,
    `ex_sprint`, `ex_localsound`, `ex_walkpathtogoal`, `ex_bot_*`, `ex_CheckPlayerEXFlags`,
    `ex_finaleFinished`, `ex_draw_point/line/arrow/circle/bounds/worldtext/sphere/cylinder`).
    Every name matches an entry in QSS-M's `extensionbuiltins[]`, so QSS-M 1.6.5 loads this
    `progs.dat` without unknown-builtin warnings. Open question: several `ex_draw_*` entries
    are commented out (inactive) in QSS-M 1.6.5; need to confirm the game never calls them
    (likely only header leftovers) when campaign/menu behavior is examined.
  - QC strings mention `campaign`, `campaign_valid`; no QC functions/strings for
    campaign/horde/help/lore menus -> those are engine-fork menus, not QC.
- Upstream QSS-M 1.6.5 has `LOC_LoadFile` and mapdesc JSON (`json.c`/`jsmn.h`) but not the
  BDD3-only campaign/help/lore/horde menus; those exist only in `AVIAO3GAME.exe` and must be
  reconstructed for full parity.

## Decisions

- Base: QSS-M tag `1.6.5` (`timbergeron/QSS-M`, commit `3de3009e`) because it is the nearest
  released SDL2 1.6.x source with the progs/builtin ABI the game uses (1.6.2 is the game's
  exact version, 1.6.5 adds only fixes). Game-specific fork features get re-added later.
- Platform layer: Switch libnx + SDL2 + EGL + Mesa GL (same pattern as
  Quakespasm-NX-Modern: `main_sdl_nx.c`, `sys_sdl_nx.c`, `pl_nx.c`, glad GL loader).
- Renderer: bring-up on Mesa GL first; **deko3d backend is the committed next milestone**
  for performance, as requested (even though original Quake engine GL code does not use it).
- Tooling: Rust `xtask` compiles each C file with `aarch64-none-elf-gcc` and links with
  `aarch64-none-elf-g++ -specs=<dkp>/libnx/switch.specs`; no make, no PowerShell.
  Host builds use `cargo +nightly-x86_64-pc-windows-gnu` (MSVC host linker unavailable here).
- Repo contains engine/builder code only; `og game/`, `dist/`, `target/` stay untracked.

## Log

1. **Recon** of game data (paks, progs.dat, configs, strings) -> engine identified as QSS-M.
2. **Base copy**: QSS-M 1.6.5 `Quake/` -> `engine/Quake/`, added `glad/`, Switch platform
   files (`main_sdl_nx.c` with `userAppInit`/`appletMainLoop`/384 MB heap, `sys_sdl_nx.c`
   with SD basedir autodetect `sdmc:/switch/bdd3`, `pl_nx.c`, `nx_stubs.c` curl stubs).
3. **Switch compile fixes**: `arch_def.h`/`net_sys.h` platform lists, `quakedef.h` Switch
   GL/SDL includes, `net_udp.c` IPv6 defines, `host_cmd.c` `ICMP_Ping_Host` stub,
   `snd_voip.c` included, curl stubbed. 79 sources compile and link.
4. **xtask build**: `cargo ... -p xtask -- build` -> `dist/bdd3-nx.nro` (8,239,301 bytes),
   valid NRO header (icon + nacp embedded). Music codecs (Vorbis/MP3) absent from installed
   devkitPro portlibs -> WAV-only build for now.
5. **GL bring-up patch** in `gl_vidsdl.c` under `__SWITCH__`: force GL 3.2 compatibility
   profile, create fullscreen window at (0,0), skip desktop fullscreen/window-position calls,
   `gladLoadGLLoader(SDL_GL_GetProcAddress)` after context creation.
6. **sdmc mount**: `fsInitialize()` + `fsdevMountSdmc()` in `userAppInit`, unmount + `fsExit()`
   on exit.
7. **progs.dat audit**: all 96 builtins in the function table resolve against QSS-M 1.6.5
   (see Findings). QC references `campaign` cvar; menus for campaign/horde/help/lore are
   engine-fork only.
8. **Docs**: README, this log, GPL-2.0 LICENSE (copied from QSS-M). Local commit only.
9. **Eden test passed**: user confirmed the NRO boots and runs in Eden with the game data in
   `sdmc:/switch/bdd3/` (2026-12-27). Repo pushed to GitHub; open work moved to `TODO.md`.

## Next

- See `TODO.md`. The list starts with the deko3d renderer backend, the BDD3 fork menus
  (campaign/horde/help/lore JSON) and music codecs.
- **deko3d renderer backend**: replace the Mesa GL raster path with deko3d (texture/model/
  world surface uploads, GLSL->DKSH shader port or fixed-function emulation for GL 1.1 style
  draws in `gl_draw.c`/`gl_rsurf.c`/`gl_rmain.c`/`gl_rmodel.c`/`gl_part*.c`).
- **BDD3 fork feature parity**: campaign.json / horde.json / help.json / lore.json menus and
  `menu_campaign`/`menu_horde`/`menu_lore` commands (from `AVIAO3GAME.exe` analysis).
- **Audio**: package music codecs (Vorbis/MP3) and handle `MusicPak.pk3` (ZIP) if upstream
  QSS-M or the fork reads it; confirm `qssm.pak` loading.
- **Input parity**: Switch button swap/gyro patches from Quakespasm-NX-Modern if needed.
