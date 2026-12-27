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
- First run of the 2.9 MB build (Eden, by the user): menus worked, and a dock/undock change was
  logged (720p, 1080p, 720p), but a map crashed at once because the cleanup had left every GL
  function pointer NULL (JOURNEY log 29). The fix is built and **not run yet**. The on-screen
  keyboard has not been tried yet.
- The user does the game testing. Work from the newest `sdmc:/switch/bdd3/logs/run-*.log`; do not
  assume a part works because it compiles.
- No game code or game data is tracked in git. Keep it that way (`og game/`, `dist/`, `target/`
  are ignored).

## P0 - needs a run by the user

- [ ] A map with the 2.9 MB build and the GL pointer fix: campaign and horde.
- [ ] Resolution: the Eden logs already show `deko3d: starting, 1280x720` in handheld mode and
  `deko3d: now 1920x1080` / `deko3d: now 1280x720` after a dock/undock change. Check the picture,
  HUD, menus and console at 720p (Eden handheld) and at 1080p, and with a map running at each.
- [ ] On-screen keyboard: `Y` in search boxes (Options, Maps, Keys, Mouse, Graphics, Sound, Game,
  HUD, Crosshair, Console, Extras, Video, Reset config, Campaign and Horde map lists), `A` on
  Setup (Hostname, Your name) and Bookmarks edit fields, `Y` in the name maker and LAN config
  (Port, Address). Log: `osk: opened`, `osk: text is "..."`, `osk: cancelled or failed`. Needs
  application mode (Eden reports applet type 0; on hardware hold R to start the homebrew menu).
- [ ] Compare a map with the PC game: textures, lightmaps, water (alpha 0.5), sky, fog, models,
  particles, gamma, fov 110.

## P1

- [ ] Real Switch: speed docked and handheld, sleep, leaving with HOME.
- [ ] Controller: button layout on hardware, gyro (Quakespasm-NX-Modern has it in `in_sdl.c`).
- [ ] Look at one PC screenshot of Options to settle the arrow after "languages".
- [ ] Decide whether to keep the PC game's horde difficulty bug (JOURNEY log 20). One line in
  `M_Horde_Key` (`skill 1`) would end it.
- [ ] After the new changes pass, publish a new release (for example 1.1.0) with the 2.9 MB NRO.

## Done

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
