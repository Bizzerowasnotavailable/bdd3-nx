# BDD3-NX TODO

Read `JOURNEY.md` for the history and `docs/REVERSE-ENGINEERING.md` for what the PC game does.

## Current state

- `cargo +nightly-x86_64-pc-windows-gnu run -q -p xtask -- build --gpu-checks` ->
  `dist/bdd3-nx.nro` (deko3d, about 2.9 MB). Without `--gpu-checks` it is the release build.
- Eden tests passed (user): campaign and horde maps, music, saving and loading, game over,
  anti-aliasing, horde back to campaign, with the 8.4 MB build from commit `e782594`. That build
  is GitHub release `v1.0.0`.
- Since then: unused code and the Mesa GL build removed (NRO 8.4 MB -> 2.9 MB, commit
  `963d0e7`), 720p handheld / 1080p docked, and the Switch on-screen keyboard.
- The 2.9 MB build with the GL pointer fix runs in Eden (user): campaign and horde maps,
  anti-aliasing, and dock/undock changes (720p, 1080p) inside a map.
- Build `b795086` (user, Eden): the handheld UI has the docked layout at 720p, the face
  buttons act by the names on the pad, and dock/undock toggles in a map work (`run-133006`
  starts in handheld, plays `start` at 59.5 fps, then toggles docked <-> handheld four times).
- The on-screen keyboard has not been tried yet (no `osk:` lines in any log).
- The handheld hang is still open: `run-133006` ends right after a toggle without `end of run`,
  and an earlier Eden log shows a libnx userspace panic in `appletGetMessage`
  (`BadAppletReceiveMessage`, JOURNEY log 31). The user will help test it later.
- Release `v1.1.0` holds the 2.9 MB NRO.
- The user does the game testing. Work from the newest `sdmc:/switch/bdd3/logs/run-*.log`; do not
  assume a part works because it compiles.
- No game code or game data is tracked in git. Keep it that way (`og game/`, `dist/`, `target/`
  are ignored).

## P0 - needs a run by the user

- [ ] Handheld hang: the game can stop in handheld mode after a dock/undock switch (see Current
  state and JOURNEY log 31). The user will help test it later.
- [ ] On-screen keyboard: `Y` in search boxes (Options, Maps, Keys, Mouse, Graphics, Sound, Game,
  HUD, Crosshair, Console, Extras, Video, Reset config, Campaign and Horde map lists), `A` on
  Setup (Hostname, Your name) and Bookmarks edit fields, `Y` in the name maker and LAN config
  (Port, Address). Log: `osk: opened`, `osk: text is "..."`, `osk: cancelled or failed`. Needs
  application mode (Eden reports applet type 0; on hardware hold R to start the homebrew menu).
- [ ] Compare a map with the PC game: textures, lightmaps, water (alpha 0.5), sky, fog, models,
  particles, gamma, fov 110.

## P1

- [ ] Real Switch: speed docked and handheld, sleep, leaving with HOME.
- [ ] Controller: gyro (Quakespasm-NX-Modern has it in `in_sdl.c`); check A/B/X/Y on a real pad.
- [ ] Look at one PC screenshot of Options to settle the arrow after "languages".
- [ ] Decide whether to keep the PC game's horde difficulty bug (JOURNEY log 20). One line in
  `M_Horde_Key` (`skill 1`) would end it.

## Done

- [x] Release 1.1.0 with the 2.9 MB NRO (`b795086` + version bump).
- [x] Handheld UI size: menus, HUD and console keep the docked layout at 720p (user, Eden).
- [x] Face buttons: A, B, X and Y act by the names printed on the pad (user, Eden).
- [x] 720p handheld / 1080p docked, with dock/undock toggles in a map (user, Eden).
- [x] 2.9 MB build and GL pointer fix: campaign and horde maps run in Eden; a dock/undock change
  in a map works (720p and 1080p).
- [x] Unused code removed: Mesa GL build, other-platform files, QSS-M Makefiles, dead functions
  (`963d0e7`).
- [x] On-screen keyboard (`nx_osk.c`, `menu.c`) and 720p/1080p switch (`nx_dk.c`, `gl_vidsdl.c`)
  written and built (see P0).
- [x] Music, saving, loading and the game-over menu, confirmed by the user in Eden.
- [x] Anti-aliasing, and a campaign map after horde, confirmed by the user in Eden.
- [x] Campaign and horde maps run in Eden with deko3d.
- [x] deko3d renderer written (`nx_dk.c`, `engine/shaders/`).
- [x] Fork features: glyph text, campaign, horde, lore, help, languages, controller and game-over
  menus, horde folder switching, fork builtins.
- [x] Ogg Vorbis music (bundled decoder). `MusicPak.pk3` is not read by the PC engine either.
- [x] `ex_draw_*` builtins: declared but never called by the game.
- [x] Per-run logs, crash report, `xtask symbolize`.

## Build / test notes

- Host Rust must be the `windows-gnu` toolchain on this machine (no working MSVC linker).
  `cargo ... -p xtask -- env` prints the tools it found; `help` lists every flag.
- Eden's SD card folder is `%APPDATA%/eden/sdmc`. Game data: `switch/bdd3/`. Logs:
  `switch/bdd3/logs/`. The last fatal error is also in `switch/bdd3/error.log`.
- `xtask symbolize <log>` needs the ELF of that build, kept in `target/symbols/`. Do not clean
  `target/` while logs from that build are still open.
- `xtask test <script>` drives an emulator with the scripts in `tests/`. Ask before using it: the
  user has taken over game testing.
- Don't run commands that rewrite git history or deploy without the user's OK.
