# BDD3-NX TODO

Read `JOURNEY.md` for the history and `docs/REVERSE-ENGINEERING.md` for what the PC game does.

## Current state

- `cargo +nightly-x86_64-pc-windows-gnu run -q -p xtask -- build --gpu-checks` ->
  `dist/bdd3-nx.nro` (deko3d). `--renderer gl` -> `dist/bdd3-nx-gl.nro` (Mesa OpenGL).
- The deko3d build runs campaign and horde maps in Eden. The user played it and reported one bug:
  a new game or horde started from inside a game (JOURNEY log 19, 20).
- The Mesa build boots and shows all menus in Eden, but Eden closes when a map loads (early
  `return` in the model shader, JOURNEY log 18; not fixed in the Mesa build).
- The user does the game testing. Work from the newest `sdmc:/switch/bdd3/logs/run-*.log`; do not
  assume a part works because it compiles.
- No game code or game data is tracked in git. Keep it that way (`og game/`, `dist/`, `target/`
  are ignored).

## P0 - needs a run by the user

- [ ] New game from inside a game: the question should now name the buttons (`A = y   B = n`) and
  the log should say `dialog closed: yes`.
- [ ] Music in a map; sound effects.
- [ ] A campaign map after horde (switches back to `id1`). Load/save are blocked in horde.
- [ ] Save, load, quicksave, dying and restarting. The game-over menu only shows with
  `sv_autoload 1`.
- [ ] Compare a map with the PC game: textures, lightmaps, water (alpha 0.5), sky, fog, models,
  particles, gamma, fov 110.
- [ ] Intro demo behind the menu (`startdemos mydemo`).

## P1

- [ ] Real Switch: speed docked and handheld, sleep, leaving with HOME.
- [ ] Controller: button layout on hardware, gyro (Quakespasm-NX-Modern has it in `in_sdl.c`), text
  entry in the search and name fields without a keyboard.
- [ ] Look at one PC screenshot of Options to settle the arrow after "languages".
- [ ] Decide whether to keep the PC game's horde difficulty bug (JOURNEY log 20). One line in
  `M_Horde_Key` (`skill 1`) would end it.
- [ ] Release build without `--gpu-checks` once the log stays free of deko3d errors.
- [ ] Remove the stale QSS-M Makefiles in `engine/Quake/` (xtask does not use them).

## Done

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
