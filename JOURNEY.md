# BDD3-NX journey

Port log for the Nintendo Switch NRO of BDD3. What was recovered from the PC exe is in
`docs/REVERSE-ENGINEERING.md`; this file is the history. Goal: 1:1 engine port (no remake) that runs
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
    are commented out (inactive) in QSS-M 1.6.5. **Settled (log 11):** the game never calls
    them.
  - QC strings mention `campaign`, `campaign_valid`; no QC functions/strings for
    campaign/horde/help/lore menus -> those are engine-fork menus, not QC.
- Upstream QSS-M 1.6.5 has `LOC_LoadFile` and mapdesc JSON (`json.c`/`jsmn.h`) but not the
  BDD3-only campaign/help/lore/horde menus; those exist only in `AVIAO3GAME.exe` and must be
  reconstructed for full parity.

## Decisions

- Base: QSS-M tag `1.6.5` (`timbergeron/QSS-M`, commit `3de3009e`) because it is the nearest
  released SDL2 1.6.x source with the progs/builtin ABI the game uses (1.6.2 is the game's
  exact version, 1.6.5 adds only fixes). Game-specific fork features get re-added later.
- Platform layer: Switch libnx + SDL2 + deko3d (same pattern as Quakespasm-NX-Modern:
  `main_sdl_nx.c`, `sys_sdl_nx.c`, `pl_nx.c`, glad GL loader). Bring-up was on Mesa GL; that
  path and its files were removed in log 27.
- Renderer: deko3d (log 14). It implements the GL calls the engine makes, so the engine's
  renderer files stay as in QSS-M. It is the only renderer now.
- Testing: the person who owns the game runs it; every start writes a log to
  `sdmc:/switch/bdd3/logs/` to work from (log 15).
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
10. **Base engine, for the record**: QSS-M 1.6.5 is the engine. Quakespasm-NX-Modern provided the
    Switch start-up/system/platform files and the GL loader; its gyro and button patches are not
    ported.
11. **Fork recovery**: disassembled `AVIAO3GAME.exe` (capstone, rz-ghidra). Found and rebuilt the
    Unicode glyph text, all fork menus, horde folder switching, the game-over menu and the two
    fork builtins (`#50 unlock_achievement`, `#71 update_stat`). Correction to log 7: those two
    numbers are empty slots in stock QSS-M (calling one stops the game), so "all 96 builtins
    resolve" was wrong until now.
12. **Music**: Ogg Vorbis through the bundled `stb_vorbis`, no portlib needed. Correction: the
    game plays loose `id1/Music/trackNN.ogg`; `MusicPak.pk3` uses a DarkPlaces path this engine
    family never reads.
13. **Mesa GL problem**: in Eden, `map 1MAPA1` closes the emulator itself (ucrtbase 0xc0000409).
    Turning things off one at a time pointed to drawing entities: with `-noglslalias` the map
    runs, but the world has flat colours and no textures. Real hardware unknown. Not fixed;
    replaced by deko3d.
14. **deko3d renderer**: `nx_dk.c` + `engine/shaders/` (14 shader variants, compiled by `uam` in
    xtask). Built with `--gpu-checks` (deko3d's checking library). Not run yet; its calls were
    compared by reading with the 209 rules in that library.
15. **Logging**: `nx_log.c` writes one log per start with console, renderer errors, slow frames,
    speed and a crash report. `xtask symbolize` names the addresses (tried on a made-up log). Not
    run on the device yet.
16. **Launcher check**: `AVIAO3.exe` 0x9010 reads `language,N` from `settings.txt`, counts from 0
    and falls back to row 0. The port did fall back to English; it now matches.
17. **Report**: `docs/REVERSE-ENGINEERING.md` and the README's status and progress table.
18. **First run of the deko3d build** (user, Eden, 2026-12-27): menus drawn, map `start` loaded,
    then Eden closed. The game's log stopped without an error because Eden itself died with an
    uncaught C++ exception. Eden had dumped our model vertex shader at that second, and another
    from the Mesa crash in log 13. Its source (build 8aeb5cdd3d, `vk_pipeline_cache.cpp`,
    `control_flow.cpp`) explains both: the model **fragment** shader compiled to `PRET`, which
    Eden does not implement, and Eden's error handler hits the same exception again with nothing
    left to catch it. `PRET` comes from an early `return` in `main()`; QSS-M's GLSL has two. The
    deko3d shader now has none, and xtask refuses to build a shader that contains it.

19. **Maps run** (user, Eden, 2026-12-27): campaign `start` and horde `horda_favela` played with
    deko3d, no renderer errors in the logs. Reported bug: a new game or horde started from inside
    a game freezes or has buggy spawns.
20. **Whose bug**: both halves are in the PC game too.
    - Freeze: the log stops right after "New game", in the "are you sure" question.
      `SCR_ModalMessage` waits forever and the text only names the `y` and `n` keys. PC has the same
      code and text (0xae920, 0x63700), but a PC has those keys. The port now adds a line with the
      buttons, logs each question and its answer, and can be closed while one is open.
    - Spawns: the horde menu never sets the difficulty, on PC either. The buggy run followed a
      campaign started on Hard; the good one was on the default Normal. On Hard the horde script
      plans wave 1 as wave 3, which has a boss. Kept, because this is a 1:1 port.
21. **Speed numbers were wrong**: the log counted every pass of the main loop ("800000 fps"), not
    drawn frames. Fixed. The loop also spun without a pause, because the game's config sets
    `sys_throttle 0`; it now sleeps 0.1 ms when no frame is due. Built, not run yet.
22. **Question not visible** (user, Eden, same day): `A` answers it, but it is not on the screen. The
    engine presents exactly one frame with the question and then waits without presenting again.
    That frame uses the same drawing as every menu frame, so the likely cause is that the last
    frame is not shown until another follows. Not proven. The port now redraws while it waits.
23. **Buttons in texts**: the game's hint names F2, F3, F6 and F9, and nothing on the controller was
    bound to them. Free buttons now are, and the texts name whatever button is bound. Done in
    memory when a text is looked up; the game files stay as they are.
24. **Confirmed by the user** (Eden): music, saving and loading, game over. The log shows the
    questions being answered and quicksave and quickload being used.
25. **Anti-aliasing**, the last missing part of the deko3d renderer. `vid_fsaa` draws into a
    multisampled image that is resolved wherever the engine shows, copies or reads the screen.
    Follows devkitPro's own multisampling example; the resolve call's checks in the deko3d debug
    library were read and are met. Off by default, as in the game's config. Not run yet.
26. **Everything confirmed in Eden** by the user: anti-aliasing in all modes inside a map, and the
    campaign after horde. No renderer errors in any log. The release build no longer needs
    `--gpu-checks`.
27. **Cleanup and release** (user request): the confirmed build was published as GitHub release
    `v1.0.0` and the builder's folder paths were kept out of the NRO. Then the Mesa OpenGL path,
    other-platform files, unused functions, the QSS-M Makefiles and two unused headers were
    removed; the NRO went from 8.4 MB to 2.9 MB, and `--renderer gl` is gone from xtask. Not run
    yet.
28. **Resolution and on-screen keyboard** (user request): deko3d picks 1280x720 in handheld mode
    and 1920x1080 when docked, and rebuilds the swapchain, depth image and anti-aliasing image
    when the mode changes; the engine takes the new size after the next swap. `Y` opens the
    Switch keyboard in menus with a search box, and the text goes through each menu's own key
    handler, so the filter is unchanged. Name fields in Setup, Bookmarks, the name maker and LAN
    config use the same keyboard (`nx_osk.c`). Written and built; not run yet.
29. **Regression caught by the user**: the 2.9 MB build drew the menus, and in Eden followed a
    dock/undock change (720p, 1080p, 720p), but Eden hung or closed when a map started. Eden's
    crash dump (read with `addr2line`) showed a jump to address 0 from `RSceneCache_Draw`, at a
    NULL `GL_EnableVertexAttribArrayFunc`. The cleanup had removed the `SDL_GL_GetProcAddress` ->
    `NXDK_GetProcAddress` mapping from `nx_dk.h`, so `GL_CheckExtensions` got NULL for every GL
    function and the log said "GLSL not available". The mapping is restored. Built; not run yet.
30. **Handheld UI too big** (user, Eden): the 2.9 MB build with the fix played campaign and horde
    maps and changed resolution inside a map. In handheld mode the menus, HUD and console stayed
    at their 1080p pixel size, so they filled 1.5 times more of the screen. The scale cvars
    (`scr_menuscale`, `scr_sbarscale`, `scr_conscale`, `scr_crosshairscale`) count pixels per
    virtual unit and the game's `config.cfg` keeps values for 1080p. The port now multiplies them
    by `vid.height / 1080` (`UI_SCALE` in `vid.h`, `vid_uiscale` in `gl_vidsdl.c`) at every place
    that sizes or places UI. Handheld gets the docked layout; docked is unchanged, and the cvars
    and `config.cfg` keep their 1080p values. Built; not run yet.
31. **Handheld hang** (user, Eden): the UI size build hangs in handheld mode: started in
    handheld, or after a docked -> handheld switch in a map or in the difficulty menu. Docked
    maps run. The Eden log of one run shows a libnx userspace panic: `appletGetMessage` stopped
    with `BadAppletReceiveMessage`, so the `ReceiveMessage` call returned a result other than
    "no message". The abort is in the applet loop, not a GL fault. Not fixed yet.
32. **Face buttons swapped** (user): on Switch, physical B did A and physical X did Y. SDL's
    Switch controller mapping (`SDL_gamecontrollerdb.h`: `a:b1,b:b0,x:b3,y:b2`) names the
    buttons by position: SDL A is the bottom button (Switch B), SDL B the right one (Switch A),
    SDL X/Y the top/left ones (Switch Y/X). `IN_KeyForControllerButton` in `in_sdl.c` now maps
    them to the game's B/A/Y/X on Switch builds. Built; not run yet.
33. **1.1.0** (user, Eden): the handheld UI size, the face buttons and dock/undock toggles in a
    map work. `run-133006` starts in handheld (720p), plays `start` at 59.5 fps, then toggles
    docked <-> handheld four times. No log has `osk:` lines yet, so the on-screen keyboard is
    still not tried. The log ends right after a toggle without `end of run`, and one Eden log
    still shows the `appletGetMessage` panic: the handheld hang is open and the user will help
    test it later. Release 1.1.0 holds the 2.9 MB NRO. See `TODO.md`.

## Next

- The handheld hang (JOURNEY log 31), with the user.
- A run of the on-screen keyboard (no `osk:` lines in the logs yet).
- A real Switch. See `TODO.md`.
