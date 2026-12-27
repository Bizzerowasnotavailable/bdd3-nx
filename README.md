# BDD3-NX

Nintendo Switch port (NRO) of **BRAZILIAN DRUG DEALER 3: I OPENED A PORTAL TO HELL IN THE FAVELA TRYING TO REVIVE MIT AIA I NEED TO CLOSE IT**.

This is a 1:1 engine port, not a remake. The game logic is the original `progs.dat`
executed by the original QuakeC VM of the game's engine family (QSS-M, a QuakeSpasm /
Quake 1 derived engine). The NRO contains **no game code and no game assets**; it loads
the game's own files from the SD card at runtime.

## Repository layout

| Path | What |
|------|------|
| `engine/Quake/` | QSS-M 1.6.5 engine source (GPL-2.0) plus the Switch platform layer |
| `engine/Quake/main_sdl_nx.c`, `sys_sdl_nx.c`, `pl_nx.c`, `nx_stubs.c` | libnx / SDL2 platform glue |
| `engine/Quake/glad/` | GL function loader (from Quakespasm-NX-Modern) |
| `xtask/` | Rust build tool (multiplatform, no make/PowerShell) |
| `JOURNEY.md` | Port log: findings, decisions, current status, next steps |

Game data (`id1/`, `qssm.pak`, `*.pak`, ...) is ignored by git and must never be committed.

## Game data needed on the SD card

Copy the contents of the Steam install folder `AVIAOZIN3/` into `sdmc:/switch/bdd3/`:

```
switch/bdd3/
  id1/
    pak0.pak pak1.pak pak2.pak
    campaign.json horde.json help.json lore.json
    config.cfg autoexec.cfg languages.txt localization/ fonts/ gfx/ maps/ ...
  mg1/pak0.pak
  qssm.pak
```

Do **not** copy the Windows executables (`AVIAO3.exe`, `AVIAO3GAME.exe`, DLLs). The NRO
does not embed any of these files.

## Build

Needs devkitPro (devkitA64, libnx, switch-sdl2, switch-mesa, deko3d) and a Rust nightly
with the `x86_64-pc-windows-gnu` host toolchain (on Windows) or the native host toolchain
(elsewhere). `xtask` finds `DEVKITPRO` itself; no make and no PowerShell are used.

```
cargo +nightly-x86_64-pc-windows-gnu run -q -p xtask -- build
```

Output: `dist/bdd3-nx.nro`. Use `cargo ... -p xtask -- env` to print the detected
toolchain, or `-- build --debug` / `--no-link` for faster iterations.

## Install and run (Eden emulator)

1. Put `dist/bdd3-nx.nro` in Eden's SD card folder as `sdmc/switch/bdd3-nx.nro`
   (on Windows: `%APPDATA%\eden\sdmc\switch\bdd3-nx.nro`).
2. Put the game data in `sdmc/switch/bdd3/` (see above).
3. Start the NRO from Eden's homebrew menu.
4. If it fails, `sdmc/switch/bdd3/error.log` holds the engine's error message.

## Controls

Defaults come from the game's own `id1/config.cfg` plus QSS-M's controller support:
left stick move, right stick look, **A** jump/confirm, **B** back, **X** use,
**LB/RB** weapon impulses, **+** (Start) = Escape/menu, D-pad = menu navigation.

## Status

Milestone 1 (bring-up): the engine builds and links into a valid NRO using the
SDL2 + EGL + Mesa OpenGL path. First boot test in Eden is pending. The deko3d renderer
backend, the game-specific engine features (campaign/horde JSON, help/lore menus) and
music codecs are the next milestones. See `JOURNEY.md`.

## License and credits

GPL-2.0 (see `LICENSE`). Based on QSS-M 1.6.5 by Tim Bergeron and contributors
(QuakeSpasm lineage by Ozkan Sezer, Steven Atkinson, et al.), with Switch platform work
referenced from Quakespasm-NX-Modern by Thorhax, glad, libnx, SDL2 and Mesa.
BRAZILIAN DRUG DEALER 3 and all game data belong to their authors; this repository ships
no game code and no game assets.
